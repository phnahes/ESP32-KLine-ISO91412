# Electrical wiring

## 1. Fit GD1 OBD-II connector

The Fit GD1 uses the standard 16-pin J1962 connector under the driver-side
dashboard, near the steering column. This is the example wiring; other
ISO 9141-2 K-line vehicles normally use the same connector, but always confirm
the pinout and protocol before plugging in.

| Pin | Signal | Use in this project |
|---|---|---|
| 4 | Chassis ground | GND |
| 5 | Signal ground | GND |
| 7 | K-line | ISO 9141-2 data |
| 15 | L-line | Not used in v1 |
| 16 | Permanent +12 V | Buck input |

> **Check with a multimeter before plugging in.** With the ignition off, pin 16
> should read battery voltage. Pins 4 and 5 should have continuity to the body.
> With the ignition ON, pin 7 should idle at about 12 V.

## 2. Bill of materials

| Qty | Item | Notes |
|---|---|---|
| 1 | ESP32 DevKitC V4 / WROOM-32 | Confirmed; avoid WROVER: GPIO16/17 are PSRAM |
| 1 | L9637D | SO-8 or ready-made module |
| 1 | 74AHCT125 | 3.3 V to 5 V buffer |
| 1 | 510 ohm, 0.5 W | K-line pull-up |
| 1 | 10 kohm | RX series resistor |
| 1 | 20 kohm | RX divider to GND |
| 2 | 100 nF | L9637D and 74AHCT125 VCC decoupling |
| 1 | 10 uF / 25 V | L9637D VS |
| 1 | 470 uF / 16 V | 5 V rail |
| 1 | 0.5 A fuse + holder | Pin 16 |
| 1 | SMBJ24A TVS | Pin 16 to GND |
| 1 | 1N4007 diode | Series reverse-polarity protection |
| 1 | 12 V to 5 V buck, 3 A | 6-36 V input, automotive-grade preferred |
| 1 | OBD-II male connector | With pigtail |
| 1 | Enclosure / perfboard | Insulation and strain relief |
| Optional | LM7805 / 78L05 + heatsink | Bench-only L9637D logic supply; see section 8 |

## 3. Logic schematic

```
                       +12 V (OBD pin 16, after the 0.5 A fuse)
                              |
                             [TVS] (SMBJ24A to GND)
                              |
                        +-----+-----+
                        |   Buck    |
                        | 12 V->5 V |
                        +-----+-----+
                              |
              +---------------+----------------+
              |                                |
          5 V (ESP32)                     5 V (L9637D VCC, pin 3)
              |                                |
              |                           [100 nF] GND
              |                                |
              |                           +----+----+
              |                           | L9637D  |
              |                           |         |
ESP32 GPIO17 --> 74AHCT125 1A        TX(4)|         |K(6) ---- OBD pin 7
                1OE --> GND               |         |          |
                1Y  --> L9637D TX         |         |        [510R]
                                          |         |          |
ESP32 GPIO16 <--[10k]-- L9637D RX(1)      |         |        +12 V
                 |                        |         |
               [20k]                      |         |
                 |                        +----+----+
                GND                          GND(5)
                                             VS(7) ---- +12 V
```

### 3.1 L9637D (SO-8)

| Pin | Name | Connection |
|---|---|---|
| 1 | RX | 5 V output -> 10k/20k divider -> GPIO16 |
| 2 | LO | Not used (L-line) |
| 3 | VCC | 5 V + 100 nF to GND |
| 4 | TX | Input from 74AHCT125 1Y |
| 5 | GND | Common GND |
| 6 | K | OBD pin 7 + 510 ohm pull-up to +12 V |
| 7 | VS | +12 V (fused), 10 uF to GND |
| 8 | LI | Not used (L-line) |

### 3.2 74AHCT125

| Pin | Name | Connection |
|---|---|---|
| 1 | 1OE | GND (enable channel 1) |
| 2 | 1A | ESP32 GPIO17 |
| 3 | 1Y | L9637D TX (pin 4) |
| 7 | GND | GND |
| 14 | VCC | 5 V + 100 nF |

#### Why the buffer is needed

The ESP32 is a **3.3 V** device. The L9637D is powered from **VCC = 5 V**, and its
TX input is a 5 V logic input. Its high-level threshold is typically around
`0.7 x VCC`, which is about **3.5 V**. A 3.3 V GPIO is therefore marginal: it may
work on the bench and fail with temperature, noise or a different chip.

Without the buffer the usual symptoms are:

- intermittent `no 0x55 response`;
- checksum errors;
- communication that works cold and fails when warm;
- a logic analyser showing a high level that never quite reaches 5 V.

The 74AHCT125 accepts a 3.3 V input and drives a clean 5 V output. It is used
only on the TX path. The RX path uses the 10k/20k divider described below.

#### Why AHCT and not HC

| Part | Input threshold at VCC = 5 V | Works with 3.3 V? |
|---|---|---|
| 74HC125 | CMOS, about 3.5 V | Marginal/no |
| 74HCT125 | TTL-compatible, about 2.0 V | Yes |
| 74AHCT125 | TTL-compatible, about 2.0 V | Yes, faster |
| 74AHCT1G125 | Single-gate version | Yes, smaller board |

A 74HC125 is a common mistake here. AHCT (or HCT) is the correct family.

#### When the buffer is not needed

| Driver | L9637D VCC | Buffer? |
|---|---|---|
| ESP32 (3.3 V) | 5 V | **Yes** |
| Arduino Uno/Nano (5 V) | 5 V | No |
| USB-TTL with 5 V logic | 5 V | No |
| 3.3 V K-line transceiver | 3.3 V | No (different part) |
| L9637D with VCC = 3.3 V | 3.3 V | Not recommended; out of spec |

