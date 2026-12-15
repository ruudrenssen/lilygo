// Small HTTPS GET + JSON helper. Certificates are not verified (the UniFi
// gateway uses a self-signed one, and the board has no CA bundle configured).
#pragma once

#include <ArduinoJson.h>
#include <stddef.h>

// GETs `url` and parses the JSON body into `doc`, optionally through `filter`.
// Sends `X-API-KEY: <apiKey>` when apiKey is not null. On failure returns false
// and writes a short reason (never the key) to `err`.
// By default it asks for HTTP/1.0 and parses the body as a stream. Servers that
// refuse HTTP/1.0 (EnergyZero answers 426) need `http11`: the body (possibly
// chunked) is then read into memory first, so keep that for small replies.
bool httpGetJson(const char *url, const char *apiKey, JsonDocument &doc, const JsonDocument *filter,
                 char *err, size_t errLen, bool http11 = false);
