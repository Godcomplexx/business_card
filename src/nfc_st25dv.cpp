#include "nfc_st25dv.h"

#include <Wire.h>

namespace nfc {
namespace {

constexpr uint8_t ADDR_USER = 0x53;  // user memory + dynamic registers
constexpr uint8_t ADDR_SYS = 0x57;   // system registers
constexpr uint16_t REG_IC_REF = 0x0017;
constexpr uint16_t REG_EH_CTRL_DYN = 0x2002;
constexpr uint8_t FIELD_ON_BIT = 0x04;
constexpr size_t CHUNK = 16;

// Capability container for a 2 KB Type 5 tag (MLEN = 0x0100 * 8 bytes).
constexpr uint8_t CC[8] = {0xE2, 0x40, 0x00, 0x01, 0x00, 0x00, 0x01, 0x00};

uint8_t msg[640];

bool readBytes(uint8_t addr, uint16_t reg, uint8_t *buf, size_t n) {
  Wire.beginTransmission(addr);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; ++i) buf[i] = Wire.read();
  return true;
}

// The chip NACKs its address until the internal EEPROM write cycle ends.
bool waitReady() {
  const uint32_t start = millis();
  for (;;) {
    Wire.beginTransmission(ADDR_USER);
    if (Wire.endTransmission() == 0) return true;
    if (millis() - start > 80) return false;
    delay(1);
  }
}

bool writeChunk(uint16_t reg, const uint8_t *data, size_t n) {
  Wire.beginTransmission(ADDR_USER);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  Wire.write(data, n);
  return Wire.endTransmission() == 0 && waitReady();
}

// Writes only the 16-byte chunks that differ: saves EEPROM cycles and time.
bool syncArea(uint16_t reg, const uint8_t *data, size_t n) {
  uint8_t current[CHUNK];
  for (size_t off = 0; off < n; off += CHUNK) {
    const size_t len = min(CHUNK, n - off);
    if (readBytes(ADDR_USER, reg + off, current, len) && memcmp(current, data + off, len) == 0) continue;
    if (!writeChunk(reg + off, data + off, len)) return false;
  }
  return true;
}

// CC + NDEF TLV with a single record. idCode < 0 means "no prefix byte".
size_t buildMessage(uint8_t tnf, const char *type, int idCode, const char *payload) {
  const size_t typeLen = strlen(type);
  const size_t textLen = strlen(payload);
  const size_t payLen = textLen + (idCode >= 0 ? 1 : 0);
  const bool shortRecord = payLen < 256;
  const size_t recLen = 2 + (shortRecord ? 1 : 4) + typeLen + payLen;
  const size_t total = sizeof(CC) + (recLen < 0xFF ? 2 : 4) + recLen + 1;
  if (total > sizeof(msg)) return 0;

  size_t p = 0;
  memcpy(msg, CC, sizeof(CC));
  p += sizeof(CC);
  msg[p++] = 0x03;  // NDEF message TLV
  if (recLen < 0xFF) {
    msg[p++] = recLen;
  } else {
    msg[p++] = 0xFF;
    msg[p++] = recLen >> 8;
    msg[p++] = recLen & 0xFF;
  }
  msg[p++] = 0xC0 | (shortRecord ? 0x10 : 0x00) | tnf;  // MB | ME | SR | TNF
  msg[p++] = typeLen;
  if (shortRecord) {
    msg[p++] = payLen;
  } else {
    for (int shift = 24; shift >= 0; shift -= 8) msg[p++] = (payLen >> shift) & 0xFF;
  }
  memcpy(msg + p, type, typeLen);
  p += typeLen;
  if (idCode >= 0) msg[p++] = idCode;
  memcpy(msg + p, payload, textLen);
  p += textLen;
  msg[p++] = 0xFE;  // terminator TLV
  return p;
}

}  // namespace

bool begin() {
  uint8_t ref;
  return readBytes(ADDR_SYS, REG_IC_REF, &ref, 1);
}

bool readField(bool &on) {
  uint8_t v;
  if (!readBytes(ADDR_USER, REG_EH_CTRL_DYN, &v, 1)) return false;
  on = v & FIELD_ON_BIT;
  return true;
}

bool writeUri(const char *url) {
  static const struct {
    const char *prefix;
    uint8_t code;
  } prefixes[] = {{"https://www.", 0x02}, {"http://www.", 0x01}, {"https://", 0x04}, {"http://", 0x03}};
  for (const auto &pre : prefixes) {
    const size_t n = strlen(pre.prefix);
    if (strncmp(url, pre.prefix, n) == 0) {
      const size_t len = buildMessage(0x01, "U", pre.code, url + n);
      return len && syncArea(0x0000, msg, len);
    }
  }
  const size_t len = buildMessage(0x01, "U", 0x00, url);
  return len && syncArea(0x0000, msg, len);
}

bool writeVCard(const char *text) {
  const size_t len = buildMessage(0x02, "text/vcard", -1, text);
  return len && syncArea(0x0000, msg, len);
}

}  // namespace nfc
