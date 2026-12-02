#include "SessionManager.h"

#include <cstdio>
#include <cstring>

#include <esp_task_wdt.h>

#include "PidCatalog.h"
#include "PidDecoder.h"
#include "config.h"

const char* sessionStateName(SessionState state) {
    switch (state) {
        case SessionState::Boot: return "boot";
        case SessionState::Init: return "init";
        case SessionState::Ready: return "ready";
        case SessionState::Error: return "error";
        default: return "?";
    }
}

SessionManager::SessionManager()
    : _serial(2),
      _transport(_serial, KLINE_RX_PIN, KLINE_TX_PIN),
      _obd(_transport) {}

void SessionManager::begin() {
    _queue = xQueueCreate(8, sizeof(Command));
    if (_queue == nullptr) {
        Serial.println("[SESSION] failed to create the command queue");
    }

    _transport.setDebug(true);
    _transport.begin();
    _log.log(1, "K-Line task ready: RX=%d TX=%d @ %d baud",
             KLINE_RX_PIN, KLINE_TX_PIN, KLINE_BAUD);
    _log.log(1, "Fit GD1: ISO 9141-2, 5-baud slow init, header 68 6A F1");
}

void SessionManager::startTask() {
    if (_taskHandle != nullptr) {
        return;
    }
    _running = true;
    xTaskCreatePinnedToCore(taskEntry, "kline", 8192, this, 3, &_taskHandle, 1);
}

void SessionManager::taskEntry(void* arg) {
    static_cast<SessionManager*>(arg)->task();
}

void SessionManager::task() {
    esp_task_wdt_add(nullptr);
    _log.log(1, "K-Line task started");
    setState(SessionState::Init, "");

    while (_running) {
        esp_task_wdt_reset();

        Command command;
        if (_queue != nullptr && xQueueReceive(_queue, &command, 0) == pdTRUE) {
            handleCommand(command);
        }

        switch (_status.state) {
            case SessionState::Boot:
                setState(SessionState::Init, "");
                break;
            case SessionState::Init:
                doInit();
                break;
            case SessionState::Ready:
                doPoll();
                break;
            case SessionState::Error:
                vTaskDelay(pdMS_TO_TICKS(KLINE_RECONNECT_DELAY_MS));
                setState(SessionState::Init, _status.error);
                break;
        }

        vTaskDelay(pdMS_TO_TICKS(5));
    }

    esp_task_wdt_delete(nullptr);
    vTaskDelete(nullptr);
}

void SessionManager::setState(SessionState state, const char* error) {
    std::lock_guard<std::mutex> lock(_mutex);
    _status.state = state;
    _status.connected = (state == SessionState::Ready);
    if (error != nullptr && error != _status.error) {
        strncpy(_status.error, error, sizeof(_status.error) - 1);
        _status.error[sizeof(_status.error) - 1] = '\0';
    }
}

void SessionManager::setError(const String& error) {
    std::lock_guard<std::mutex> lock(_mutex);
    strncpy(_status.error, error.c_str(), sizeof(_status.error) - 1);
    _status.error[sizeof(_status.error) - 1] = '\0';
    _status.connected = false;
}

void SessionManager::doInit() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_status.initAttempts;
        _status.connected = false;
        _status.error[0] = '\0';
    }
    _log.log(1, "init attempt #%lu",
             static_cast<unsigned long>(_status.initAttempts));

    String error;
    uint8_t kw1 = 0;
    uint8_t kw2 = 0;
    if (!_transport.slowInit(kw1, kw2, error)) {
        setError(error);
        _log.log(1, "init failed: %s", error.c_str());
        vTaskDelay(pdMS_TO_TICKS(KLINE_RECONNECT_DELAY_MS));
        return;
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        _status.kw1 = kw1;
        _status.kw2 = kw2;
        _status.connected = true;
    }
    _log.log(1, "ECU awake (keywords %02X %02X)", kw1, kw2);

    if (!discover()) {
        _log.log(1, "PID discovery failed");
        vTaskDelay(pdMS_TO_TICKS(KLINE_RECONNECT_DELAY_MS));
        return;
    }

    setState(SessionState::Ready, "");
    _log.log(1, "session ready");
}

