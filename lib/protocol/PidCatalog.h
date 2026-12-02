#pragma once

#include <cstddef>
#include <cstdint>

// Human-readable name for a standard OBD-II PID. Unknown PIDs return "PID".
const char* pidName(uint8_t pid);

// Fills out[] with the PIDs flagged in the three supported-PID masks.
// Returns the number of PIDs written.
size_t collectSupportedPids(const uint32_t masks[3], uint8_t* out, size_t max);
