#include "ota/OtaManager.h"

#include <HTTPClient.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

#include <cstdio>
#include <cstring>

namespace ota {

namespace {

struct OtaState {
  bool busy;
  bool rebootRequested;
  bool localActive;
  bool cloudPending;
  char currentVersion[32];
  char phase[24];
  char message[128];
  OtaRequest request;
} gOta{};

void SetPhase(const char *phase, const char *message) {
  std::snprintf(gOta.phase, sizeof(gOta.phase), "%s", phase);
  std::snprintf(gOta.message, sizeof(gOta.message), "%s", message);
}

void Fail(const char *message) {
  SetPhase("error", message);
  gOta.busy = false;
  gOta.localActive = false;
  gOta.cloudPending = false;
}

bool ParseSemver(const char *version, int &major, int &minor, int &patch) {
  const char *cursor = std::strrchr(version, 'v');
  cursor = cursor == nullptr ? version : cursor + 1;
  return std::sscanf(cursor, "%d.%d.%d", &major, &minor, &patch) == 3;
}

bool IsNewerVersion(const char *candidate) {
  int curMajor = 0, curMinor = 0, curPatch = 0;
  int newMajor = 0, newMinor = 0, newPatch = 0;
  if (!ParseSemver(gOta.currentVersion, curMajor, curMinor, curPatch) ||
      !ParseSemver(candidate, newMajor, newMinor, newPatch)) {
    return std::strcmp(candidate, gOta.currentVersion) != 0;
  }
  if (newMajor != curMajor) return newMajor > curMajor;
  if (newMinor != curMinor) return newMinor > curMinor;
  return newPatch > curPatch;
}

}  // namespace

bool OtaManager::Begin(const char *currentVersion) {
  std::memset(&gOta, 0, sizeof(gOta));
  std::snprintf(gOta.currentVersion, sizeof(gOta.currentVersion), "%s",
                currentVersion == nullptr ? "" : currentVersion);
  SetPhase("idle", "Idle");
  return true;
}

void OtaManager::MarkAppValid() {
  const esp_partition_t *running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
  }
}

bool OtaManager::BeginLocal(size_t sizeBytes, char *error, size_t errorSize) {
  if (gOta.busy) return std::snprintf(error, errorSize, "OTA already in progress"), false;
  if (!Update.begin(sizeBytes > 0 ? sizeBytes : UPDATE_SIZE_UNKNOWN)) {
    return std::snprintf(error, errorSize, "Failed to initialize OTA"), false;
  }
  gOta.busy = true;
  gOta.localActive = true;
  SetPhase("upload", "Receiving local OTA image");
  return true;
}

bool OtaManager::WriteLocal(const uint8_t *data, size_t dataLen, char *error,
                            size_t errorSize) {
  if (!gOta.localActive) return std::snprintf(error, errorSize, "Local OTA not active"), false;
  if (Update.write(const_cast<uint8_t *>(data), dataLen) != dataLen) {
    Update.abort();
    Fail("Local OTA write failed");
    return std::snprintf(error, errorSize, "Local OTA write failed"), false;
  }
  return true;
}

bool OtaManager::FinalizeLocal(char *error, size_t errorSize) {
  if (!gOta.localActive) return std::snprintf(error, errorSize, "Local OTA not active"), false;
  if (!Update.end(true)) {
    Fail("Local OTA finalize failed");
    return std::snprintf(error, errorSize, "Local OTA finalize failed"), false;
  }
  gOta.busy = false;
  gOta.localActive = false;
  gOta.rebootRequested = true;
  SetPhase("success", "Local OTA complete, reboot required");
  return true;
}

void OtaManager::AbortLocal(const char *reason) {
  Update.abort();
  Fail(reason == nullptr ? "Local OTA aborted" : reason);
}

bool OtaManager::RequestCloudUpdate(const OtaRequest &request, char *error,
                                    size_t errorSize) {
  if (gOta.busy) return std::snprintf(error, errorSize, "OTA already in progress"), false;
  if (request.url[0] == '\0' || request.version[0] == '\0') {
    return std::snprintf(error, errorSize, "OTA URL and version are required"), false;
  }
  gOta.request = request;
  gOta.busy = true;
  gOta.cloudPending = true;
  SetPhase("queued", "Cloud OTA queued");
  return true;
}

void OtaManager::Tick(uint32_t) {
  if (gOta.cloudPending) {
    gOta.cloudPending = false;
    RunCloudUpdate();
  }
}

bool OtaManager::IsBusy() const { return gOta.busy; }
bool OtaManager::ShouldReboot() const { return gOta.rebootRequested; }
void OtaManager::ClearRebootFlag() { gOta.rebootRequested = false; }
const char *OtaManager::Phase() const { return gOta.phase; }
const char *OtaManager::Message() const { return gOta.message; }

bool OtaManager::RunCloudUpdate() {
  if (!WiFi.isConnected()) return Fail("WiFi not connected for cloud OTA"), false;
  if (!IsNewerVersion(gOta.request.version)) return Fail("Requested OTA version is not newer"), false;

  WiFiClient client;
  HTTPClient http;
  if (!http.begin(client, gOta.request.url)) return Fail("Failed to start HTTP client"), false;
  SetPhase("download", "Downloading cloud firmware");
  const int status = http.GET();
  if (status != HTTP_CODE_OK) return http.end(), Fail("Cloud OTA HTTP GET failed"), false;

  const int size = http.getSize();
  if (!Update.begin(size > 0 ? static_cast<size_t>(size) : UPDATE_SIZE_UNKNOWN)) {
    return http.end(), Fail("Update begin failed"), false;
  }

  WiFiClient *stream = http.getStreamPtr();
  uint8_t buffer[1024];
  int remaining = size;
  while (http.connected() && (remaining > 0 || size < 0)) {
    const size_t available = stream->available();
    if (available == 0) {
      delay(1);
      continue;
    }
    const size_t chunk = stream->readBytes(reinterpret_cast<char *>(buffer),
                                           available < sizeof(buffer) ? available
                                                                      : sizeof(buffer));
    if (chunk == 0) continue;
    if (Update.write(buffer, chunk) != chunk) {
      http.end();
      Update.abort();
      return Fail("Cloud OTA write failed"), false;
    }
    if (size > 0) remaining -= static_cast<int>(chunk);
  }
  http.end();

  if (!Update.end(true)) return Fail("Cloud OTA finalize failed"), false;
  gOta.busy = false;
  gOta.rebootRequested = true;
  SetPhase("success", "Cloud OTA complete, reboot required");
  return true;
}

}  // namespace ota
