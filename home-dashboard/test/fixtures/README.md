# Test fixtures

Responses from the four data sources, used by `test/test_model`.

Run `tools/capture.sh` (and `tools/capture.sh outage` with KPN unplugged) to
replace them with real captures. Status:

| File | Status |
| --- | --- |
| `rd4_2026.json`, `rd4_2027.json` | real capture, 12 Dec 2026 |
| `weather.json` | real capture, 12 Dec 2026 |
| `prices.json` | real capture, 12 Dec 2026 |
| `unifi_health.json` | real capture, 12 Dec 2026 (IPs and MACs masked) |
| `unifi_health_kpn_down.json` | real capture with KPN unplugged: WAN2 monitors report `bad`/`unknown` (IPs and MACs masked) |

Note: the tests expect `rd4_2026.json`. After a capture in another year, rename
or update the test.
