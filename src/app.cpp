#include "app.h"

#include <Wire.h>

#include "app_state.h"
#include "assets.h"
#include "bio.h"
#include "buttons.h"
#include "config.h"
#include "nfc_st25dv.h"
#include "pet.h"
#include "radar.h"
#include "storage.h"
#include "ui_oled.h"
#include "ui_tft.h"

LinkId linkFor(const State &s) {
  switch (s.mode) {
    case Mode::Card: return CARD_LINKS[s.contact];
    case Mode::Radar: return LinkId::GitHub;
    case Mode::Buddy: return LinkId::Easter;
    default: return QR_TARGETS[s.qr];
  }
}

namespace app {
namespace {

State st;

uint32_t lastActivity = 0;
uint32_t lastNfcPoll = 0;
uint32_t lastNfcProbe = 0;
uint8_t nfcErrors = 0;
uint32_t fieldOffSince = 0;
uint32_t nfcDueAt = 0;
int writtenLink = -1;  // LinkId currently in the tag EEPROM, -1 = unknown

bool swallow[2] = {false, false};  // ignore the rest of the press that woke us

bool tftDirty = true;
bool oledDirty = true;
uint32_t lastFrame = 0;
uint32_t lastOled = 0;
bool tftOverlayWas = false;
bool oledOverlayWas = false;

void markDirty() { tftDirty = oledDirty = true; }

// ---------- NFC ----------
void scheduleNfc(uint32_t now, uint32_t delayMs = cfg::NFC_COMMIT_DELAY_MS) {
  st.nfcPending = true;
  nfcDueAt = now + delayMs;
  oledDirty = true;
}

void commitNfc(uint32_t now) {
  store::saveNav((uint8_t)st.mode, st.qr, st.contact);
  const LinkId id = linkFor(st);
  if (!st.nfcOk || (int)id == writtenLink) {
    st.nfcPending = false;
    oledDirty = true;
    return;
  }
  if (st.fieldOn) {  // tag is busy with the phone, I2C writes would be refused
    nfcDueAt = now + 200;
    return;
  }
  const auto &link = cfg::LINKS[(uint8_t)id];
  const uint32_t t0 = millis();
  const char *payload = id == LinkId::Easter ? bio::creatureUrl() : link.payload;
  const bool ok = id == LinkId::VCard ? nfc::writeVCard(payload) : nfc::writeUri(payload);
  if (ok) Serial.println(payload);
  Serial.printf("NFC write %s: %s (%lu ms)\n", link.label, ok ? "OK" : "FAIL", (unsigned long)(millis() - t0));
  if (ok) {
    writtenLink = (int)id;
    st.nfcPending = false;
  } else {
    nfcDueAt = now + 250;  // retry
  }
  oledDirty = true;
}

void wake(uint32_t now);

void enterBuddy(uint32_t now) {
  pet::wake(now);
  bio::enter(now);
}

void onTap(uint32_t now) {
  st.taps = store::addTap();
  st.hasTap = true;
  st.tapAt = now;
  Serial.printf("TAP #%lu\n", (unsigned long)st.taps);
  if (st.sleeping) wake(now);
  if (st.mode == Mode::Buddy) pet::onTap(now);
  markDirty();
}

void pollNfc(uint32_t now) {
  if (now - lastNfcPoll < cfg::NFC_POLL_MS) return;
  lastNfcPoll = now;

  if (!st.nfcOk) {
    if (now - lastNfcProbe < 2000) return;
    lastNfcProbe = now;
    if (nfc::begin()) {
      Serial.println("NFC: ST25DV found");
      st.nfcOk = true;
      nfcErrors = 0;
      writtenLink = -1;
      scheduleNfc(now, 0);
    }
    return;
  }

  bool on;
  if (!nfc::readField(on)) {
    if (++nfcErrors >= 10) {
      Serial.println("NFC: lost");
      st.nfcOk = false;
      st.fieldOn = false;
      oledDirty = true;
    }
    return;
  }
  nfcErrors = 0;
  if (on != st.fieldOn) {
    // A new tap = field appears after being off long enough (phones pulse the field).
    if (on && now - fieldOffSince >= cfg::TAP_REARM_MS) onTap(now);
    if (!on) fieldOffSince = now;
    st.fieldOn = on;
    oledDirty = true;
  }
  if (on) lastActivity = now;
}

// ---------- Power ----------
void goSleep() {
  Serial.println("sleep");
  st.sleeping = true;
  bio::leave();
  radar::leave();
  tftui::blank();
  oledui::power(false);
}

void wake(uint32_t now) {
  Serial.println("wake");
  st.sleeping = false;
  lastActivity = now;
  oledui::power(true);
  if (st.mode == Mode::Buddy) enterBuddy(now);
  if (st.mode == Mode::Radar) radar::enter(now);
  markDirty();
}

// ---------- Navigation ----------
void nextMode(uint32_t now) {
  if (st.mode == Mode::Buddy) bio::leave();
  if (st.mode == Mode::Radar) radar::leave();
  st.mode = (Mode)(((uint8_t)st.mode + 1) % MODE_COUNT);
  if (st.mode == Mode::Buddy) enterBuddy(now);
  if (st.mode == Mode::Radar) radar::enter(now);
  scheduleNfc(now);
  markDirty();
}

void modeAction(uint32_t now) {
  switch (st.mode) {
    case Mode::Card:
      st.contact = (st.contact + 1) % CARD_LINK_COUNT;
      scheduleNfc(now);
      break;
    case Mode::Radar: radar::rescan(now); break;
    case Mode::Qr:
      st.qr = (st.qr + 1) % QR_COUNT;
      scheduleNfc(now);
      break;
    case Mode::Buddy:
      if (bio::phase() == bio::Phase::Idle) {
        pet::poke(now);
      } else if (bio::phase() == bio::Phase::Reveal || bio::phase() == bio::Phase::Failed) {
        bio::rescan(now);
        if (bio::phase() == bio::Phase::Idle) pet::wake(now);
      }
      break;
  }
  markDirty();
}

void handleButton(const buttons::Event &e, uint32_t now) {
  using buttons::Type;
  lastActivity = now;

  if (st.sleeping) {
    if (e.type == Type::Down) {
      wake(now);
      swallow[e.button] = true;
    }
    return;
  }
  if (swallow[e.button]) {
    if (e.type == Type::Up) swallow[e.button] = false;
    return;
  }

  if (e.button == buttons::NAV) {
    if (e.type == Type::Long) {
      goSleep();
    } else if (e.type == Type::Click) {
      nextMode(now);
    }
    return;
  }
  if (e.type == Type::Click) modeAction(now);  // B2
}

// ---------- Rendering ----------
void render(uint32_t now) {
  const bool tftOverlay = st.tapActive(now, cfg::TAP_TFT_MS);
  const bool oledOverlay = st.tapActive(now, cfg::TAP_OLED_MS);
  if (tftOverlay != tftOverlayWas) tftDirty = true;
  if (oledOverlay != oledOverlayWas) oledDirty = true;
  tftOverlayWas = tftOverlay;
  oledOverlayWas = oledOverlay;

  const bool animated = st.mode == Mode::Buddy || st.mode == Mode::Radar || tftOverlay;
  const bool cardVideo = st.mode == Mode::Card;
  if (tftDirty || (animated && now - lastFrame >= cfg::FRAME_MS) ||
      (cardVideo && now - lastFrame >= cfg::ANIM_FRAME_MS)) {
    lastFrame = now;
    tftDirty = false;
    tftui::render(st, now);
  }

  // OLED: redraw on change; the pulse wave and the beating heart refresh ~15 times a second.
  const bool pulseLive = st.mode == Mode::Buddy &&
                         (bio::phase() == bio::Phase::Collect || bio::phase() == bio::Phase::Reveal);
  if (oledDirty || (pulseLive && now - lastOled >= 66)) {
    lastOled = now;
    oledDirty = false;
    oledui::render(st, now);
  }
}

}  // namespace

void begin() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== SmartBadge v1.0 ===");

