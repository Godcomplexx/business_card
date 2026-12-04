#include "ui_tft.h"

#include <lgfx/utility/lgfx_qrcode.h>

#include "anim_frames.h"
#include "assets.h"
#include "bio.h"
#include "config.h"
#include "lcd.h"
#include "pet.h"
#include "radar.h"
#include "theme.h"

namespace tftui {
namespace {

using namespace theme;

class Panel : public lgfx::LGFX_Device {
 public:
  Panel() {
    auto b = bus_.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = cfg::TFT_SPI_HZ;
    b.spi_3wire = false;
    b.use_lock = true;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = cfg::PIN_TFT_SCLK;
    b.pin_mosi = cfg::PIN_TFT_MOSI;
    b.pin_miso = -1;
    b.pin_dc = cfg::PIN_TFT_DC;
    bus_.config(b);
    panel_.setBus(&bus_);

    auto p = panel_.config();
    p.pin_cs = cfg::PIN_TFT_CS;
    p.pin_rst = cfg::PIN_TFT_RST;
    p.panel_width = cfg::TFT_W;
    p.panel_height = cfg::TFT_H;
    p.offset_x = cfg::TFT_OFFSET_X;
    p.readable = false;
    p.invert = true;
    p.bus_shared = false;
    panel_.config(p);
    setPanel(&panel_);
  }

