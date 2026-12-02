#include "PidCatalog.h"

const char* pidName(uint8_t pid) {
    switch (pid) {
        case 0x01: return "MIL/readiness";
        case 0x02: return "freeze frame DTC";
        case 0x03: return "fuel system status";
        case 0x04: return "engine load";
        case 0x05: return "coolant temperature";
        case 0x06: return "short-term fuel trim";
        case 0x07: return "long-term fuel trim";
        case 0x08: return "fuel system status";
        case 0x09: return "fuel pressure";
        case 0x0A: return "fuel pressure";
        case 0x0B: return "MAP";
        case 0x0C: return "RPM";
        case 0x0D: return "vehicle speed";
        case 0x0E: return "timing advance";
        case 0x0F: return "intake air temperature";
        case 0x10: return "MAF";
        case 0x11: return "throttle position";
        case 0x12: return "secondary air status";
        case 0x13: return "oxygen sensors";
        case 0x14: return "O2 sensor 1";
        case 0x15: return "O2 sensor 2";
        case 0x16: return "O2 sensor 3";
        case 0x17: return "O2 sensor 4";
        case 0x18: return "O2 sensor 5";
        case 0x19: return "O2 sensor 6";
        case 0x1A: return "O2 sensor 7";
        case 0x1B: return "O2 sensor 8";
        case 0x1C: return "OBD standard";
        case 0x1D: return "O2 sensors";
        case 0x1E: return "auxiliary input";
        case 0x1F: return "engine runtime";
        case 0x20: return "supported PIDs 21-40";
        case 0x21: return "distance with MIL";
        case 0x22: return "fuel rail pressure";
        case 0x23: return "fuel rail pressure";
        case 0x24: return "O2 sensor 1";
        case 0x25: return "O2 sensor 2";
        case 0x26: return "O2 sensor 3";
        case 0x27: return "O2 sensor 4";
        case 0x28: return "O2 sensor 5";
        case 0x29: return "O2 sensor 6";
        case 0x2A: return "O2 sensor 7";
        case 0x2B: return "O2 sensor 8";
        case 0x2C: return "commanded EGR";
        case 0x2D: return "EGR error";
        case 0x2E: return "evap purge";
        case 0x2F: return "fuel level";
        case 0x30: return "warm-ups since clear";
        case 0x31: return "distance since clear";
        case 0x32: return "evap pressure";
        case 0x33: return "barometric pressure";
        case 0x34: return "O2 sensor 1";
        case 0x35: return "O2 sensor 2";
        case 0x36: return "O2 sensor 3";
        case 0x37: return "O2 sensor 4";
        case 0x38: return "O2 sensor 5";
        case 0x39: return "O2 sensor 6";
        case 0x3A: return "O2 sensor 7";
        case 0x3B: return "O2 sensor 8";
        case 0x3C: return "catalyst temperature";
        case 0x3D: return "catalyst temperature";
        case 0x3E: return "catalyst temperature";
        case 0x3F: return "catalyst temperature";
        case 0x40: return "supported PIDs 41-60";
        case 0x41: return "monitor status";
        case 0x42: return "module voltage";
        case 0x43: return "absolute load";
        case 0x44: return "commanded equivalence ratio";
        case 0x45: return "relative throttle position";
        case 0x46: return "ambient temperature";
        case 0x47: return "absolute throttle position B";
        case 0x48: return "absolute throttle position C";
        case 0x49: return "accelerator pedal D";
        case 0x4A: return "accelerator pedal E";
        case 0x4B: return "accelerator pedal F";
        case 0x4C: return "commanded throttle";
        case 0x4D: return "time with MIL";
        case 0x4E: return "time since clear";
        case 0x4F: return "max equivalence ratio";
        case 0x50: return "max MAF";
        case 0x51: return "fuel type";
        case 0x52: return "ethanol percentage";
        case 0x53: return "absolute evap pressure";
        case 0x54: return "evap pressure";
        case 0x55: return "short O2 trim";
        case 0x56: return "long O2 trim";
        case 0x57: return "short O2 trim";
        case 0x58: return "long O2 trim";
        case 0x59: return "fuel rail pressure";
        case 0x5A: return "relative accelerator pedal";
        case 0x5B: return "hybrid battery life";
        case 0x5C: return "engine oil temperature";
        case 0x5D: return "fuel injection timing";
        case 0x5E: return "engine fuel rate";
        case 0x5F: return "emission requirements";
        case 0x60: return "supported PIDs 61-80";
        default: return "PID";
    }
}

size_t collectSupportedPids(const uint32_t masks[3], uint8_t* out, size_t max) {
    if (masks == nullptr || out == nullptr || max == 0) {
        return 0;
    }

    size_t count = 0;
    for (uint16_t pid = 1; pid <= 0x60 && count < max; ++pid) {
        const uint8_t index = static_cast<uint8_t>((pid - 1) / 32);
        const uint8_t bit = static_cast<uint8_t>(31 - ((pid - 1) % 32));
        if ((masks[index] & (1UL << bit)) != 0) {
            out[count++] = static_cast<uint8_t>(pid);
        }
    }
    return count;
}
