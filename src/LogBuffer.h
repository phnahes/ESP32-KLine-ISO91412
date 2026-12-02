#pragma once

#include <Arduino.h>

#include <cstdint>
#include <mutex>
#include <vector>

struct LogEntry {
    uint32_t seq = 0;
    uint8_t level = 0;
    char message[160] = {0};
};

// Ring buffer of human-readable log lines. The web diagnostics panel reads new
// lines through snapshot().
class LogBuffer {
public:
    void log(uint8_t level, const char* format, ...);
    void logHex(uint8_t level, const char* prefix, const uint8_t* data, size_t len);
    void snapshot(uint32_t& cursor, std::vector<LogEntry>& out, size_t maxLines) const;
    uint32_t version() const;

private:
    mutable std::mutex _mutex;
    static constexpr size_t kCapacity = 48;
    LogEntry _entries[kCapacity];
    uint32_t _nextSeq = 1;
};
