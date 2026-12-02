#pragma once

#include <cstddef>
#include <cstdint>

// Chooses which PIDs to poll. The supported-PID masks come from mode 01
// PIDs 00/20/40, where bit 31 of mask 0 means PID 0x01.
class PidScheduler {
public:
    void begin(uint32_t mask0, uint32_t mask1, uint32_t mask2);

    bool supported(uint8_t pid) const;
    uint8_t nextFast();   // alternates 0x0C and 0x0D when supported
    uint8_t nextSlow();   // round-robin over the remaining PIDs
    uint32_t mask(uint8_t index) const;

private:
    uint32_t _masks[3] = {0, 0, 0};
    uint8_t _fastIndex = 0;
    uint8_t _slowIndex = 0;
};
