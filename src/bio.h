#pragma once
// Mode 3 "BIO CREATURE": finger on the pulse sensor -> collect a "bio seed"
// (BPM, rhythm variability, hash of the raw signal) -> slot machine -> creature.
#include "lcd.h"
#include "theme.h"

namespace bio {

enum class Phase : uint8_t { Idle, Collect, Failed, Spin, Reveal };

constexpr int WAVE_N = 128;

struct Seed {
  uint16_t bpm = 0;
  uint16_t rmssd = 0;  // beat-to-beat variability, ms
  uint32_t hash = 0;
};

void begin();
void enter(uint32_t now);     // mode 3 shown: sensor on
void leave();                 // any other mode / sleep: sensor off
void update(uint32_t now);
void rescan(uint32_t now);    // B2 on a result: read again (or back to the face)
void simulate(uint32_t now);  // debug: fake finger with a synthetic pulse

Phase phase();
bool sensorOk();
const Seed &seed();
const char *creatureName();
const char *creatureUrl();  // link to the last hatched creature (the bare page before the first one)
const char *mood();
bool secret();                        // the rare pink palette
uint32_t oneIn();                     // chance of exactly this creature: 1 in N
uint8_t rarityLevel();                    // 1 COMMON .. 5 MYTHIC
void rarityText(char *out, size_t size);  // "RARE · 6.9%" (Latin-1 middle dot)
bool heartBeat(uint32_t now);  // true during the beat, in time with the measured BPM
uint8_t secondsLeft(uint32_t now);
bool extended(uint32_t now);  // beats are missing, collecting longer
void wave(int8_t *out);  // WAVE_N latest samples, -16..16, oldest first

const lcd::Palette &screenPalette();  // colours of the current screen
void draw(theme::G &g, uint32_t now);  // TFT, all phases except Idle

}  // namespace bio
