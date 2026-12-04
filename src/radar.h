#pragma once
// Mode 2 "SIGNAL RADAR": counts Bluetooth LE devices and Wi-Fi access points around the badge.
// The radios are powered only between enter() and leave().
#include <Arduino.h>

namespace radar {

struct Blip {
  uint16_t angle;  // degrees, derived from the address (the badge cannot know the direction)
  int8_t rssi;     // dBm
  bool wifi;
};
constexpr int MAX_BLIPS = 24;  // only the strongest are drawn; the counters keep counting

void enter(uint32_t now);
void leave();
void rescan(uint32_t now);
bool update(uint32_t now);  // true when something on screen changed

bool scanning();
bool hasResults();
uint16_t bleCount();
uint16_t wifiCount();
int nearest();  // strongest RSSI seen, dBm
const Blip *blips(int &count);

}  // namespace radar
