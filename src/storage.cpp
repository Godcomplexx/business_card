#include "storage.h"

#include <Preferences.h>

namespace store {
namespace {
Preferences prefs;
uint32_t tapCount = 0;
uint8_t savedMode = 0;
uint8_t savedQr = 0;
uint8_t savedContact = 0;
}  // namespace

void begin() {
  prefs.begin("badge", false);
  tapCount = prefs.getUInt("taps", 0);
  savedMode = prefs.getUChar("mode", 0);
  savedQr = prefs.getUChar("qr", 0);
  savedContact = prefs.getUChar("contact", 0);
}

uint32_t taps() { return tapCount; }

uint32_t addTap() {
  prefs.putUInt("taps", ++tapCount);
  return tapCount;
}

uint8_t mode() { return savedMode; }
uint8_t qr() { return savedQr; }
uint8_t contact() { return savedContact; }

void saveNav(uint8_t mode, uint8_t qr, uint8_t contact) {
  if (contact != savedContact) prefs.putUChar("contact", savedContact = contact);
  if (mode != savedMode) prefs.putUChar("mode", savedMode = mode);
  if (qr != savedQr) prefs.putUChar("qr", savedQr = qr);
}

}  // namespace store
