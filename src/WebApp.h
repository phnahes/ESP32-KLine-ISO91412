#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>

#include <functional>

// Access point + HTTP + WebSocket server.
class WebApp {
public:
    using CommandHandler = std::function<void(const char*, size_t)>;
    using ConnectHandler = std::function<void(uint32_t)>;

    WebApp();

    bool begin();
    void loop();

    void onCommand(CommandHandler handler) { _commandHandler = std::move(handler); }
    void onConnect(ConnectHandler handler) { _connectHandler = std::move(handler); }

    void broadcast(const char* json);
    void broadcast(const String& json);
    void sendTo(uint32_t clientId, const char* json);
    size_t clientCount() const;

    String apSsid() const { return _ssid; }
    IPAddress apIp() const { return WiFi.softAPIP(); }

private:
    void handleWsEvent(AsyncWebSocket* server,
                       AsyncWebSocketClient* client,
                       AwsEventType type,
                       void* arg,
                       uint8_t* data,
                       size_t len);

    AsyncWebServer _server;
    AsyncWebSocket _ws;
    DNSServer _dns;
    CommandHandler _commandHandler;
    ConnectHandler _connectHandler;
    String _ssid;
};
