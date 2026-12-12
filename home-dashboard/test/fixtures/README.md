# Test fixtures

Responses from the four data sources, used by `test/test_model`.

Run `tools/capture.sh` (and `tools/capture.sh outage` with KPN unplugged) to
replace them with real captures. Status:

| File | Status |
| --- | --- |
| `rd4_2026.json`, `rd4_2027.json` | real capture, 12 Dec 2026 |
| `weather.json` | real capture, 12 Dec 2026 |
| `prices.json` | real capture, 12 Dec 2026 |
| `unifi_health.json` | trimmed from a real response, WAN IP replaced |
| `unifi_health_kpn_down.json` | hand-made guess: WAN2 with an empty `alerting_monitors` |

Note: the tests expect `rd4_2026.json`. After a capture in another year, rename
or update the test.
