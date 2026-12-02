#include "PidScheduler.h"

namespace {

const uint8_t kSlowPids[] = {
    0x05,  // coolant
    0x11,  // TPS
    0x0B,  // MAP
    0x0F,  // IAT
    0x04,  // engine load
    0x0E,  // timing advance
    0x06,  // STFT
    0x07,  // LTFT
    0x10,  // MAF
    0x42,  // module voltage
    0x1F,  // run time
    0x2F,  // fuel level
    0x33,  // barometric pressure
    0x21,  // distance with MIL
    0x46,  // ambient temperature
    0x5C,  // oil temperature
};

constexpr size_t kSlowCount = sizeof(kSlowPids) / sizeof(kSlowPids[0]);

}  // namespace

void PidScheduler::begin(uint32_t mask0, uint32_t mask1, uint32_t mask2) {
    _masks[0] = mask0;
    _masks[1] = mask1;
    _masks[2] = mask2;
    _fastIndex = 0;
    _slowIndex = 0;
}

bool PidScheduler::supported(uint8_t pid) const {
    if (pid == 0) {
        return false;
    }
    const uint8_t index = static_cast<uint8_t>((pid - 1) / 32);
    if (index > 2) {
        return false;
    }
    const uint8_t bit = static_cast<uint8_t>(31 - ((pid - 1) % 32));
    return (_masks[index] & (1UL << bit)) != 0;
}

uint8_t PidScheduler::nextFast() {
    for (uint8_t attempt = 0; attempt < 2; ++attempt) {
        const uint8_t pid = (_fastIndex == 0) ? 0x0C : 0x0D;
        _fastIndex = static_cast<uint8_t>((_fastIndex + 1) % 2);
        if (supported(pid)) {
            return pid;
        }
    }
    return 0;
}

uint8_t PidScheduler::nextSlow() {
    for (size_t attempt = 0; attempt < kSlowCount; ++attempt) {
        const uint8_t pid = kSlowPids[_slowIndex];
        _slowIndex = static_cast<uint8_t>((_slowIndex + 1) % kSlowCount);
        if (supported(pid)) {
            return pid;
        }
    }
    return 0;
}

uint32_t PidScheduler::mask(uint8_t index) const {
    return index < 3 ? _masks[index] : 0;
}
