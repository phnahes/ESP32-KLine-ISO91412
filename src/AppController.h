#pragma once

#include <Arduino.h>

#include "SessionManager.h"
#include "WebApp.h"

class AppController {
public:
    AppController();

    void begin();
    void loop();

private:
    void handleCommand(const char* json, size_t len);
    void handleClearDtcs(const char* confirmation);
    void handleRaw(const char* hex);

    void buildState(String& out);
    void buildDtcs(String& out);
    bool buildLogs(String& out);
    bool buildRaw(String& out, uint32_t& version);
    void sendInitial(uint32_t clientId);

    static void broadcastTask(void* arg);

    SessionManager _session;
    WebApp _web;
    TaskHandle_t _broadcastTask = nullptr;

    uint32_t _dtcVersionSent = 0;
    uint32_t _rawVersionSent = 0;
    uint32_t _logCursor = 0;

    volatile uint32_t _initialClientId = 0;
};
