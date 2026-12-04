#include "buttons.h"

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "config.h"

namespace buttons {
namespace {

struct Btn {
  uint8_t pin;
  bool raw;
  bool stable;
  bool longFired;
  uint32_t changedAt;
  uint32_t downAt;
};

Btn btns[2] = {{(uint8_t)cfg::PIN_B1}, {(uint8_t)cfg::PIN_B2}};
QueueHandle_t queue = nullptr;

void push(uint8_t button, Type type) {
  Event e{button, type};
  xQueueSend(queue, &e, 0);
}

void sample(uint32_t now) {
  for (uint8_t i = 0; i < 2; ++i) {
    Btn &b = btns[i];
    const bool reading = digitalRead(b.pin) == LOW;
    if (reading != b.raw) {
      b.raw = reading;
      b.changedAt = now;
    }
    if (b.stable != b.raw && now - b.changedAt >= cfg::DEBOUNCE_MS) {
      b.stable = b.raw;
      if (b.stable) {
        b.downAt = now;
        b.longFired = false;
        push(i, Type::Down);
      } else {
        push(i, Type::Up);
        if (!b.longFired) push(i, Type::Click);
      }
    }
    if (b.stable && !b.longFired && now - b.downAt >= cfg::LONG_PRESS_MS) {
      b.longFired = true;
      push(i, Type::Long);
    }
  }
}

void task(void *) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    sample(millis());
    vTaskDelayUntil(&last, pdMS_TO_TICKS(2));
  }
}

}  // namespace

void begin() {
  const uint32_t now = millis();
  for (auto &b : btns) {
    pinMode(b.pin, INPUT_PULLUP);
    b.raw = b.stable = digitalRead(b.pin) == LOW;
    b.longFired = true;  // a button held at boot never fires Long/Click
    b.changedAt = b.downAt = now;
  }
  queue = xQueueCreate(16, sizeof(Event));
  xTaskCreatePinnedToCore(task, "buttons", 2048, nullptr, 3, nullptr, 0);
}

bool poll(Event &e) { return queue && xQueueReceive(queue, &e, 0) == pdTRUE; }

}  // namespace buttons
