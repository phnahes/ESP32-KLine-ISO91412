#include "WebApp.h"

#include <LittleFS.h>
#include <WiFi.h>

#include "config.h"

WebApp::WebApp() : _server(80), _ws("/ws") {}

bool WebApp::begin() {
    _ssid = String(AP_SSID_PREFIX) +
            String(static_cast<uint32_t>(ESP.getEfuseMac() & 0xFFFF), HEX);
    _ssid.toUpperCase();

    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_MASK);
    const bool ok = WiFi.softAP(_ssid.c_str(), AP_PASSWORD, AP_CHANNEL, 0,
                                AP_MAX_CLIENTS);
    if (!ok) {
        Serial.println("[WEB] failed to start the access point");
        return false;
    }

    Serial.printf("[WEB] AP \"%s\" at http://%s\n",
                  _ssid.c_str(), WiFi.softAPIP().toString().c_str());

    _dns.start(53, "*", WiFi.softAPIP());

    _ws.onEvent([this](AsyncWebSocket* server, AsyncWebSocketClient* client,
                       AwsEventType type, void* arg, uint8_t* data, size_t len) {
        handleWsEvent(server, client, type, arg, data, len);
    });
    _server.addHandler(&_ws);

    _server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
    _server.onNotFound([](AsyncWebServerRequest* request) {
        // Captive portal and SPA fallback.
        request->send(LittleFS, "/index.html", "text/html");
    });
    _server.begin();

    return true;
}

void WebApp::loop() {
    _dns.processNextRequest();
    _ws.cleanupClients();
}

void WebApp::broadcast(const char* json) {
    if (json != nullptr && _ws.count() > 0) {
        _ws.textAll(json);
    }
}

void WebApp::broadcast(const String& json) {
    broadcast(json.c_str());
}

void WebApp::sendTo(uint32_t clientId, const char* json) {
    if (json == nullptr) {
        return;
    }
    AsyncWebSocketClient* client = _ws.client(clientId);
    if (client != nullptr) {
        client->text(json);
    }
}

size_t WebApp::clientCount() const {
    return _ws.count();
}

void WebApp::handleWsEvent(AsyncWebSocket* server,
                           AsyncWebSocketClient* client,
                           AwsEventType type,
                           void* arg,
                           uint8_t* data,
                           size_t len) {
    (void)server;

    switch (type) {
        case WS_EVT_CONNECT:
            Serial.printf("[WEB] client #%u connected\n", client->id());
            if (_connectHandler) {
                _connectHandler(client->id());
            }
            break;

        case WS_EVT_DISCONNECT:
            Serial.printf("[WEB] client #%u disconnected\n", client->id());
            break;

        case WS_EVT_DATA: {
            AwsFrameInfo* info = static_cast<AwsFrameInfo*>(arg);
            if (info == nullptr) {
                break;
            }
            const bool complete = info->final && info->index == 0 &&
                                  info->len == len;
            if (complete && info->opcode == WS_TEXT && _commandHandler) {
                _commandHandler(reinterpret_cast<const char*>(data), len);
            }
            break;
        }

        default:
            break;
    }
}