bool SessionManager::discover() {
    uint32_t mask0 = 0;
    uint32_t mask1 = 0;
    uint32_t mask2 = 0;
    String error;

    if (!_obd.readSupportedPids(0x00, mask0, error)) {
        setError(String("PIDs 00: ") + error);
        return false;
    }
    if (!_obd.readSupportedPids(0x20, mask1, error)) {
        _log.log(2, "PIDs 20 unavailable: %s", error.c_str());
        mask1 = 0;
    }
    if (!_obd.readSupportedPids(0x40, mask2, error)) {
        _log.log(2, "PIDs 40 unavailable: %s", error.c_str());
        mask2 = 0;
    }

    _scheduler.begin(mask0, mask1, mask2);

    const uint32_t masks[3] = {mask0, mask1, mask2};
    uint8_t pidList[64] = {0};
    const size_t pidCount = collectSupportedPids(masks, pidList, sizeof(pidList));

    String pidText;
    for (size_t i = 0; i < pidCount; ++i) {
        char item[8];
        snprintf(item, sizeof(item), "%02X ", pidList[i]);
        pidText += item;
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        _status.supported[0] = mask0;
        _status.supported[1] = mask1;
        _status.supported[2] = mask2;
        _status.source = _obd.lastSource();
        _supportedPids.assign(pidList, pidList + pidCount);
    }

    _log.log(1, "Supported PIDs (%u): %s",
             static_cast<unsigned>(pidCount), pidText.c_str());
    _log.log(2, "PID masks: %08lX %08lX %08lX",
             static_cast<unsigned long>(mask0),
             static_cast<unsigned long>(mask1),
             static_cast<unsigned long>(mask2));

    // PID 01 carries MIL, DTC count and readiness monitors.
    uint8_t data[16] = {0};
    size_t len = 0;
    if (_obd.readPid(0x01, data, len, error)) {
        std::lock_guard<std::mutex> lock(_mutex);
        pids::decode(0x01, data, len, _live);
        _live.updatedAt = millis();
    } else {
        _log.log(2, "PID 01 unavailable: %s", error.c_str());
    }

    return true;
}

void SessionManager::doPoll() {
    const uint8_t fast = _scheduler.nextFast();
    if (fast != 0) {
        pollPid(fast);
    }

    const uint8_t slow = _scheduler.nextSlow();
    if (slow != 0) {
        pollPid(slow);
    }

    const uint32_t now = millis();
    if (now - _lastStatusRead >= KLINE_STATUS_INTERVAL_MS) {
        _lastStatusRead = now;
        pollPid(0x01);
    }

    if (now - _lastPoll >= KLINE_KEEPALIVE_MS) {
        pollPid(0x00);  // harmless supported-PID request, keeps the ECU awake
    }

    if (_consecutiveErrors >= KLINE_MAX_CONSECUTIVE_ERRORS) {
        _consecutiveErrors = 0;
        setState(SessionState::Init, "too many consecutive errors");
        _log.log(1, "reconnecting: too many consecutive errors");
        return;
    }

    vTaskDelay(pdMS_TO_TICKS(_pollMs));
}

void SessionManager::pollPid(uint8_t pid) {
    const uint32_t start = millis();
    uint8_t data[16] = {0};
    size_t len = 0;
    String error;

    if (!_obd.readPid(pid, data, len, error)) {
        ++_consecutiveErrors;
        setError(error);
        _log.log(2, "PID %02X failed (%u/%u): %s", pid,
                 _consecutiveErrors, KLINE_MAX_CONSECUTIVE_ERRORS, error.c_str());
        return;
    }

    _consecutiveErrors = 0;
    _lastPoll = millis();

    std::lock_guard<std::mutex> lock(_mutex);
    if (pid != 0x00) {
        pids::decode(pid, data, len, _live);
        _live.updatedAt = millis();
    }
    _status.latencyMs = millis() - start;
    _status.source = _obd.lastSource();
    _status.connected = true;
    _status.error[0] = '\0';
}

bool SessionManager::enqueue(const Command& command) {
    if (_queue == nullptr) {
        return false;
    }
    if (xQueueSend(_queue, &command, 0) != pdTRUE) {
        _log.log(1, "command queue full");
        return false;
    }
    return true;
}

void SessionManager::requestReadDtcs() {
    Command command;
    command.type = CmdType::ReadDtcs;
    enqueue(command);
}

void SessionManager::requestClearDtcs(const char* confirmation) {
    Command command;
    command.type = CmdType::ClearDtcs;
    strncpy(command.confirmation, confirmation ? confirmation : "",
            sizeof(command.confirmation) - 1);
    enqueue(command);
}

void SessionManager::requestScanPids() {
    Command command;
    command.type = CmdType::ScanPids;
    enqueue(command);
}

void SessionManager::requestInit() {
    Command command;
    command.type = CmdType::Init;
    enqueue(command);
}

void SessionManager::requestRaw(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0 || len > sizeof(Command::data)) {
        return;
    }
    Command command;
    command.type = CmdType::Raw;
    command.len = len;
    memcpy(command.data, data, len);
    enqueue(command);
}

