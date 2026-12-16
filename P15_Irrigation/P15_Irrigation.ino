#include "Board.h"
#include "Panel.h"
#include "Page.h"
#include "Water.h"

void state() {
  water::View s = water::read();
  char json[400];
  snprintf(json, sizeof(json),
    "{\"raw\":%d,\"dry\":%d,\"wet\":%d,\"moisture\":%d,\"used\":%d,"
    "\"cooldown\":%d,\"refill\":%d,\"storage\":%d,\"tank\":%d,\"stop\":%d,"
    "\"steady\":%d,\"running\":%d,\"automatic\":%d,\"note\":%d}",
    s.raw, s.cfg.dry, s.cfg.wet, s.moisture, s.cfg.used, s.cooldown, s.refill,
    s.storage, s.tank, s.stop, s.steady, s.running, s.automatic, s.note);
  respond(json);
}

void control() {
  int op;
  if (!numberArg("op", water::PAUSE, water::SAVE_WET, op)) return reject("无效操作");
  if (!water::submit(op)) return reject("控制器忙，请检查实体停止键");
  respond("{\"queued\":1}");
}

void setup() {
  Serial.begin(115200);
  water::begin();
  beginPanel(PAGE, state, control);
}

void loop() {
  http.handleClient();
  delay(2);
}
