package one.jenix.nursecall;

import android.Manifest;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.location.LocationManager;
import android.net.wifi.ScanResult;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import com.getcapacitor.JSArray;
import com.getcapacitor.JSObject;
import com.getcapacitor.PermissionState;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import com.getcapacitor.annotation.Permission;
import com.getcapacitor.annotation.PermissionCallback;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Lists the Wi-Fi networks the phone can see, for "join the bell to school Wi-Fi"
 * (same behaviour as the Jenix Pixel app). Only 2.4 GHz networks are listed (the bell
 * cannot join 5 GHz), each name once at its strongest signal, hidden networks and other
 * Jenix hotspots left out. Android only returns scan results with location allowed and
 * turned on; the app never reads or stores the phone's location.
 */
@CapacitorPlugin(
    name = "WifiScan",
    permissions = {
        @Permission(alias = "wifiLocation", strings = { Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION })
    }
)
public class WifiScanPlugin extends Plugin {
    private final Handler handler = new Handler(Looper.getMainLooper());

    private WifiManager wifi() {
        return (WifiManager) getContext().getApplicationContext().getSystemService(Context.WIFI_SERVICE);
    }

    @PluginMethod
    public void scan(PluginCall call) {
        WifiManager manager = wifi();
        if (manager == null || !manager.isWifiEnabled()) {
            call.reject("Wi-Fi is off.", "WIFI_OFF");
            return;
        }
        if (!isLocationEnabled()) {
            call.reject("Location is off.", "LOCATION_OFF");
            return;
        }
        if (getPermissionState("wifiLocation") != PermissionState.GRANTED) {
            requestPermissionForAlias("wifiLocation", call, "permissionCallback");
            return;
        }
        runScan(call, manager);
    }

    @PermissionCallback
    private void permissionCallback(PluginCall call) {
        if (getPermissionState("wifiLocation") != PermissionState.GRANTED) {
            call.reject("Permission to list Wi-Fi networks was denied.", "PERMISSION_DENIED");
            return;
        }
        WifiManager manager = wifi();
        if (manager == null) {
            call.resolve(payload(new ArrayList<>()));
            return;
        }
        runScan(call, manager);
    }

    /** Fresh scan when Android allows it (a few per two minutes), otherwise the phone's last results. */
    private void runScan(PluginCall call, WifiManager manager) {
        final boolean[] finished = { false };
        final BroadcastReceiver[] receiver = new BroadcastReceiver[1];
        final Runnable finish = () -> {
            if (finished[0]) return;
            finished[0] = true;
            try { getContext().unregisterReceiver(receiver[0]); } catch (RuntimeException ignored) { }
            List<ScanResult> results;
            try { results = manager.getScanResults(); } catch (SecurityException e) { results = new ArrayList<>(); }
            call.resolve(payload(results == null ? new ArrayList<>() : results));
        };
        receiver[0] = new BroadcastReceiver() {
            @Override public void onReceive(Context context, Intent intent) { handler.post(finish); }
        };
        IntentFilter filter = new IntentFilter(WifiManager.SCAN_RESULTS_AVAILABLE_ACTION);
        if (Build.VERSION.SDK_INT >= 33) {
            getContext().registerReceiver(receiver[0], filter, Context.RECEIVER_NOT_EXPORTED);
        } else {
            getContext().registerReceiver(receiver[0], filter);
        }
        boolean started;
        try {
            //noinspection deprecation
            started = manager.startScan();
        } catch (RuntimeException e) {
            started = false;
        }
        if (!started) handler.post(finish); else handler.postDelayed(finish, 6000L);
    }

    private JSObject payload(List<ScanResult> results) {
        Map<String, ScanResult> strongest = new LinkedHashMap<>();
        for (ScanResult result : results) {
            if (result.frequency < 2400 || result.frequency > 2500) continue;
            //noinspection deprecation
            String name = result.SSID == null ? "" : result.SSID.replaceAll("^\"|\"$", "");
            if (name.trim().isEmpty() || name.startsWith("JENIX-")) continue;
            ScanResult known = strongest.get(name);
            if (known == null || result.level > known.level) strongest.put(name, result);
        }
        List<Map.Entry<String, ScanResult>> sorted = new ArrayList<>(strongest.entrySet());
        sorted.sort((a, b) -> Integer.compare(b.getValue().level, a.getValue().level));
        JSArray networks = new JSArray();
        for (int i = 0; i < sorted.size() && i < 30; i++) {
            Map.Entry<String, ScanResult> entry = sorted.get(i);
            String security = entry.getValue().capabilities == null ? "" : entry.getValue().capabilities;
            boolean secure = security.contains("WPA") || security.contains("WEP") || security.contains("SAE")
                || security.contains("PSK") || security.contains("EAP");
            JSObject network = new JSObject();
            network.put("ssid", entry.getKey());
            network.put("rssi", entry.getValue().level);
            network.put("secure", secure);
            networks.put(network);
        }
        JSObject out = new JSObject();
        out.put("networks", networks);
        return out;
    }

    private boolean isLocationEnabled() {
        LocationManager lm = (LocationManager) getContext().getSystemService(Context.LOCATION_SERVICE);
        if (lm == null) return false;
        if (Build.VERSION.SDK_INT >= 28) return lm.isLocationEnabled();
        //noinspection deprecation
        return lm.isProviderEnabled(LocationManager.GPS_PROVIDER) || lm.isProviderEnabled(LocationManager.NETWORK_PROVIDER);
    }

    /** Opens the phone's Wi-Fi panel (Android 10+) or Wi-Fi / location settings. */
    @PluginMethod
    public void openSettings(PluginCall call) {
        String target = call.getString("target", "wifi");
        String action;
        if ("location".equals(target)) action = Settings.ACTION_LOCATION_SOURCE_SETTINGS;
        else if (Build.VERSION.SDK_INT >= 29) action = Settings.Panel.ACTION_WIFI;
        else action = Settings.ACTION_WIFI_SETTINGS;
        getContext().startActivity(new Intent(action).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        call.resolve();
    }
}
