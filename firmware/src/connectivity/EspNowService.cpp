#include "connectivity/EspNowService.h"

#include <WiFi.h>
#include <esp_now.h>

#include <cstdio>
#include <cstring>

namespace connectivity {

namespace {

constexpr uint8_t kBroadcastMac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
EspNowService *gService = nullptr;

void OnDataSent(const uint8_t *, esp_now_send_status_t status) {
  if (gService == nullptr) return;
  gService->NoteSendResult(status == ESP_NOW_SEND_SUCCESS);
}

}  // namespace

bool EspNowService::Begin(const identity::DeviceIdentity &deviceIdentity,
                          const config::ReceiverSettings &settings) {
  std::snprintf(deviceId_, sizeof(deviceId_), "%s", deviceIdentity.deviceId);
  if (esp_now_init() != ESP_OK) {
    std::snprintf(stats_.lastStatus, sizeof(stats_.lastStatus), "%s", "init_failed");
    return false;
  }
  initialized_ = true;
  gService = this;
  esp_now_register_send_cb(OnDataSent);
  ApplySettings(settings);
  return true;
}

void EspNowService::ApplySettings(const config::ReceiverSettings &settings) {
  stats_.enabled = settings.espNowEnabled != 0;
  stats_.ready = initialized_ && stats_.enabled;
  broadcastEnabled_ = settings.espNowBroadcast != 0;
  if (!initialized_) return;

  SyncPeer(kBroadcastMac, stats_.enabled && broadcastEnabled_, settings.espNowChannel);
  stats_.peerConfigured = ParseMac(settings.espNowPeerMac, peerMac_);
  std::snprintf(stats_.peerMac, sizeof(stats_.peerMac), "%s", settings.espNowPeerMac);
  SyncPeer(peerMac_, stats_.enabled && stats_.peerConfigured, settings.espNowChannel);
  std::snprintf(stats_.lastStatus, sizeof(stats_.lastStatus), "%s",
                stats_.enabled ? "ready" : "disabled");
}

bool EspNowService::PublishSystemEvent(const events::SystemEvent &event) {
  if (!stats_.ready) return false;
  espnow::Packet packet{};
  if (!espnow::BuildPacket(packet, deviceId_, event, nextSequence_++)) {
    ++stats_.failCount;
    std::snprintf(stats_.lastStatus, sizeof(stats_.lastStatus), "%s", "packet_error");
    return false;
  }

  bool queued = false;
  if (stats_.peerConfigured) {
    queued |= esp_now_send(peerMac_, reinterpret_cast<uint8_t *>(&packet),
                           espnow::PacketSize(packet)) == ESP_OK;
  }
  if (broadcastEnabled_) {
    queued |= esp_now_send(kBroadcastMac, reinterpret_cast<uint8_t *>(&packet),
                           espnow::PacketSize(packet)) == ESP_OK;
  }
  if (!queued) ++stats_.failCount;
  return queued;
}

bool EspNowService::IsReady() const { return stats_.ready; }
const EspNowStats &EspNowService::stats() const { return stats_; }

void EspNowService::NoteSendResult(bool success) {
  if (success) {
    ++stats_.sentCount;
    std::snprintf(stats_.lastStatus, sizeof(stats_.lastStatus), "%s", "sent");
  } else {
    ++stats_.failCount;
    std::snprintf(stats_.lastStatus, sizeof(stats_.lastStatus), "%s", "send_failed");
  }
}

bool EspNowService::SyncPeer(const uint8_t *address, bool shouldExist,
                             uint8_t channel) {
  if (address == nullptr) return false;
  const bool exists = esp_now_is_peer_exist(address);
  if (exists && !shouldExist) return esp_now_del_peer(address) == ESP_OK;
  if (!shouldExist || exists) return true;

  esp_now_peer_info_t peer{};
  std::memcpy(peer.peer_addr, address, sizeof(peer.peer_addr));
  peer.channel = channel;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  return esp_now_add_peer(&peer) == ESP_OK;
}

bool EspNowService::ParseMac(const char *text, uint8_t output[6]) const {
  if (text == nullptr || text[0] == '\0' || output == nullptr) return false;
  unsigned int bytes[6]{};
  if (std::sscanf(text, "%2x:%2x:%2x:%2x:%2x:%2x", &bytes[0], &bytes[1], &bytes[2],
                  &bytes[3], &bytes[4], &bytes[5]) != 6) {
    return false;
  }
  for (size_t index = 0; index < 6; ++index) output[index] = bytes[index];
  return true;
}

}  // namespace connectivity
