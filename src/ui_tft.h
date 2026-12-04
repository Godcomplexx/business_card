#pragma once
#include "app_state.h"

// "Showcase" screen: renders a whole frame into a PSRAM sprite, then pushes it.
namespace tftui {

bool begin();
void render(const State &s, uint32_t now);
uint8_t cardCount();  // Figma card_N files, or the built-in styles
void printQr(const char *payload);  // debug: modules as text on the serial port
void blank();  // backlight is hard-wired, so "sleep" = black fill

}  // namespace tftui
