package one.jenix.smartcall;

import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.PowerManager;
import android.provider.Settings;
import androidx.core.content.ContextCompat;
import com.getcapacitor.JSArray;
import com.getcapacitor.JSObject;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import org.json.JSONArray;

/** Starts / stops the background call watch (NurseAlertService) and passes it the receiver details. */
@CapacitorPlugin(name = "NurseAlert")
public class NurseAlertPlugin extends Plugin {

    @PluginMethod
    public void start(PluginCall call) {
        Context context = getContext();
        JSArray hosts = call.getArray("hosts", new JSArray());
        JSArray wards = call.getArray("wards", new JSArray());
        String deviceId = call.getString("deviceId", "");
        android.content.SharedPreferences prefs = NurseAlertService.prefs(context);
        android.content.SharedPreferences.Editor edit = prefs.edit();
        // A different receiver: its calls are not the ones remembered.
        if (!deviceId.equals(prefs.getString("deviceId", ""))) edit.remove("snapshot");
        edit.putBoolean("enabled", true)
            .putString("deviceId", deviceId)
            .putString("hosts", hosts.toString())
            .putString("wards", wards.toString())
            .putString("receiverName", call.getString("receiverName", "Receiver"))
            .putString("nurseName", call.getString("nurseName", ""))
            // SmartCall modes: "Bed" / "Room" / "Table" / "Desk", and the button names.
            .putString("place", call.getString("place", "Bed"))
            .putString("labels", call.getString("labels", "{}"))
            .putString("accessKey", call.getString("accessKey", ""))
            .apply();
        try {
            ContextCompat.startForegroundService(context, new Intent(context, NurseAlertService.class));
            call.resolve(state());
        } catch (RuntimeException e) {
            call.reject("Could not start the background alarm: " + e.getMessage());
        }
    }

    @PluginMethod
    public void stop(PluginCall call) {
        Context context = getContext();
        NurseAlertService.prefs(context).edit().putBoolean("enabled", false).apply();
        context.stopService(new Intent(context, NurseAlertService.class));
        call.resolve(state());
    }

    @PluginMethod
    public void status(PluginCall call) {
        call.resolve(state());
    }

    /** minutes 0 = unmute. Also stops a ringing alarm now. */
    @PluginMethod
    public void mute(PluginCall call) {
        int minutes = call.getInt("minutes", 0);
        Context context = getContext();
        NurseAlertService.prefs(context).edit()
            .putLong("mutedUntil", minutes > 0 ? System.currentTimeMillis() + minutes * 60000L : 0)
            .apply();
        if (minutes > 0 && NurseAlertService.running) {
            context.startService(new Intent(context, NurseAlertService.class).setAction(NurseAlertService.ACTION_SILENCE));
        }
        call.resolve();
    }

    /** Opens Android's "allow running in background / unrestricted battery" prompt. */
    /** "Receiver not reachable" alert: mode sound | silent | off; snooze = hours (0 = end the snooze). */
    @PluginMethod
    public void setOfflineAlert(PluginCall call) {
        android.content.SharedPreferences.Editor e = NurseAlertService.prefs(getContext()).edit();
        String mode = call.getString("mode");
        if (mode != null) e.putString("offlineAlert", mode);
        String sound = call.getString("alarmSound");
        if ("alarm".equals(sound) || "gentle".equals(sound)) e.putString("alarmSound", sound);
        Integer hours = call.getInt("snoozeHours");
        if (hours != null) e.putLong("offlineSnoozeUntil", hours <= 0 ? 0 : System.currentTimeMillis() + hours * 3600000L);
        e.apply();
        call.resolve(offlineState());
    }

    /** hours: 0 = on duty, -1 = off duty until switched back, n = off duty for n hours. */
    @PluginMethod
    public void setDuty(PluginCall call) {
        int hours = call.getInt("offHours", 0);
        long until = hours == 0 ? 0 : hours < 0 ? -1 : System.currentTimeMillis() + hours * 3600000L;
        NurseAlertService.prefs(getContext()).edit().putLong("offDutyUntil", until).apply();
        if (hours != 0) {
            CloudAlerts.stopRinging();
            if (NurseAlertService.running) {
                try {
                    getContext().startService(new Intent(getContext(), NurseAlertService.class).setAction(NurseAlertService.ACTION_SILENCE));
                } catch (RuntimeException ignored) { }
            }
        }
        call.resolve(offlineState());
    }

