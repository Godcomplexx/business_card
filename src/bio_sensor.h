#pragma once
#include <Arduino.h>

// MAX30102 (HW-605) on its own I2C bus (Wire1): its address 0x57 collides with the
// ST25DV, so it must never share the main bus.
namespace sensor {

constexpr uint32_t SAMPLE_HZ = 100;

bool begin();          // true if the chip answers; leaves it in shutdown
bool present();
uint8_t partId();      // 0x15 = MAX30102
void enable(bool on);  // LEDs + sampling on/off
int read(uint32_t *ir, int maxCount);  // drains the FIFO, returns number of IR samples

}  // namespace sensor
