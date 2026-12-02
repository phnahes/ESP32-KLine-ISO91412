#include "LogBuffer.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

void LogBuffer::log(uint8_t level, const char* format, ...) {
    char message[160];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    {
        std::lock_guard<std::mutex> lock(_mutex);
        LogEntry& entry = _entries[_nextSeq % kCapacity];
        entry.seq = _nextSeq;
        entry.level = level;
        strncpy(entry.message, message, sizeof(entry.message) - 1);
        entry.message[sizeof(entry.message) - 1] = '\0';
        ++_nextSeq;
    }

    Serial.printf("[%lu] %s\n", static_cast<unsigned long>(millis()), message);
}

void LogBuffer::logHex(uint8_t level, const char* prefix,
                       const uint8_t* data, size_t len) {
    if (data == nullptr) {
        return;
    }
    char buffer[256];
    int offset = snprintf(buffer, sizeof(buffer), "%s [%u]: ",
                          prefix, static_cast<unsigned>(len));
    const size_t maxBytes = len > 64 ? 64 : len;
    for (size_t i = 0; i < maxBytes && offset < static_cast<int>(sizeof(buffer)) - 4; ++i) {
        offset += snprintf(buffer + offset, sizeof(buffer) - offset, "%02X ", data[i]);
    }
    log(level, "%s", buffer);
}

void LogBuffer::snapshot(uint32_t& cursor, std::vector<LogEntry>& out,
                         size_t maxLines) const {
    std::lock_guard<std::mutex> lock(_mutex);
    out.clear();

    const uint32_t last = _nextSeq - 1;
    uint32_t start = (cursor == 0) ? (last > kCapacity ? last - kCapacity + 1 : 1)
                                   : cursor + 1;
    if (start < 1) {
        start = 1;
    }

    for (uint32_t seq = start; seq <= last && out.size() < maxLines; ++seq) {
        const LogEntry& entry = _entries[seq % kCapacity];
        if (entry.seq == seq) {
            out.push_back(entry);
        }
    }
    cursor = last;
}

uint32_t LogBuffer::version() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return _nextSeq - 1;
}
