#include "pet.h"

#include "config.h"
#include "lcd.h"

// Dot-matrix LCD face: the whole TFT is a green LCD with a ghost dot grid,
// expressions are 19x13 ASCII bitmaps ('#' = lit dot). Edit them freely.
namespace pet {
namespace {

using namespace theme;

constexpr int FACE_W = 19, FACE_H = 13;
constexpr int FACE_COL = (lcd::COLS - FACE_W) / 2;  // 0: the face spans the full width
constexpr int FACE_ROW = 11;
constexpr const lcd::Palette &LCD = lcd::GREEN;

typedef const char *Face[FACE_H];

// clang-format off
const Face HAPPY = {
  "...................",
  "...................",
  "....##.......##....",
  "....##.......##....",
  "....##.......##....",
  "...................",
  "...................",
  "...................",
  "...#...........#...",
  "....#.........#....",
  ".....#########.....",
  "...................",
  "..................."};
const Face BLINK = {
  "...................",
  "...................",
  "...................",
  "...................",
  "...####.....####...",
  "...................",
  "...................",
  "...................",
  "...#...........#...",
  "....#.........#....",
  ".....#########.....",
  "...................",
  "..................."};
const Face LOOK_LEFT = {
  "...................",
  "...................",
  "..##.......##......",
  "..##.......##......",
  "..##.......##......",
  "...................",
  "...................",
  "...................",
  "...#...........#...",
  "....#.........#....",
  ".....#########.....",
  "...................",
  "..................."};
const Face LOOK_RIGHT = {
  "...................",
  "...................",
  "......##.......##..",
  "......##.......##..",
  "......##.......##..",
  "...................",
  "...................",
  "...................",
  "...#...........#...",
  "....#.........#....",
  ".....#########.....",
  "...................",
  "..................."};
const Face WINK = {
  "...................",
  "...................",
  "....##.............",
  "....##.......#.....",
  "....##......#.#....",
  "...........#...#...",
  "...................",
  "...................",
  "...#...........#...",
  "....#.........#....",
  ".....#########.....",
  "...................",
  "..................."};
const Face LOVE = {
  "...................",
  "...................",
  "...##.##...##.##...",
  "..#######.#######..",
  "...#####...#####...",
  "....###.....###....",
  ".....#.......#.....",
  "...................",
  "...#...........#...",
  "....#.........#....",
  ".....#########.....",
  "...................",
  "..................."};
const Face LAUGH = {
  "...................",
  "...................",
  "...................",
  ".....#.......#.....",
  "....#.#.....#.#....",
  "...#...#...#...#...",
  "...................",
  "...................",
  "...#############...",
  "....#.........#....",
  ".....#.......#.....",
  "......#######......",
  "..................."};
const Face WOW = {
  "...................",
  "...................",
  "...###.......###...",
  "...###.......###...",
  "...###.......###...",
  "...................",
  "...................",
  "........###........",
  ".......#...#.......",
  ".......#...#.......",
  "........###........",
  "...................",
  "..................."};
const Face QUESTION = {
  "...................",
  ".......#####.......",
  "......#.....#......",
  "............#......",
  "...........#.......",
  "..........#........",
  ".........#.........",
  ".........#.........",
  "...................",
  "...................",
  ".........#.........",
  "...................",
  "..................."};
const Face SLEEPY = {
  "...................",
  "...................",
  "...................",
  "...................",
  "...####.....####...",
  "...................",
  "...................",
  "...................",
  "...................",
  ".......#####.......",
  "...................",
  "...................",
  "..................."};
// clang-format on

constexpr int Z_SIZE = 4;
const char *const ZZZ[Z_SIZE] = {"####", "..#.", ".#..", "####"};  // little "z" above the face (top-right)

enum class Mood : uint8_t { Happy, Wink, Love, Laugh, Wow, Question, Sleepy };

constexpr uint32_t REACTION_MS = 2500;

Mood mood = Mood::Happy;
uint32_t reactionUntil = 0;
uint32_t lastAttention = 0;
uint32_t nextBlinkAt = 0, blinkUntil = 0;
uint32_t nextIdleAt = 0;   // next idle "look around" / "?" moment
uint32_t idleStart = 0;
uint8_t idleKind = 0;      // 0 none, 1 look left->right, 2 question
uint8_t pokeIndex = 0;

void react(uint32_t now, Mood m) {
  mood = m;
  reactionUntil = now + REACTION_MS;
  lastAttention = now;
  idleKind = 0;
}

void drawFace(G &g, const Face &face) {
  for (int r = 0; r < FACE_H; ++r)
    for (int c = 0; c < FACE_W; ++c)
      if (face[r][c] == '#') lcd::dot(g, FACE_COL + c, FACE_ROW + r, LCD.ink);
}

const Face &currentFace(uint32_t now) {
  switch (mood) {
    case Mood::Wink: return WINK;
    case Mood::Love: return LOVE;
    case Mood::Laugh: return LAUGH;
    case Mood::Wow: return WOW;
    case Mood::Question: return QUESTION;
    case Mood::Sleepy: return SLEEPY;
    default: break;
  }
  if (idleKind == 1) {  // look left, then right, then back
    const uint32_t t = now - idleStart;
    if (t < 700) return LOOK_LEFT;
    if (t < 1400) return LOOK_RIGHT;
  }
  if (idleKind == 2 && now - idleStart < 1500) return QUESTION;
  if (now < blinkUntil) return BLINK;
  return HAPPY;
}

}  // namespace

void wake(uint32_t now) {
  mood = Mood::Happy;
  reactionUntil = 0;
  idleKind = 0;
  lastAttention = now;
  nextBlinkAt = now + 1500;
  nextIdleAt = now + 6000;
}

void poke(uint32_t now) {
  static const Mood cycle[] = {Mood::Wink, Mood::Love, Mood::Laugh, Mood::Wow, Mood::Question};
  react(now, cycle[pokeIndex]);
  pokeIndex = (pokeIndex + 1) % (sizeof(cycle) / sizeof(cycle[0]));
}

void onTap(uint32_t now) { react(now, Mood::Wink); }

void update(uint32_t now) {
  if (reactionUntil && (int32_t)(now - reactionUntil) >= 0) reactionUntil = 0;
  if (!reactionUntil) mood = now - lastAttention >= cfg::PET_SLEEPY_MS ? Mood::Sleepy : Mood::Happy;

  if (mood == Mood::Happy) {
    if ((int32_t)(now - nextBlinkAt) >= 0) {
      blinkUntil = now + 140;
      nextBlinkAt = now + random(2000, 5000);
    }
    if (idleKind && now - idleStart > 1600) idleKind = 0;
    if (!idleKind && (int32_t)(now - nextIdleAt) >= 0) {
      idleKind = random(0, 4) == 0 ? 2 : 1;  // mostly look around, sometimes "?"
      idleStart = now;
      nextIdleAt = now + random(6000, 11000);
    }
  }
}

void draw(G &g, uint32_t now) {
  lcd::clear(g, LCD);
  drawFace(g, currentFace(now));
  if (mood == Mood::Sleepy && (now / 700) % 2) {
    for (int r = 0; r < Z_SIZE; ++r)
      for (int c = 0; c < Z_SIZE; ++c)
        if (ZZZ[r][c] == '#') lcd::dot(g, FACE_COL + 14 + c, FACE_ROW - 5 + r, LCD.ink);
  }
}

}  // namespace pet
