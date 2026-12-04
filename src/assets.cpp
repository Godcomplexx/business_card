#include "assets.h"

#include <LittleFS.h>

namespace assets {
namespace {

struct Entry {
  char name[28];
  Image img;
};

constexpr int MAX_ENTRIES = 64;
Entry entries[MAX_ENTRIES];
int entryCount = 0;
const Image EMPTY;

bool load(File &f) {
  char magic[4];
  uint16_t wh[2];
  if (f.read((uint8_t *)magic, 4) != 4 || memcmp(magic, "R565", 4) != 0) return false;
  if (f.read((uint8_t *)wh, 4) != 4) return false;
  const size_t bytes = (size_t)wh[0] * wh[1] * 2;
  auto *buf = (uint8_t *)ps_malloc(bytes);
  if (!buf) return false;
  if (f.read(buf, bytes) != bytes) {
    free(buf);
    return false;
  }
  Entry &e = entries[entryCount++];
  const char *base = f.name();
  const char *slash = strrchr(base, '/');
  if (slash) base = slash + 1;
  strlcpy(e.name, base, sizeof(e.name));
  char *dot = strrchr(e.name, '.');
  if (dot) *dot = 0;
  e.img.w = wh[0];
  e.img.h = wh[1];
  e.img.px = (const lgfx::rgb565_t *)buf;
  return true;
}

}  // namespace

void begin() {
  if (!LittleFS.begin(false)) {
    Serial.println("assets: no LittleFS (run: pio run -t uploadfs)");
    return;
  }
  const uint32_t t0 = millis();
  File root = LittleFS.open("/");
  for (File f = root.openNextFile(); f && entryCount < MAX_ENTRIES; f = root.openNextFile()) {
    if (!f.isDirectory() && strstr(f.name(), ".565") && !load(f)) Serial.printf("assets: bad file %s\n", f.name());
  }
  Serial.printf("assets: %d images loaded in %lu ms\n", entryCount, (unsigned long)(millis() - t0));
}

const Image &get(const char *name) {
  for (int i = 0; i < entryCount; ++i)
    if (strcmp(entries[i].name, name) == 0) return entries[i].img;
  return EMPTY;
}

const Image &indexed(const char *prefix, uint8_t i) {
  char name[28];
  snprintf(name, sizeof(name), "%s%u", prefix, i);
  return get(name);
}

uint8_t count(const char *prefix) {
  uint8_t n = 0;
  while (indexed(prefix, n)) ++n;
  return n;
}

void draw(theme::G &g, const Image &img, int x, int y) {
  if (img) g.pushImage(x, y, img.w, img.h, img.px);
}

// Pushes only the runs of non-KEY pixels, row by row. (Doing it by hand avoids
// LovyanGFX's colour-format rules for the transparent argument.)
void drawKeyed(theme::G &g, const Image &img, int x, int y) {
  if (!img) return;
  const auto *raw = reinterpret_cast<const uint16_t *>(img.px);
  for (int row = 0; row < img.h; ++row) {
    const uint16_t *line = raw + row * img.w;
    int col = 0;
    while (col < img.w) {
      while (col < img.w && line[col] == KEY) ++col;
      const int start = col;
      while (col < img.w && line[col] != KEY) ++col;
      if (col > start) g.pushImage(x + start, y + row, col - start, 1, img.px + row * img.w + start);
    }
  }
}

}  // namespace assets
