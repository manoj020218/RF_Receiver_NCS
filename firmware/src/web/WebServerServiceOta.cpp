#include "web/WebServerService.h"

#include "web/AccessKey.h"

#include <Arduino.h>
#include <WebServer.h>

#include <cstring>

#include "web/WebServerShared.h"

namespace web {

void WebServerService::HandleOtaStatus() {
  StaticJsonDocument<256> document;
  document["busy"] = otaManager_.IsBusy();
  document["phase"] = otaManager_.Phase();
  document["message"] = otaManager_.Message();
  SendJson(document);
}

void WebServerService::HandleOtaCloud() {
  StaticJsonDocument<384> requestDoc;
  if (deserializeJson(requestDoc, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }

  ota::OtaRequest request{};
  strlcpy(request.url, requestDoc["url"] | configManager_.settings().otaUrl,
          sizeof(request.url));
  strlcpy(request.version, requestDoc["version"] | "", sizeof(request.version));
  strlcpy(request.checksum, requestDoc["checksum"] | "", sizeof(request.checksum));
  char error[128] = {};
  const bool ok = otaManager_.RequestCloudUpdate(request, error, sizeof(error));
  if (ok) {
    Server().send(200, "application/json", "{\"status\":\"ota_queued\"}");
    return;
  }
  StaticJsonDocument<192> response;
  response["status"] = "ota_failed";
  response["message"] = error;
  String payload;
  serializeJson(response, payload);
  Server().send(400, "application/json", payload);
}

namespace {
bool gUploadRefused = false;   // firmware upload without the access key
}  // namespace

void WebServerService::HandleUpdateDone() {
  if (gUploadRefused) {
    gUploadRefused = false;
    Server().send(401, "application/json", "{\"status\":\"pin_required\"}");
    return;
  }
  char error[128] = {};
  if (otaManager_.FinalizeLocal(error, sizeof(error))) {
    Server().send(200, "text/plain", "OK: Firmware update verified. Rebooting.");
  } else {
    Server().send(500, "text/plain", error);
  }
}

void WebServerService::HandleUpdateUpload() {
  HTTPUpload &upload = Server().upload();
  char error[128] = {};
  if (upload.status == UPLOAD_FILE_START) {
    gUploadRefused = !accesspin::Matches(Server().header("X-Access-Key"));
    if (gUploadRefused) return;
    if (!otaManager_.BeginLocal(upload.totalSize, error, sizeof(error))) {
      otaManager_.AbortLocal(error);
    }
  } else if (gUploadRefused) {
    return;
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    otaManager_.WriteLocal(upload.buf, upload.currentSize, error, sizeof(error));
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    otaManager_.AbortLocal("Upload aborted");
  }
}

}  // namespace web