If you use an Arduino or a 5 V USB-TTL, connect TX directly to the L9637D TX
pin. The buffer is specifically for the ESP32's 3.3 V output.

#### Alternatives

- **74AHCT1G125** or **74HCT1G125**: one channel, smaller package.
- **74HCT125**: same idea, slightly slower; fine at 10,400 baud.
- A discrete MOSFET level shifter can work, but the 74AHCT125 is simpler and
  more predictable.

Tie unused inputs of the 74AHCT125 to GND and unused outputs can stay open. Add a
100 nF decoupling capacitor at VCC.

#### What the buffer does not do

The 74AHCT125 is **not galvanic isolation** and **not transient protection**. It
only translates the TX logic level. The K-line still needs the L9637D, the 510
ohm pull-up, the fuse and the TVS.

### 3.3 RX divider

```
L9637D RX (5 V) ----[10k]----+---- GPIO16 (3.3 V)
                             |
                           [20k]
                             |
                            GND
```

With 5 V at the L9637D output, the GPIO sees about 3.33 V. Never connect the RX
pin directly to the ESP32.

If RX stays low even when the K-line is idle, the output may be open-drain. In
that case add a 10 kohm pull-up from RX to 5 V; keep the divider in place.

## 4. Power and protection

The car electrical environment is hostile. Minimum protection:

- 0.5 A fuse on pin 16;
- SMBJ24A TVS between +12 V and GND;
- series diode for reverse polarity;
- 470 uF at the buck input and 470 uF on the 5 V rail;
- 100 nF next to the L9637D and 74AHCT125 VCC pins;
- buck with at least a 6-36 V input range.

Pin 16 is **permanent**. The adapter draws current even with the car off. Use a
switch, a connector you can unplug, or accept the drain.

## 5. L-line (pin 15)

The Fit GD1 normally answers on the K-line only. The L-line is optional in
ISO 9141-2 and often only wakes the ECU.

**Leave pin 15 disconnected in v1.** If the slow init fails consistently after
you have checked the K-line, power and ignition, then consider an L-line driver
with a transistor. The L9637D has LI/LO pins but does not drive the L-line by
itself.

## 6. Test points

With the adapter connected and the ignition ON:

| Point | Expected |
|---|---|
| OBD 16 | ~12.4 V |
| OBD 4/5 | 0 V / continuity to body |
| OBD 7 (idle) | ~12 V (idle high) |
| L9637D VCC (3) | 5.0 V |
| L9637D VS (7) | ~12 V |
| GPIO17 (TX) idle | 3.3 V |
| GPIO16 (RX) idle | ~3.3 V (divider) |

During slow init, pin 7 should drop to ~0 V for 200 ms, rise for 200 ms, fall
again, and so on, forming the 10 bits of `0x33`. An oscilloscope or logic
analyser helps a lot.

## 7. Assembly notes

- Keep the K-line wire short and away from the ignition cable.
- Use a star ground at the buck input.
- Secure the OBD connector with strain relief; the harness must not pull the
  board.
- Insulate the board in a plastic enclosure; no exposed 12 V.
- Label the pin 7 wire before closing the enclosure.

## 8. Bench power option: LM7805

For **bench testing only**, a classic **LM7805** (or 78L05 for very low current)
can derive the L9637D logic supply from a clean 12 V bench supply. This is handy
when you do not want to use the ESP32 5 V rail or a buck during early tests.

```
+12 V --[0.5 A fuse]--[TVS]--[1N4007]--+---- 7805 IN
                                       |
                                    [0.33 uF]
                                       |
                                      GND

7805 OUT --+---- 5 V to L9637D VCC (pin 3)
           |
        [0.1 uF]
           |
          GND
```

### When it works well

| Load | 7805 suitable? |
|---|---|
| L9637D VCC only (a few mA) | **Yes**, no heatsink needed |
| Arduino Nano/Uno logic supply | Usually yes, but USB already provides 5 V |
| ESP32 with Wi-Fi | **Not recommended**; use a buck or USB |
| Car installation, long term | Only with full automotive protection; a buck is better |

### Thermal check

The 7805 dissipates:

```
P = (Vin - 5 V) x I
```

Examples with a 12 V input:

| Current | Dissipation |
|---|---|
| 50 mA | 0.35 W |
| 100 mA | 0.70 W |
| 300 mA | 2.10 W |
| 500 mA | 3.50 W |

Above roughly 100 mA, use a heatsink. The ESP32 Wi-Fi current peaks can easily
push a 7805 into thermal shutdown. For the L9637D alone the current is low, so a
TO-220 7805 will stay cool.

### USB back-feed warning

If the USB-TTL is plugged into the PC, **do not connect the 7805 output to the
USB-TTL 5 V pin**. That can inject voltage into the PC USB port. Power only the
L9637D VCC from the 7805 and leave the USB-TTL powered by USB:

```
USB-TTL TX/RX/GND  -> L9637D logic side
7805 5 V           -> L9637D VCC only
```

If you really want to power the USB-TTL from the 7805, disconnect the USB 5 V
line or use a proper power switch/diode. Never let two 5 V sources fight.

### Automotive caveat

The 7805 has an absolute maximum input of about 35 V. Automotive load dump can
exceed that. A TVS with a clamp below 35 V (for example SMBJ18A) and a fuse are
mandatory in a car. For a permanent installation, use an automotive buck
converter instead; it is more efficient and handles transients better.

The 7805 does **not** provide galvanic isolation. The PC ground, the 12 V supply
ground and the car ground remain connected. For laptop-in-car use, add a USB
isolator or a digital isolator plus an isolated DC-DC converter.
