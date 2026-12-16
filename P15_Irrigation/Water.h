#pragma once
#include <Preferences.h>
#include <esp_timer.h>

namespace water {
constexpr int SOIL = 34, LEVEL = 32, STOP = 33;
constexpr int MAX_SHOTS = 4, MIN_SPAN = 350;
constexpr int64_t PULSE = 1450, COOL = 1800000, DAY = 86400000;
enum Action { NONE, PAUSE, AUTO_ON, TEST, SAVE_DRY, SAVE_WET };
enum Note { IDLE, PAUSED, DRY_SAVED, WET_SAVED, SHORT_SPAN, CHECK, WATERED, FAULT, WAIT, BUSY };
struct Settings {
  int dry = 0, wet = 0, used = 0;
};
struct View {
  Settings cfg;
  int raw = 0, moisture = -1, cooldown = 0, refill = 0;
  bool storage = false, tank = false, stop = false, steady = false;
  bool running = false, automatic = false;
  int note = IDLE;
};

Preferences prefs;
QueueHandle_t inbox = nullptr;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
View current, published;
int64_t history[MAX_SHOTS] = {};
int64_t started = 0, drySince = 0, stableSince = 0;

inline int64_t nowMs() { return esp_timer_get_time() / 1000; }
inline bool inRange(int raw) { return raw >= 120 && raw <= 3920; }
inline bool calibrated() {
  const Settings &c = current.cfg;
  return inRange(c.dry) && inRange(c.wet) && abs(c.wet - c.dry) >= MIN_SPAN;
}
inline void save() {
  if (prefs.putBytes("config", &current.cfg, sizeof(Settings)) != sizeof(Settings))
    current.storage = false;
}
inline void restore() {
  current.storage = prefs.begin("plant15", false);
  if (!current.storage || !prefs.isKey("config")) return;
  Settings &c = current.cfg;
  if (prefs.getBytes("config", &c, sizeof(c)) != sizeof(c) || c.used < 0 || c.used > MAX_SHOTS) {
    current.storage = false;
    c = Settings{};
  }
  // 没有实时时钟，断电前的用量按本次上电时刚发生处理，禁止重启清空配额。
}
inline void limits(int64_t now) {
  int &n = current.cfg.used;
  if (!current.running && current.storage && n && now - history[0] >= DAY) {
    while (n && now - history[0] >= DAY) {
      for (int i = 1; i < n; ++i) history[i-1] = history[i];
      --n;
    }
    save();
  }
  int64_t left = n ? COOL - (now - history[n-1]) : 0;
  current.cooldown = left > 0 ? (left + 999) / 1000 : 0;
  current.refill = n == MAX_SHOTS ? (DAY - (now - history[0]) + 999) / 1000 : 0;
}

inline void sample(int64_t now) {
  View &v = current;
  v.stop = digitalRead(STOP) == LOW;
  v.tank = digitalRead(LEVEL) == LOW; // 浮球仅在有水时闭合，断线按缺水处理。
  int sum = 0, lo = 4095, hi = 0;
  for (int i = 0; i < 8; ++i) {
    int x = analogRead(SOIL);
    sum += x;
    if (x < lo) lo = x;
    if (x > hi) hi = x;
  }
  // 一组内的噪声和相邻两组的突变都需要重新等待稳定。
  int previous = v.raw;
  v.raw = sum / 8;
  if (!inRange(lo) || !inRange(hi) || hi - lo > 250 || abs(v.raw - previous) > 250) {
    stableSince = now;
  }
  v.steady = now - stableSince >= 1500;
  v.moisture = -1;
  if (!v.steady || !calibrated()) return;
  int value = (v.raw - v.cfg.dry) * 100 / (v.cfg.wet - v.cfg.dry);
  // 明显超出标定区间时拒绝开泵，允许盆土和标定样本之间的少量偏差。
  if (value >= -20 && value <= 120) v.moisture = constrain(value, 0, 100);
}
inline bool healthy() {
  return current.storage && !current.stop && current.tank && current.moisture >= 0;
}
inline void halt(int note, bool disarm) {
  board::relay(false);
  current.running = false;
  current.note = note;
  drySince = 0;
  if (disarm) current.automatic = false;
}

inline void startDose() {
  View &v = current;
  if (!healthy() || v.running || v.cooldown || v.cfg.used >= MAX_SHOTS || v.moisture >= 55) {
    v.note = CHECK;
    return;
  }
  // 先持久化扣次，掉电也不会漏记。写失败或条件变化时不开泵。
  int index = v.cfg.used++;
  save();
  started = nowMs();
  history[index] = started;
  sample(started);
  if (!healthy() || v.moisture >= 55) return halt(FAULT, true);
  v.running = true;
  v.note = IDLE;
  drySince = 0;
  board::relay(true);
}

inline void command(int action) {
  View &v = current;
  if (action == PAUSE) return halt(PAUSED, true);
  if (v.running || v.automatic) {
    v.note = BUSY;
    return;
  }
  if (action == AUTO_ON) {
    if (!healthy()) { v.note = CHECK; return; }
    v.automatic = true;
    v.note = WAIT;
    drySince = 0;
  } else if (action == TEST) startDose();
  else if (!v.storage || !v.steady || v.stop) v.note = CHECK;
  else if (action == SAVE_DRY) {
    v.cfg.dry = v.raw;
    v.cfg.wet = 0;
    v.moisture = -1;
    save();
    v.note = DRY_SAVED;
  } else if (action == SAVE_WET) {
    if (!inRange(v.cfg.dry) || abs(v.cfg.dry - v.raw) < MIN_SPAN) { v.note = SHORT_SPAN; return; }
    v.cfg.wet = v.raw;
    save();
    v.note = WET_SAVED;
  }
}

inline void task(void *) {
  restore();
  stableSince = nowMs();
  for (;;) {
    int64_t now = nowMs();
    View &v = current;
    if (v.running && now - started >= PULSE) halt(WATERED, false);
    sample(now);
    if ((v.running || v.automatic) && !healthy()) halt(FAULT, true);
    if (v.running && v.moisture >= 55) halt(WATERED, false);
    limits(now);
    int action = NONE;
    if (xQueueReceive(inbox, &action, 0) == pdTRUE) command(action);
    if (v.automatic && !v.running && healthy() && v.moisture <= 30 &&
        !v.cooldown && v.cfg.used < MAX_SHOTS) {
      if (!drySince) drySince = now;
      if (now - drySince >= 15000) startDose();
    } else drySince = 0;
    portENTER_CRITICAL(&mux);
    published = v;
    portEXIT_CRITICAL(&mux);
    vTaskDelay(pdMS_TO_TICKS(40));
  }
}

inline View read() {
  portENTER_CRITICAL(&mux);
  View result = published;
  portEXIT_CRITICAL(&mux);
  return result;
}
inline bool submit(int action) {
  if (!inbox) return false;
  if (action == PAUSE) return xQueueOverwrite(inbox, &action) == pdTRUE;
  return xQueueSend(inbox, &action, 0) == pdTRUE;
}

inline void begin() {
  board::beginRelay();
  board::relay(false);
  pinMode(SOIL, INPUT);
  pinMode(LEVEL, INPUT_PULLUP);
  pinMode(STOP, INPUT_PULLUP);
  analogReadResolution(12);
  inbox = xQueueCreate(1, sizeof(int));
  if (inbox && xTaskCreate(task, "plantWatch", 6144, nullptr, 3, nullptr) != pdPASS) {
    vQueueDelete(inbox);
    inbox = nullptr;
  }
}
}
