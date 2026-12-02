#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT}"

PYTHON="${PYTHON:-}"
if [[ -z "${PYTHON}" ]]; then
    if [[ -x "${ROOT}/.venv/bin/python" ]]; then
        PYTHON="${ROOT}/.venv/bin/python"
    else
        PYTHON="python3"
    fi
fi

echo "== native protocol tests =="
./scripts/run_native_tests.sh

echo "== python syntax =="
"${PYTHON}" -m py_compile scripts/serial_monitor.py scripts/decode_kline_log.py

echo "== dashboard javascript syntax =="
if command -v node >/dev/null 2>&1; then
    node --check data/app.js
else
    echo "node not found; skipping app.js syntax check"
fi

echo "== firmware build =="
pio run

echo "== filesystem image =="
pio run -t buildfs

echo "== ecu simulator build =="
pio run -d tools/ecu_simulator

echo "OK: all checks passed"
