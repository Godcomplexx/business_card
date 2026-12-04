#pragma once
#include "theme.h"

// Mode 3 companion: dot-matrix LCD face (see the ASCII expressions in pet.cpp).
namespace pet {

void wake(uint32_t now);    // reset to idle, e.g. when entering the mode
void poke(uint32_t now);    // B2 single click: next expression
void onTap(uint32_t now);   // phone tapped: wink
void update(uint32_t now);  // blink / look around / sleepy timers
void draw(theme::G &g, uint32_t now);

}  // namespace pet
