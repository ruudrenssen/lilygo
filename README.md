# LilyGo T5 4.7" e-paper experiments

Experiments for the LilyGo T5 4.7" e-paper ESP32-S3 board (V2.3), the cased
T5 E-Paper S3 Pro, and the Elecrow CrowPanel ESP32 5.79" e-paper.

- Board: https://lilygo.cc/en-us/products/t5-4-7-inch-e-paper-v2-3
- Library and examples: https://github.com/Xinyuan-LilyGO/LilyGo-EPD47/tree/esp32s3

| Experiment | What it does |
| --- | --- |
| [truenas-dashboard](truenas-dashboard/) | Status screen for a TrueNAS SCALE server: pools, alerts, CPU, memory, network |
| [home-dashboard](home-dashboard/) | Dutch home screen: waste pickups, weather, 12 h electricity prices, internet line status. Runs on the T5 V2.3 and the T5 E-Paper S3 Pro |
| [crowpanel-dashboard](crowpanel-dashboard/) | The home dashboard on the CrowPanel 5.79" (792×272), updated every minute |
| [morse-trainer](morse-trainer/) | Learn Morse code by ear and by tapping, with a Grove buzzer and button on the caseless T5 |

`shared/` holds the home dashboard's data code, used by both home dashboards. The Morse trainer uses its battery code.
