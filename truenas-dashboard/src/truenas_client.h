// Minimal TrueNAS JSON-RPC 2.0 over WebSocket client.
// Each fetch() opens a connection, logs in with an API key, runs a handful of
// read-only queries, and closes the connection again.
#pragma once

#include <ArduinoJson.h>
#include <WebSocketsClient.h>
#include <functional>

#include "nas_model.h"

class TrueNasClient {
public:
    void configure(const char *host, uint16_t port, const char *path, bool tls,
                   const char *user, const char *apiKey);

    // Fills `out`. On failure returns false and writes a short reason to `err`.
    bool fetch(nas::Snapshot &out, char *err, size_t errLen);

private:
    using ParamsFn = std::function<void(JsonArray)>;

    bool connect(uint32_t timeoutMs);
    void disconnect();
    bool login(char *err, size_t errLen);
    // Sends a request and waits for its response. `result` receives the
    // "result" member on success.
    bool call(const char *method, ParamsFn params, JsonDocument &result,
              char *err, size_t errLen, uint32_t timeoutMs = 10000);
    bool fetchRealtime(nas::Snapshot &out, uint32_t timeoutMs);
    void onEvent(WStype_t type, uint8_t *payload, size_t length);

    WebSocketsClient ws_;
    const char *host_ = nullptr;
    const char *path_ = nullptr;
    const char *user_ = nullptr;
    const char *apiKey_ = nullptr;
    uint16_t port_ = 443;
    bool tls_ = true;

    bool connected_ = false;
    int nextId_ = 1;
    int waitingId_ = -1;
    bool gotResponse_ = false;
    JsonDocument response_;

    nas::Snapshot *realtimeTarget_ = nullptr;
    bool gotRealtime_ = false;
};
