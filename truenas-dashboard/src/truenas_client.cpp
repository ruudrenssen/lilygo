#include "truenas_client.h"

#include <Arduino.h>

namespace {

void setErr(char *err, size_t len, const char *msg) {
    if (!err || len == 0) return;
    snprintf(err, len, "%s", msg);
}

// Waits while `pending` stays true, pumping the socket.
template <typename F>
bool pumpUntil(WebSocketsClient &ws, F done, uint32_t timeoutMs) {
    uint32_t start = millis();
    while (!done()) {
        if (millis() - start > timeoutMs) return false;
        ws.loop();
        delay(2);
    }
    return true;
}

} // namespace

void TrueNasClient::configure(const char *host, uint16_t port, const char *path, bool tls,
                              const char *user, const char *apiKey) {
    host_ = host;
    port_ = port;
    path_ = path;
    tls_ = tls;
    user_ = user;
    apiKey_ = apiKey;
    ws_.onEvent([this](WStype_t t, uint8_t *p, size_t l) { onEvent(t, p, l); });
    // The library only (re)connects inside loop() once this interval has passed
    // since the last failure (and begin() resets that to time 0), so keep it short.
    // fetch() gives up after its own timeout and disconnects.
    ws_.setReconnectInterval(2000);
}

void TrueNasClient::onEvent(WStype_t type, uint8_t *payload, size_t length) {
    switch (type) {
    case WStype_CONNECTED:
        connected_ = true;
        break;
    case WStype_DISCONNECTED:
        if (connected_) Serial.println("[truenas] disconnected");
        connected_ = false;
        break;
    case WStype_ERROR:
        Serial.printf("[truenas] websocket error: %.*s\n", (int)length, payload ? (const char *)payload : "");
        break;
    case WStype_TEXT: {
        JsonDocument doc;
        if (deserializeJson(doc, (const char *)payload, length)) {
            Serial.println("[truenas] could not parse message");
            return;
        }
        // Responses carry the id of our request.
        if (!doc["id"].isNull()) {
            if (doc["id"].as<int>() == waitingId_) {
                response_ = std::move(doc);
                gotResponse_ = true;
            }
            return;
        }
        // Event notifications: {"method":"collection_update","params":{"collection":..,"fields":{..}}}
        const char *method = doc["method"] | "";
        if (strcmp(method, "collection_update") == 0 && realtimeTarget_) {
            const char *coll = doc["params"]["collection"] | "";
            if (strncmp(coll, "reporting.realtime", 18) == 0) {
                if (nas::parseRealtime(doc["params"]["fields"].as<JsonVariantConst>(), *realtimeTarget_)) {
                    gotRealtime_ = true;
                }
            }
        }
        break;
    }
    default:
        break;
    }
}

bool TrueNasClient::connect(uint32_t timeoutMs) {
    connected_ = false;
    // Empty protocol string: don't send a Sec-WebSocket-Protocol header.
    if (tls_) ws_.beginSSL(host_, port_, path_, "", "");
    else ws_.begin(host_, port_, path_, "");
    return pumpUntil(ws_, [this] { return connected_; }, timeoutMs);
}

void TrueNasClient::disconnect() {
    ws_.disconnect();
    connected_ = false;
}

bool TrueNasClient::call(const char *method, ParamsFn params, JsonDocument &result,
                         char *err, size_t errLen, uint32_t timeoutMs) {
    JsonDocument req;
    int id = nextId_++;
    req["jsonrpc"] = "2.0";
    req["id"] = id;
    req["method"] = method;
    JsonArray arr = req["params"].to<JsonArray>();
    if (params) params(arr);

    String body;
    serializeJson(req, body);
    waitingId_ = id;
    gotResponse_ = false;
    if (!ws_.sendTXT(body)) {
        setErr(err, errLen, "send failed");
        return false;
    }
    bool ok = pumpUntil(ws_, [this] { return gotResponse_ || !connected_; }, timeoutMs);
    waitingId_ = -1;
    if (!ok || !gotResponse_) {
        snprintf(err, errLen, "%s: %s", method, connected_ ? "timeout" : "disconnected");
        return false;
    }
    if (!response_["error"].isNull()) {
        const char *reason = response_["error"]["data"]["reason"] |
                             (response_["error"]["message"] | "error");
        snprintf(err, errLen, "%s: %s", method, reason);
        return false;
    }
    result.set(response_["result"]);
    return true;
}

