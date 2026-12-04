#pragma once
// TFT design system: black canvas, white text, one main accent + one alert accent,
// pixel fonts (Font8x8C64 for headings, Font0 for body).
#include <LovyanGFX.hpp>

namespace theme {

using G = lgfx::LovyanGFX;

constexpr uint16_t BG = 0x0000;
constexpr uint16_t FG = 0xFFFF;
constexpr uint16_t DIM = lgfx::color565(130, 130, 130);
constexpr uint16_t LINE = lgfx::color565(45, 45, 45);
constexpr uint16_t ACC = lgfx::color565(64, 230, 190);   // main accent (teal)
constexpr uint16_t ACC2 = lgfx::color565(255, 84, 120);  // alert / love (pink)
constexpr uint16_t WARN = lgfx::color565(255, 190, 70);

extern const lgfx::IFont *const HEAD;  // pixel heading font, 8x8 per glyph at size 1
extern const lgfx::IFont *const BODY;  // 6x8 body font

void text(G &g, const char *s, int x, int y, uint16_t color, const lgfx::IFont *font, int size,
          textdatum_t datum = textdatum_t::top_left);
// Largest integer text size <= maxSize at which s fits into maxW.
int fitSize(G &g, const char *s, const lgfx::IFont *font, int maxW, int maxSize);

// Status bar shared by all four modes (top 27 px): "01 . TITLE        RIGHT" and a rule.
constexpr int BAR_H = 27;
void statusBar(G &g, int mode, const char *title, const char *right, uint16_t color);
void dots(G &g, int count, int active, int y);                             // page indicator
void nfcIcon(G &g, int x, int y, uint16_t color);                          // ~16x16
void corners(G &g, int x, int y, int w, int h, int len, uint16_t color);   // viewfinder brackets

}  // namespace theme
