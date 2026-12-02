# Scripts

All scripts use the Python 3 standard library. The project uses a local
virtualenv, following the machine convention:

```bash
python3 -m venv .venv
```

## run_native_tests.sh

Compiles and runs the protocol tests without hardware:

```bash
./scripts/run_native_tests.sh
```

Requires `g++` (Xcode Command Line Tools on macOS).

## check_all.sh

Runs everything that can be done without the car: native tests, Python/JS syntax
checks, firmware build and LittleFS image:

```bash
./scripts/check_all.sh
```

## serial_monitor.py

Simple serial monitor, no `pyserial`:

```bash
.venv/bin/python scripts/serial_monitor.py /dev/tty.usbserial-0001
.venv/bin/python scripts/serial_monitor.py /dev/ttyUSB0 --baud 115200
```

Use `Ctrl+C` to exit. On macOS, find the port with:

```bash
ls /dev/tty.*
```

## decode_kline_log.py

Decodes logs containing hex sequences:

```bash
.venv/bin/python scripts/decode_kline_log.py capture.log
pio device monitor | .venv/bin/python scripts/decode_kline_log.py -
```

It validates the ISO 9141-2 checksum, identifies requests/responses, translates
services and PIDs, and decodes DTCs. Example:

```bash
.venv/bin/python scripts/decode_kline_log.py test/fixtures/sample_frames.log
```
