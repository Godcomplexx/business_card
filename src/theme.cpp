#include "theme.h"

#include "config.h"

namespace theme {

const lgfx::IFont *const HEAD = &fonts::Font8x8C64;
const lgfx::IFont *const BODY = &fonts::Font0;

void text(G &g, const char *s, int x, int y, uint16_t color, const lgfx::IFont *font, int size,
          textdatum_t datum) {
  g.setFont(font);
  g.setTextSize(size);
  g.setTextColor(color);
  g.setTextDatum(datum);
  g.drawString(s, x, y);
}

int fitSize(G &g, const char *s, const lgfx::IFont *font, int maxW, int maxSize) {
  g.setFont(font);
  for (int size = maxSize; size > 1; --size) {
    g.setTextSize(size);
    if (g.textWidth(s) <= maxW) return size;
  }
  return 1;
}

void statusBar(G &g, int mode, const char *title, const char *right, uint16_t color) {
  constexpr int X = 14, Y = 8;  // inset: the panel glass has a 28 px corner radius
  char index[4];
  snprintf(index, sizeof(index), "%02d", mode);
  text(g, index, X, Y, color, &fonts::Font2, 1);
  const int dot = X + g.textWidth(index) + 4;
  g.fillRect(dot, Y + 6, 3, 3, color);
  text(g, title, dot + 7, Y, color, &fonts::Font2, 1);
  if (right) text(g, right, cfg::TFT_W - X, Y, color, &fonts::Font2, 1, textdatum_t::top_right);
  g.drawFastHLine(8, BAR_H - 1, cfg::TFT_W - 16, color);
}

void dots(G &g, int count, int active, int y) {
  const int step = 12;
  int x = (cfg::TFT_W - (count - 1) * step) / 2 - 3;
  for (int i = 0; i < count; ++i, x += step) {
    if (i == active) {
      g.fillRect(x, y, 6, 6, ACC);
    } else {
      g.drawRect(x, y, 6, 6, DIM);
    }
  }
}

void nfcIcon(G &g, int x, int y, uint16_t color) {
  g.fillCircle(x + 2, y + 8, 2, color);
  for (int r = 6; r <= 14; r += 4) g.drawArc(x + 2, y + 8, r, r - 1, -45, 45, color);
}

void corners(G &g, int x, int y, int w, int h, int len, uint16_t color) {
  const int r = x + w - 1, b = y + h - 1;
  g.drawFastHLine(x, y, len, color);
  g.drawFastVLine(x, y, len, color);
  g.drawFastHLine(r - len + 1, y, len, color);
  g.drawFastVLine(r, y, len, color);
  g.drawFastHLine(x, b, len, color);
  g.drawFastVLine(x, b - len + 1, len, color);
  g.drawFastHLine(r - len + 1, b, len, color);
  g.drawFastVLine(r, b - len + 1, len, color);
}

}  // namespace theme
