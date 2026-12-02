# Protocol: ISO 9141-2 on the K-line (Fit GD1 example)

## 1. Summary

The Fit GD1 is the reference vehicle for this document, but the sequence below
applies to any **ISO 9141-2 OBD-II** car on the K-line. The ECU address, keyword
values, supported PIDs and keep-alive behaviour can vary by model. Check them
with a scan tool before assuming they match the Fit.

The Fit GD1 uses **ISO 9141-2**, not KWP2000 fast init. The sequence is slower
and happens in two phases:

1. **5 baud:** the tester sends address `0x33` for about 2 s.
2. **10,400 baud, 8N1:** the ECU answers `0x55`, sends keywords and starts the
   OBD-II session.

The application protocol is standard OBD-II (SAE J1979) with services `01`,
`02`, `03`, `04`, `07`, `09` and `0A`.

## 2. Electrical levels

- The K-line idles at **~12 V** (idle high).
- The ECU and the tester pull the line to **~0 V** to transmit (open collector,
  half-duplex).
- The L9637D converts the 12 V line to 5 V logic.
- The ESP32 is 3.3 V: RX needs a divider and TX needs a level shifter.
- Every transmitted byte is reflected back on RX (**echo**). The firmware reads
  and discards the echo before reading the ECU response.

## 3. 5-baud slow init

### 3.1 `0x33` byte format

`0x33` = `0011 0011` binary. At 5 baud, LSB first, each bit lasts 200 ms:

| Part | Level | Duration |
|---|---|---|
| Start | low | 200 ms |
| bit 0 = 1 | high | 200 ms |
| bit 1 = 1 | high | 200 ms |
| bit 2 = 0 | low | 200 ms |
| bit 3 = 0 | low | 200 ms |
| bit 4 = 1 | high | 200 ms |
| bit 5 = 1 | high | 200 ms |
| bit 6 = 0 | low | 200 ms |
| bit 7 = 0 | low | 200 ms |
| Stop | high | 200 ms |

Total: 10 bits x 200 ms = **2 s**.

Let the line idle for ~300 ms before starting. After the stop bit, switch back
to 10,400 8N1.

### 3.2 ECU response

| Step | Direction | Byte | Timing |
|---|---|---|---|
| 1 | ECU -> tester | `0x55` (sync) | W1 = 60-300 ms |
| 2 | ECU -> tester | KW1 | W2 = 5-20 ms |
| 3 | ECU -> tester | KW2 | W3 = 0-20 ms |
| 4 | tester -> ECU | `~KW2` | W4 = 25-50 ms |
| 5 | ECU -> tester | echo of `~KW2` | W5 = 25-50 ms |

If KW1/KW2 are `08 08` or `94 94`, the protocol is **ISO 9141-2**. Other values
indicate KWP2000 slow; the current firmware logs the keywords and continues with
the ISO frame. If your car is not ISO, the frame and services must be adapted.

Example:

```
Tester: 33 @ 5 baud
ECU:    55 08 08
Tester: F7            (~0x08)
ECU:    F7            (echo)
```

## 4. ISO 9141-2 frame

### 4.1 Request

```
68 6A F1 <service> <data...> <checksum>
```

| Byte | Value | Meaning |
|---|---|---|
| 0 | `0x68` | request format |
| 1 | `0x6A` | functional address (all ECUs) |
| 2 | `0xF1` | tester address |
| 3 | service | `01`, `03`, `04`, ... |
| ... | data | PID and parameters |
| last | checksum | sum of previous bytes, modulo 256 |

### 4.2 Response

```
48 6B <source> <service+0x40> <data...> <checksum>
```

| Byte | Value | Meaning |
|---|---|---|
| 0 | `0x48` | response format |
| 1 | `0x6B` | tester address |
| 2 | `0x10` | engine ECU (may vary) |
| 3 | `0x41` | response to service `01` |
| ... | data | PID and values |
| last | checksum | sum modulo 256 |

The firmware accepts `0x6B` and `0x6A` in byte 1 because some ECUs answer with
the functional address.

### 4.3 Checksum

```
checksum = (sum of all preceding bytes) & 0xFF
```

Examples:

```
68 + 6A + F1 + 01 + 0C = 0x1D0 -> D0
68 6A F1 01 0C D0
```

```
48 + 6B + 10 + 41 + 0C + 1A + F8 = 0x222 -> 22
48 6B 10 41 0C 1A F8 22
```

