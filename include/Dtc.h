#pragma once

#include <cstdint>

// SAE J2012 / OBD-II diagnostic trouble code, e.g. "P0133".
struct Dtc {
    char code[6] = {0};
};
