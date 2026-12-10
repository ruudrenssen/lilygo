// Copy this file to secrets.h (same folder) and fill it in.
// secrets.h is git-ignored, so your WiFi password and API key stay local.
#pragma once

#define WIFI_SSID      "your-wifi"
#define WIFI_PASSWORD  "your-wifi-password"

// TrueNAS host name or IP, without scheme. Port 443 = the web UI's HTTPS port.
#define TRUENAS_HOST   "truenas.local"
#define TRUENAS_PORT   443

// Create a dedicated user with the "Read-only Administrator" role, then create
// an API key for it (top bar > user menu > API Keys). See README.md.
#define TRUENAS_USER     "dashboard"
#define TRUENAS_API_KEY  "1-xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