bool TrueNasClient::login(char *err, size_t errLen) {
    JsonDocument res;
    // TrueNAS 25.04+: auth.login_ex with API_KEY_PLAIN.
    bool ok = call("auth.login_ex", [this](JsonArray p) {
        JsonObject o = p.add<JsonObject>();
        o["mechanism"] = "API_KEY_PLAIN";
        o["username"] = user_;
        o["api_key"] = apiKey_;
        // Skip the (large) user info in the reply; we only need response_type.
        o["login_options"]["user_info"] = false;
    }, res, err, errLen);
    if (ok) {
        const char *rt = res["response_type"] | "";
        if (strcmp(rt, "SUCCESS") == 0) return true;
        snprintf(err, errLen, "login refused (%s)", rt);
        return false;
    }
    if (!connected_) return false;

    // TrueNAS 24.10: auth.login_with_api_key (removed later).
    Serial.printf("[truenas] login_ex failed (%s), trying login_with_api_key\n", err);
    ok = call("auth.login_with_api_key", [this](JsonArray p) { p.add(apiKey_); },
              res, err, errLen);
    if (ok && res.as<bool>()) return true;
    if (ok) setErr(err, errLen, "login refused (bad API key?)");
    return false;
}

bool TrueNasClient::fetchRealtime(nas::Snapshot &out, uint32_t timeoutMs) {
    char err[96];
    JsonDocument res;
    realtimeTarget_ = &out;
    gotRealtime_ = false;
    out.haveRealtime = false;
    if (!call("core.subscribe", [](JsonArray p) { p.add("reporting.realtime"); },
              res, err, sizeof err)) {
        Serial.printf("[truenas] %s\n", err);
        realtimeTarget_ = nullptr;
        return false;
    }
    String subId = res.as<String>();
    // The first sample can be thin (rates need two readings), so take the second
    // one if it arrives in time.
    pumpUntil(ws_, [this] { return gotRealtime_ || !connected_; }, timeoutMs);
    if (gotRealtime_) {
        gotRealtime_ = false;
        pumpUntil(ws_, [this] { return gotRealtime_ || !connected_; }, 3000);
    }
    realtimeTarget_ = nullptr;
    if (connected_) {
        call("core.unsubscribe", [&subId](JsonArray p) { p.add(subId); }, res, err, sizeof err, 3000);
    }
    return out.haveRealtime;
}

bool TrueNasClient::fetch(nas::Snapshot &out, char *err, size_t errLen) {
    setErr(err, errLen, "");
    Serial.printf("[truenas] connecting to %s://%s:%u%s\n", tls_ ? "wss" : "ws", host_, port_, path_);
    if (!connect(15000)) {
        setErr(err, errLen, "cannot reach TrueNAS");
        disconnect();
        return false;
    }

    bool ok = login(err, errLen);
    JsonDocument res;
    nas::Snapshot snap;

    if (ok) ok = call("system.info", nullptr, res, err, errLen) && nas::parseSystemInfo(res.as<JsonVariantConst>(), snap);
    if (ok) {
        ok = call("pool.query", [](JsonArray p) {
            p.add<JsonArray>(); // no filters
            JsonArray sel = p.add<JsonObject>()["select"].to<JsonArray>();
            for (const char *f : {"name", "status", "healthy", "size", "allocated", "free", "scan"}) sel.add(f);
        }, res, err, errLen) && nas::parsePools(res.as<JsonVariantConst>(), snap);
    }
    if (ok) ok = call("alert.list", nullptr, res, err, errLen) && nas::parseAlerts(res.as<JsonVariantConst>(), snap);
    if (ok && !fetchRealtime(snap, 6000)) {
        Serial.println("[truenas] no realtime stats (continuing without CPU/network)");
    }

    disconnect();
    if (ok) out = snap;
    else if (err[0] == '\0') setErr(err, errLen, "unexpected response");
    return ok;
}
