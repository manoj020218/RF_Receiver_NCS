#pragma once

namespace storage::keys {

inline constexpr char kSystemNamespace[] = "system";
inline constexpr char kSchemaVersion[] = "schema_ver";
inline constexpr char kConfigRevision[] = "config_rev";
inline constexpr char kDeviceNamespace[] = "device";
inline constexpr char kConfigNamespace[] = "receiver_cfg";
inline constexpr char kNetworkNamespace[] = "network";
inline constexpr char kWifiSsid[] = "wifi_ssid";
inline constexpr char kWifiPassword[] = "wifi_pass";
inline constexpr char kSettingsBlob[] = "settings";
inline constexpr char kBackupFilePath[] = "/config/backup.json";

}  // namespace storage::keys
