#pragma once
#include <Arduino.h>

enum class Mode : uint8_t { Card = 0, Radar, Buddy, Qr };
constexpr uint8_t MODE_COUNT = 4;

// Indexes into cfg::LINKS
enum class LinkId : uint8_t { LinkedIn = 0, Portfolio, GitHub, VCard, Easter, Telegram };
constexpr LinkId CARD_LINKS[] = {LinkId::LinkedIn, LinkId::Telegram};  // B2 on the ID card flips between them
constexpr uint8_t CARD_LINK_COUNT = sizeof(CARD_LINKS) / sizeof(CARD_LINKS[0]);
constexpr LinkId QR_TARGETS[] = {LinkId::LinkedIn, LinkId::GitHub};  // add LinkId::Portfolio back with a real link
constexpr uint8_t QR_COUNT = sizeof(QR_TARGETS) / sizeof(QR_TARGETS[0]);

// Everything the UI needs to draw a frame.
struct State {
  Mode mode = Mode::Card;
  uint8_t contact = 0;  // index into CARD_LINKS
  uint8_t qr = 0;
  bool sleeping = false;

  bool nfcOk = false;
  bool nfcPending = false;  // a link change is waiting to be written
  bool fieldOn = false;

  uint32_t taps = 0;
  bool calibrate = false;  // serial 'c': corner-radius test pattern
  bool hasTap = false;
  uint32_t tapAt = 0;

  bool tapActive(uint32_t now, uint32_t window) const { return hasTap && now - tapAt < window; }
};

LinkId linkFor(const State &s);
