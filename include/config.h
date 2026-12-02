#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Firmware identity
// ---------------------------------------------------------------------------
#define FW_NAME        "K-Line FIT"
#define FW_VERSION     "0.1.0"

// ---------------------------------------------------------------------------
// K-Line hardware
// ---------------------------------------------------------------------------
// ESP32 DevKitC / WROOM-32. Do NOT use a WROVER module: GPIO16/17 are PSRAM.
#define KLINE_RX_PIN             16
#define KLINE_TX_PIN             17

// ISO 9141-2 / Honda Fit GD
#define KLINE_BAUD               10400
#define KLINE_INIT_ADDRESS       0x33
#define KLINE_FIVE_BAUD_BIT_MS   200
#define KLINE_IDLE_BEFORE_INIT_MS 300
#define KLINE_SYNC_TIMEOUT_MS    300
#define KLINE_KEYWORD_TIMEOUT_MS 30
#define KLINE_ECHO_TIMEOUT_MS    120
#define KLINE_RESPONSE_TIMEOUT_MS 300
#define KLINE_INTERBYTE_TIMEOUT_MS 60
#define KLINE_MAX_FRAME          32

// ---------------------------------------------------------------------------
// Session behaviour
// ---------------------------------------------------------------------------
#define KLINE_INIT_RETRIES       3
#define KLINE_RECONNECT_DELAY_MS 2000
#define KLINE_KEEPALIVE_MS       2000
#define KLINE_STATUS_INTERVAL_MS 5000
#define KLINE_MAX_CONSECUTIVE_ERRORS 3
#define KLINE_DEFAULT_POLL_MS    150
#define KLINE_MIN_POLL_MS        50
#define KLINE_MAX_POLL_MS        2000

// ---------------------------------------------------------------------------
// Wi-Fi access point
// ---------------------------------------------------------------------------
#define AP_SSID_PREFIX           "FitKLine-"
#define AP_PASSWORD              "fit12345678"   // min. 8 characters
#define AP_CHANNEL               6
#define AP_MAX_CLIENTS           4
#define AP_IP                    IPAddress(192, 168, 4, 1)
#define AP_GATEWAY               IPAddress(192, 168, 4, 1)
#define AP_MASK                  IPAddress(255, 255, 255, 0)

// ---------------------------------------------------------------------------
// Optional status LED (set to -1 to disable)
// ---------------------------------------------------------------------------
#define STATUS_LED_PIN           2

// ---------------------------------------------------------------------------
// Debug
// ---------------------------------------------------------------------------
#define KLINE_DEBUG_SERIAL       1
