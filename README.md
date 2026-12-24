# LilyGo e-paper experiments

Small applications for e-paper boards with an ESP32-S3: two home dashboards, a
server monitor and a Morse code trainer. Each folder is its own
[PlatformIO](https://platformio.org/) project.

| Application | What it does | Board | Build |
| --- | --- | --- | --- |
| [home-dashboard](#home-dashboard) | Waste pickups, weather, electricity prices and internet status, in Dutch | T5 4.7" V2.3 | `t5-s3` |
| | | T5 E-Paper S3 Pro | `t5-pro` |
| [crowpanel-dashboard](#crowpanel-dashboard) | The home dashboard on a wide black and white screen | Elecrow CrowPanel 5.79" | `crowpanel` |
| [truenas-dashboard](#truenas-dashboard) | Status of a TrueNAS SCALE server | T5 4.7" V2.3 | `t5-s3` |
| [morse-trainer](#morse-trainer) | Learn Morse code by ear and by tapping | T5 4.7" V2.4, without a case | `t5-s3` |

The pictures below are drawn by the applications' own screen code on a computer,
with made-up data.

## Applications

### Home dashboard

![Home dashboard: waste pickups on the left, date and weather on top, electricity prices at the bottom](home-dashboard/docs/preview-normal.png)

Shows the next waste pickups, the weather, and the electricity price for the next
16 hours. It runs on a battery: every 15 minutes it wakes up, updates the screen
and goes back to sleep.

For example:

- **The bin goes out tonight.** From 18:00 the evening before, the pickup is in the
  black box as "MORGEN".

  ![The evening before a pickup](home-dashboard/docs/preview-evening-before-pickup.png)

- **An internet line is down.** A badge says which one. Without a problem there is no badge.

  ![Badge: KPN offline](home-dashboard/docs/preview-kpn-offline.png)

[More about the home dashboard](home-dashboard/README.md): battery, buttons, data sources and settings.

### CrowPanel dashboard

![CrowPanel dashboard in three columns: waste pickups, date and weather, electricity prices](crowpanel-dashboard/docs/preview-normal.png)

The same information in three columns. This board stays on USB power and updates
every minute, without the black flash that e-paper usually makes.

For example, when the main internet line fails and the backup takes over:

![Badge: Odido offline, via KPN](crowpanel-dashboard/docs/preview-odido-offline.png)

[More about the CrowPanel dashboard](crowpanel-dashboard/README.md)

### TrueNAS dashboard

![TrueNAS dashboard: storage pools, CPU, memory, network and alerts](truenas-dashboard/docs/preview-dashboard.png)

Shows a server's storage pools, CPU, memory, network traffic and alerts, updated
every 5 minutes. In this example the pool `tank` has a problem and is almost full, so
its bar is black.

Tap the alerts box to read all alerts. Tap anywhere else to update now.

![The list of alerts](truenas-dashboard/docs/preview-alerts.png)

[More about the TrueNAS dashboard](truenas-dashboard/README.md): the API key it needs, and its limits.

### Morse trainer

Teaches Morse code with a Grove buzzer and a Grove button. There are two exercises:

- **Listen:** hear a letter and pick it on the keyboard. Letters you haven't learned
  yet are gray. With 18 or more of 20 right, you get a new letter.

  ![Listen: which letter do you hear?](morse-trainer/docs/listen.png)

- **Send:** see a letter or word and tap it in Morse, on the button or on the screen.

  ![Send: the word WATER, with the A to tap next](morse-trainer/docs/send-word.png)

[More about the Morse trainer](morse-trainer/README.md). Read its wiring section before
connecting the buzzer and button: a Grove cable must not go straight into the board.

## Getting started

You need [PlatformIO](https://platformio.org/) (the VS Code extension, or
`pip install platformio`) and a USB cable. For example, to put the home dashboard on
the T5 V2.3:

```sh
git clone https://github.com/ruudrenssen/lilygo.git
cd lilygo/home-dashboard
cp src/secrets.example.h src/secrets.h   # then fill in your WiFi and API key
pio run -e t5-s3 -t upload
pio device monitor                       # optional: watch the log
```

For another application, use its folder and the build name from the table at the top.
The Morse trainer doesn't use WiFi, so it has no `secrets.h`.

- **Your passwords stay on your computer:** git ignores `src/secrets.h`.
- **Other settings**, such as the address for the waste calendar and the place for
  the weather, are in each application's `src/config.h`.
- **Upload doesn't start?** The board may be asleep. The READMEs of the LilyGo applications say
  which buttons to press.

To run an application's tests on your computer, without a board:

```sh
pio test -e native
```

## Boards

- **LilyGo T5 4.7" (V2.3 and V2.4):** 960×540, 16 shades of gray, touch.
  [Product page](https://lilygo.cc/en-us/products/t5-4-7-inch-e-paper-v2-3),
  [library and examples](https://github.com/Xinyuan-LilyGO/LilyGo-EPD47/tree/esp32s3)
- **LilyGo T5 E-Paper S3 Pro (H752-01):** the same size of screen, in a case.
  [Hardware and factory firmware](https://github.com/Xinyuan-LilyGO/T5S3-4.7-e-paper-PRO)
- **Elecrow CrowPanel ESP32 5.79":** 792×272, black and white.

The boards have different pins, so flash the build that matches your board.

## What's in this repository

| Folder | Contents |
| --- | --- |
| `home-dashboard/`, `crowpanel-dashboard/`, `truenas-dashboard/`, `morse-trainer/` | The applications |
| `shared/` | Fetching and reading the home data, used by both home dashboards. The Morse trainer uses its battery code |
| `docs/superpowers/` | Design documents and build plans |
