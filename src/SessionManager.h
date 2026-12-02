#pragma once

#include <Arduino.h>

#include <mutex>
#include <vector>

#include "DtcStore.h"
#include "KLineTransport.h"
#include "LiveData.h"
#include "LogBuffer.h"
#include "Obd2Service.h"
#include "PidScheduler.h"

enum class SessionState : uint8_t {
    Boot,
    Init,
    Ready,
    Error,
};

struct SessionStatus {
    SessionState state = SessionState::Boot;
    bool connected = false;
    uint8_t kw1 = 0;
    uint8_t kw2 = 0;
    uint8_t source = 0;
    uint32_t initAttempts = 0;
    uint32_t latencyMs = 0;
    uint32_t uptimeMs = 0;
    uint32_t supported[3] = {0, 0, 0};
    char protocol[16] = "ISO 9141-2";
    char error[80] = "";
};

const char* sessionStateName(SessionState state);

// Owns the K-Line task, the OBD-II service and the shared state.
// Public methods are safe to call from the web/task context.
class SessionManager {
public:
    SessionManager();

    void begin();
    void startTask();

    void requestReadDtcs();
    void requestClearDtcs(const char* confirmation);
    void requestScanPids();
    void requestInit();
    void requestRaw(const uint8_t* data, size_t len);
    void setPollInterval(uint32_t ms);

    uint32_t pollInterval() const;

    void getLive(LiveData& out) const;
    void getStatus(SessionStatus& out) const;
    void getSupportedPids(std::vector<uint8_t>& out) const;
    bool getRawResult(String& tx, String& rx, uint32_t& version) const;

    DtcStore& dtcs() { return _dtcs; }
    const DtcStore& dtcs() const { return _dtcs; }
    LogBuffer& log() { return _log; }
    const LogBuffer& log() const { return _log; }

private:
    enum class CmdType : uint8_t {
        None,
        ReadDtcs,
        ClearDtcs,
        ScanPids,
        Init,
        Raw,
    };

    struct Command {
        CmdType type = CmdType::None;
        uint8_t data[16] = {0};
        size_t len = 0;
        char confirmation[8] = {0};
    };

    static void taskEntry(void* arg);
    void task();
    void handleCommand(const Command& command);

    void doInit();
    bool discover();
    void doPoll();
    void pollPid(uint8_t pid);
    void readAllDtcs();
    void clearDtcs(const char* confirmation);
    void scanPids();
    void sendRaw(const uint8_t* data, size_t len);

    void setState(SessionState state, const char* error = "");
    void setError(const String& error);
    bool enqueue(const Command& command);

    HardwareSerial _serial;
    KLineTransport _transport;
    Obd2Service _obd;
    PidScheduler _scheduler;
    DtcStore _dtcs;
    LogBuffer _log;

    QueueHandle_t _queue = nullptr;
    TaskHandle_t _taskHandle = nullptr;

    mutable std::mutex _mutex;
    LiveData _live;
    SessionStatus _status;
    std::vector<uint8_t> _supportedPids;

    volatile uint32_t _pollMs = 150;
    uint32_t _lastPoll = 0;
    uint32_t _lastStatusRead = 0;
    uint8_t _consecutiveErrors = 0;

    String _rawTx;
    String _rawRx;
    uint32_t _rawVersion = 0;

    volatile bool _running = false;
};
