#include "AppController.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <esp_task_wdt.h>

#include <cstring>
#include <vector>

#include "DtcDescriptions.h"
#include "config.h"

namespace {

int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

size_t parseHex(const char* text, uint8_t* out, size_t maxLen) {
    if (text == nullptr) {
        return 0;
    }
    size_t count = 0;
    int high = -1;
    for (const char* p = text; *p != '\0' && count < maxLen; ++p) {
        const int value = hexNibble(*p);
        if (value < 0) {
            continue;  // spaces, colons and dashes are separators
        }
        if (high < 0) {
            high = value;
        } else {
            out[count++] = static_cast<uint8_t>((high << 4) | value);
            high = -1;
        }
    }
    return count;
}

void addDtcArray(JsonDocument& doc, const char* name,
                 const std::vector<Dtc>& list) {
    JsonArray array = doc.createNestedArray(name);
    for (const Dtc& dtc : list) {
        JsonObject item = array.createNestedObject();
        item["code"] = dtc.code;
        item["desc"] = describeDtc(dtc.code);
    }
}

}  // namespace

AppController::AppController() {}

void AppController::begin() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("=== K-Line FIT ===");
    Serial.printf("Firmware %s\n", FW_VERSION);
    Serial.println("Honda Fit GD1 / ISO 9141-2 / slow init 5 baud");

    esp_task_wdt_init(10, true);

    if (!LittleFS.begin(true)) {
        Serial.println("[SYS] LittleFS failed; the dashboard will not load");
    } else {
        Serial.println("[SYS] LittleFS mounted");
    }

    _session.begin();

    _web.onCommand([this](const char* data, size_t len) {
        handleCommand(data, len);
    });
    _web.onConnect([this](uint32_t clientId) {
        _initialClientId = clientId;
    });
    _web.begin();

    _session.startTask();

    xTaskCreatePinnedToCore(broadcastTask, "webcast", 8192, this, 2,
                            &_broadcastTask, 0);
    Serial.println("[SYS] ready");
}

void AppController::loop() {
    _web.loop();
    delay(10);
}

void AppController::handleCommand(const char* json, size_t len) {
    StaticJsonDocument<512> doc;
    const DeserializationError error = deserializeJson(doc, json, len);
    if (error) {
        _session.log().log(1, "invalid JSON: %s", error.c_str());
        return;
    }

    const char* command = doc["cmd"] | "";
    if (strcmp(command, "readDtcs") == 0) {
        _session.requestReadDtcs();
    } else if (strcmp(command, "clearDtcs") == 0) {
        handleClearDtcs(doc["confirm"] | "");
    } else if (strcmp(command, "scanPids") == 0) {
        _session.requestScanPids();
    } else if (strcmp(command, "init") == 0) {
        _session.requestInit();
    } else if (strcmp(command, "setPoll") == 0) {
        const uint32_t ms = doc["ms"] | KLINE_DEFAULT_POLL_MS;
        _session.setPollInterval(ms);
    } else if (strcmp(command, "raw") == 0) {
        handleRaw(doc["hex"] | "");
    } else if (strcmp(command, "reboot") == 0) {
        _session.log().log(1, "reboot requested by the dashboard");
        delay(150);
        ESP.restart();
    } else {
        _session.log().log(1, "unknown command: %s", command);
    }
}

void AppController::handleClearDtcs(const char* confirmation) {
    if (confirmation == nullptr || strcmp(confirmation, "CLEAR") != 0) {
        _session.log().log(1, "clearing DTC requires the CLEAR confirmation");
        return;
    }
    _session.requestClearDtcs(confirmation);
}

void AppController::handleRaw(const char* hex) {
    uint8_t buffer[16];
    const size_t len = parseHex(hex, buffer, sizeof(buffer));
    if (len == 0) {
        _session.log().log(1, "empty or invalid RAW request");
        return;
    }
    _session.requestRaw(buffer, len);
}

