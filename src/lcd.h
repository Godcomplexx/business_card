#pragma once
// Dot-matrix "LCD" look shared by the BUDDY face and BIO CREATURE.
#include "config.h"
#include "theme.h"

namespace lcd {

constexpr int CELL = 9;  // one LCD dot = 9x9 px (7x7 lit square)
constexpr int GRID_X = (cfg::TFT_W % CELL) / 2;
constexpr int COLS = cfg::TFT_W / CELL;      // 19
constexpr int ROWS = cfg::TFT_H / CELL + 1;  // 36 (last row partly off-screen)

struct Palette {
  uint16_t bg, ghost, ink, mid;  // mid = soft tone for skin patterns
};
constexpr Palette GREEN = {cfg::rgb(167, 184, 94), cfg::rgb(154, 171, 85), cfg::rgb(43, 53, 16),
                             cfg::rgb(98, 112, 48)};
constexpr Palette BLUE = {cfg::rgb(150, 188, 216), cfg::rgb(137, 174, 203), cfg::rgb(18, 36, 62),
                            cfg::rgb(84, 112, 144)};
constexpr Palette AMBER = {cfg::rgb(234, 188, 92), cfg::rgb(219, 174, 82), cfg::rgb(68, 42, 8),
                             cfg::rgb(158, 112, 38)};
constexpr Palette CORAL = {cfg::rgb(240, 144, 118), cfg::rgb(224, 130, 106), cfg::rgb(68, 18, 12),
                             cfg::rgb(164, 74, 58)};

constexpr Palette PINK = {cfg::rgb(242, 128, 176), cfg::rgb(227, 114, 162), cfg::rgb(74, 8, 42),
                          cfg::rgb(168, 62, 108)};  // secret

inline void dot(theme::G &g, int col, int row, uint16_t c) {
  g.fillRect(GRID_X + col * CELL + 1, row * CELL + 1, CELL - 2, CELL - 2, c);
}

inline void clear(theme::G &g, const Palette &p) {  // background + ghost dots of the unlit LCD
  g.fillScreen(p.bg);
  for (int r = 0; r < ROWS; ++r)
    for (int c = 0; c < COLS; ++c) dot(g, c, r, p.ghost);
}

// A label on a blank plate, so small text stays readable over the dot grid.
inline void label(theme::G &g, const char *s, int y, int size, const Palette &p) {
  g.setFont(theme::HEAD);
  g.setTextSize(size);
  const int w = g.textWidth(s) + 8;
  g.fillRect((cfg::TFT_W - w) / 2, y - 3, w, 8 * size + 6, p.bg);
  theme::text(g, s, cfg::TFT_W / 2, y, p.ink, theme::HEAD, size, textdatum_t::top_center);
}

}  // namespace lcd
