#include "bio.h"

#include <algorithm>

#include "bio_sensor.h"
#include "config.h"
#include "lcd.h"

namespace bio {
namespace {

using namespace theme;

// ---------- Creature parts: 15 columns, '#' = lit dot. Add your own variants! ----------
constexpr int PW = 15;
constexpr int TOP_H = 3, BODY_H = 10, EYE_H = 3, MOUTH_H = 2, LEG_H = 3;
constexpr int PART_COL = (lcd::COLS - PW) / 2;
constexpr int TOP_ROW = 6, BODY_ROW = TOP_ROW + TOP_H, LEG_ROW = BODY_ROW + BODY_H;
constexpr int EYES_ROW = 2, MOUTH_ROW = 5;  // inside the body
constexpr int BLINK_EYES = 2;               // the ^ ^ eyes

// clang-format off
const char *const TOPS[][TOP_H] = {
  {"...#.......#...", "....#.....#....", ".....#...#....."},
  {"...#.......#...", "...##.....##...", "...###...###..."},
  {".......###.....", ".......##......", ".......#......."},
  {"..#.........#..", "..##.......##..", "...##.....##..."},
  {".....#.#.#.....", ".....#####.....", ".....#####....."},
  {"...............", "...##.....##...", "..####...####.."},
  {"...#...........", "...##.....####.", "...###...###..."},
  {".........###...", "........##.....", ".......#......."},
  {"...........##..", "....#......#...", "...###....#...."},
};
const char *const BODIES[][BODY_H] = {
  {"....#######....", "...#.......#...", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "...#.......#...", "....#######...."},
  {"..###########..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..###########.."},
  {"......###......", "....##...##....", "...#.......#...", "..#.........#..", ".#...........#.", ".#...........#.", ".#...........#.", ".#...........#.", "..#.........#..", "...#########..."},
  {"...###...###...", "..#...###...#..", ".#...........#.", ".#...........#.", ".#...........#.", "..#.........#..", "..#.........#..", "..#.........#..", "...#.......#...", "....#######...."},
  {".....#####.....", "...##.....##...", "..#.........#..", "..#.........#..", ".#...........#.", ".#...........#.", ".#...........#.", ".#...........#.", ".#...........#.", ".#############."},
  {"...............", "....#######....", "..##.......##..", ".#...........#.", ".#...........#.", ".#...........#.", ".#...........#.", ".#...........#.", ".#...........#.", "..###########.."},
  {"....#######....", "...#.......#...", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#.#", "..#.........#.#", "..#.........##.", "...#.......#...", "....#######...."},
  {"........##.....", "....####..#....", "...#.......#...", "...#........#..", "..#.........#..", "..#.........#..", "..#.........#..", "..#.........#..", "...#.......#...", "....#######...."},
  {".....#####.....", "....#.....#....", "...#.......#...", "...#.......#...", "...#.......#...", "...#.......#...", "...#.......#...", "...#.......#...", "....#.....#....", ".....#####....."},
};
const char *const EYES[][EYE_H] = {
  {"....##...##....", "....##...##....", "..............."},
  {"...............", "....###.###....", "..............."},
  {".....#...#.....", "....#.#.#.#....", "..............."},
  {".....##..##....", "....###.###....", "....###.###...."},
  {"......###......", "......#.#......", "......###......"},
  {"....#.#.#.#....", ".....#...#.....", "....#.#.#.#...."},
  {".....#...##....", "....#.#..##....", "..............."},
  {"....#######....", "....#..#..#....", "....#######...."},
  {"....###........", "....#.#...#....", "....###........"},
};
const char *const MOUTHS[][MOUTH_H] = {
  {".....#...#.....", "......###......"},
  {".....#####.....", "......###......"},
  {".....#####.....", "......#.#......"},
  {".......#.......", "..............."},
  {".....#.#.#.....", "......#.#......"},
  {".....#####.....", "........##....."},
  {"...###.#.###...", "......#.#......"},
  {"....#...#...#..", ".....#.#.#.#..."},
};
const char *const LEGS[][LEG_H] = {
  {".....#...#.....", ".....#...#.....", "....##...##...."},
  {"...#..#.#..#...", "..#...#.#...#..", ".#....#.#....#."},
  {".....##.##.....", "....###.###....", "..............."},
  {"......###......", ".......#.......", ".....#####....."},
  {"...#.#...#.#...", "...#.#...#.#...", "..##.##.##.##.."},
  {".....#....#....", ".....#....##...", "....##........."},
  {".....#...#.....", ".....#...#..#..", "....##...###..."},
};

// Skin by rhythm: STEADY = outline with cheeks and belly, FLOWY = filled body
// (face cut out of it), WILD = outline with scattered speckles. {row, col} in the body.
constexpr int8_t CHEEKS[][2] = {{5, 3}, {5, 4}, {5, 10}, {5, 11}};
constexpr int8_t BELLY[][2] = {{7, 6}, {7, 7}, {7, 8}, {8, 6}, {8, 7}, {8, 8}};
constexpr int8_t SPECKLES[][2] = {{5, 3}, {5, 4}, {6, 3}, {6, 4}, {5, 11},  // big cheek, small cheek
                                  {1, 9}, {7, 6}, {8, 4}, {7, 10}, {8, 8}, {8, 9}, {6, 11}};
// clang-format on

template <class T, size_t N>
constexpr uint8_t count(const T (&)[N]) { return N; }

// ---------- Rarity ----------
// Chance of every part in tenths of a percent (each row adds up to 1000), same order as the art.
// Skin and colour depend on the measured pulse: their numbers are estimates, only used for "1 IN N".
constexpr uint16_t TOP_W[] = {150, 150, 150, 100, 50, 150, 100, 50, 100};    // rare: crown, leaf
constexpr uint16_t BODY_W[] = {150, 150, 150, 100, 150, 100, 50, 50, 100};   // rare: tail, leaning drop
constexpr uint16_t EYE_W[] = {150, 150, 150, 150, 50, 125, 125, 50, 50};     // rare: cyclops, visor, O o
constexpr uint16_t MOUTH_W[] = {150, 150, 75, 150, 125, 150, 125, 75};       // rare: fangs, zigzag
constexpr uint16_t LEG_W[] = {200, 75, 200, 75, 200, 125, 125};              // rare: tentacles, pot
constexpr uint16_t SKIN_W[] = {500, 350, 150};                               // STEADY, FLOWY, WILD
constexpr uint16_t COLOUR_W[] = {150, 550, 220, 80};                         // CALM, COZY, LIVELY, FIERY
constexpr float PINK_CHANCE = 0.02f;                                         // the secret palette
constexpr uint16_t PINK_BPM = 120;  // ...from this pulse on, or by luck of the hash (1 in 64)

template <size_t N>
constexpr uint32_t total(const uint16_t (&w)[N], size_t i = 0) { return i == N ? 0 : w[i] + total(w, i + 1); }
static_assert(total(TOP_W) == 1000 && total(BODY_W) == 1000 && total(EYE_W) == 1000 && total(MOUTH_W) == 1000 &&
                  total(LEG_W) == 1000 && total(SKIN_W) == 1000 && total(COLOUR_W) == 1000,
              "rarity weights must add up to 1000");
static_assert(count(TOP_W) == count(TOPS) && count(BODY_W) == count(BODIES) && count(EYE_W) == count(EYES) &&
                  count(MOUTH_W) == count(MOUTHS) && count(LEG_W) == count(LEGS),
              "every part needs a rarity weight");

struct Creature {
  uint8_t top, body, eyes, mouth, legs, spots;
  bool pink;       // secret palette
  uint32_t oneIn;  // chance of exactly this creature
  char name[12];
};

// ---------- State ----------
Phase ph = Phase::Idle;
uint32_t phaseAt = 0;
bool active = false;
bool needLift = false;  // a finger must leave the sensor before a new run
bool simulating = false;
uint32_t simStart = 0, simSamples = 0;

Seed sd;
Creature cr;
char url[160] = "";  // web card of the last hatched creature

// signal processing
float dc = 0, smooth = 0, envelope = 0, prev = 0;
bool rising = false;
uint32_t sampleNo = 0, lastBeatSample = 0;
uint16_t ibi[24];
uint8_t ibiCount = 0;
uint32_t hashAcc = 2166136261u;
uint8_t fingerCount = 0, noFingerCount = 0;
bool finger = false;
uint32_t beatAt = 0;
uint32_t lastIr = 0;

int8_t waveBuf[WAVE_N];
int waveHead = 0;

void setPhase(Phase p, uint32_t now) {
  ph = p;
  phaseAt = now;
}

void resetSignal(uint32_t first) {
  dc = first;
  smooth = envelope = prev = 0;
  rising = false;
  sampleNo = lastBeatSample = 0;
  ibiCount = 0;
  hashAcc = 2166136261u;
  memset(waveBuf, 0, sizeof(waveBuf));
  waveHead = 0;
}

// One IR sample at 100 Hz: remove DC, smooth, find beats, keep a scaled copy for the OLED.
void process(uint32_t ir, uint32_t now) {
  ++sampleNo;
  for (int shift = 0; shift < 24; shift += 8) hashAcc = (hashAcc ^ ((ir >> shift) & 0xFF)) * 16777619u;
  dc += (ir - dc) * 0.04f;
  const float ac = -(ir - dc);  // blood absorbs IR: invert so a beat points up
  smooth += (ac - smooth) * 0.25f;
  const bool settled = sampleNo > cfg::PULSE_SETTLE_MS * sensor::SAMPLE_HZ / 1000;
  // The envelope only starts after settling, so the touch-down step does not hide the beats.
  envelope = settled ? max(envelope * 0.992f, fabsf(smooth)) : fabsf(smooth);

  if (smooth > prev) {
    rising = true;
  } else if (rising && settled) {  // local maximum at `prev`
    rising = false;
    const uint32_t gap = sampleNo - lastBeatSample;
    if (prev > envelope * 0.45f && prev > cfg::PULSE_MIN_AMPLITUDE && gap >= 33) {
      const uint32_t ms = gap * 1000 / sensor::SAMPLE_HZ;
      if (lastBeatSample && ms <= 1500 && ibiCount < 24) ibi[ibiCount++] = ms;
      lastBeatSample = sampleNo;
      beatAt = now;
    }
  }
  prev = smooth;

  if (sampleNo % 3 == 0) {  // 128 columns = ~3.8 s of signal
    const float scale = envelope > 1 ? 15.0f / envelope : 0;
    waveBuf[waveHead] = sampleNo > 40 ? (int8_t)constrain(smooth * scale, -16.0f, 16.0f) : 0;
    waveHead = (waveHead + 1) % WAVE_N;
  }
}

bool computeSeed() {
  if (ibiCount < cfg::PULSE_MIN_INTERVALS) return false;
  uint16_t sorted[24];
  memcpy(sorted, ibi, ibiCount * sizeof(uint16_t));
  std::sort(sorted, sorted + ibiCount);
  const int median = sorted[ibiCount / 2];
  float sum = 0;
  int pairs = 0;
  for (int i = 1; i < ibiCount; ++i) {
    // skip intervals far from the median: a missed or doubled beat, not real variability
    if (abs(ibi[i] - median) > median / 3 || abs(ibi[i - 1] - median) > median / 3) continue;
    const float d = (float)ibi[i] - ibi[i - 1];
    sum += d * d;
    ++pairs;
  }
  sd.bpm = (60000 + median / 2) / median;
  sd.rmssd = pairs ? (uint16_t)sqrtf(sum / pairs) : 0;
  sd.hash = hashAcc;
  return true;
}

// Why a reading failed: printed on the serial port to help tuning.
void logFail(const char *why, uint32_t now) {
  Serial.printf("BIO: fail, %s after %lu ms: intervals=%u amplitude=%.0f ir=%lu\n", why,
                (unsigned long)(now - phaseAt), ibiCount, envelope, (unsigned long)lastIr);
}

// Share of hatches that are this rare or rarer. Computed from the weights above over all
// part/skin/colour combinations ({1 in N, TOP %}); recompute if the weights change.
float topPercent(uint32_t oneIn) {
  static const float T[][2] = {
      {36648, 100},    {50000, 96.16f},   {65000, 90.14f},     {80000, 85.05f},    {100000, 79.65f},
      {130000, 72.59f}, {170000, 61.73f}, {220000, 52.3f},     {300000, 42.87f},   {400000, 33.75f},
      {550000, 24.67f}, {750000, 18.22f}, {1000000, 13.15f},   {1400000, 8.654f},  {2000000, 5.453f},
      {3000000, 3.076f}, {4500000, 1.628f}, {7000000, 0.7988f}, {10000000, 0.4246f}, {15000000, 0.1913f},
      {25000000, 0.0659f}, {40000000, 0.0215f}, {70000000, 0.0056f}, {500000000, 0}};
  constexpr int N = sizeof(T) / sizeof(T[0]);
  if (oneIn <= T[0][0]) return T[0][1];
  for (int i = 1; i < N; ++i)
    if (oneIn <= T[i][0]) {
      const float k = logf(oneIn / T[i - 1][0]) / logf(T[i][0] / T[i - 1][0]);
      return T[i - 1][1] + (T[i][1] - T[i - 1][1]) * k;
    }
  return 0;
}

void findInside();  // marks the cells enclosed by the body outline

void makeCreature() {
  uint32_t x = sd.hash ^ ((uint32_t)sd.bpm << 16) ^ (sd.rmssd * 2654435761u);
  if (!x) x = 1;
  auto pick = [&x](uint16_t n) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return (uint16_t)(x % n);
  };
  auto rare = [&pick](const uint16_t *w) {  // weighted pick
    int roll = pick(1000);
    uint8_t i = 0;
    while (roll >= w[i]) roll -= w[i++];
    return i;
  };
  cr.top = rare(TOP_W);
  cr.body = rare(BODY_W);
  cr.eyes = rare(EYE_W);
  cr.mouth = rare(MOUTH_W);
  cr.legs = rare(LEG_W);
  findInside();
  cr.spots = sd.rmssd < 30 ? 0 : sd.rmssd < 70 ? 1 : 2;  // calm rhythm = smooth skin
  static const char *const A[] = {"ZO", "MI", "PU", "KRI", "LU", "NEB", "TA", "VOX", "BI", "FLU"};
  static const char *const B[] = {"RP", "BO", "KO", "ZZ", "NA", "MP", "XI", "LET"};
  static const char *const C[] = {"", "O", "Y", "A", "IX"};
  const uint8_t a = pick(10), b = pick(8), c = pick(5);
  snprintf(cr.name, sizeof(cr.name), "%s%s%s", A[a], B[b], C[c]);
  cr.pink = sd.bpm >= PINK_BPM || (sd.hash >> 7) % 64 == 0;
  const uint8_t colour = sd.bpm < 65 ? 0 : sd.bpm < 85 ? 1 : sd.bpm < 100 ? 2 : 3;
  const float p = TOP_W[cr.top] / 1000.0f * BODY_W[cr.body] / 1000.0f * EYE_W[cr.eyes] / 1000.0f *
                  MOUTH_W[cr.mouth] / 1000.0f * LEG_W[cr.legs] / 1000.0f * SKIN_W[cr.spots] / 1000.0f *
                  (cr.pink ? PINK_CHANCE : (1 - PINK_CHANCE) * COLOUR_W[colour] / 1000.0f);
  cr.oneIn = (uint32_t)(1.0f / p + 0.5f);
  // The page gets the exact parts, so it shows the very same creature.
  snprintf(url, sizeof(url), "%s?g=%u%u%u%u%u&s=%u&c=%u&b=%u&name=%s&r=%.2f", cfg::CREATURE_URL, cr.top, cr.body,
           cr.eyes, cr.mouth, cr.legs, cr.spots, cr.pink ? 4 : colour, sd.bpm, cr.name,
           max(topPercent(cr.oneIn), 0.01f));
}

const lcd::Palette &palette() {
  if (cr.pink) return lcd::PINK;
  if (sd.bpm < 65) return lcd::BLUE;
  if (sd.bpm < 85) return lcd::GREEN;
  if (sd.bpm < 100) return lcd::AMBER;
  return lcd::CORAL;
}

uint32_t beatPeriod() { return 60000 / max<uint16_t>(sd.bpm, 30); }

const char *moodName() { return sd.bpm < 65 ? "CALM" : sd.bpm < 85 ? "COZY" : sd.bpm < 100 ? "LIVELY" : "FIERY"; }
const char *rhythmName() { return cr.spots == 0 ? "STEADY" : cr.spots == 1 ? "FLOWY" : "WILD"; }

bool topDot(int k, int r, int c) { return TOPS[(cr.top + k) % count(TOPS)][r][c] == '#'; }
bool legDot(int k, int r, int c) { return LEGS[(cr.legs + k) % count(LEGS)][r][c] == '#'; }

bool blinking = false;
uint16_t inside[BODY_H];  // bit c set = cell is enclosed by the outline of the winning body

// Flood the outside from the border (4-neighbours); whatever stays dry is inside.
void findInside() {
  bool out[BODY_H + 2][PW + 2] = {};
  out[0][0] = true;
  for (bool grew = true; grew;) {
    grew = false;
    for (int r = 0; r < BODY_H + 2; ++r)
      for (int c = 0; c < PW + 2; ++c) {
        if (out[r][c]) continue;
        const bool wall = r >= 1 && r <= BODY_H && c >= 1 && c <= PW && BODIES[cr.body][r - 1][c - 1] == '#';
        if (!wall && ((r && out[r - 1][c]) || (r <= BODY_H && out[r + 1][c]) || (c && out[r][c - 1]) ||
                      (c <= PW && out[r][c + 1])))
          out[r][c] = grew = true;
      }
  }
  for (int r = 0; r < BODY_H; ++r) {
    inside[r] = 0;
    for (int c = 0; c < PW; ++c)
      if (!out[r + 1][c + 1] && BODIES[cr.body][r][c] != '#') inside[r] |= 1 << c;
  }
}

bool insideBody(int r, int c) { return inside[r] & (1 << c); }

bool featureDot(uint8_t eyes, uint8_t mouth, int r, int c) {  // eyes or mouth
  if (r >= EYES_ROW && r < EYES_ROW + EYE_H && EYES[eyes][r - EYES_ROW][c] == '#') return true;
  return r >= MOUTH_ROW && r < MOUTH_ROW + MOUTH_H && MOUTHS[mouth][r - MOUTH_ROW][c] == '#';
}

uint8_t winningEyes() { return blinking ? BLINK_EYES : cr.eyes; }

// Row `r` of the middle band for variant offset k (0 = the winning creature).
constexpr int FACE_VARIANTS = 72;  // multiple of 9 bodies, 9 eyes, 8 mouths
static_assert(FACE_VARIANTS % count(BODIES) == 0 && FACE_VARIANTS % count(EYES) == 0 &&
                  FACE_VARIANTS % count(MOUTHS) == 0,
              "FACE_VARIANTS must be a multiple of every face part count");
bool filled = false;  // FLOWY skin, once the body reel has stopped
bool faceDot(int k, int r, int c) {
  if (BODIES[(cr.body + k) % count(BODIES)][r][c] == '#') return true;
  const uint8_t eyes = k == 0 ? winningEyes() : (cr.eyes + k) % count(EYES);
  const bool feature = featureDot(eyes, (cr.mouth + k) % count(MOUTHS), r, c);
  if (k == 0 && filled && insideBody(r, c)) return !feature;  // face cut out of the filled body
  return feature;
}

template <size_t N>
void pattern(G &g, const int8_t (&dots)[N][2], int bodyRow, uint16_t c) {
  for (const auto &d : dots)
    if (insideBody(d[0], d[1]) && !featureDot(winningEyes(), cr.mouth, d[0], d[1]))
      lcd::dot(g, PART_COL + d[1], bodyRow + d[0], c);
}

// Ears and antennae over a sloping or dented head: grow their roots down to the outline.
void seatTop(G &g, int bodyRow, int gap, uint16_t ink) {
  for (int c = 0; c < PW; ++c) {
    if (TOPS[cr.top][TOP_H - 1][c] != '#') continue;
    int r = gap;
    while (r < BODY_H && BODIES[cr.body][r][c] != '#') ++r;
    if (r == BODY_H || r - gap > 4) continue;
    for (int y = gap; y < r; ++y) lcd::dot(g, PART_COL + c, bodyRow + y, ink);
  }
}

// Empty rows above this body: the top part moves down to sit on it.
int headGap() {
  int r = 0;
  while (r < BODY_H && !strchr(BODIES[cr.body][r], '#')) ++r;
  return r;
}

// One slot reel: a vertical strip of variants that decelerates and stops on variant 0.
void reel(G &g, int row, int h, int variants, uint32_t t, uint32_t stopAt, uint16_t ink,
          bool (*dotAt)(int, int, int)) {
  const float left = t < stopAt ? (stopAt - t) / 1000.0f : 0;
  const int strip = variants * h;
  const int offset = (int)(left * left * 14.0f + left * 6.0f) % strip;
  for (int y = 0; y < h; ++y) {
    const int src = (y - offset + strip) % strip;
    for (int c = 0; c < PW; ++c)
      if (dotAt(src / h, src % h, c)) lcd::dot(g, PART_COL + c, row + y, ink);
  }
}

// `breath` = 1 on the exhale: head and body sink by one dot, the feet stay put.
void drawCreature(G &g, uint32_t t, bool spinning, int breath, const lcd::Palette &p) {
  const bool bodyStopped = !spinning || t >= cfg::SPIN_STOP_2_MS;
  const bool topStopped = !spinning || t >= cfg::SPIN_STOP_1_MS;
  filled = bodyStopped && cr.spots == 1;
  reel(g, LEG_ROW, LEG_H, count(LEGS), t, spinning ? cfg::SPIN_STOP_3_MS : 0, p.ink, legDot);
  reel(g, BODY_ROW + breath, BODY_H, FACE_VARIANTS, t, spinning ? cfg::SPIN_STOP_2_MS : 0, p.ink, faceDot);
  const bool seated = topStopped && bodyStopped;
  const int gap = seated ? headGap() : 0;
  reel(g, TOP_ROW + breath + gap, TOP_H, count(TOPS), t, spinning ? cfg::SPIN_STOP_1_MS : 0, p.ink, topDot);
  if (seated) seatTop(g, BODY_ROW + breath, gap, p.ink);
  if (bodyStopped) {
    if (cr.spots == 0) pattern(g, BELLY, BODY_ROW + breath, p.mid);
    if (cr.spots <= 1) pattern(g, CHEEKS, BODY_ROW + breath, p.mid);
    if (cr.spots == 2) pattern(g, SPECKLES, BODY_ROW + breath, p.mid);
  }
}

void drawHeart(G &g, int col, int row, bool big, uint16_t c) {
  static const char *const SMALL[7] = {".........", "..#...#..", ".###.###.", ".#######.", "..#####..", "...###...", "....#...."};
  static const char *const BIG[7] = {".##...##.", "####.####", "#########", "#########", ".#######.", "..#####..", "....#...."};
  const char *const *bmp = big ? BIG : SMALL;
  for (int r = 0; r < 7; ++r)
    for (int x = 0; x < 9; ++x)
      if (bmp[r][x] == '#') lcd::dot(g, col + x, row + r, c);
}

}  // namespace

void begin() {
  if (sensor::begin()) {
    Serial.println("PULSE: MAX30102 OK");
  } else {
    Serial.printf("PULSE: not found (part id 0x%02X, expected 0x15)\n", sensor::partId());
  }
}

void enter(uint32_t now) {
  active = true;
  needLift = false;
  finger = false;
  fingerCount = noFingerCount = 0;
  setPhase(Phase::Idle, now);
  sensor::enable(true);
}

void leave() {
  active = false;
  simulating = false;
  ph = Phase::Idle;
  sensor::enable(false);
}

void simulate(uint32_t now) {
  if (!active) return;
  simulating = true;
  simStart = now;
  simSamples = 0;
  needLift = false;
  finger = false;
}

void rescan(uint32_t now) {
  needLift = false;
  if (finger) {  // still on the sensor: start over right away
    resetSignal(lastIr);
    setPhase(Phase::Collect, now);
  } else {
    setPhase(Phase::Idle, now);
  }
}

void update(uint32_t now) {
  if (!active) return;
  uint32_t ir[32];
  int n = 0;
  if (simulating) {  // ~75 BPM synthetic pulse with a bit of jitter
    const uint32_t due = (now - simStart) * sensor::SAMPLE_HZ / 1000;
    while (simSamples < due && n < 32) {
      const float beat = fmodf(simSamples / 80.0f + 0.015f * sinf(simSamples / 170.0f), 1.0f);
      ir[n++] = 100000 - (uint32_t)(900 * expf(-sq((beat - 0.2f) / 0.08f))) + random(-25, 25);
      ++simSamples;
    }
    if (now - simStart > cfg::PULSE_SETTLE_MS + cfg::PULSE_MAX_CAPTURE_MS + 1000) simulating = finger = false;
  } else {
    n = sensor::read(ir, 32);
  }

  for (int i = 0; i < n; ++i) {
    lastIr = ir[i];
    const bool touching = ir[i] > cfg::PULSE_FINGER_IR;
    fingerCount = touching ? min(fingerCount + 1, 255) : 0;
    noFingerCount = touching ? 0 : min(noFingerCount + 1, 255);
    if (!finger && fingerCount >= 10) {
      finger = true;
      if (!needLift && ph != Phase::Collect && ph != Phase::Spin) {
        resetSignal(ir[i]);
        setPhase(Phase::Collect, now);
      }
    } else if (finger && noFingerCount >= cfg::PULSE_LIFT_SAMPLES) {
      finger = false;
      needLift = false;
      if (ph == Phase::Collect) {  // lifted too early
        logFail("finger lifted", now);
        setPhase(Phase::Failed, now);
      }
    }
    if (finger && ph == Phase::Collect) process(ir[i], now);
  }

  const uint32_t t = now - phaseAt;
  const bool enough = t >= cfg::PULSE_SETTLE_MS + cfg::PULSE_CAPTURE_MS && ibiCount >= cfg::PULSE_GOOD_INTERVALS;
  const bool timeUp = t >= cfg::PULSE_SETTLE_MS + cfg::PULSE_MAX_CAPTURE_MS;
  if (ph == Phase::Collect && (enough || timeUp)) {
    needLift = true;
    if (computeSeed()) {
      makeCreature();
      setPhase(Phase::Spin, now);
      Serial.printf("BIO: bpm=%u rmssd=%u hash=%08lX -> %s, 1 in %lu%s\n", sd.bpm, sd.rmssd, (unsigned long)sd.hash,
                    cr.name, (unsigned long)cr.oneIn, cr.pink ? " (secret pink)" : "");
      char rank[24];
      rarityText(rank, sizeof(rank));
      Serial.printf("BIO: rarity %u/5 %s\n", rarityLevel(), rank);
    } else {
      logFail("too few beats", now);
      setPhase(Phase::Failed, now);
    }
  } else if (ph == Phase::Spin && t >= cfg::SPIN_STOP_3_MS + 400) {
    setPhase(Phase::Reveal, now);
  } else if (ph == Phase::Failed && t >= cfg::BIO_FAIL_MS) {
    setPhase(Phase::Idle, now);
  } else if (ph == Phase::Reveal && t >= cfg::BIO_REVEAL_MS) {
    setPhase(Phase::Idle, now);
  }
}

Phase phase() { return ph; }
bool sensorOk() { return sensor::present(); }
const Seed &seed() { return sd; }
const char *creatureName() { return cr.name; }
const char *creatureUrl() { return url[0] ? url : cfg::CREATURE_URL; }
const char *mood() { return moodName(); }
bool secret() { return cr.pink; }
uint32_t oneIn() { return cr.oneIn; }
uint8_t rarityLevel() {  // 1 COMMON .. 5 MYTHIC
  const float top = topPercent(cr.oneIn);
  return top >= 28 ? 1 : top >= 8 ? 2 : top >= 1.5f ? 3 : top >= 0.2f ? 4 : 5;
}

void rarityText(char *out, size_t size) {  // "RARE · 6.9%": this rare or rarer is 6.9% of all creatures
  static const char *const WORDS[] = {"COMMON", "UNUSUAL", "RARE", "EPIC", "MYTHIC"};
  const float top = max(topPercent(cr.oneIn), 0.01f);
  const int decimals = top >= 10 ? 0 : top >= 1 ? 1 : 2;
  snprintf(out, size, "%s \xb7 %.*f%%", WORDS[rarityLevel() - 1], decimals, top);
}
bool heartBeat(uint32_t now) { return (now - phaseAt) % beatPeriod() < 180; }

bool extended(uint32_t now) { return now - phaseAt >= cfg::PULSE_SETTLE_MS + cfg::PULSE_CAPTURE_MS; }

uint8_t secondsLeft(uint32_t now) {  // to the short time first, then to the long one
  const uint32_t total = cfg::PULSE_SETTLE_MS + (extended(now) ? cfg::PULSE_MAX_CAPTURE_MS : cfg::PULSE_CAPTURE_MS);
  const uint32_t t = now - phaseAt;
  return t >= total ? 0 : (total - t + 999) / 1000;
}

void wave(int8_t *out) {
  for (int i = 0; i < WAVE_N; ++i) out[i] = waveBuf[(waveHead + i) % WAVE_N];
}

const lcd::Palette &screenPalette() { return ph == Phase::Spin || ph == Phase::Reveal ? palette() : lcd::GREEN; }

void draw(G &g, uint32_t now) {
  const uint32_t t = now - phaseAt;
  char buf[24];
  switch (ph) {
    case Phase::Collect: {
      lcd::clear(g, lcd::GREEN);
      lcd::label(g, "BIO SEED", 40, 2, lcd::GREEN);
      drawHeart(g, (lcd::COLS - 9) / 2, 10, now - beatAt < 180, lcd::GREEN.ink);  // jumps on every beat
      const uint32_t total = cfg::PULSE_SETTLE_MS + cfg::PULSE_CAPTURE_MS;
      const int filled = min<uint32_t>(15, t * 15 / total + 1);
      for (int i = 0; i < filled; ++i) {
        lcd::dot(g, 2 + i, 21, lcd::GREEN.ink);
        lcd::dot(g, 2 + i, 22, lcd::GREEN.ink);
      }
      lcd::label(g, extended(now) ? "ALMOST..." : "HOLD STILL", 226, 2, lcd::GREEN);
      snprintf(buf, sizeof(buf), "%u", secondsLeft(now));
      lcd::label(g, buf, 256, 4, lcd::GREEN);
      break;
    }
    case Phase::Failed:
      lcd::clear(g, lcd::GREEN);
      lcd::label(g, "OOPS", 100, 4, lcd::GREEN);
      lcd::label(g, "PRESS", 164, 2, lcd::GREEN);
      lcd::label(g, "LIGHTER", 186, 2, lcd::GREEN);
      lcd::label(g, "AND HOLD", 220, 2, lcd::GREEN);
      lcd::label(g, "STILL", 242, 2, lcd::GREEN);
      break;
    case Phase::Spin: {
      const auto &p = palette();
      lcd::clear(g, p);
      lcd::label(g, "HATCHING", 34, 2, p);
      blinking = false;
      drawCreature(g, t, true, 0, p);
      break;
    }
    case Phase::Reveal: {
      const auto &p = palette();
      lcd::clear(g, p);
      const uint32_t period = beatPeriod(), inBeat = t % period;
      blinking = (t / period) % 5 == 4 && inBeat < 150;  // blinks every fifth beat
      drawCreature(g, t, false, inBeat >= period / 2 ? 1 : 0, p);
      lcd::label(g, cr.name, 204, fitSize(g, cr.name, HEAD, cfg::TFT_W - 12, 3), p);
      snprintf(buf, sizeof(buf), "%u BPM", sd.bpm);
      lcd::label(g, buf, 236, 2, p);
      lcd::label(g, moodName(), 262, 2, p);
      lcd::label(g, rhythmName(), 284, 2, p);
      break;
    }
    default: break;
  }
}

}  // namespace bio
