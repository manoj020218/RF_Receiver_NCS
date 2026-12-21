package one.jenix.smartcall;

import androidx.annotation.NonNull;
import com.google.firebase.messaging.FirebaseMessagingService;
import com.google.firebase.messaging.RemoteMessage;
import java.util.Map;
import org.json.JSONObject;

/**
 * Pushes from the SmartCall cloud bridge (data-only, high priority), also with the app closed.
 *   kind=call     ring the alarm + notification (Attend / Silence)
 *   kind=cleared  the call was attended somewhere: stop the alarm, remove the notification
 *   kind=offline / online / linked / test   plain notifications
 * When this phone is on the home Wi-Fi and its local watch already sees the receiver,
 * the local watch rings instead (no double alarm).
 */
public class CloudPushService extends FirebaseMessagingService {
    private static final long LOCAL_FRESH_MS = 15000;

    @Override
    public void onMessageReceived(@NonNull RemoteMessage message) {
        Map<String, String> d = message.getData();
        String deviceId = d.get("deviceId");
        JSONObject home = CloudAlerts.home(this, deviceId);
        if (home == null) return; // not (or no longer) following this receiver
        String name = home.optString("name", d.get("receiverName"));
        String kind = d.get("kind");
        if (kind == null) return;
        switch (kind) {
            case "call": {
                String callId = d.get("callId");
                if (callId == null) return;
                String title = orEmpty(d.get("title"), "Call");
                String body = orEmpty(d.get("body"), name);
                boolean localWatching = NurseAlertService.running
                    && deviceId.equals(NurseAlertService.prefs(this).getString("deviceId", ""))
                    && System.currentTimeMillis() - NurseAlertService.localOkAt < LOCAL_FRESH_MS;
                if (localWatching || !NurseAlertService.onDuty(this)) return;
                // Only a new call may sound the full alarm; repeats, reminders and "still waiting" chime.
                String ev = d.get("event");
                boolean reminder = ev != null && !"call_activated".equals(ev);
                CloudAlerts.postCall(this, deviceId, callId, title, body, false);
                long ms = AlertPolicy.decide(this, !reminder, CloudAlerts.ALARM_MS, CloudAlerts.SHORT_MS);
                if (ms > 0) CloudAlerts.ring(this, ms);
                break;
            }
            case "cleared": {
                String callId = d.get("callId");
                if (callId == null) return;
                CloudAlerts.cancel(this, CloudAlerts.notificationId(deviceId, callId));
                CloudAlerts.stopRinging();
                break;
            }
            case "offline": {
                // Same setting and snooze as the local "receiver not reachable" alert.
                if ("off".equals(NurseAlertService.offlineAlertMode(this))) break;
                CloudAlerts.postStatus(this, statusId(deviceId), orEmpty(d.get("title"), "Receiver offline"), orEmpty(d.get("body"), name), true);
                if (NurseAlertService.offlineSoundDue(this)) CloudAlerts.ring(this, CloudAlerts.SHORT_MS);
                break;
            }
            case "online":
            case "linked":
                CloudAlerts.postStatus(this, statusId(deviceId), orEmpty(d.get("title"), "Receiver online"), orEmpty(d.get("body"), name));
                break;
            case "test":
                CloudAlerts.postCall(this, deviceId, "test", "Test alert", name + ": alerts reach this phone.", false);
                CloudAlerts.ring(this, CloudAlerts.SHORT_MS * 2);
                break;
            default:
                break;
        }
    }

    @Override
    public void onNewToken(@NonNull String token) {
        CloudAlerts.prefs(this).edit().putString("token", token).apply();
        // Tell the bridge for every followed receiver, so alarms keep reaching this phone.
        new Thread(() -> {
            try {
                org.json.JSONArray homes = new org.json.JSONArray(CloudAlerts.prefs(this).getString("homes", "[]"));
                String phoneId = CloudAlerts.prefs(this).getString("phoneId", "");
                String phoneName = CloudAlerts.prefs(this).getString("phoneName", "Phone");
                for (int i = 0; i < homes.length(); i++) {
                    JSONObject h = homes.getJSONObject(i);
                    JSONObject body = new JSONObject()
                        .put("deviceId", h.getString("deviceId"))
                        .put("phoneId", phoneId)
                        .put("phoneName", phoneName)
                        .put("fcmToken", token);
                    try {
                        CloudAlerts.post(this, "/v1/phone", h.getString("key"), body);
                    } catch (Exception ignored) {
                        // the app sends it again when opened
                    }
                }
            } catch (Exception ignored) {
            }
        }).start();
    }

    private static int statusId(String deviceId) {
        return 3000 + (deviceId.hashCode() & 0xfff);
    }

    private static String orEmpty(String v, String fallback) {
        return v == null || v.isEmpty() ? (fallback == null ? "" : fallback) : v;
    }
}