 private:
  lgfx::Bus_SPI bus_;
  lgfx::Panel_ST7789 panel_;
};

Panel tft;
LGFX_Sprite canvas(&tft);
bool useCanvas = false;

// ---------- Mode 1: name, two-word tagline, spinning you, TAP -> IN ----------
void drawAvatar(G &g, int x, int y, int px, uint16_t c) {
  for (int r = 0; r < 12; ++r)
    for (int col = 0; col < 12; ++col)
      if (cfg::AVATAR[r][col] == '#') g.fillRect(x + col * px, y + r * px, px, px, c);
}

void drawTapIn(G &g, int y, uint16_t c) {
  g.setFont(HEAD);
  g.setTextSize(3);
  const int tapW = g.textWidth("TAP"), inW = g.textWidth("IN"), arrowW = 26, gap = 6;
  int x = (cfg::TFT_W - (tapW + gap + arrowW + gap + inW)) / 2;
  text(g, "TAP", x, y, c, HEAD, 3);
  x += tapW + gap;
  g.fillRect(x, y + 10, 16, 4, c);
  g.fillTriangle(x + 14, y + 3, x + 14, y + 20, x + arrowW, y + 11, c);
  text(g, "IN", x + arrowW + gap, y, c, HEAD, 3);
}

void drawSpin(G &g, int x, int y, uint32_t now) {
  if (!anim::COUNT) return;
  const uint16_t i = (now / cfg::ANIM_FRAME_MS) % anim::COUNT;
  g.drawJpg(anim::DATA + anim::OFFSETS[i], anim::OFFSETS[i + 1] - anim::OFFSETS[i], x, y);
}

void drawCard(G &g, const State &s, uint32_t now) {
  // A card_1 background, if you ever add one, goes with the second contact.
  const uint8_t style = s.contact < cardCount() ? s.contact : 0;
  const auto &bg = assets::indexed("card_", style);
  if (bg) {  // Figma: background -> video in its window -> card_N_top (name, chips)
    assets::draw(g, bg, 0, 0);
    drawSpin(g, cfg::ANIM_X, cfg::ANIM_Y, now);
    if (anim::COUNT) {  // put the window's rounded corners back from the background
      const int r = cfg::ANIM_RADIUS, x1 = cfg::ANIM_X + anim::W - r, y1 = cfg::ANIM_Y + anim::H - r;
      const int cx[] = {cfg::ANIM_X, x1, cfg::ANIM_X, x1}, cy[] = {cfg::ANIM_Y, cfg::ANIM_Y, y1, y1};
      for (int i = 0; i < 4; ++i) {
        g.setClipRect(cx[i], cy[i], r, r);
        assets::draw(g, bg, 0, 0);
      }
      g.clearClipRect();
    }
    char top[16];
    snprintf(top, sizeof(top), "card_%u_top", style);
    assets::drawKeyed(g, assets::get(top), 0, 0);
    return;
  }
  const auto &look = cfg::CARD_STYLES[style];
  const uint16_t acc = look.accent;
  text(g, cfg::NAME, cfg::TFT_W / 2, 12, FG, HEAD, fitSize(g, cfg::NAME, HEAD, cfg::TFT_W - 8, 4), textdatum_t::top_center);
  text(g, look.line1, cfg::TFT_W / 2, 54, acc, HEAD, fitSize(g, look.line1, HEAD, cfg::TFT_W - 8, 2), textdatum_t::top_center);
  text(g, look.line2, cfg::TFT_W / 2, 74, acc, HEAD, fitSize(g, look.line2, HEAD, cfg::TFT_W - 8, 2), textdatum_t::top_center);

  const int boxY = 100, boxH = 148;
  if (anim::COUNT) {
    const uint16_t i = (now / cfg::ANIM_FRAME_MS) % anim::COUNT;
    g.drawJpg(anim::DATA + anim::OFFSETS[i], anim::OFFSETS[i + 1] - anim::OFFSETS[i], (cfg::TFT_W - anim::W) / 2,
              boxY + (boxH - anim::H) / 2);
  } else {
    drawAvatar(g, (cfg::TFT_W - 120) / 2, boxY + 14, 10, acc);
  }
  corners(g, 8, boxY, cfg::TFT_W - 16, boxH, 12, acc);

  drawTapIn(g, 262, acc);
  dots(g, cfg::CARD_STYLE_COUNT, style, 304);
}

// ---------- Mode 2: SIGNAL RADAR ----------
constexpr int RX = 86, RY = 114, RR = 75;  // radar centre and outer ring

void polar(float deg, float r, int &x, int &y) {  // 0 degrees = up, clockwise
  const float a = (deg - 90) * DEG_TO_RAD;
  x = RX + lroundf(r * cosf(a));
  y = RY + lroundf(r * sinf(a));
}

const lcd::Palette &radarPalette() {
  if (!radar::hasResults()) return lcd::GREEN;
  const int total = radar::bleCount() + radar::wifiCount();
  return total <= 5 ? lcd::BLUE : total <= 15 ? lcd::GREEN : total <= 30 ? lcd::AMBER : lcd::CORAL;
}

const char *radarWord() {
  if (!radar::hasResults()) return "LISTENING";
  const int total = radar::bleCount() + radar::wifiCount();
  return total <= 5 ? "SILENT" : total <= 15 ? "ALIVE" : total <= 30 ? "BUSY" : "CROWDED";
}

void plusMark(G &g, int x, int y, uint16_t c) {  // Wi-Fi point
  g.fillRect(x - 1, y - 4, 3, 9, c);
  g.fillRect(x - 4, y - 1, 9, 3, c);
}

void drawRadarScreen(G &g, uint32_t now) {
  const lcd::Palette &p = radarPalette();
  g.fillScreen(p.bg);
  int x, y;
  for (int r : {25, 50, RR}) {  // dotted rings
    const int n = r * 2 * PI / 5;
    for (int k = 0; k < n; ++k) {
      polar(k * 360.0f / n, r, x, y);
      g.fillRect(x - 1, y - 1, 2, 2, p.mid);
    }
  }
  for (int d = -RR; d <= RR; d += 7) {
    g.drawPixel(RX + d, RY, p.mid);
    g.drawPixel(RX, RY + d, p.mid);
  }
  const float sweep = (now % cfg::RADAR_TURN_MS) * 360.0f / cfg::RADAR_TURN_MS;
  for (int t = 1; t <= 9; ++t)  // dithered tail behind the beam
    for (int r = 8 + (t % 2) * 3; r < RR - 1; r += 5 + t / 2) {
      polar(sweep - t * 5, r, x, y);
      g.fillRect(x - 1, y - 1, 2, 2, p.mid);
    }
  for (int r = 4; r <= RR; r += 2) {
    polar(sweep, r, x, y);
    g.fillRect(x - 1, y - 1, 3, 3, p.ink);
  }
  int count = 0;
  const radar::Blip *list = radar::blips(count);
  for (int i = 0; i < count; ++i) {  // the stronger the signal, the closer to the centre
    const float far = constrain((float)(cfg::RADAR_NEAR_DBM - list[i].rssi) / (cfg::RADAR_NEAR_DBM - cfg::RADAR_FAR_DBM), 0.0f, 1.0f);
    polar(list[i].angle, 12 + far * 60, x, y);
    if (list[i].wifi) plusMark(g, x, y, p.ink);
    else g.fillRect(x - 3, y - 3, 6, 6, p.ink);
  }
  g.fillRect(RX - 4, RY - 4, 8, 8, p.bg);  // you
  g.fillRect(RX - 2, RY - 2, 4, 4, p.ink);

  // counters, which double as the legend
  g.fillRect(27, 206, 6, 6, p.ink);
  text(g, "BLE", 52, 205, p.ink, HEAD, 1, textdatum_t::top_center);
  plusMark(g, 101, 209, p.ink);
  text(g, "WIFI", 126, 205, p.ink, HEAD, 1, textdatum_t::top_center);
  char ble[6] = "--", wifi[6] = "--";
  if (radar::hasResults()) {
    snprintf(ble, sizeof(ble), "%02u", radar::bleCount());
    snprintf(wifi, sizeof(wifi), "%02u", radar::wifiCount());
  }
  text(g, ble, 46, 222, p.ink, HEAD, fitSize(g, ble, HEAD, 74, 3), textdatum_t::top_center);
  text(g, wifi, 126, 222, p.ink, HEAD, fitSize(g, wifi, HEAD, 74, 3), textdatum_t::top_center);
  g.fillRect(RX, 206, 1, 40, p.mid);
  text(g, radarWord(), cfg::TFT_W / 2, 268, p.ink, HEAD, 2, textdatum_t::top_center);
}

// ---------- Mode 4: one big word + QR ----------
// QR with error correction L. Always at least version 4 (33 modules = 132 px at 4 px each), so all
// links come out the same size; longer payloads move up. nullptr if it does not fit.
QRCode *buildQr(const char *payload) {
  static QRCode qr;
  static uint8_t modules[512];  // enough up to version 10
  for (uint8_t v = 4; v <= 10; ++v)
    if (lgfx_qrcode_initText(&qr, modules, v, 0, payload) == 0) return &qr;
  return nullptr;
}

// Only the dark modules, straight onto the pale card: no white box around the code.
void drawQrModules(G &g, const char *payload, int x, int y, int area, uint16_t ink) {
  QRCode *qr = buildQr(payload);
  if (!qr) return;
  const int px = area / qr->size, off = (area - px * qr->size) / 2;
  for (int r = 0; r < qr->size; ++r)
    for (int c = 0; c < qr->size; ++c)
      if (lgfx_qrcode_getModule(qr, c, r)) g.fillRect(x + off + c * px, y + off + r * px, px, px, ink);
}

void drawQr(G &g, uint8_t index) {
  const auto &link = cfg::LINKS[(uint8_t)QR_TARGETS[index]];
  const auto &bg = assets::indexed("qr_", index);
  if (bg) {
    assets::draw(g, bg, 0, 0);
    drawQrModules(g, link.payload, cfg::QR_X, cfg::QR_Y, cfg::QR_SIZE, cfg::QR_INK[index]);
    return;
  }
  text(g, link.label, cfg::TFT_W / 2, 36, cfg::LIME, HEAD, fitSize(g, link.label, HEAD, cfg::TFT_W - 8, 3),
       textdatum_t::top_center);
  const int size = 152, x = (cfg::TFT_W - size) / 2, y = (cfg::TFT_H - size) / 2;
  g.fillRect(x, y, size, size, FG);
  g.qrcode(link.payload, x, y, size, 1, true);
  dots(g, QR_COUNT, index, 304);
}

// Dark ink on a light Figma background, light ink on a dark one (sampled under the bar).
uint16_t onTop(const assets::Image &bg, uint16_t fallback) {
  if (!bg) return fallback;
  const uint16_t c = reinterpret_cast<const uint16_t *>(bg.px)[(BAR_H / 2) * bg.w + bg.w / 2];
  const int luma = ((c >> 11) * 8 * 3 + ((c >> 5) & 63) * 4 * 6 + (c & 31) * 8) / 10;
  return luma > 150 ? cfg::rgb(11, 11, 13) : FG;
}

// ---------- Tap confirmation ----------
void drawTapOverlay(G &g, const State &s, uint32_t now) {
  const auto &link = cfg::LINKS[(uint8_t)linkFor(s)];
  if ((now - s.tapAt) / 150 % 2 == 0) {
    g.drawRect(0, 0, cfg::TFT_W, cfg::TFT_H, ACC);
    g.drawRect(1, 1, cfg::TFT_W - 2, cfg::TFT_H - 2, ACC);
    g.drawRect(2, 2, cfg::TFT_W - 4, cfg::TFT_H - 4, ACC);
  }
  const int y = 120;
  g.fillRect(6, y, cfg::TFT_W - 12, 78, BG);
  g.drawRect(6, y, cfg::TFT_W - 12, 78, ACC);
  nfcIcon(g, 20, y + 10, ACC);
  text(g, "LINK", 48, y + 10, ACC, HEAD, 2);
  text(g, "SENT!", 48, y + 28, ACC, HEAD, 2);
  text(g, link.label, cfg::TFT_W / 2, y + 54, FG, HEAD, fitSize(g, link.label, HEAD, cfg::TFT_W - 20, 2),
       textdatum_t::top_center);
}

// Corner test: outlines from the screen edge with growing radius. The panel glass
// hides corner pixels, so the smallest radius whose corner is fully visible = panel radius.
void drawCornerTest(G &g) {
  static const struct { int r; uint16_t c; const char *name; } rings[] = {
      {12, 0xF800, "RED"}, {16, 0xFD20, "ORANGE"}, {20, 0xFFE0, "YELLOW"}, {24, 0x07E0, "GREEN"},
      {28, 0x07FF, "CYAN"}, {32, 0x041F, "BLUE"}, {36, 0xF81F, "PINK"}, {40, 0xFFFF, "WHITE"}};
  char buf[24];
  int y = 70;
  for (const auto &ring : rings) {
    g.drawRoundRect(0, 0, cfg::TFT_W, cfg::TFT_H, ring.r, ring.c);
    g.drawRoundRect(1, 1, cfg::TFT_W - 2, cfg::TFT_H - 2, ring.r - 1, ring.c);
    snprintf(buf, sizeof(buf), "%-6s R=%d", ring.name, ring.r);
    text(g, buf, 40, y, ring.c, BODY, 1);
    y += 14;
  }
  text(g, "CORNER TEST", cfg::TFT_W / 2, 40, FG, HEAD, 1, textdatum_t::top_center);
  text(g, "smallest colour", cfg::TFT_W / 2, 200, DIM, BODY, 1, textdatum_t::top_center);
  text(g, "with a FULL corner", cfg::TFT_W / 2, 212, DIM, BODY, 1, textdatum_t::top_center);
}

// ---------- Mode 3: BUDDY face while idle, BIO CREATURE once a finger is on the sensor ----------
void drawBuddy(G &g, uint32_t now) {
  if (bio::phase() != bio::Phase::Idle) {
    bio::draw(g, now);
    return;
  }
  pet::draw(g, now);
  if (bio::sensorOk() && (now / 900) % 4 != 3) {
    lcd::label(g, "TOUCH", 252, 2, lcd::GREEN);
    lcd::label(g, "SENSOR", 276, 2, lcd::GREEN);
  }
}

// The bar stays put while B1 flips through the modes; its colour follows the screen under it.
void drawStatusBar(G &g, const State &s) {
  char right[12] = "";
  switch (s.mode) {
    case Mode::Card:
      g.setClipRect(0, 0, cfg::TFT_W, BAR_H + 1);  // dark strip inside the video window
      g.fillRoundRect(cfg::ANIM_X, cfg::ANIM_Y, cfg::TFT_W - 2 * cfg::ANIM_X, 2 * BAR_H, cfg::ANIM_RADIUS,
                      cfg::rgb(17, 17, 20));
      g.clearClipRect();
      snprintf(right, sizeof(right), "%02u/%02u", s.contact + 1, CARD_LINK_COUNT);
      statusBar(g, 1, cfg::LINKS[(uint8_t)CARD_LINKS[s.contact]].label, right, FG);
      break;
    case Mode::Radar:
      statusBar(g, 2, "RADAR", radar::scanning() ? "SCAN" : "LIVE", radarPalette().ink);
      break;
    case Mode::Buddy: {
      const bio::Phase ph = bio::phase();
      const lcd::Palette &p = bio::screenPalette();
      if (ph == bio::Phase::Reveal) snprintf(right, sizeof(right), "%u BPM", bio::seed().bpm);
      else strlcpy(right, ph == bio::Phase::Collect ? "SCAN" : ph == bio::Phase::Spin ? "SPIN"
                          : ph == bio::Phase::Failed ? "OOPS" : "IDLE", sizeof(right));
      g.fillRect(0, 0, cfg::TFT_W, BAR_H, p.bg);
      statusBar(g, 3, "BIO", right, p.ink);
      break;
    }
    case Mode::Qr:
      snprintf(right, sizeof(right), "%02u/%02u", s.qr + 1, QR_COUNT);
      statusBar(g, 4, "QR MODE", right, assets::indexed("qr_", s.qr) ? cfg::QR_INK[s.qr] : FG);
      break;
  }
}

void compose(G &g, const State &s, uint32_t now) {
  g.fillScreen(BG);
  if (s.calibrate) {
    drawCornerTest(g);
    return;
  }
  switch (s.mode) {
    case Mode::Card: drawCard(g, s, now); break;
    case Mode::Radar: drawRadarScreen(g, now); break;
    case Mode::Buddy: drawBuddy(g, now); break;
    case Mode::Qr: drawQr(g, s.qr); break;
  }
  drawStatusBar(g, s);
  // The face reacts to a tap with its own wink, everything else gets the overlay.
  const bool faceShown = s.mode == Mode::Buddy && bio::phase() == bio::Phase::Idle;
  if (s.tapActive(now, cfg::TAP_TFT_MS) && !faceShown) drawTapOverlay(g, s, now);
}

}  // namespace

uint8_t cardCount() {
  const uint8_t n = assets::count("card_");
  return n ? n : cfg::CARD_STYLE_COUNT;
}

bool begin() {
  if (!tft.init()) return false;
  tft.setRotation(cfg::TFT_ROTATION);
  tft.fillScreen(BG);
  canvas.setColorDepth(16);
  canvas.setPsram(true);
  useCanvas = canvas.createSprite(cfg::TFT_W, cfg::TFT_H) != nullptr;
  if (!useCanvas) {
    canvas.setPsram(false);
    useCanvas = canvas.createSprite(cfg::TFT_W, cfg::TFT_H) != nullptr;
  }
  Serial.printf("TFT ok, frame buffer: %s\n", useCanvas ? "yes" : "NO (direct draw, may flicker)");
  return true;
}

void render(const State &s, uint32_t now) {
  if (useCanvas) {
    compose(canvas, s, now);
    canvas.pushSprite(0, 0);
  } else {
    tft.startWrite();
    compose(tft, s, now);
    tft.endWrite();
  }
}

void blank() { tft.fillScreen(BG); }

void printQr(const char *payload) {
  QRCode *qr = buildQr(payload);
  if (!qr) return;
  for (int r = 0; r < qr->size; ++r) {
    Serial.print("QR:");
    for (int c = 0; c < qr->size; ++c) Serial.print(lgfx_qrcode_getModule(qr, c, r) ? '#' : '.');
    Serial.println();
  }
  Serial.println("QR:end");
}

}  // namespace tftui