Do not confuse this with the two's-complement checksum used by some KWP2000
implementations (`0x100 - sum`). The Fit uses a **plain sum**.

## 5. Request examples

| Function | Request | Expected response |
|---|---|---|
| Supported PIDs 01-20 | `68 6A F1 01 00 C4` | `48 6B 10 41 00 ...` |
| RPM | `68 6A F1 01 0C D0` | `48 6B 10 41 0C 1A F8 22` |
| Speed | `68 6A F1 01 0D D1` | `48 6B 10 41 0D 00 11` |
| Coolant | `68 6A F1 01 05 C9` | `48 6B 10 41 05 57 ...` |
| Stored DTCs | `68 6A F1 03 C6` | `48 6B 10 43 ...` |
| Pending DTCs | `68 6A F1 07 CA` | `48 6B 10 47 ...` |
| Permanent DTCs | `68 6A F1 0A CD` | `48 6B 10 4A ...` |
| Clear DTCs | `68 6A F1 04 C7` | `48 6B 10 44 07` |
| VIN (first frame) | `68 6A F1 09 02 CE` | `48 6B 10 49 02 01 ...` |

## 6. PIDs and formulas

The firmware discovers supported PIDs with `01 00`, `01 20` and `01 40`. The
bits indicate which PIDs exist. For example, in the `01 00` response, bit 31
(most significant) is PID `0x01`, bit 30 is `0x02`, and so on. PID `0x20` is
bit 0.

| PID | Quantity | Bytes | Formula |
|---|---|---|---|
| `01` | MIL, DTC count, readiness | 4 | A: bit 7 = MIL; bits 6-0 = DTC count |
| `04` | engine load | 1 | `A * 100 / 255` |
| `05` | coolant | 1 | `A - 40` |
| `06` | STFT | 1 | `A / 1.28 - 100` |
| `07` | LTFT | 1 | `A / 1.28 - 100` |
| `0B` | MAP | 1 | `A` kPa |
| `0C` | RPM | 2 | `(A*256+B)/4` |
| `0D` | speed | 1 | `A` km/h |
| `0E` | timing advance | 1 | `A/2 - 64` |
| `0F` | IAT | 1 | `A - 40` |
| `10` | MAF | 2 | `(A*256+B)/100` g/s |
| `11` | TPS | 1 | `A*100/255` |
| `1F` | runtime | 2 | `A*256+B` s |
| `21` | distance with MIL | 2 | `A*256+B` km |
| `2F` | fuel level | 1 | `A*100/255` |
| `33` | barometric pressure | 1 | `A` kPa |
| `42` | module voltage | 2 | `(A*256+B)/1000` V |
| `46` | ambient temperature | 1 | `A - 40` |

## 7. DTCs

Each DTC uses two bytes. The first byte:

```
bits 7-6: system (00=P, 01=C, 10=B, 11=U)
bits 5-4: first digit (0-3)
bits 3-0 + byte 2: remaining 12 bits
```

Examples:

```
01 33 -> P0133
03 00 -> P0300
C1 00 -> U0100
00 00 -> padding, ignore
```

Mode `03` returns stored DTCs; `07`, pending; `0A`, permanent. Mode `04` clears
stored DTCs and resets readiness monitors.

## 8. Timing and tolerances

| Parameter | Typical range |
|---|---|
| W1 (sync after 0x33) | 60-300 ms |
| W2 (sync -> KW1) | 5-20 ms |
| W3 (KW1 -> KW2) | 0-20 ms |
| W4 (KW2 -> tester reply) | 25-50 ms |
| P2 (end of request -> start of response) | 25-50 ms |
| P3 (between response bytes) | 20-50 ms |
| Firmware first-response timeout | 300 ms |
| Firmware inter-byte timeout | 60 ms |

The firmware is conservative: it waits up to 300 ms for the first response byte
and considers the response complete after 60 ms of silence.

## 9. Common errors

| Symptom | Likely cause |
|---|---|
| No `0x55` | ignition off; wrong pin 7; GND; L9637D without 12 V; inverted TX |
| `0x55` but odd keywords | not ISO 9141-2 (possibly KWP) |
| Handshake without echo | some ECUs do not echo; firmware continues |
| Response with bad checksum | noise, wrong baud, marginal logic level |
| Echo not received | open line, unpowered transceiver, RX not connected |
| `NRC 0x12` | service not supported / conditions not met |
| Empty DTC list | no active codes, or mode 03 not supported |
| Clear DTC fails | ignition must be ON; some ECUs require the engine off |


