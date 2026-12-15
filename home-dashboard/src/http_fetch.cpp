#include "http_fetch.h"

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

bool httpGetJson(const char *url, const char *apiKey, JsonDocument &doc, const JsonDocument *filter,
                 char *err, size_t errLen, bool http11) {
    WiFiClientSecure client;
    client.setInsecure();
    client.setHandshakeTimeout(10); // seconds; the default of 120 would stall the loop
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(10000);
    // HTTP/1.0 avoids chunked replies, so the body can be parsed as a stream.
    http.useHTTP10(!http11);
    if (!http.begin(client, url)) {
        snprintf(err, errLen, "bad URL");
        return false;
    }
    http.addHeader("Accept", "application/json");
    if (apiKey) http.addHeader("X-API-KEY", apiKey);

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        if (code < 0) snprintf(err, errLen, "%s", HTTPClient::errorToString(code).c_str());
        else snprintf(err, errLen, "HTTP %d", code);
        http.end();
        return false;
    }
    DeserializationError jsonErr;
    if (http11) {
        String body = http.getString(); // de-chunks
        jsonErr = filter ? deserializeJson(doc, body, DeserializationOption::Filter(*filter))
                         : deserializeJson(doc, body);
    } else {
        jsonErr = filter ? deserializeJson(doc, http.getStream(), DeserializationOption::Filter(*filter))
                         : deserializeJson(doc, http.getStream());
    }
    http.end();
    if (jsonErr) {
        snprintf(err, errLen, "JSON: %s", jsonErr.c_str());
        return false;
    }
    return true;
}
