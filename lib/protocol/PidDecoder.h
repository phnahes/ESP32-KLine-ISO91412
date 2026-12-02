#pragma once

#include <cstddef>
#include <cstdint>

#include "LiveData.h"

namespace pids {

// Decodes the data bytes of a mode 01 response into live. Returns false if the
// PID is unsupported by this firmware or the payload is too short.
bool decode(uint8_t pid, const uint8_t* data, size_t len, LiveData& live);

}  // namespace pids
