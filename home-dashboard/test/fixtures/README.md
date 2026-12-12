# Test fixtures

Responses from the four data sources, used by `test/test_model`.

Run `tools/capture.sh` (and `tools/capture.sh outage` with KPN unplugged) to
replace them with real captures. Until then these files are **hand-made** from
the documented response shapes:

| File | Status |
| --- | --- |
| `rd4_2026.json`, `rd4_2027.json` | hand-made (shape from the Home Assistant Afvalbeheer RD4 collector) |
| `weather.json` | hand-made (Open-Meteo docs) |
| `prices.json` | hand-made (dynamisch-tarief.nl API docs) |
| `unifi_health.json` | trimmed from a real response, WAN IP replaced |
| `unifi_health_kpn_down.json` | hand-made guess: WAN2 with an empty `alerting_monitors` |

Note: the tests expect `rd4_2026.json`. After a capture in another year, rename
or update the test.
