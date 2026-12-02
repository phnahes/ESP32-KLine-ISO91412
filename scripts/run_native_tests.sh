#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT}/.pio/native"
mkdir -p "${BUILD_DIR}"

CXX="${CXX:-g++}"
"${CXX}" -std=c++17 -Wall -Wextra -Werror \
    -I"${ROOT}/include" \
    -I"${ROOT}/lib/protocol" \
    "${ROOT}/test/test_protocol.cpp" \
    "${ROOT}/lib/protocol/Iso9141.cpp" \
    "${ROOT}/lib/protocol/PidCatalog.cpp" \
    "${ROOT}/lib/protocol/PidDecoder.cpp" \
    "${ROOT}/lib/protocol/PidScheduler.cpp" \
    -o "${BUILD_DIR}/test_protocol"

"${BUILD_DIR}/test_protocol"
