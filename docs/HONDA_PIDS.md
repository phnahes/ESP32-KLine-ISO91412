# Honda proprietary PIDs

## Short answer

There is **no official public Honda PID list** for the Fit GD1. Honda publishes
diagnostic data through service information and the HDS tool, not as an open
standard. What exists online is community reverse engineering, and most of it is
for other platforms, other model years or CAN/UDS cars.

The current firmware implements **standard OBD-II** only. Honda-specific
readings need a separate table and, on the K-line, usually a different
request/response path.

## Sources that do exist

| Source | What it covers | Caveat |
|---|---|---|
| [kerpz/ArduinoHondaUNI](https://github.com/kerpz/ArduinoHondaUNI) | Honda 3-pin DLC, ECUs before 2002; custom `21AA`, `22AA`, `24AA` access | OBD1 3-pin, not the GD1 16-pin OBD-II port |
| [AutotronicCommunity/Honda_Keihin_KLine_Protocol](https://github.com/AutotronicCommunity/Honda_Keihin_KLine_Protocol) | Honda Keihin K-line protocol notes | Reverse-engineered; verify against your ECU |
| [CarGeek Honda Fit PIDs](https://cargeek.org/vehicles/honda/fit/pids) | Large database of mode `22` requests and module addresses | Many entries are unverified; mostly newer CAN/UDS platforms |
| [huhwhatbruh/HondaDiagnosticSuite](https://github.com/huhwhatbruh/HondaDiagnosticSuite) | Open-source Honda diagnostic tool | Targets modern Honda modules, not GD1 K-line |
| Torque Pro / Car Scanner community PID files | Mode `22` custom PIDs for various Hondas | Usually CAN cars; formulas and addresses vary by ECU |

None of these is a drop-in list for a 2003 Fit GD1 on ISO 9141-2.

## Mode 21 vs mode 22

- **Mode `21`** is "read data by local identifier". It is common on older Honda
  K-line ECUs.
- **Mode `22`** is "read data by common identifier". It is common on CAN/UDS
  Hondas and in Torque custom PID files.

Sending mode `22` to a GD1 K-line ECU may simply return a negative response or
nothing. The correct service, header and address have to be confirmed on the
car.

## Why this is not just "add a PID number"

A proprietary reading needs more than an ID:

| Field | Example | Why it matters |
|---|---|---|
| Service | `21` or `22` | Different request semantics |
| Header/address | `68 6A F1` or Honda-specific | The ECU may not answer the OBD functional address |
| Identifier | `0x0100`, `0x2301`, ... | Model/ECU-specific |
| Reply offset | byte 3, bits 4-7, ... | Honda replies pack many signals per response |
| Formula | `x * 0.1`, `(A*256+B)/4`, ... | Wrong scaling gives plausible but wrong values |
| Unit | `C`, `kPa`, `rpm`, ... | Dashboard labels |
| Length | 1, 2, 4 bytes | Bit/byte extraction |

## How to add them safely

1. **Capture a known-good session.** Use a Honda HDS, a known-working scan tool,
   or a logic analyser on the K-line while reading the desired parameter.
2. **Record the exact request and response.** Include header, service,
   identifier, checksum and timing.
3. **Confirm the protocol path.** Is it standard `68 6A F1` OBD, Honda mode
   `21`, or a Honda-specific header? Does the ECU echo the request?
4. **Add one table entry at a time.** Do not add a whole list from a forum
   without testing.
5. **Validate against the car.** Compare with a known gauge or the HDS value.
6. **Only then expose it in the dashboard.**

A possible table shape for a future firmware version:

```cpp
struct HondaPid {
    uint8_t  service;      // 0x21 or 0x22
    uint16_t identifier;   // e.g. 0x0100
    uint8_t  header;       // 0x68 for OBD, or Honda-specific
    uint8_t  length;       // expected payload length
    uint8_t  offset;       // first data byte
    float    scale;
    float    bias;
    const char* name;
    const char* unit;
};
```

## What the current firmware can do today

- Discover and poll standard OBD-II PIDs.
- Send a **manual raw request** from the Diagnostics panel, including arbitrary
  Honda mode `21`/`22` bytes.
- Show the raw response in hex.

That is enough to start probing a car, but not enough to decode proprietary
values automatically.

## Recommendation

Do not hardcode a random list from the internet. The safe path is:

1. capture the traffic for the specific GD1 ECU;
2. add a small table of verified PIDs;
3. validate each formula;
4. then extend the dashboard.

If you can capture a session with HDS or a known scanner, the raw request and
response bytes are enough to build the table.
