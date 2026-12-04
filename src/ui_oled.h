#pragma once
#include "app_state.h"

// "System terminal" OLED: mode header / NFC status + counters / button hints.
namespace oledui {

bool begin();  // Wire must be started
void render(const State &s, uint32_t now);
void power(bool on);

}  // namespace oledui
