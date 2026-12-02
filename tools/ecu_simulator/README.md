# ECU simulator (bench)

This separate project turns a **second ESP32 + L9637D** into a fake Honda Fit
GD1 ECU. It lets you test the adapter and dashboard without plugging anything
into the car.

## What it simulates

- ISO 9141-2 slow init: waits for `0x33` at 5 baud, answers `55 08 08` and does
  the `F7` handshake.
- OBD-II `01` with supported PIDs: RPM, speed, coolant, TPS, MAP, IAT, MAF,
  load, timing, fuel trims, voltage, fuel level, runtime, etc.
- `03` / `07` / `0A` for DTCs.
- `04` to clear DTCs.
- `09 02` with a fake VIN (first frame only).
- Negative `7F` responses for unsupported PIDs/services.
- USB serial bench commands to change RPM, speed, temperature, DTCs, MIL,
  ignition and demo mode.

## Wiring

```
                 +12 V (bench supply)
                      |
                 [510 ohm]  (only ONE pull-up on the line)
                      |
Tester K (OBD 7) -----+----- Simulator L9637D K (pin 6)
                      |
                    Common GND
```

- Connect **tester K** to **simulator K**.
- Common GND between both boards, the 12 V supply and the L9637D.
- Power both L9637D with **5 V on VCC** and **12 V on VS**.
- Power both ESP32 boards with **5 V** (buck or USB).
- Use **one** 510 ohm pull-up from K to +12 V. If both boards already have a
  pull-up, remove one.
- **Do not connect OBD pin 16** to the simulator; use the bench supply.
- The simulator does not need an OBD connector.

A bench-only LM7805 can supply the L9637D VCC (a few mA). Do not use it for the
ESP32 with Wi-Fi, and do not back-feed the USB-TTL 5 V pin. See
[`../../docs/WIRING.md`](../../docs/WIRING.md#8-bench-power-option-lm7805).

## Flash

```bash
pio run -d tools/ecu_simulator
pio run -d tools/ecu_simulator -t upload
pio device monitor -d tools/ecu_simulator -b 115200
```

The simulator monitor is separate from the tester monitor. Open two terminals:

```bash
# terminal 1 - tester
pio device monitor -b 115200

# terminal 2 - simulator
pio device monitor -d tools/ecu_simulator -b 115200
```

## Commands

Type these in the simulator monitor:

| Command | Effect |
|---|---|
| `help` | List commands |
| `status` | Show current values and PID masks |
| `rpm 3000` | Set RPM |
| `speed 60` | Set speed |
| `coolant 90` | Set coolant temperature |
| `tps 20` | Set TPS |
| `map 40` | Set MAP |
| `iat 30` | Set intake air temperature |
| `batt 12.6` | Set battery voltage |
| `mil on` / `mil off` | Turn MIL on/off |
| `dtc add P0133` | Add a DTC (max 3) |
| `dtc clear` | Clear DTCs |
| `dtc list` | List DTCs |
| `ign on` / `ign off` | Simulate ignition on/off |
| `demo on` / `demo off` | RPM/TPS vary automatically |
| `reset` | End the session and go back to listening for `0x33` |

## Test flow

1. Power the simulator. The monitor should show it is waiting for `0x33`.
2. Power the tester. The dashboard should move from `init` to `ready`.
3. On the simulator, run `demo on`; RPM on the dashboard should oscillate.
4. Run `speed 60`; the panel should show 60 km/h.
5. Run `dtc add P0133`, then **Read DTCs** in the dashboard. `P0133` should
   appear.
6. Run `dtc clear` or use the clear button in the dashboard.
7. Run `ign off`; the tester should lose the session and try to reconnect.
8. Run `ign on`; the tester should return to `ready` on the next attempt.
9. Run `reset` to simulate an ECU reboot.

## Limitations

- The simulator answers only one frame per request; VIN/DTC multi-frame is not
  implemented.
- The 5-baud detection is done by GPIO sampling; it is suitable for the bench
  but is not as precise as a dedicated UART.
- The simulator does not replace in-car testing: it validates the electronics,
  protocol and dashboard, not the vehicle harness.
- Do not use the simulator in place of the ECU with the car running.