  Wire.begin(cfg::PIN_I2C_SDA, cfg::PIN_I2C_SCL, cfg::I2C_HZ);
  Wire.setTimeOut(20);

  store::begin();
  st.taps = store::taps();
  st.mode = (Mode)(store::mode() % MODE_COUNT);
  st.qr = store::qr() % QR_COUNT;
  st.contact = store::contact() % CARD_LINK_COUNT;

  buttons::begin();
  bio::begin();
  if (!tftui::begin()) Serial.println("TFT init FAILED");
  assets::begin();
  Serial.printf("OLED: %s\n", oledui::begin() ? "OK" : "NOT FOUND");
  st.nfcOk = nfc::begin();
  Serial.printf("NFC: %s\n", st.nfcOk ? "OK" : "NOT FOUND");

  const uint32_t now = millis();
  lastActivity = now;
  lastNfcProbe = now;
  pet::wake(now);
  if (st.mode == Mode::Buddy) bio::enter(now);
  if (st.mode == Mode::Radar) radar::enter(now);
  scheduleNfc(now, 0);  // make sure the tag matches the restored mode
  markDirty();
}

// Debug console: s = status, n = B1 click, a = B2 click, L = B1 hold, b = fake finger, c = corner test, q = dump QR codes.
void serialConsole(uint32_t now) {
  using buttons::Type;
  static const char *modeNames[] = {"CARD", "RADAR", "BUDDY", "QR"};
  while (Serial.available()) {
    const int c = Serial.read();
    switch (c) {
      case 's':
        Serial.printf("mode=%s contact=%u radar=%u/%u qr=%u bio=%u pulse=%d sleep=%d | nfc=%d pending=%d field=%d link=%s | taps=%lu\n",
                      modeNames[(uint8_t)st.mode], st.contact, radar::bleCount(), radar::wifiCount(), st.qr, (unsigned)bio::phase(),
                      bio::sensorOk(), st.sleeping, st.nfcOk, st.nfcPending, st.fieldOn,
                      cfg::LINKS[(uint8_t)linkFor(st)].label, (unsigned long)st.taps);
        break;
      case 'n': handleButton({buttons::NAV, Type::Down}, now); handleButton({buttons::NAV, Type::Up}, now);
                handleButton({buttons::NAV, Type::Click}, now); break;
      case 'a': handleButton({buttons::ACT, Type::Down}, now); handleButton({buttons::ACT, Type::Up}, now);
                handleButton({buttons::ACT, Type::Click}, now); break;
      case 'L': handleButton({buttons::NAV, Type::Down}, now); handleButton({buttons::NAV, Type::Long}, now);
                handleButton({buttons::NAV, Type::Up}, now); break;
      case 'b': bio::simulate(now); lastActivity = now; break;
      case 'q':
        for (const LinkId id : QR_TARGETS) tftui::printQr(cfg::LINKS[(uint8_t)id].payload);
        break;
      case 'c':
        st.calibrate = !st.calibrate;
        lastActivity = now;
        markDirty();
        break;
    }
  }
}

