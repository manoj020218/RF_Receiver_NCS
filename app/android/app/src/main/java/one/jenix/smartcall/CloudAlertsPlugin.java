package one.jenix.smartcall;

import com.getcapacitor.JSArray;
import com.getcapacitor.JSObject;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import com.google.firebase.messaging.FirebaseMessaging;

/** App side of cloud alerts: the phone's push token, and which receivers this phone follows. */
@CapacitorPlugin(name = "CloudAlerts")
public class CloudAlertsPlugin extends Plugin {

    @PluginMethod
    public void token(PluginCall call) {
        FirebaseMessaging.getInstance().getToken().addOnCompleteListener(task -> {
            if (!task.isSuccessful() || task.getResult() == null) {
                call.reject("Push is not available on this phone (Google Play services needed).", "NO_PUSH");
                return;
            }
            CloudAlerts.prefs(getContext()).edit().putString("token", task.getResult()).apply();
            JSObject out = new JSObject();
            out.put("token", task.getResult());
            call.resolve(out);
        });
    }

    /** homes: [{deviceId, key, name}], phoneId, phoneName, baseUrl. */
    @PluginMethod
    public void setHomes(PluginCall call) {
        JSArray homes = call.getArray("homes", new JSArray());
        CloudAlerts.prefs(getContext()).edit()
            .putString("homes", homes.toString())
            .putString("phoneId", call.getString("phoneId", ""))
            .putString("phoneName", call.getString("phoneName", "Phone"))
            .putString("baseUrl", call.getString("baseUrl", "https://smartcall.jenix.in/cloud"))
            .apply();
        CloudAlerts.channels(getContext());
        call.resolve();
    }

    /** Stops a ringing cloud alarm and removes its notification (call attended in the app). */
    @PluginMethod
    public void dismiss(PluginCall call) {
        CloudAlerts.stopRinging();
        String deviceId = call.getString("deviceId");
        String callId = call.getString("callId");
        if (deviceId != null && callId != null) CloudAlerts.cancel(getContext(), CloudAlerts.notificationId(deviceId, callId));
        call.resolve();
    }
}
