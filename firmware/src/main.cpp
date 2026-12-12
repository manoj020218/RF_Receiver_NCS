#include <Arduino.h>

#include "app/AppController.h"

#include "esp_err.h"
#include "esp_log.h"

namespace {

app::AppController gController;
bool gStartupOk = false;

}  // namespace

void setup() {
  Serial.begin(115200);
  const esp_err_t err = gController.Start();
  if (err != ESP_OK) {
    ESP_LOGE("main", "Startup failed: %s", esp_err_to_name(err));
    return;
  }

  gStartupOk = true;
}

void loop() {
  if (!gStartupOk) {
    delay(250);
    return;
  }

  gController.Tick();
}