void AppController::buildState(String& out) {
    SessionStatus status;
    LiveData live;
    _session.getStatus(status);
    _session.getLive(live);

    StaticJsonDocument<2048> doc;
    doc["type"] = "state";
    doc["ts"] = millis();

    JsonObject st = doc.createNestedObject("status");
    st["state"] = sessionStateName(status.state);
    st["connected"] = status.connected;
    st["protocol"] = status.protocol;
    st["fw"] = FW_VERSION;
    st["ap"] = _web.apSsid();
    st["kw1"] = status.kw1;
    st["kw2"] = status.kw2;
    st["source"] = status.source;
    st["initAttempts"] = status.initAttempts;
    st["latency"] = status.latencyMs;
    st["uptime"] = status.uptimeMs;
    st["error"] = status.error;
    st["pollMs"] = _session.pollInterval();
    st["clients"] = _web.clientCount();
    JsonArray supported = st.createNestedArray("supported");
    supported.add(status.supported[0]);
    supported.add(status.supported[1]);
    supported.add(status.supported[2]);

    std::vector<uint8_t> pids;
    _session.getSupportedPids(pids);
    JsonArray pidArray = st.createNestedArray("pids");
    for (uint8_t pid : pids) {
        pidArray.add(pid);
    }

    JsonObject l = doc.createNestedObject("live");
    l["valid"] = live.valid;
    l["updatedAt"] = live.updatedAt;
    l["rpm"] = live.rpm;
    l["speed"] = live.speed;
    l["coolant"] = live.coolant;
    l["tps"] = live.tps;
    l["map"] = live.map;
    l["iat"] = live.iat;
    l["maf"] = live.maf;
    l["load"] = live.load;
    l["timing"] = live.timing;
    l["stft"] = live.stft;
    l["ltft"] = live.ltft;
    l["battery"] = live.battery;
    l["fuel"] = live.fuelLevel;
    l["baro"] = live.baro;
    l["ambient"] = live.ambient;
    l["oilTemp"] = live.oilTemp;
    l["accel"] = live.accel;
    l["runtime"] = live.runtime;
    l["distanceMil"] = live.distanceMil;
    l["mil"] = live.mil;
    l["dtcCount"] = live.dtcCount;
    JsonArray readiness = l.createNestedArray("readiness");
    readiness.add(live.readiness[0]);
    readiness.add(live.readiness[1]);
    readiness.add(live.readiness[2]);

    serializeJson(doc, out);
}

void AppController::buildDtcs(String& out) {
    std::vector<Dtc> stored;
    std::vector<Dtc> pending;
    std::vector<Dtc> permanent;
    _session.dtcs().snapshot(stored, pending, permanent);

    StaticJsonDocument<3072> doc;
    doc["type"] = "dtcs";
    doc["storedCount"] = stored.size();
    doc["pendingCount"] = pending.size();
    doc["permanentCount"] = permanent.size();
    addDtcArray(doc, "stored", stored);
    addDtcArray(doc, "pending", pending);
    addDtcArray(doc, "permanent", permanent);
    serializeJson(doc, out);
}

bool AppController::buildLogs(String& out) {
    std::vector<LogEntry> entries;
    _session.log().snapshot(_logCursor, entries, 8);
    if (entries.empty()) {
        return false;
    }

    StaticJsonDocument<3072> doc;
    doc["type"] = "logs";
    JsonArray array = doc.createNestedArray("items");
    for (const LogEntry& entry : entries) {
        JsonObject item = array.createNestedObject();
        item["seq"] = entry.seq;
        item["level"] = entry.level;
        item["msg"] = entry.message;
    }
    serializeJson(doc, out);
    return true;
}

bool AppController::buildRaw(String& out, uint32_t& version) {
    String tx;
    String rx;
    if (!_session.getRawResult(tx, rx, version)) {
        return false;
    }

    StaticJsonDocument<512> doc;
    doc["type"] = "raw";
    doc["version"] = version;
    doc["tx"] = tx;
    doc["rx"] = rx;
    serializeJson(doc, out);
    return true;
}

void AppController::sendInitial(uint32_t clientId) {
    String state;
    buildState(state);
    _web.sendTo(clientId, state.c_str());

    String dtcs;
    buildDtcs(dtcs);
    _web.sendTo(clientId, dtcs.c_str());
    _dtcVersionSent = _session.dtcs().version();

    String logs;
    if (buildLogs(logs)) {
        _web.sendTo(clientId, logs.c_str());
    }

    String raw;
    uint32_t version = 0;
    if (buildRaw(raw, version)) {
        _web.sendTo(clientId, raw.c_str());
        _rawVersionSent = version;
    }
}

void AppController::broadcastTask(void* arg) {
    AppController* self = static_cast<AppController*>(arg);
    esp_task_wdt_add(nullptr);

    for (;;) {
        esp_task_wdt_reset();

        const uint32_t initial = self->_initialClientId;
        if (initial != 0) {
            self->_initialClientId = 0;
            self->sendInitial(initial);
        }

        String state;
        self->buildState(state);
        self->_web.broadcast(state);

        const uint32_t dtcVersion = self->_session.dtcs().version();
        if (dtcVersion != self->_dtcVersionSent) {
            String dtcs;
            self->buildDtcs(dtcs);
            self->_web.broadcast(dtcs);
            self->_dtcVersionSent = dtcVersion;
        }

        String logs;
        if (self->buildLogs(logs)) {
            self->_web.broadcast(logs);
        }

        String raw;
        uint32_t rawVersion = 0;
        if (self->buildRaw(raw, rawVersion) &&
            rawVersion != self->_rawVersionSent) {
            self->_web.broadcast(raw);
            self->_rawVersionSent = rawVersion;
        }

        vTaskDelay(pdMS_TO_TICKS(250));
    }
}
