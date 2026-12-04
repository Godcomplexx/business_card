# SmartBadge: a dual-screen NFC business card

A wearable badge on the XIAO ESP32-S3 with a colour display, a small OLED and a writable NFC tag.

## Modes (button B1 switches, B2 is the mode action)

| Mode | What it does | B2 |
|---|---|---|
| 01 LinkedIn | ID card with animation, tap to connect | NFC link: LinkedIn / Telegram |
| 02 Radar | Nearby Bluetooth LE devices and Wi-Fi points | start the count over |
| 03 Bio | Pixel face; a finger on the pulse sensor hatches a creature from your heartbeat; NFC then opens its web card (`creature/`, GitHub Pages) | face mood / rescan |
| 04 QR | QR codes | next code |

Holding B1 puts the badge to sleep.

## Hardware

| Part | Connection |
|---|---|
| Seeed XIAO ESP32-S3 | |
| 1.47" TFT 172x320, ST7789 | SCLK GPIO7, MOSI GPIO9, RES GPIO4, DC GPIO2, CS GPIO1, BL 3V3 |
| SSD1306 OLED 128x64 (I2C) | SDA GPIO5, SCL GPIO6 |
| ST25DV16K NFC tag (I2C) | same bus as the OLED |
| MAX30102 pulse sensor (HW-605) | SDA GPIO3, SCL GPIO43 (its own bus) |
| Buttons B1, B2 | GPIO44, GPIO8 to GND |
| LiPo battery | |

## Build

[PlatformIO](https://platformio.org/):

```
pio run -t upload     # firmware
pio run -t uploadfs   # screen backgrounds
```

Links, name, timings and limits are in `src/config.h`.

## Graphics

Backgrounds are 172x320 PNGs in `assets/`. After changing them run `python tools/assets.py`
(needs Pillow), then `pio run -t uploadfs`. `tools/make_anim.py` turns a video into the card animation.

The pulse creature is a toy: neither its readings nor its rarity numbers are medical or statistical data.
