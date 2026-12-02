# K-Line FIT

Diagnostic interface for **ISO 9141-2 OBD-II on the K-line**, using an
**ESP32 + L9637D**. The reference vehicle is the **Honda Fit GD1**, but the
firmware works with any car that uses this same K-line protocol. The firmware
starts a Wi-Fi access point with a web dashboard: no router, internet, app or
cloud is required.

> **Warning:** this is an experimental project. You are working on the car's
> electrical system at your own risk. Use a fuse, transient protection and never
> connect 12 V to the ESP32 logic pins. Do not use the clear-DTC button to bypass
> emissions inspections or hide faults.

**Status:** the firmware builds, the dashboard is included and the native tests
pass. In-car validation still depends on your hardware. Start on the bench and
follow [`docs/TESTING.md`](docs/TESTING.md).

## Vehicle compatibility

The example and bench target is the **Honda Fit GD1**, the 1.3 L i-DSI
front-wheel-drive first-generation Fit/Jazz. The first-generation GD family
uses the same K-line diagnostic family, but ECU/PID support can vary:

| Vehicle | Chassis | Notes |
|---|---|---|
| Fit/Jazz 1.3 2WD | **GD1** | Reference target of this project |
| Fit 1.3 4WD (JDM) | GD2 | Same generation; verify PID set and connector |
| Fit/Jazz 1.5 2WD | GD3 | Same generation; verify PID set and connector |
| Fit 1.5 4WD (JDM) | GD4 | Same generation; verify PID set and connector |
| Jazz 1.2 (Europe) | GD5 | Same generation; verify PID set and connector |
| Any ISO 9141-2 OBD-II vehicle | — | Should work at the protocol level; supported PIDs vary |

The GD generation was produced from roughly 2001 to 2008, depending on the
market. A 16-pin OBD-II connector alone does not guarantee ISO 9141-2: confirm
pin 7 and the protocol before connecting.

**Not supported as-is:** CAN (ISO 15765), KWP2000 fast init, KWP2000 slow init
with a different frame, and proprietary Honda diagnostic modes such as mode
`21`. This firmware targets standard ISO 9141-2 + OBD-II.

## Why ISO 9141-2 instead of KWP2000 fast init

Some Honda diagnostic interfaces use KWP2000 fast init, especially on
motorcycles. The Fit GD1 is different:

| Item | Fit GD1 |
|---|---|
| Protocol | ISO 9141-2 |
| Initialisation | slow init: `0x33` at 5 baud for ~2 s |
| ECU response | `0x55`, KW1, KW2 |
| Handshake | complement of KW2 (e.g. `F7`) |
| Baud rate | 10,400, 8N1 |
| Header | `68 6A F1` / `48 6B 10` |
| Checksum | sum of all bytes, modulo 256 |
| Services | OBD-II: `01`, `02`, `03`, `04`, `07`, `09`, `0A` |

This firmware implements the Fit path. A KWP2000 fast-init sequence will not
wake this ECU.

## Features

- 5-baud slow init with bit-banging on the TX pin.
- ISO 9141-2 handshake and keyword logging.
- Automatic supported-PID discovery (`01 00`, `01 20`, `01 40`) as soon as the
  session opens, shown as chips in the Engine panel.
- Polling for RPM, speed, coolant, TPS, MAP, IAT, MAF, load, timing, fuel trims,
  battery voltage, fuel level, runtime and distance with MIL on.
- Stored (`03`), pending (`07`) and permanent (`0A`) DTC reading.
- DTC clearing (`04`) only after typing `CLEAR` in the dashboard.
- Automatic reconnection and keep-alive requests.
- Access point with captive portal, HTTP and WebSocket.
- Responsive dashboard with overview, engine, DTCs, graphs, diagnostics and
  settings.
- Hex console, manual request and live logs.
- Native tests for checksums, frames, DTCs, PIDs and the 5-baud bit order.

## Hardware

Full BOM and wiring: [`docs/WIRING.md`](docs/WIRING.md). Summary:

| Item | Notes |
|---|---|
| ESP32 DevKitC / WROOM-32 | Confirmed; 3.3 V; **do not use WROVER** (GPIO16/17 are PSRAM) |
| L9637D | ISO 9141-2 transceiver |
| 74AHCT125 | 3.3 V to 5 V level shifter on TX |
| 510 ohm / 0.5 W | K-line pull-up to +12 V |
| 10 k + 20 k | RX divider (5 V to 3.33 V) |
| 12 V to 5 V buck | 3 A, automotive protection recommended |
| 0.5 A fuse + SMBJ24A TVS | Protection on OBD pin 16 |
| OBD-II male connector | J1962, 16 pins |

Connection summary:

```
OBD 16 --[fuse]--[TVS]-- +12 V --> buck --> 5 V --> ESP32 + L9637D VCC
OBD 4/5 ------------------------------> common GND
OBD 7 --------------------------------> L9637D K (pin 6)
L9637D K --[510R]--> +12 V
ESP32 GPIO17 --> 74AHCT125 --> L9637D TX (pin 4)
L9637D RX (pin 1) --[10k]--> GPIO16 --[20k]--> GND
```