    /** The phone's IPv4 address and prefix on Wi-Fi, for "Find receivers on this Wi-Fi". */
    @PluginMethod
    public void wifiAddress(PluginCall call) {
        JSObject out = new JSObject();
        try {
            android.net.ConnectivityManager cm = (android.net.ConnectivityManager) getContext().getSystemService(Context.CONNECTIVITY_SERVICE);
            for (android.net.Network n : cm.getAllNetworks()) {
                android.net.NetworkCapabilities caps = cm.getNetworkCapabilities(n);
                if (caps == null || !caps.hasTransport(android.net.NetworkCapabilities.TRANSPORT_WIFI)) continue;
                android.net.LinkProperties lp = cm.getLinkProperties(n);
                if (lp == null) continue;
                for (android.net.LinkAddress la : lp.getLinkAddresses()) {
                    if (la.getAddress() instanceof java.net.Inet4Address) {
                        out.put("ip", la.getAddress().getHostAddress());
                        out.put("prefix", la.getPrefixLength());
                        call.resolve(out);
                        return;
                    }
                }
            }
        } catch (RuntimeException ignored) {
        }
        call.resolve(out);
    }

    /** Plays the chosen call sound for 3 s (Settings: Test sound). */
    @PluginMethod
    public void testSound(PluginCall call) {
        NurseAlertService.prefs(getContext()).edit().putLong("mutedUntil", 0).apply();
        CloudAlerts.ring(getContext(), 3700);
        call.resolve();
    }

    @PluginMethod
    public void getOfflineAlert(PluginCall call) {
        call.resolve(offlineState());
    }

    private JSObject offlineState() {
        JSObject out = new JSObject();
        out.put("mode", NurseAlertService.prefs(getContext()).getString("offlineAlert", "sound"));
        out.put("snoozedUntil", NurseAlertService.prefs(getContext()).getLong("offlineSnoozeUntil", 0));
        out.put("alarmSound", NurseAlertService.prefs(getContext()).getString("alarmSound", "alarm"));
        out.put("offDutyUntil", NurseAlertService.prefs(getContext()).getLong("offDutyUntil", 0));
        return out;
    }

    @PluginMethod
    public void openBatterySettings(PluginCall call) {
        Context context = getContext();
        try {
            Intent intent = new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS)
                .setData(Uri.parse("package:" + context.getPackageName()))
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            context.startActivity(intent);
        } catch (RuntimeException e) {
            context.startActivity(new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        }
        call.resolve();
    }

    /**
     * Xiaomi / Oppo / Vivo / Realme / Huawei kill apps (and their background alarm) on
     * "clear all" in Recents unless Autostart is allowed. Opens that page where the phone has one.
     */
    @PluginMethod
    public void openAutostartSettings(PluginCall call) {
        Context context = getContext();
        String[][] pages = {
            {"com.miui.securitycenter", "com.miui.permcenter.autostart.AutoStartManagementActivity"},
            {"com.coloros.safecenter", "com.coloros.safecenter.permission.startup.StartupAppListActivity"},
            {"com.coloros.safecenter", "com.coloros.safecenter.startupapp.StartupAppListActivity"},
            {"com.oplus.safecenter", "com.oplus.safecenter.permission.startup.StartupAppListActivity"},
            {"com.vivo.permissionmanager", "com.vivo.permissionmanager.activity.BgStartUpManagerActivity"},
            {"com.iqoo.secure", "com.iqoo.secure.ui.phoneoptimize.BgStartUpManager"},
            {"com.huawei.systemmanager", "com.huawei.systemmanager.startupmgr.ui.StartupNormalAppListActivity"},
        };
        for (String[] page : pages) {
            try {
                context.startActivity(new Intent().setClassName(page[0], page[1]).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                call.resolve();
                return;
            } catch (RuntimeException ignored) {
                // not this phone
            }
        }
        context.startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS)
            .setData(Uri.parse("package:" + context.getPackageName())).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        call.resolve();
    }

    private JSObject state() {
        Context context = getContext();
        PowerManager power = (PowerManager) context.getSystemService(Context.POWER_SERVICE);
        JSObject out = new JSObject();
        out.put("running", NurseAlertService.running);
        out.put("enabled", NurseAlertService.prefs(context).getBoolean("enabled", false));
        out.put("batteryRestricted", power != null && !power.isIgnoringBatteryOptimizations(context.getPackageName()));
        out.put("manufacturer", android.os.Build.MANUFACTURER == null ? "" : android.os.Build.MANUFACTURER.toLowerCase());
        return out;
    }
}
