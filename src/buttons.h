#pragma once
#include <Arduino.h>

// Buttons are sampled every 2 ms in a FreeRTOS task, so presses are not lost
// while the main loop is busy pushing frames or writing NFC EEPROM.
namespace buttons {

enum : uint8_t { NAV = 0, ACT = 1 };  // B1, B2
enum class Type : uint8_t { Down, Up, Click, Long };

struct Event {
  uint8_t button;
  Type type;
};

void begin();
bool poll(Event &e);  // non-blocking

}  // namespace buttons