void SessionManager::handleCommand(const Command& command) {
    switch (command.type) {
        case CmdType::ReadDtcs:
            readAllDtcs();
            break;
        case CmdType::ClearDtcs:
            clearDtcs(command.confirmation);
            break;
        case CmdType::ScanPids:
            scanPids();
            break;
        case CmdType::Init:
            _log.log(1, "init requested by the dashboard");
            setState(SessionState::Init, "manual init");
            break;
        case CmdType::Raw:
            sendRaw(command.data, command.len);
            break;
        default:
            break;
    }
}

void SessionManager::readAllDtcs() {
    _log.log(1, "reading DTCs...");
    String error;

    std::vector<Dtc> stored;
    if (_obd.readDtcs(0x03, stored, error)) {
        _dtcs.set(0x03, stored);
        _log.log(1, "Stored DTCs: %u", static_cast<unsigned>(stored.size()));
    } else {
        _log.log(1, "failed to read stored DTCs: %s", error.c_str());
    }

    std::vector<Dtc> pending;
    if (_obd.readDtcs(0x07, pending, error)) {
        _dtcs.set(0x07, pending);
        _log.log(1, "Pending DTCs: %u", static_cast<unsigned>(pending.size()));
    } else {
        _log.log(2, "pending DTCs unavailable: %s", error.c_str());
    }

    std::vector<Dtc> permanent;
    if (_obd.readDtcs(0x0A, permanent, error)) {
        _dtcs.set(0x0A, permanent);
        _log.log(1, "Permanent DTCs: %u", static_cast<unsigned>(permanent.size()));
    } else {
        _log.log(2, "permanent DTCs unavailable: %s", error.c_str());
    }
}

void SessionManager::clearDtcs(const char* confirmation) {
    if (confirmation == nullptr || strcmp(confirmation, "CLEAR") != 0) {
        _log.log(1, "clear DTC refused: invalid confirmation");
        return;
    }

    _log.log(1, "clearing DTCs...");
    String error;
    if (!_obd.clearDtcs(error)) {
        _log.log(1, "failed to clear DTCs: %s", error.c_str());
        return;
    }
    _log.log(1, "DTCs cleared; readiness monitors were reset");
    _dtcs.set(0x03, {});
    _dtcs.set(0x07, {});
    _dtcs.set(0x0A, {});
    readAllDtcs();
}

void SessionManager::scanPids() {
    _log.log(1, "scanning supported PIDs...");
    if (!discover()) {
        _log.log(1, "scan failed");
    }
}

void SessionManager::sendRaw(const uint8_t* data, size_t len) {
    uint8_t response[KLINE_MAX_FRAME] = {0};
    size_t responseLen = 0;
    String error;

    String tx;
    for (size_t i = 0; i < len; ++i) {
        char byte[4];
        snprintf(byte, sizeof(byte), "%02X ", data[i]);
        tx += byte;
    }

    const bool ok = _obd.raw(data, len, response, sizeof(response), responseLen, error);
    String rx;
    if (ok) {
        for (size_t i = 0; i < responseLen; ++i) {
            char byte[4];
            snprintf(byte, sizeof(byte), "%02X ", response[i]);
            rx += byte;
        }
        _log.logHex(1, "RAW RX", response, responseLen);
    } else {
        rx = "ERROR: " + error;
        _log.log(1, "RAW failed: %s", error.c_str());
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        _rawTx = tx;
        _rawRx = rx;
        ++_rawVersion;
    }
}

void SessionManager::setPollInterval(uint32_t ms) {
    if (ms < KLINE_MIN_POLL_MS) ms = KLINE_MIN_POLL_MS;
    if (ms > KLINE_MAX_POLL_MS) ms = KLINE_MAX_POLL_MS;
    _pollMs = ms;
    _log.log(1, "polling interval: %lu ms", static_cast<unsigned long>(ms));
}

uint32_t SessionManager::pollInterval() const {
    return _pollMs;
}

void SessionManager::getLive(LiveData& out) const {
    std::lock_guard<std::mutex> lock(_mutex);
    out = _live;
}

void SessionManager::getStatus(SessionStatus& out) const {
    std::lock_guard<std::mutex> lock(_mutex);
    out = _status;
    out.uptimeMs = millis();
}

void SessionManager::getSupportedPids(std::vector<uint8_t>& out) const {
    std::lock_guard<std::mutex> lock(_mutex);
    out = _supportedPids;
}

bool SessionManager::getRawResult(String& tx, String& rx, uint32_t& version) const {
    std::lock_guard<std::mutex> lock(_mutex);
    tx = _rawTx;
    rx = _rawRx;
    version = _rawVersion;
    return version != 0;
}
