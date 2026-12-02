#pragma once

#include <cstdint>

// Snapshot of the values we decode from OBD-II mode 01.
// All values are already converted to physical units.
struct LiveData {
    bool     valid       = false;
    uint32_t updatedAt   = 0;       // millis() when the last valid PID arrived

    float rpm            = 0.0f;
    float speed          = 0.0f;    // km/h
    float coolant        = 0.0f;    // deg C
    float tps            = 0.0f;    // %
    float map            = 0.0f;    // kPa
    float iat            = 0.0f;    // deg C
    float maf            = 0.0f;    // g/s
    float load           = 0.0f;    // %
    float timing         = 0.0f;    // deg before TDC
    float stft           = 0.0f;    // %
    float ltft           = 0.0f;    // %
    float battery        = 0.0f;    // V
    float fuelLevel      = 0.0f;    // %
    float baro           = 0.0f;    // kPa
    float ambient        = 0.0f;    // deg C
    float oilTemp        = 0.0f;    // deg C
    float accel          = 0.0f;    // accelerator pedal, %

    uint16_t runtime     = 0;       // s since engine start
    uint16_t distanceMil = 0;       // km since MIL on

    bool    mil          = false;
    uint8_t dtcCount     = 0;       // number of DTCs reported by PID 01
    uint8_t readiness[3] = {0, 0, 0};
};
