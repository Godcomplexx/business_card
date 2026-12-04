#include "radar.h"

#include <NimBLEDevice.h>
#include <WiFi.h>

#include <algorithm>

#include "config.h"

namespace radar {
namespace {

enum class Step : uint8_t { Off, Wifi, Ble };

// Everything heard lately. Signals are averaged over scans and forgotten only after a while,
// so a device that misses one scan does not blink off the screen.
struct Device {
  uint32_t key = 0;
  float rssi = 0;
  uint32_t seen = 0;
  bool wifi = false;
  bool near = false;  // counted and drawn
  bool used = false;
};
constexpr int TABLE = 160;
Device table[TABLE];

Step step = Step::Off;
uint32_t stepAt = 0;
bool published = false;
volatile bool bleDone = false;

Blip shown[MAX_BLIPS];
int shownCount = 0;
uint16_t bleTotal = 0, wifiTotal = 0;
int strongest = -127;
uint16_t farAway = 0;  // heard, but too weak to count

uint32_t hashOf(const uint8_t *bytes, size_t len) {  // FNV-1a
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < len; ++i) h = (h ^ bytes[i]) * 16777619u;
  return h;
}

void heard(uint32_t key, bool wifi, int rssi, uint32_t now) {
  Device *slot = nullptr, *oldest = &table[0];
  for (auto &d : table) {
    if (d.used && d.key == key && d.wifi == wifi) {
      // two readings in the same scan (one router, several networks): keep the stronger one
      if (now == d.seen) d.rssi = max(d.rssi, (float)rssi);
      else d.rssi += (rssi - d.rssi) * cfg::RADAR_SMOOTHING;
      d.seen = now;
      return;
    }
    if (!d.used && !slot) slot = &d;
    if (d.seen < oldest->seen) oldest = &d;
  }
  if (!slot) slot = oldest;
  *slot = Device();
  slot->key = key;
  slot->wifi = wifi;
  slot->rssi = rssi;
  slot->seen = now;
  slot->used = true;
}

void publish(uint32_t now) {
  static Blip all[TABLE];
  int n = 0;
  bleTotal = wifiTotal = farAway = 0;
  strongest = -127;
  for (auto &d : table) {
    if (!d.used) continue;
    if (now - d.seen > (d.wifi ? cfg::RADAR_WIFI_FORGET_MS : cfg::RADAR_BLE_FORGET_MS)) {
      d.used = false;
      continue;
    }
    // a few dB of hysteresis so that a signal on the edge does not flicker
    const int limit = d.wifi ? cfg::RADAR_WIFI_MIN_DBM : cfg::RADAR_BLE_MIN_DBM;
    d.near = d.rssi >= limit - (d.near ? 3 : 0);
    if (!d.near) {
      ++farAway;
      continue;
    }
    d.wifi ? ++wifiTotal : ++bleTotal;
    strongest = max(strongest, (int)lroundf(d.rssi));
    all[n++] = {(uint16_t)(d.key % 360), (int8_t)constrain((int)lroundf(d.rssi), -127, 0), d.wifi};
  }
  std::sort(all, all + n, [](const Blip &a, const Blip &b) { return a.rssi > b.rssi; });
  shownCount = min(n, MAX_BLIPS);
  std::copy(all, all + shownCount, shown);
}

void onBleDone(NimBLEScanResults) { bleDone = true; }

void startWifi(uint32_t now) {
  WiFi.scanDelete();
  WiFi.scanNetworks(true /*async*/, true /*hidden*/, false /*active*/, cfg::RADAR_WIFI_MS_PER_CHANNEL);
  step = Step::Wifi;
  stepAt = now;
}

void startBle(uint32_t now) {
  bleDone = false;
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->clearResults();
  scan->setActiveScan(false);  // listen only
  scan->setInterval(100);
  scan->setWindow(99);  // listen practically all the time
  scan->start(cfg::RADAR_BLE_SECONDS, onBleDone, false);
  step = Step::Ble;
  stepAt = now;
}

void forget() {
  for (auto &d : table) d = Device();
  published = false;
  shownCount = 0;
  bleTotal = wifiTotal = farAway = 0;
  strongest = -127;
}

}  // namespace

void enter(uint32_t now) {
  if (step != Step::Off) return;
  forget();
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  NimBLEDevice::init("");
  startWifi(now);
}

void leave() {
  if (step == Step::Off) return;
  NimBLEDevice::getScan()->stop();
  NimBLEDevice::deinit(true);
  WiFi.scanDelete();
  WiFi.mode(WIFI_OFF);
  step = Step::Off;
}

void rescan(uint32_t now) {
  if (step == Step::Off) return;
  forget();  // start counting from scratch; the scan cycle keeps running
}

// Wi-Fi and Bluetooth share one radio, so they take turns, round and round.
bool update(uint32_t now) {
  switch (step) {
    case Step::Wifi: {
      const int n = WiFi.scanComplete();
      if (n == WIFI_SCAN_RUNNING && now - stepAt < 10000) return false;
      for (int i = 0; i < n; ++i) {
        uint8_t id[6];
        memcpy(id, WiFi.BSSID(i), 6);
        id[0] &= ~0x02;  // virtual networks of one router differ in this bit and the last digit
        id[5] &= 0xF0;
        heard(hashOf(id, 6), true, WiFi.RSSI(i), now);
      }
      WiFi.scanDelete();
      if (published) publish(now);
      startBle(now);
      return published;
    }
    case Step::Ble: {
      if (!bleDone && now - stepAt < (cfg::RADAR_BLE_SECONDS + 3) * 1000) return false;
      NimBLEScan *scan = NimBLEDevice::getScan();
      NimBLEScanResults found = scan->getResults();
      for (int i = 0; i < found.getCount(); ++i) {
        NimBLEAdvertisedDevice d = found.getDevice(i);
        const NimBLEAddress address = d.getAddress();
        heard(hashOf(address.getNative(), 6), false, d.getRSSI(), now);
      }
      scan->clearResults();
      published = true;
      publish(now);
      Serial.printf("RADAR: ble=%u wifi=%u nearest=%d dBm (+%u too weak)\n", bleTotal, wifiTotal, strongest, farAway);
      startWifi(now);
      return true;
    }
    default: return false;
  }
}

bool scanning() { return step != Step::Off && !published; }
bool hasResults() { return published; }
uint16_t bleCount() { return bleTotal; }
uint16_t wifiCount() { return wifiTotal; }
int nearest() { return strongest; }
const Blip *blips(int &count) {
  count = shownCount;
  return shown;
}

}  // namespace radar
