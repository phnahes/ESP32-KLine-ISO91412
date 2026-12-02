# Testing

## 1. Native tests (no hardware)

```bash
./scripts/run_native_tests.sh
```

To run everything that can be done without the car (tests, Python/JS syntax,
firmware build and LittleFS image):

```bash
./scripts/check_all.sh
```

The script compiles:

- `lib/protocol/Iso9141.cpp`
- `lib/protocol/PidDecoder.cpp`
- `lib/protocol/PidScheduler.cpp`
- `test/test_protocol.cpp`

with `g++` and runs the tests. It covers:

- checksum and `68 6A F1 ...` frame construction;
- parsing `48 6B 10 ...`;
- rejection of invalid checksums;
- 5-baud `0x33` bit order;
- DTC decoding (P0133, P0300, U0100);
- RPM, speed, coolant and PID 01 formulas;
- supported-PID bitmap.

Expected output:

```
OK: protocol tests passed
```

## 2. Bench test

### 2.1 Equipment

- 12 V bench supply with a 0.5 A current limit.
- Multimeter.
- Oscilloscope or logic analyser (recommended).
- Assembled adapter.
- ESP32 with the firmware flashed.

### 2.2 Without the car

1. Power the buck with 12 V and check for 5 V at its output.
2. Measure 5 V at the L9637D VCC and 74AHCT125 VCC.
3. Measure 3.3 V at GPIO17 idle.
4. Measure ~3.3 V at GPIO16 (RX divider) idle.
5. Connect the K-line to a 510 ohm pull-up to 12 V; the line should idle at 12 V.
6. Open the serial monitor and watch the boot and init attempts.
7. Without an ECU, the firmware should stay in `init` and log "no 0x55 response".

If you want a bench-only 5 V source for the L9637D, an LM7805 from the 12 V
supply works for the few mA of the logic side. See
[`WIRING.md`](WIRING.md#8-bench-power-option-lm7805). Do not use the 7805 to
power the ESP32 with Wi-Fi; use the buck or USB.

### 2.3 ECU simulator

The project includes a ready-made emulator in
[`tools/ecu_simulator/`](../tools/ecu_simulator/). It is a second ESP32 + L9637D
that:

- waits for the 5-baud `0x33`;
- answers `55 08 08`;
- reads the `F7` handshake;
- answers `01 00`, `01 0C`, `01 0D`, `01 05`, `03`, `04`, `07`, `0A` and `09 02`;
- accepts bench commands (`rpm`, `speed`, `dtc add`, `ign off`, `demo`).

Wiring: tester K <-> simulator K, common GND, 12 V on both L9637D VS pins and
**one** 510 ohm pull-up on the K-line. See the simulator README.

A simple emulator already lets you validate:

- echo;
- timeouts;
- checksums;
- reconnection;
- DTC reading;
- negative responses (`7F`).

If you have an ELM327 or an OBD-II simulator, it can also serve as a frame
reference.

## 3. In-car test

### 3.1 Before plugging in

- Battery at rest: ~12.4 V.
- OBD pin 16: battery voltage.
- Pins 4 and 5: continuity to the body.
- Pin 7 with ignition ON: ~12 V idle.
- Pin 15: not connected.
- Confirm that the connector is the 16-pin J1962.

### 3.2 First connection

1. Ignition **ON**, engine off.
2. Connect the adapter.
3. Open the AP and the dashboard.
4. Watch the log:

```
[KLINE] slow init: 0x33 @ 5 baud
[KLINE] sync OK, keywords 08 08
[KLINE] handshake echoed
[KLINE] Supported PIDs: ...
[KLINE] session ready
```

5. The dashboard should move from `init` to `ready`.
6. The Engine panel should list the supported PIDs discovered automatically
   from `01 00`, `01 20` and `01 40`. **Scan PIDs** repeats the discovery.
7. Read RPM, speed, coolant and voltage.
8. Read the DTCs.

### 3.3 Engine running

1. Start the engine.
2. Check idle RPM (about 700-900 rpm, depending on the version).
3. Check speed with the car stopped (0 km/h).
4. Check coolant rising gradually.
5. Check voltage between ~13.5 and 14.5 V with the alternator charging.
6. Turn on headlights, A/C and windows; watch for checksum errors.
7. Run for 20-30 minutes and check reconnection and buck temperature.

### 3.4 DTCs

- Read with ignition ON and the engine off, if possible.
- Do not clear codes without writing them down first.
- If you clear them, remember that readiness monitors will reset.
- After clearing, drive the car and read again to see whether the code returns.

## 4. Test tools

### 4.1 Serial monitor

```bash
.venv/bin/python scripts/serial_monitor.py /dev/tty.usbserial-0001
```

On macOS the port is usually `/dev/tty.usbserial-*` or
`/dev/tty.SLAB_USBtoUART`. On Linux it is `/dev/ttyUSB0`.

### 4.2 Log decoder

Save the monitor output to a file and run:

```bash
.venv/bin/python scripts/decode_kline_log.py capture.log
```

It finds hex sequences, validates the checksum and translates services, PIDs and
DTCs.

### 4.3 Dashboard console

In the **Diagnostics** panel:

- **Reinit:** forces a new session.
- **Scan PIDs:** repeats discovery.
- **Read DTCs:** reads `03`, `07` and `0A`.
- **Manual request:** sends a complete frame, including the checksum. Example:

```
68 6A F1 01 0C D0
```

The response appears in TX/RX and in the console.

## 5. Troubleshooting checklist

| Observation | What to check |
|---|---|
| Stuck in `init` | ignition ON; pin 7; GND; 12 V at VS; 5 V at VCC |
| `no 0x55 response` | inverted TX; level shifter; open pin 7; sleeping ECU |
| `sync inesperado` | noise; baud rate; another protocol; L-line needed |
| Odd `keywords` | may be KWP2000, not ISO 9141-2 |
| `echo not received` | RX not connected; divider; unpowered transceiver |
| `invalid frame/checksum` | noise; marginal 3.3 V level; baud rate; crystal |
| `no response from ECU` | P2 longer than 300 ms; busy ECU; ignition |
| `NRC 0x12` | service not supported by this ECU |
| Dashboard opens but does not update | WebSocket; phone firewall; captive portal |
| AP does not appear | bad antenna; `WiFi.softAP` failed; reset |
| ESP32 reboots | 5 V brownout; weak buck; Wi-Fi current spike; capacitors |

## 6. Oscilloscope checks

With ignition ON and the adapter connected:

- **Idle:** pin 7 at ~12 V.
- **Slow init:** 10 levels of 200 ms; start low, data bits LSB first, stop high.
- **Sync:** `0x55` at 10,400 8N1 right after the stop bit.
- **Request:** `68 6A F1 ...` on pin 7, pulling toward 0 V.
- **Response:** `48 6B 10 ...` a few milliseconds later.

If pin 7 never reaches ~0 V, the L9637D internal transistor is not conducting:
check TX, VCC and GND.

## 7. Stress test

- Leave the dashboard open for 1 hour with the engine running.
- Open and close the browser several times.
- Turn the ignition off and on; the firmware should return to `init` and
  reconnect.
- Disconnect and reconnect the OBD connector with the ignition off, then turn it
  on.
- Check that free heap does not fall continuously (serial monitor).
- If possible, inject noise (headlights, A/C, horn) and watch for checksum
  errors.