void tick() {
  const uint32_t now = millis();

  buttons::Event e;
  while (buttons::poll(e)) handleButton(e, now);
  serialConsole(now);

  pollNfc(now);
  if (st.nfcPending && (int32_t)(now - nfcDueAt) >= 0) commitNfc(now);

  if (!st.sleeping && st.mode == Mode::Radar) {
    const bool wasScanning = radar::scanning();
    if (radar::update(now) || wasScanning != radar::scanning()) markDirty();
  }
  if (!st.sleeping && st.mode == Mode::Buddy) {
    const bio::Phase before = bio::phase();
    bio::update(now);
    const bio::Phase after = bio::phase();
    if (after != before) {
      markDirty();
      if (after == bio::Phase::Idle) pet::wake(now);
      if (after == bio::Phase::Reveal) {  // a new creature: put its link into the tag
        writtenLink = -1;
        scheduleNfc(now, 0);
      }
    }
    if (after != bio::Phase::Idle && after != bio::Phase::Reveal) lastActivity = now;
    if (after == bio::Phase::Idle) pet::update(now);
  }
  if (!st.sleeping && cfg::AUTO_SLEEP_MS && now - lastActivity >= cfg::AUTO_SLEEP_MS) goSleep();
  if (st.sleeping) {
    delay(5);
    return;
  }

  render(now);
  delay(1);
}

}  // namespace app
