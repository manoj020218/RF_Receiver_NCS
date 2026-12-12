#include <Arduino.h>
#include <WiFi.h>

#if defined(JNX_WIFI_AP_PROBE_STANDALONE)

namespace {

constexpr uint8_t kStatusLedGpio = 8;
constexpr uint32_t kStatusPrintMs = 5000;

char gApSsid[32]{};
char gApPassword[16]{};
uint32_t gLastStatusMs = 0;
bool gApStarted = false;

void PrintStatus() {
  Serial.printf("[AP-PROBE] SSID=%s password=%s started=%d channel=%d stations=%d ip=%s\n",
                gApSsid, gApPassword, gApStarted ? 1 : 0, WiFi.channel(),
                WiFi.softAPgetStationNum(), WiFi.softAPIP().toString().c_str());
}

}  // namespace

void setup() {
  Serial.begin(115200);
  const uint32_t serialWaitStart = millis();
  while (!Serial && millis() - serialWaitStart < 3000) {
    delay(10);
  }

  pinMode(kStatusLedGpio, OUTPUT);
  digitalWrite(kStatusLedGpio, HIGH);

  const uint64_t mac = ESP.getEfuseMac();
  const unsigned suffix = static_cast<unsigned>(mac & 0xFFFFU);
  std::snprintf(gApSsid, sizeof(gApSsid), "JNX-AP-PROBE-%04X", suffix);
  std::snprintf(gApPassword, sizeof(gApPassword), "setup-%04X", suffix);

  Serial.println();
  Serial.println("[AP-PROBE] Booting standalone Wi-Fi AP probe");
  Serial.printf("[AP-PROBE] MAC suffix=%04X\n", suffix);

  WiFi.persistent(false);
  WiFi.disconnect(true, true);
  delay(200);
  WiFi.mode(WIFI_OFF);
  delay(100);
  WiFi.setSleep(false);
  WiFi.mode(WIFI_AP);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  delay(100);

  gApStarted = WiFi.softAP(gApSsid, gApPassword, 1, 0, 4);
  digitalWrite(kStatusLedGpio, gApStarted ? LOW : HIGH);

  PrintStatus();
}

void loop() {
  const uint32_t nowMs = millis();
  if (nowMs - gLastStatusMs >= kStatusPrintMs) {
    gLastStatusMs = nowMs;
    PrintStatus();
  }

  delay(20);
}

#endif
