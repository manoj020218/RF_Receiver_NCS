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

    private JSObject state() {
        Context context = getContext();
        PowerManager power = (PowerManager) context.getSystemService(Context.POWER_SERVICE);
        JSObject out = new JSObject();
        out.put("running", NurseAlertService.running);
        out.put("enabled", NurseAlertService.prefs(context).getBoolean("enabled", false));
        out.put("batteryRestricted", power != null && !power.isIgnoringBatteryOptimizations(context.getPackageName()));
        return out;
    }
}
