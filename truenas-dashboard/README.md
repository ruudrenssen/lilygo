# TrueNAS dashboard

An always-on status screen for a TrueNAS SCALE server on the LilyGo T5 4.7"
e-paper board (ESP32-S3, GT911 touch).

![Dashboard preview](docs/preview-dashboard.png)

Every 5 minutes it connects over WiFi, reads the server's state through the
TrueNAS API and redraws the panel:

- **Header**: host name, TrueNAS version, uptime
- **Storage**: every pool with status, used/total space and a usage bar
  (black when over 85% or not healthy), plus scrub/resilver progress
- **System**: CPU usage and temperature, load average, memory and ZFS cache,
  traffic on the busiest network interface
- **Alerts**: counts by severity and the two most serious alerts
- **Footer**: when the data was fetched (or why the last update failed),
  WiFi signal, battery voltage

Touch the alerts box for the full alert list, tap anywhere else to refresh now.
The button next to the USB port (IO21) also refreshes.

![Alerts view](docs/preview-alerts.png)

## Requirements

- TrueNAS SCALE **24.10 or newer** (tested against the 25.04 API docs). It uses
  the WebSocket JSON-RPC API at `wss://<host>/api/current`, which is the only API
  left in TrueNAS 26 (the REST API was removed there). TrueNAS CORE is not
  supported.
- [PlatformIO](https://platformio.org/) (VS Code extension or `pip install platformio`).

## TrueNAS setup

1. **Credentials → Users → Add**: create a user, for example `dashboard`, with
   the **Read-only Administrator** role. It needs no shell, no password login
   and no home directory.
2. Open the user menu (top right) → **API Keys** → **Add**, pick the
   `dashboard` user and copy the key. It is shown once.

The board talks to the web UI's HTTPS port. TrueNAS revokes an API key that is
ever sent over plain HTTP, so keep `TRUENAS_USE_TLS` at 1. The certificate is
not verified, because TrueNAS uses a self-signed one by default.

## Build and flash

```sh
cd truenas-dashboard
cp src/secrets.example.h src/secrets.h   # then fill in WiFi + TrueNAS details
pio run -e t5-s3 -t upload
pio device monitor                       # optional: watch the log
```

`src/secrets.h` is git-ignored. If the upload doesn't start, hold BOOT, press
RST, release BOOT, and try again.

Settings you can change in `src/config.h` (or override with `-D` build flags):
`REFRESH_MINUTES`, `TIMEZONE` (POSIX TZ string, default Amsterdam),
`TRUENAS_API_PATH`, `TRUENAS_USE_TLS`.

## Layout

```
src/main.cpp            setup, WiFi, refresh loop, touch and button
src/truenas_client.*    JSON-RPC over WebSocket: login, queries, live stats
src/ui.*                draws the screens into the 4-bit framebuffer
lib/nasmodel/           data model, JSON parsing, number formatting (no hardware)
test/test_model/        unit tests for lib/nasmodel
tools/preview/          renders the screens to images on your computer
```

API calls per refresh: `auth.login_ex` (falls back to `auth.login_with_api_key`
on 24.10), `system.info`, `pool.query`, `alert.list`, and a short
`core.subscribe` to `reporting.realtime` for CPU, memory and network.

## Tests and previews

```sh
pio test -e native                 # parsing/formatting tests, runs on your computer
tools/preview/build.sh             # after one `pio run`: writes PGM images to tools/preview/out
```

The preview tool compiles `ui.cpp` and the LilyGo font code for your computer,
so you can change the layout without flashing the board. It needs a C/C++
compiler and zlib.

## Known limits and ideas

- Not yet run against a live TrueNAS. The `reporting.realtime` field names come
  from the middleware source (25.04), so CPU/network may show `n/a` on other
  versions. The rest of the dashboard still works without them.
- Each refresh is a full-panel redraw (one flash every 5 minutes).
- Stays awake on WiFi. Deep sleep between refreshes would make it run on
  battery for much longer, at the cost of touch only working after a button press.
- Ideas: apps/containers status, disk temperatures, replication and cloud sync
  task results, a per-pool detail view.
