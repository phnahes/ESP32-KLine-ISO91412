#include "PidDecoder.h"

namespace pids {
namespace {

uint16_t u16(const uint8_t* data) {
    return static_cast<uint16_t>((data[0] << 8) | data[1]);
}

}  // namespace

bool decode(uint8_t pid, const uint8_t* data, size_t len, LiveData& live) {
    if (data == nullptr) {
        return false;
    }

    switch (pid) {
        case 0x01:  // MIL, DTC count and readiness monitors
            if (len < 4) return false;
            live.mil = (data[0] & 0x80) != 0;
            live.dtcCount = data[0] & 0x7F;
            live.readiness[0] = data[1];
            live.readiness[1] = data[2];
            live.readiness[2] = data[3];
            break;

        case 0x04:  // calculated engine load, %
            if (len < 1) return false;
            live.load = data[0] * 100.0f / 255.0f;
            break;

        case 0x05:  // coolant temperature, deg C
            if (len < 1) return false;
            live.coolant = static_cast<float>(data[0]) - 40.0f;
            break;

        case 0x06:  // short-term fuel trim, %
            if (len < 1) return false;
            live.stft = data[0] / 1.28f - 100.0f;
            break;

        case 0x07:  // long-term fuel trim, %
            if (len < 1) return false;
            live.ltft = data[0] / 1.28f - 100.0f;
            break;

        case 0x0B:  // intake manifold pressure, kPa
            if (len < 1) return false;
            live.map = static_cast<float>(data[0]);
            break;

        case 0x0C:  // engine speed, rpm
            if (len < 2) return false;
            live.rpm = u16(data) / 4.0f;
            break;

        case 0x0D:  // vehicle speed, km/h
            if (len < 1) return false;
            live.speed = static_cast<float>(data[0]);
            break;

        case 0x0E:  // timing advance, deg before TDC
            if (len < 1) return false;
            live.timing = data[0] / 2.0f - 64.0f;
            break;

        case 0x0F:  // intake air temperature, deg C
            if (len < 1) return false;
            live.iat = static_cast<float>(data[0]) - 40.0f;
            break;

        case 0x10:  // MAF, g/s
            if (len < 2) return false;
            live.maf = u16(data) / 100.0f;
            break;

        case 0x11:  // throttle position, %
            if (len < 1) return false;
            live.tps = data[0] * 100.0f / 255.0f;
            break;

        case 0x1F:  // run time since engine start, s
            if (len < 2) return false;
            live.runtime = u16(data);
            break;

        case 0x21:  // distance travelled with MIL on, km
            if (len < 2) return false;
            live.distanceMil = u16(data);
            break;

        case 0x2F:  // fuel level, %
            if (len < 1) return false;
            live.fuelLevel = data[0] * 100.0f / 255.0f;
            break;

        case 0x33:  // barometric pressure, kPa
            if (len < 1) return false;
            live.baro = static_cast<float>(data[0]);
            break;

        case 0x42:  // control module voltage, V
            if (len < 2) return false;
            live.battery = u16(data) / 1000.0f;
            break;

        case 0x46:  // ambient air temperature, deg C
            if (len < 1) return false;
            live.ambient = static_cast<float>(data[0]) - 40.0f;
            break;

        case 0x49:  // accelerator pedal position D, %
        case 0x4A:  // accelerator pedal position E, %
            if (len < 1) return false;
            live.accel = data[0] * 100.0f / 255.0f;
            break;

        case 0x5C:  // engine oil temperature, deg C
            if (len < 1) return false;
            live.oilTemp = static_cast<float>(data[0]) - 40.0f;
            break;

        default:
            return false;
    }

    live.valid = true;
    return true;
}

}  // namespace pids