A bench-only **LM7805** option for the L9637D logic supply is documented in
[`docs/WIRING.md`](docs/WIRING.md#8-bench-power-option-lm7805). It is not the
best choice for the ESP32.

## Build and flash

Requirements: PlatformIO Core or the PlatformIO extension for VS Code.

```bash
# build
pio run

# flash firmware
pio run -t upload

# flash the dashboard (LittleFS)
pio run -t uploadfs

# serial monitor
pio device monitor -b 115200
```

If the serial port is not detected, pass `--upload-port` and the monitor port
for your system.

## Usage

1. Turn the ignition to ON. The ECU only answers with the ignition on.
2. Connect the adapter to the OBD-II port.
3. On your phone or laptop, join the `FitKLine-XXXX` network.
4. Default password: `fit12345678` (change it in `include/config.h`).
5. Open `http://192.168.4.1`. Many phones open the captive portal automatically.
6. The dashboard shows `init` while it tries the slow init and `ready` when the
   session is open.
7. Use **Read DTCs** with the engine off or idling. To clear codes, type
   `CLEAR` in the confirmation dialog.

There is no internet on the AP. All assets are served from the ESP32 LittleFS.

## Dashboard panels

A static preview with simulated data is in
[`docs/preview/`](docs/preview/). It opens in a browser without an ESP32.

| Overview | Engine |
|---|---|
| ![Overview](docs/preview/overview.jpg) | ![Engine](docs/preview/engine.jpg) |

| DTCs | Diagnostics |
|---|---|
| ![DTCs](docs/preview/dtcs.jpg) | ![Diagnostics](docs/preview/diagnostics.jpg) |

| Panel | Contents |
|---|---|
| Overview | RPM, speed, coolant, TPS, MAP, IAT, battery, fuel, MIL, DTCs, latency |
| Engine | load, timing, STFT/LTFT, MAF, MAP, temperatures, voltage, runtime, supported PIDs |
| DTCs | stored, pending, permanent, descriptions, clear button |
| Graphs | RPM/speed/coolant/TPS/MAP history, pause |
| Diagnostics | console, manual request, reinit, PID scan, keywords, source |
| Settings | polling interval, theme, reboot, SSID, firmware |

## Project layout

```
include/                 configuration and shared structs
lib/protocol/            ISO 9141-2, K-line transport, OBD-II, PIDs
src/                     session, DTC store, logs, web, application
data/                    dashboard (HTML/CSS/JS) stored in LittleFS
test/                    native protocol tests
tools/ecu_simulator/     second ESP32 + L9637D that simulates the ECU
scripts/                 test and bench tools
docs/                    wiring, protocol, testing, API, Honda PIDs and preview
docs/preview/            static dashboard mock-up with simulated data
```

## Tests

```bash
./scripts/run_native_tests.sh
```

The script compiles the pure protocol sources with `g++` and runs the tests
without hardware. See [`docs/TESTING.md`](docs/TESTING.md) for the bench and
in-car checklist.

To run everything that does not need a car:

```bash
./scripts/check_all.sh
```

### ECU simulator

Included in [`tools/ecu_simulator/`](tools/ecu_simulator/): a second
ESP32 + L9637D that pretends to be the Fit ECU, with slow init, PIDs, DTCs and
bench commands (`rpm`, `speed`, `dtc add`, `ign on/off`, `demo`).

```bash
pio run -d tools/ecu_simulator
pio run -d tools/ecu_simulator -t upload
pio device monitor -d tools/ecu_simulator -b 115200
```

It lets you validate the whole tester -> K-line -> dashboard path without the
car. See the simulator README for K-to-K wiring and commands.

## Known limitations

- **ISO 9141-2 K-line only.** The GD1 does not use CAN; other cars may. Confirm
  the protocol before using this on another model or model year.
- **VIN:** the implementation reads only the first frame of `09 02`. The full
  VIN requires multiple frames and is not implemented yet.
- **Honda proprietary PIDs:** mode `21` and Honda tables are not implemented.
  The focus is standard OBD-II. Sources and a safe path to add them are in
  [`docs/HONDA_PIDS.md`](docs/HONDA_PIDS.md).
- **More than 3 DTCs:** only the first mode 03 frame is read; multi-frame
  sequencing is not implemented yet.
- **No OTA in AP mode.** Update over USB, or add STA support in a future version.
- **No OLED/SD** in this version; the hardware and firmware were kept simple.

## Safety

- 0.5 A fuse on pin 16.
- TVS and reverse-polarity diode.
- Common ground between OBD, buck, ESP32 and L9637D.
- Do not leave the adapter plugged in for days: pin 16 is permanent +12 V.
- Avoid connecting or disconnecting with the ignition on.
- Clearing DTCs resets readiness monitors. Do not use it to bypass inspections.

## License

MIT. See [`LICENSE`](LICENSE).
