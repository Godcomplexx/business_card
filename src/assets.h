#pragma once
// Figma-made graphics: data/*.565 on LittleFS (see tools/assets.py), loaded into PSRAM at boot.
#include "theme.h"

namespace assets {

constexpr uint16_t KEY = 0xF81F;  // transparent colour in spr_* sprites

struct Image {
  uint16_t w = 0, h = 0;
  const lgfx::rgb565_t *px = nullptr;
  explicit operator bool() const { return px != nullptr; }
};

void begin();
const Image &get(const char *name);  // empty Image when the file is missing
uint8_t count(const char *prefix);    // how many of prefix0, prefix1, ... exist
const Image &indexed(const char *prefix, uint8_t i);

void draw(theme::G &g, const Image &img, int x, int y);       // opaque
void drawKeyed(theme::G &g, const Image &img, int x, int y);  // KEY pixels skipped

}  // namespace assets
