package one.jenix.smartcall;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.widget.Toast;
import org.json.JSONObject;

/** Attend / Silence on a cloud call notification. Attend goes to the receiver through the bridge. */
public class CloudActionReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        CloudAlerts.stopRinging();
        String action = intent.getAction();
        if (CloudAlerts.ACTION_SNOOZE_OFFLINE.equals(action)) {
            NurseAlertService.snoozeOffline(context);
            CloudAlerts.cancel(context, intent.getIntExtra("notificationId", 0));
            return;
        }
        String deviceId = intent.getStringExtra("deviceId");
        String callId = intent.getStringExtra("callId");
        if (deviceId == null || callId == null) return; // swiped away: silence only
        int id = CloudAlerts.notificationId(deviceId, callId);

        if (CloudAlerts.ACTION_SILENCE.equals(action)) {
            // Keep the call on screen without sound, with Attend still there.
            CloudAlerts.postCall(context, deviceId, callId,
                String.valueOf(intent.getStringExtra("title")), String.valueOf(intent.getStringExtra("body")), true);
            return;
        }
        if (!CloudAlerts.ACTION_ATTEND.equals(action)) return;
        CloudAlerts.cancel(context, id);
        if ("test".equals(callId)) return;
        JSONObject home = CloudAlerts.home(context, deviceId);
        if (home == null) return;
        final PendingResult pending = goAsync();
        final Context app = context.getApplicationContext();
        new Thread(() -> {
            String text;
            try {
                String by = NurseAlertService.prefs(app).getString("nurseName", "");
                CloudAlerts.post(app, "/v1/attend", home.optString("key"),
                    new JSONObject().put("deviceId", deviceId).put("callId", callId).put("attendedBy", by.isEmpty() ? "Phone" : by));
                text = "Call marked attended";
            } catch (Exception e) {
                text = String.valueOf(e.getMessage()).contains("receiver_offline")
                    ? "Receiver is offline: could not close the call"
                    : "Could not reach the internet to attend the call";
            }
            final String shown = text;
            new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
                Toast.makeText(app, shown, Toast.LENGTH_SHORT).show();
                pending.finish();
            });
        }).start();
    }
}
