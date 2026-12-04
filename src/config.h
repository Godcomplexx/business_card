#pragma once
// Everything you are likely to edit lives here: pins, timings, links, texts.
#include <Arduino.h>

namespace cfg {

// ---------- Pins (XIAO ESP32-S3) ----------
constexpr int PIN_TFT_SCLK = 7;   // D8
constexpr int PIN_TFT_MOSI = 9;   // D10
constexpr int PIN_TFT_RST = 4;    // D3
constexpr int PIN_TFT_DC = 2;     // D1
constexpr int PIN_TFT_CS = 1;     // D0
constexpr int PIN_I2C_SDA = 5;    // D4  (OLED + ST25DV)
constexpr int PIN_I2C_SCL = 6;    // D5
constexpr int PIN_B1 = 44;        // D7  nav / exit (do not hold while powering up)
constexpr int PIN_B2 = 8;         // D9  action

// ---------- Displays / bus ----------
constexpr uint32_t I2C_HZ = 400000;
constexpr uint32_t TFT_SPI_HZ = 40000000;  // lower to 20000000 if you see artifacts
constexpr int TFT_W = 172;
constexpr int TFT_H = 320;
constexpr int TFT_OFFSET_X = 34;
constexpr uint8_t TFT_ROTATION = 2;      // 0 = portrait, 2 = portrait upside down
constexpr uint8_t OLED_ADDR = 0x3C;

// ---------- Pulse sensor MAX30102 / HW-605 (separate I2C bus) ----------
constexpr int PIN_PULSE_SDA = 3;               // D2
constexpr int PIN_PULSE_SCL = 43;              // D6
constexpr uint8_t PULSE_LED_CURRENT = 0x24;    // ~7 mA
constexpr uint32_t PULSE_FINGER_IR = 40000;    // IR level that means "finger on sensor"
constexpr float PULSE_MIN_AMPLITUDE = 40;      // smaller ripples are noise
constexpr uint32_t PULSE_SETTLE_MS = 1000;     // signal settles after touching
constexpr uint32_t PULSE_CAPTURE_MS = 4000;     // shortest "bio seed" collection
constexpr uint32_t PULSE_MAX_CAPTURE_MS = 11000; // ...keeps listening this long if beats are missing
constexpr uint8_t PULSE_GOOD_INTERVALS = 3;      // enough to finish at the short time
constexpr uint8_t PULSE_MIN_INTERVALS = 2;       // the least accepted at the long time
constexpr uint8_t PULSE_LIFT_SAMPLES = 50;       // 0.5 s without a finger = lifted

// ---------- Timings (ms) ----------
constexpr uint32_t DEBOUNCE_MS = 25;
constexpr uint32_t LONG_PRESS_MS = 2500;       // B1 hold -> sleep
constexpr uint32_t NFC_POLL_MS = 75;           // FIELD_ON polling
constexpr uint32_t NFC_COMMIT_DELAY_MS = 400;  // deferred EEPROM write after last change
constexpr uint32_t TAP_REARM_MS = 1500;        // field must be off this long before a new tap counts
constexpr uint32_t TAP_OLED_MS = 2000;
constexpr uint32_t TAP_TFT_MS = 1600;
constexpr uint32_t AUTO_SLEEP_MS = 3UL * 60UL * 1000UL;  // 0 = disabled
constexpr uint32_t FRAME_MS = 33;              // animation frame period
constexpr uint32_t ANIM_FRAME_MS = 83;         // ID-card video, ~12 fps (frames: tools/make_anim.py)
constexpr uint32_t PET_SLEEPY_MS = 30000;      // companion dozes off without attention
constexpr uint32_t SPIN_STOP_1_MS = 1400, SPIN_STOP_2_MS = 2200, SPIN_STOP_3_MS = 3000;  // slot reels
constexpr uint32_t BIO_FAIL_MS = 2500;
constexpr uint32_t BIO_REVEAL_MS = 60000;      // creature stays this long

// ---------- Links ----------
// Index order must match enum LinkId in app_state.h
struct Link {
  const char *label;    // one big word (QR header, OLED)
  const char *payload;  // what goes into NFC + QR
};

// The web page that shows a hatched creature (creature/index.html, served by GitHub Pages).
constexpr const char *CREATURE_URL = "https://godcomplexx.github.io/business_card/creature/";

constexpr Link LINKS[] = {
    {"LINKEDIN", "https://www.linkedin.com/in/darya-melnikova-a94590400/"},
    {"BEHANCE", "https://www.behance.net/your-profile"},  // not used until there is a real address (see QR_TARGETS)
    {"GITHUB", "https://github.com/Godcomplexx"},
    {"VCARD",
     "BEGIN:VCARD\r\n"
     "VERSION:3.0\r\n"
     "N:Surname;Daria\r\n"
     "FN:Daria Surname\r\n"
     "TITLE:Design & R&D Engineer\r\n"
     "EMAIL:you@example.com\r\n"
     "URL:https://godcomplexx.github.io/portfolio/\r\n"
     "END:VCARD\r\n"},
    {"CREATURE", CREATURE_URL},  // mode 3: gets the hatched creature appended, see bio::creatureUrl()
    {"TELEGRAM", "https://t.me/Shash_d"},  // https, not tg://: opens the app or a web page
};

// ---------- Colors (RGB565 built from the Figma palette) ----------
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
constexpr uint16_t LIME = rgb(198, 242, 78);
constexpr uint16_t CORAL = rgb(255, 122, 89);
constexpr uint16_t MINT = rgb(127, 227, 208);
constexpr uint16_t VIOLET = rgb(123, 97, 255);

// ---------- Figma layout: where live elements go on top of the backgrounds ----------
constexpr int ANIM_X = 2, ANIM_Y = 2;  // spin video window in card_N (168x316, radius 26)
constexpr int ANIM_RADIUS = 26;  // panel glass corner radius is 28 px (measured with the corner test)
constexpr int QR_X = 20, QR_Y = 76, QR_SIZE = 132;  // area on the pale qr_N card; corner brackets sit 10 px out
constexpr uint16_t QR_INK[] = {rgb(18, 36, 62), rgb(30, 30, 34)};  // per QR_TARGETS entry: navy, graphite

// ---------- Mode 1: ID card ----------
constexpr const char *NAME = "DARIA";

// B2 cycles these styles: accent color + two short tagline lines.
struct CardStyle {
  uint16_t accent;
  const char *line1;
  const char *line2;
};
constexpr CardStyle CARD_STYLES[] = {
    {CORAL, "DESIGN", "& R&D"},
    {MINT, "AI PCB", "CAD"},
    {0xFFFF, "DESIGN", "& R&D"},  // monochrome
};
constexpr uint8_t CARD_STYLE_COUNT = sizeof(CARD_STYLES) / sizeof(CARD_STYLES[0]);

// 12x12 pixel character, shown when there is no spin animation ('#' = lit).
constexpr const char *AVATAR[12] = {
    "....####....",
    "...######...",
    "..########..",
    "..#..##..#..",
    "..########..",
    "..###..###..",
    "...######...",
    "....####....",
    "............",
    "..########..",
    ".##########.",
    "############",
};

// ---------- Mode 2: SIGNAL RADAR ----------
constexpr uint32_t RADAR_BLE_SECONDS = 4;       // BLE listening time in each round
constexpr uint32_t RADAR_WIFI_MS_PER_CHANNEL = 140;
constexpr int RADAR_BLE_MIN_DBM = -64;          // "this room", about 1.5-3 m: weaker Bluetooth is ignored
constexpr int RADAR_WIFI_MIN_DBM = -68;         // your own networks, not the neighbours'
constexpr uint32_t RADAR_BLE_FORGET_MS = 8000;    // short: the radar follows what is here right now
constexpr uint32_t RADAR_WIFI_FORGET_MS = 8000;
constexpr float RADAR_SMOOTHING = 0.4f;         // 0..1: how fast a new reading moves the average
constexpr uint32_t RADAR_TURN_MS = 3000;       // one turn of the sweep beam
constexpr int RADAR_NEAR_DBM = -35, RADAR_FAR_DBM = -68;  // drawn at the centre / at the edge

}  // namespace cfg
