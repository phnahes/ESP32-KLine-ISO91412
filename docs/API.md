# Dashboard API

The ESP32 serves the dashboard at `http://192.168.4.1` and a WebSocket at
`/ws`. The WebSocket has no authentication of its own; access is protected by
the access-point password.

## 1. HTTP

| Route | Content |
|---|---|
| `/` | LittleFS `index.html` |
| `/style.css` | CSS |
| `/app.js` | JavaScript |
| `/ws` | WebSocket |

Any unknown route returns `index.html`, which makes the captive portal/SPA
fallback work.

## 2. WebSocket

Messages are JSON text. The server sends four message types.

### 2.1 `state`

Sent about every 250 ms.

```json
{
  "type": "state",
  "ts": 123456,
  "status": {
    "state": "ready",
    "connected": true,
    "protocol": "ISO 9141-2",
    "fw": "0.1.0",
    "ap": "FitKLine-1A2B",
    "kw1": 8,
    "kw2": 8,
    "source": 16,
    "initAttempts": 1,
    "latency": 42,
    "uptime": 123456,
    "error": "",
    "pollMs": 150,
    "clients": 1,
    "supported": [403701760, 0, 0],
    "pids": [1, 4, 5, 6, 7, 11, 12, 13, 14, 15, 16, 17, 31, 33, 47, 51, 66, 70, 73, 74, 92]
  },
  "live": {
    "valid": true,
    "updatedAt": 123400,
    "rpm": 1726,
    "speed": 0,
    "coolant": 87,
    "tps": 12,
    "map": 35,
    "iat": 32,
    "maf": 0,
    "load": 18,
    "timing": 12,
    "stft": 0,
    "ltft": 0,
    "battery": 12.4,
    "fuel": 50,
    "baro": 101,
    "ambient": 28,
    "oilTemp": 90,
    "accel": 12,
    "runtime": 300,
    "distanceMil": 0,
    "mil": false,
    "dtcCount": 0,
    "readiness": [0, 0, 0]
  }
}
```

`supported` is an array of three 32-bit integers. The first covers PIDs
`01`-`20`, the second `21`-`40`, the third `41`-`60`.

`pids` is the decoded list of supported PID numbers (decimal). The firmware
discovers it automatically after the slow init by reading `01 00`, `01 20` and
`01 40`; the Engine panel renders the list as chips. **Scan PIDs** repeats the
discovery.

### 2.2 `dtcs`

Sent when the list changes (read or clear).

```json
{
  "type": "dtcs",
  "storedCount": 1,
  "pendingCount": 0,
  "permanentCount": 0,
  "stored": [
    {"code": "P0133", "desc": "Slow response from oxygen sensor (bank 1, sensor 1)"}
  ],
  "pending": [],
  "permanent": []
}
```

### 2.3 `logs`

Sent when there are new lines in the buffer.

```json
{
  "type": "logs",
  "items": [
    {"seq": 12, "level": 1, "msg": "session ready"},
    {"seq": 13, "level": 2, "msg": "PID 05 failed (1/3): no ECU response"}
  ]
}
```

### 2.4 `raw`

Sent when a manual request finishes.

```json
{
  "type": "raw",
  "version": 3,
  "tx": "68 6A F1 01 0C D0 ",
  "rx": "48 6B 10 41 0C 1A F8 22 "
}
```

## 3. Browser commands

### Read DTCs

```json
{"cmd": "readDtcs"}
```

Reads `03` (stored), `07` (pending) and `0A` (permanent). The result arrives as
a `dtcs` message.

### Clear DTCs

```json
{"cmd": "clearDtcs", "confirm": "CLEAR"}
```

Without `confirm: "CLEAR"` the command is rejected. Clearing DTCs resets the
readiness monitors.

### Scan PIDs

```json
{"cmd": "scanPids"}
```

Repeats `01 00`, `01 20` and `01 40`.

### Reinit

```json
{"cmd": "init"}
```

Forces a new session (slow init). Use it after turning the ignition on.

### Adjust polling

```json
{"cmd": "setPoll", "ms": 200}
```

Range: 50-2000 ms. The value is the interval between cycles; each cycle makes
two requests (one fast, one slow).

### Manual request

```json
{"cmd": "raw", "hex": "68 6A F1 01 0C D0"}
```

The frame is sent as-is; **include the checksum**. Maximum 16 bytes.

### Reboot

```json
{"cmd": "reboot"}
```

Reboots the ESP32. The WebSocket drops and the dashboard reconnects by itself.

## 4. Notes

- The WebSocket has no authentication of its own; any client on the AP can send
  commands. Do not expose this AP on a public network.
- The server limits clients to four.
- The dashboard does not use a CDN; all content is stored in LittleFS.
- If the browser keeps an old cache, hard-refresh or reflash the filesystem with
  `pio run -t uploadfs`.
