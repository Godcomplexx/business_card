#pragma once
#include <Arduino.h>

// Persistent counters in NVS (Preferences).
namespace store {

void begin();
uint32_t taps();
uint32_t addTap();  // returns the new total
uint8_t mode();
uint8_t qr();
uint8_t contact();
void saveNav(uint8_t mode, uint8_t qr, uint8_t contact);  // writes only when changed

}  // namespace store
