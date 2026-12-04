#include "ui_oled.h"

#include <U8g2lib.h>
#include <Wire.h>

#include "bio.h"
#include "config.h"
#include "radar.h"

namespace oledui {
namespace {

// HW I2C on the Wire bus shared with the ST25DV (Wire.begin() is done in app).
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
bool ok = false;

const char *modeTitle(const State &s) {
  switch (s.mode) {
    case Mode::Card: return cfg::LINKS[(uint8_t)CARD_LINKS[s.contact]].label;
    case Mode::Radar: return "SIGNAL RADAR";
    case Mode::Buddy:
      if (bio::phase() == bio::Phase::Idle) return "BUDDY";
      if (bio::phase() == bio::Phase::Reveal) {
        static char title[12];
        snprintf(title, sizeof(title), "BIO %u BPM", bio::seed().bpm);
        return title;
      }
      return "BIO SEED";
    default: return cfg::LINKS[(uint8_t)QR_TARGETS[s.qr]].label;
  }
}

const char *hint(const State &s, uint32_t now) {
  static char buf[20];
  switch (s.mode) {
    case Mode::Card: return "B1:NEXT  B2:LINK";
    case Mode::Radar: return "B1:NEXT  B2:SCAN";
    case Mode::Buddy:
      switch (bio::phase()) {
        case bio::Phase::Idle: return "B1:NEXT  B2:MOOD";
        case bio::Phase::Collect:
          snprintf(buf, sizeof(buf), "%s STILL %us", bio::extended(now) ? "KEEP" : "HOLD", bio::secondsLeft(now));
          return buf;
        case bio::Phase::Spin: return "HATCHING...";
        default: return "B1:NEXT  B2:RESCAN";
      }
    default: return "B1:NEXT  B2:LINK";
  }
}

const char *nfcStatus(const State &s) {
  if (!s.nfcOk) return "NO NFC";
  if (s.nfcPending) return "SYNCING";
  if (s.fieldOn) return "RF ON";
  return "RF WAIT";
}

void centered(const char *str, int baseline) { oled.drawStr((128 - oled.getStrWidth(str)) / 2, baseline, str); }

// Live pulse wave (PPG) between the header and the hint line.
void drawWave() {
  int8_t w[bio::WAVE_N];
  bio::wave(w);
  constexpr int mid = 34;
  for (int x = 1; x < bio::WAVE_N; ++x) oled.drawLine(x - 1, mid - w[x - 1], x, mid - w[x]);
}

// Small heart that jumps in time with the creature's BPM.
void drawHeart(int cx, int cy, bool big) {
  static const char *const SMALL[7] = {".........", "..#...#..", ".###.###.", ".#######.", "..#####..", "...###...", "....#...."};
  static const char *const BIG[7] = {".##...##.", "####.####", "#########", "#########", ".#######.", "..#####..", "....#...."};
  const char *const *bmp = big ? BIG : SMALL;
  for (int r = 0; r < 7; ++r)
    for (int c = 0; c < 9; ++c)
      if (bmp[r][c] == '#') oled.drawBox(cx - 13 + c * 3, cy - 10 + r * 3, 2, 2);
}

// "■■■□□ RARE · 6.9%": five square dots and the rank, centred on one line.
void drawRarity(int baseline) {
  char text[24];
  bio::rarityText(text, sizeof(text));
  constexpr int BOXES_W = 5 * 5 - 1, GAP = 4;
  int x = (128 - BOXES_W - GAP - oled.getStrWidth(text)) / 2;
  for (int i = 0; i < 5; ++i) {
    if (i < bio::rarityLevel()) oled.drawBox(x + i * 5, baseline - 5, 4, 4);
    else oled.drawFrame(x + i * 5, baseline - 5, 4, 4);
  }
  oled.drawStr(x + BOXES_W + GAP, baseline, text);
}

// Total, the loudest signal and a 16-step "how busy is the air" scale.
void drawRadar() {
  char buf[24];
  if (!radar::hasResults()) {
    centered("LISTENING...", 36);
    return;
  }
  const int total = radar::bleCount() + radar::wifiCount();
  snprintf(buf, sizeof(buf), "TOTAL: %d", total);
  centered(buf, 29);
  oled.setFont(u8g2_font_6x10_tf);
  if (total) snprintf(buf, sizeof(buf), "NEAREST %d dBm", radar::nearest());
  else snprintf(buf, sizeof(buf), "NOTHING NEAR");
  centered(buf, 40);
  const int level = min(16, (total + 1) / 2);
  for (int i = 0; i < 16; ++i) {
    if (i < level) oled.drawBox(17 + i * 6, 43, 4, 6);
    else oled.drawFrame(17 + i * 6, 43, 4, 6);
  }
}

}  // namespace

bool begin() {
  Wire.beginTransmission(cfg::OLED_ADDR);
  if (Wire.endTransmission() != 0) return ok = false;
  oled.setI2CAddress(cfg::OLED_ADDR << 1);
  oled.setBusClock(cfg::I2C_HZ);
  ok = oled.begin();
  return ok;
}

void power(bool on) {
  if (ok) oled.setPowerSave(on ? 0 : 1);
}

void render(const State &s, uint32_t now) {
  if (!ok) return;
  char buf[32];
  oled.clearBuffer();

  // Top: "01 LINKEDIN"
  oled.setFont(u8g2_font_7x14B_tf);
  snprintf(buf, sizeof(buf), "%02u %s", (unsigned)s.mode + 1, modeTitle(s));
  oled.drawStr(0, 12, buf);
  oled.drawHLine(0, 15, 128);

  // Center: status + counter (or score in the game)
  if (s.tapActive(now, cfg::TAP_OLED_MS)) {
    oled.drawBox(0, 19, 128, 17);
    oled.setDrawColor(0);
    centered("LINK SENT!", 33);
    oled.setDrawColor(1);
    oled.setFont(u8g2_font_6x10_tf);
    snprintf(buf, sizeof(buf), "TAPS: %02lu", (unsigned long)s.taps);
    centered(buf, 45);
  } else if (s.mode == Mode::Radar) {
    drawRadar();
  } else if (s.mode == Mode::Buddy && bio::phase() == bio::Phase::Collect) {
    drawWave();
  } else if (s.mode == Mode::Buddy && bio::phase() == bio::Phase::Reveal) {
    drawHeart(22, 31, bio::heartBeat(now));
    oled.drawStr(40, 28, bio::creatureName());
    oled.setFont(u8g2_font_5x7_tf);
    snprintf(buf, sizeof(buf), "%s%s", bio::mood(), bio::secret() ? " SECRET" : "");
    oled.drawStr(40, 39, buf);
    drawRarity(50);
  } else if (s.mode == Mode::Buddy && bio::phase() != bio::Phase::Idle) {
    centered(bio::phase() == bio::Phase::Spin ? "SEED OK!" : "NO SIGNAL", 37);
  } else {
    centered(nfcStatus(s), 33);
    oled.setFont(u8g2_font_6x10_tf);
    snprintf(buf, sizeof(buf), "TAPS: %02lu", (unsigned long)s.taps);
    centered(buf, 45);
  }

  // Bottom: button hints
  oled.drawHLine(0, 52, 128);
  oled.setFont(u8g2_font_5x7_tf);
  centered(hint(s, now), 62);
  oled.sendBuffer();
}

}  // namespace oledui
