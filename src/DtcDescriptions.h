#pragma once

#include <cstdint>

// Small description table for the most common Honda Fit / generic OBD-II
// codes. Unknown codes still appear in the dashboard; the description is
// "Consult the service manual".
const char* describeDtc(const char* code);
