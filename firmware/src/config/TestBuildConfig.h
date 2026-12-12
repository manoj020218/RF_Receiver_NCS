#pragma once

namespace config {

#if defined(JNX_RF_DEV_BUILD)
inline constexpr const char *kBuildChannel = "rf-dev";
inline constexpr bool kAlwaysOnAccessPoint = true;
inline constexpr bool kEnableBleProvisioning = true;
inline constexpr bool kForceAccessPointOnly = false;
inline constexpr bool kUseProbeStyleWifiStartup = true;
inline constexpr bool kEnableEspNowTransport = false;
inline constexpr bool kEnableRfDiagnosticsUi = true;
inline constexpr bool kEnableRfProfileProvisioning = true;
inline constexpr bool kEnableVerboseRfSerialLogging = true;
#elif defined(JNX_RF_PRODUCTION_BUILD)
inline constexpr const char *kBuildChannel = "production";
inline constexpr bool kAlwaysOnAccessPoint = false;
inline constexpr bool kEnableBleProvisioning = true;
inline constexpr bool kForceAccessPointOnly = false;
inline constexpr bool kUseProbeStyleWifiStartup = false;
inline constexpr bool kEnableEspNowTransport = true;
inline constexpr bool kEnableRfDiagnosticsUi = false;
inline constexpr bool kEnableRfProfileProvisioning = false;
inline constexpr bool kEnableVerboseRfSerialLogging = false;
#elif defined(JNX_RECEIVER_AP_PROBE_TEST_BUILD)
inline constexpr const char *kBuildChannel = "receiver-ap-probe-test";
inline constexpr bool kAlwaysOnAccessPoint = true;
inline constexpr bool kEnableBleProvisioning = false;
inline constexpr bool kForceAccessPointOnly = true;
inline constexpr bool kUseProbeStyleWifiStartup = true;
inline constexpr bool kEnableEspNowTransport = false;
inline constexpr bool kEnableRfDiagnosticsUi = true;
inline constexpr bool kEnableRfProfileProvisioning = false;
inline constexpr bool kEnableVerboseRfSerialLogging = true;
#elif defined(JNX_AP_ONLY_TEST_BUILD)
inline constexpr const char *kBuildChannel = "ap-only-test";
inline constexpr bool kAlwaysOnAccessPoint = true;
inline constexpr bool kEnableBleProvisioning = false;
inline constexpr bool kForceAccessPointOnly = false;
inline constexpr bool kUseProbeStyleWifiStartup = false;
inline constexpr bool kEnableEspNowTransport = true;
inline constexpr bool kEnableRfDiagnosticsUi = true;
inline constexpr bool kEnableRfProfileProvisioning = false;
inline constexpr bool kEnableVerboseRfSerialLogging = true;
#else
inline constexpr const char *kBuildChannel = "standard";
inline constexpr bool kAlwaysOnAccessPoint = false;
inline constexpr bool kEnableBleProvisioning = true;
inline constexpr bool kForceAccessPointOnly = false;
inline constexpr bool kUseProbeStyleWifiStartup = false;
inline constexpr bool kEnableEspNowTransport = true;
inline constexpr bool kEnableRfDiagnosticsUi = false;
inline constexpr bool kEnableRfProfileProvisioning = false;
inline constexpr bool kEnableVerboseRfSerialLogging = false;
#endif

}  // namespace config
