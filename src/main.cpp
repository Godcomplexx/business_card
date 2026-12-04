// SmartBadge / ID-Companion — dual-screen dynamic NFC badge.
// XIAO ESP32-S3 + ST7789 172x320 + SSD1306 128x64 + ST25DV16K.
#include <Arduino.h>

#include "app.h"

void setup() { app::begin(); }

void loop() { app::tick(); }
