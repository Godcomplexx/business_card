#include "bio_sensor.h"

#include <Wire.h>

#include "config.h"

namespace sensor {
namespace {

constexpr uint8_t ADDR = 0x57;
constexpr uint8_t REG_FIFO_WR = 0x04, REG_FIFO_OVF = 0x05, REG_FIFO_RD = 0x06, REG_FIFO_DATA = 0x07;
constexpr uint8_t REG_FIFO_CFG = 0x08, REG_MODE = 0x09, REG_SPO2 = 0x0A, REG_LED1 = 0x0C, REG_LED2 = 0x0D;
constexpr uint8_t REG_PART_ID = 0xFF;
constexpr uint8_t MODE_SPO2 = 0x03, MODE_SHDN = 0x80, MODE_RESET = 0x40;

bool ok = false;
bool on = false;
uint8_t id = 0;

bool write(uint8_t reg, uint8_t value) {
  Wire1.beginTransmission(ADDR);
  Wire1.write(reg);
  Wire1.write(value);
  return Wire1.endTransmission() == 0;
}

bool readRegs(uint8_t reg, uint8_t *buf, size_t n) {
  Wire1.beginTransmission(ADDR);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) return false;
  if (Wire1.requestFrom(ADDR, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; ++i) buf[i] = Wire1.read();
  return true;
}

}  // namespace

bool begin() {
  Wire1.begin(cfg::PIN_PULSE_SDA, cfg::PIN_PULSE_SCL, cfg::I2C_HZ);
  Wire1.setTimeOut(20);
  ok = readRegs(REG_PART_ID, &id, 1) && id == 0x15;
  if (!ok) return false;
  write(REG_MODE, MODE_RESET);
  delay(10);
  write(REG_FIFO_CFG, 0x50);  // average 4 samples, roll over when full
  write(REG_SPO2, 0x2F);      // 4096 nA range, 400 sps (-> 100 Hz after averaging), 411 us pulses
  write(REG_LED1, cfg::PULSE_LED_CURRENT);  // red
  write(REG_LED2, cfg::PULSE_LED_CURRENT);  // IR
  write(REG_MODE, MODE_SHDN | MODE_SPO2);
  return true;
}

bool present() { return ok; }
uint8_t partId() { return id; }

void enable(bool enableIt) {
  if (!ok || enableIt == on) return;
  on = enableIt;
  if (on) {
    write(REG_FIFO_WR, 0);
    write(REG_FIFO_OVF, 0);
    write(REG_FIFO_RD, 0);
    write(REG_MODE, MODE_SPO2);
  } else {
    write(REG_MODE, MODE_SHDN | MODE_SPO2);
  }
}

int read(uint32_t *ir, int maxCount) {
  if (!ok || !on) return 0;
  uint8_t p[3];  // write pointer, overflow counter, read pointer
  if (!readRegs(REG_FIFO_WR, p, 3)) return 0;
  int n = (p[0] - p[2]) & 0x1F;
  if (n == 0 && p[1]) n = 32;
  n = min(n, maxCount);
  for (int i = 0; i < n; ++i) {
    uint8_t d[6];  // red[3], ir[3]
    if (!readRegs(REG_FIFO_DATA, d, 6)) return i;
    ir[i] = (((uint32_t)d[3] << 16) | ((uint32_t)d[4] << 8) | d[5]) & 0x3FFFF;
  }
  return n;
}

}  // namespace sensor
