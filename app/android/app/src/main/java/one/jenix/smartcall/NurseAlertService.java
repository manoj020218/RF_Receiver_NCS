package one.jenix.smartcall;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ServiceInfo;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.util.Log;
import android.widget.Toast;
import androidx.core.app.NotificationCompat;
import androidx.core.app.ServiceCompat;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Watches the nurse call receiver while the app is closed or the phone is locked:
 * polls the open calls every 3 s over Wi-Fi, and for a new or late call plays the
 * alarm (alarm volume, so it sounds on silent too), vibrates and posts a notification
 * with an Attend button. A repeat press gives a short reminder. Runs as a foreground
 * service (connected device) with a small permanent notification, and starts again
 * after a reboot when it was on.
 */
public class NurseAlertService extends Service {
    static final String TAG = "NurseAlert";
    static final String PREFS = "nurse_alert";
    static final String ACTION_STOP = "one.jenix.smartcall.STOP";
    static final String ACTION_ATTEND = "one.jenix.smartcall.ATTEND";
    static final String ACTION_SILENCE = "one.jenix.smartcall.SILENCE";
    static final String ACTION_SNOOZE_OFFLINE = "one.jenix.smartcall.SNOOZE_OFFLINE";
    static final String EXTRA_CALL = "callId";

    static final String CH_WATCH = "nurse-watch";
    static final String CH_ALARM = "nurse-alarm";
    static final int ID_WATCH = 1;
    static final int ID_OFFLINE = 2;

    static final long POLL_MS = 3000;
    static final long OFFLINE_ALERT_MS = 120000;
    /** "Receiver not reachable" rings at most once in this time; later drops only show a silent notice. */
    static final long OFFLINE_SOUND_GAP_MS = 12L * 60 * 60 * 1000;
    static final long OFFLINE_SNOOZE_MS = 8L * 60 * 60 * 1000;
    static final long ALARM_MS = 6000;
    static final long REMINDER_MS = 1500;

    static volatile boolean running = false;
    /** Last time the local watch reached the receiver (cloud pushes then leave the alarm to it). */
    static volatile long localOkAt = 0;

    private HandlerThread thread;
    private Handler worker;
    private final Handler main = new Handler(Looper.getMainLooper());
    private PowerManager.WakeLock wakeLock;
    private WifiManager.WifiLock wifiLock;
    private MediaPlayer player;
    private NotificationManager notifications;

    /** callId -> {pressCount, overdue} from the last poll; null until the first answer. */
    private Map<String, int[]> known = null;
    private int failures = 0;
    private int hostIndex = 0;
    /** Address whose /device answered with this receiver's ID (another receiver may sit at 192.168.4.1). */
    private String verifiedHost = null;
    private long offlineSince = 0;
    private boolean offlineNotified = false;

    private final Runnable pollTask = new Runnable() {
        @Override
        public void run() {
            try {
                poll();
            } catch (RuntimeException e) {
                Log.w(TAG, "poll failed", e);
            }
            worker.postDelayed(this, POLL_MS);
        }
    };

    private final Runnable stopRing = this::stopRinging;

    static SharedPreferences prefs(Context context) {
        return context.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    @Override
    public void onCreate() {
        super.onCreate();
        notifications = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        createChannels();
        thread = new HandlerThread("nurse-alert");
        thread.start();
        worker = new Handler(thread.getLooper());
        // Keep the CPU and Wi-Fi awake between polls, or Android stops the watch when the screen is off.
        PowerManager power = (PowerManager) getSystemService(Context.POWER_SERVICE);
        wakeLock = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "jenix:nurse-watch");
        wakeLock.setReferenceCounted(false);
        wakeLock.acquire();
        WifiManager wifi = (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        if (wifi != null) {
            wifiLock = wifi.createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "jenix:nurse-watch");
            wifiLock.setReferenceCounted(false);
            wifiLock.acquire();
        }
        known = loadSnapshot();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String action = intent == null ? null : intent.getAction();
        if (ACTION_STOP.equals(action) || !prefs(this).getBoolean("enabled", false)) {
            if (ACTION_STOP.equals(action)) prefs(this).edit().putBoolean("enabled", false).apply();
            KeepAlive.cancelChecks(this);
            // startForeground must still be called once when started as a foreground service.
            startInForeground(watchNotification("Stopping…"));
            stopSelf();
            return START_NOT_STICKY;
        }
        startInForeground(watchNotification("Connecting to the receiver…"));
        running = true;
        KeepAlive.scheduleChecks(this);
        if (ACTION_SNOOZE_OFFLINE.equals(action)) {
            snoozeOffline(this);
        } else if (ACTION_SILENCE.equals(action)) {
            main.post(this::stopRinging);
        } else if (ACTION_ATTEND.equals(action)) {
            final String callId = intent.getStringExtra(EXTRA_CALL);
            main.post(this::stopRinging);
            if (callId != null) worker.post(() -> attend(callId));
        } else {
            // Start or settings changed: rotate from the first (last working) address again.
            hostIndex = 0;
            failures = 0;
        }
        worker.removeCallbacks(pollTask);
        worker.post(pollTask);
        return START_STICKY;
    }

    private void startInForeground(Notification notification) {
        int type = Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q ? ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE : 0;
        ServiceCompat.startForeground(this, ID_WATCH, notification, type);
    }

    /** App swiped away from Recents: some phones kill the service with it, so ask to be started again. */
    @Override
    public void onTaskRemoved(Intent rootIntent) {
        if (prefs(this).getBoolean("enabled", false)) KeepAlive.restartSoon(this);
        super.onTaskRemoved(rootIntent);
    }

    @Override
    public void onDestroy() {
        running = false;
        worker.removeCallbacksAndMessages(null);
        thread.quitSafely();
        stopRinging();
        if (wakeLock != null && wakeLock.isHeld()) wakeLock.release();
        if (wifiLock != null && wifiLock.isHeld()) wifiLock.release();
        notifications.cancel(ID_OFFLINE);
        // Killed while still switched on (memory cleaner, maker battery saver): come back shortly.
        if (prefs(this).getBoolean("enabled", false)) KeepAlive.restartSoon(this);
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    // ---- polling ----

    private List<String> hosts() {
        List<String> out = new ArrayList<>();
        try {
            JSONArray list = new JSONArray(prefs(this).getString("hosts", "[]"));
            for (int i = 0; i < list.length(); i++) {
                String h = list.optString(i, "");
                if (!h.isEmpty() && !out.contains(h)) out.add(h);
            }
        } catch (Exception ignored) {
        }
        return out;
    }

    private List<String> wards() {
        List<String> out = new ArrayList<>();
        try {
            JSONArray list = new JSONArray(prefs(this).getString("wards", "[]"));
            for (int i = 0; i < list.length(); i++) out.add(list.optString(i, ""));
        } catch (Exception ignored) {
        }
        return out;
    }

    private void poll() {
        List<String> hosts = hosts();
        if (hosts.isEmpty()) {
            updateWatch("No receiver set up");
            return;
        }
        String host = hosts.get(hostIndex % hosts.size());
        JSONArray calls;
        try {
            if (!host.equals(verifiedHost)) {
                String id = new JSONObject(http("GET", host, "/api/v1/device", null, 2500)).optString("deviceId", "");
                String want = prefs(this).getString("deviceId", "");
                if (!want.isEmpty() && !want.equals(id)) throw new java.io.IOException("other receiver at " + host);
                verifiedHost = host;
            }
            calls = new JSONObject(http("GET", host, "/api/v1/calls/active", null, 2500)).optJSONArray("calls");
            if (calls == null) calls = new JSONArray();
        } catch (Exception e) {
            onUnreachable(hosts.size());
            return;
        }
        failures = 0;
        localOkAt = System.currentTimeMillis();
        offlineSince = 0;
        if (offlineNotified) {
            offlineNotified = false;
            notifications.cancel(ID_OFFLINE);
        }
        process(calls);
    }

    private void onUnreachable(int hostCount) {
        failures++;
        if (failures >= 2 && hostCount > 1) {
            hostIndex++;
            failures = 0;
        }
        long now = System.currentTimeMillis();
        if (offlineSince == 0) offlineSince = now;
        updateWatch("Receiver not reachable — check Wi-Fi");
        if (!offlineNotified && now - offlineSince > OFFLINE_ALERT_MS) {
            offlineNotified = true;
            String mode = offlineAlertMode(this);
            if ("off".equals(mode)) return;
            Intent snooze = new Intent(this, NurseAlertService.class).setAction(ACTION_SNOOZE_OFFLINE);
            PendingIntent snoozePi = PendingIntent.getService(this, 4, snooze, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
            Notification n = new NotificationCompat.Builder(this, CH_ALARM)
                .setSmallIcon(R.drawable.ic_stat_nurse)
                .setContentTitle("SmartCall receiver not reachable")
                .setContentText("Calls will not reach this phone. Check the phone's Wi-Fi and the receiver's power.")
                .setStyle(new NotificationCompat.BigTextStyle().bigText(
                    "Calls will not reach this phone. Check the phone's Wi-Fi and the receiver's power."))
                .setPriority(NotificationCompat.PRIORITY_HIGH)
                .setCategory(NotificationCompat.CATEGORY_ERROR)
                .setContentIntent(openAppIntent())
                .addAction(0, "Snooze 8 h", snoozePi)
                .setAutoCancel(true)
                .build();
            notifications.notify(ID_OFFLINE, n);
            if (offlineSoundDue(this)) ring(REMINDER_MS);
        }
    }

    private void process(JSONArray calls) {
        List<String> myWards = wards();
        Map<String, int[]> next = new HashMap<>();
        boolean alarm = false;
        boolean reminder = false;
        int visible = 0;
        boolean duty = onDuty(this);
        for (int i = 0; i < calls.length(); i++) {
            JSONObject call = calls.optJSONObject(i);
            if (call == null) continue;
            String id = call.optString("callId", "");
            if (id.isEmpty()) continue;
            int presses = call.optInt("pressCount", 1);
            boolean overdue = call.optBoolean("overdue", false);
            next.put(id, new int[] {presses, overdue ? 1 : 0});
            String ward = call.optString("wardId", "");
            if (!myWards.isEmpty() && !ward.isEmpty() && !myWards.contains(ward)) continue;
            visible++;
            if (known == null || !duty) continue;   // first answer after install, or off duty: no alarm
            int[] old = known.get(id);
            if (old == null) {
                alarm = true;
                postCall(call, " is calling", false);
            } else if (overdue && old[1] == 0) {
                alarm = true;
                postCall(call, " still waiting", true);
            } else if (presses > old[0]) {
                reminder = true;
                postCall(call, " pressed again (" + presses + "×)", overdue);
            }
        }
        if (known != null) {
            for (String id : known.keySet()) {
                if (!next.containsKey(id)) notifications.cancel(callNotificationId(id));
            }
        }
        known = next;
        saveSnapshot(next);

        if (alarm || reminder) {
            long ms = AlertPolicy.decide(this, alarm, ALARM_MS, REMINDER_MS);
            if (ms > 0) ring(ms);
        }

        String name = prefs(this).getString("receiverName", "Receiver");
        if (!duty) updateWatch("Off duty · no alarms on this phone");
        else updateWatch(visible == 0 ? "No open calls · " + name
            : visible == 1 ? "1 call waiting" : visible + " calls waiting");
    }

    private static int callNotificationId(String callId) {
        return 1000 + (callId.hashCode() & 0xffff);
    }

    private void postCall(JSONObject call, String what, boolean late) {
        String id = call.optString("callId");
        String bed = bedLabel(prefs(this).getString("place", "Bed"), call.optString("bedId", ""), call.optString("remoteName", ""));
        String ward = call.optString("wardId", "");
        String text = buttonLabel(prefs(this).getString("labels", "{}"), call.optInt("buttonType", 2)) + (ward.isEmpty() ? "" : " · " + ward)
            + (late ? " · LATE" : "");

        Intent attend = new Intent(this, NurseAlertService.class).setAction(ACTION_ATTEND).putExtra(EXTRA_CALL, id);
        PendingIntent attendPi = PendingIntent.getService(this, callNotificationId(id), attend,
            PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        Intent silence = new Intent(this, NurseAlertService.class).setAction(ACTION_SILENCE);
        PendingIntent silencePi = PendingIntent.getService(this, 3, silence,
            PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        Notification n = new NotificationCompat.Builder(this, CH_ALARM)
            .setSmallIcon(R.drawable.ic_stat_nurse)
            .setColor(0xFFEB5757)
            .setContentTitle(bed + what)
            .setContentText(text)
            .setPriority(NotificationCompat.PRIORITY_MAX)
            .setCategory(NotificationCompat.CATEGORY_ALARM)
            .setVisibility(NotificationCompat.VISIBILITY_PUBLIC)
            .setContentIntent(openAppIntent())
            .setDeleteIntent(silencePi)
            .addAction(0, "Attend", attendPi)
            .addAction(0, "Silence", silencePi)
            .setOnlyAlertOnce(false)
            .build();
        notifications.notify(callNotificationId(id), n);
    }

    private void attend(String callId) {
        String nurse = prefs(this).getString("nurseName", "");
        try {
            JSONObject body = new JSONObject();
            body.put("callId", callId);
            body.put("attendedBy", nurse);
            body.put("via", "app");
            List<String> hosts = hosts();
            if (hosts.isEmpty()) throw new IOException("no receiver");
            http("POST", hosts.get(hostIndex % hosts.size()), "/api/v1/calls/attend", body.toString(), 4000);
            notifications.cancel(callNotificationId(callId));
            toast("Call marked attended");
        } catch (Exception e) {
            toast("Could not reach the receiver to attend the call");
        }
        worker.removeCallbacks(pollTask);
        worker.post(pollTask);
    }

    // ---- network ----

    /** The Wi-Fi network, even when it has no internet (receiver hotspot) and mobile data is the default. */
    private Network wifiNetwork() {
        ConnectivityManager cm = (ConnectivityManager) getSystemService(Context.CONNECTIVITY_SERVICE);
        if (cm == null) return null;
        for (Network network : cm.getAllNetworks()) {
            NetworkCapabilities caps = cm.getNetworkCapabilities(network);
            if (caps != null && caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)) return network;
        }
        return null;
    }

    private String http(String method, String host, String path, String body, int timeoutMs) throws IOException {
        URL url = new URL("http://" + host + path);
        Network wifi = wifiNetwork();
        HttpURLConnection c = (HttpURLConnection) (wifi != null ? wifi.openConnection(url) : url.openConnection());
        try {
            c.setConnectTimeout(timeoutMs);
            c.setReadTimeout(timeoutMs);
            c.setRequestMethod(method);
            String accessKey = prefs(this).getString("accessKey", "");
            if (!accessKey.isEmpty()) c.setRequestProperty("X-Access-Key", accessKey);
            c.setUseCaches(false);
            if (body != null) {
                byte[] bytes = body.getBytes(StandardCharsets.UTF_8);
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type", "application/json");
                c.setFixedLengthStreamingMode(bytes.length);
                try (OutputStream out = c.getOutputStream()) {
                    out.write(bytes);
                }
            }
            int code = c.getResponseCode();
            InputStream in = code < 400 ? c.getInputStream() : c.getErrorStream();
            ByteArrayOutputStream buffer = new ByteArrayOutputStream();
            if (in != null) {
                try (InputStream stream = in) {
                    byte[] chunk = new byte[4096];
                    int n;
                    while ((n = stream.read(chunk)) > 0) buffer.write(chunk, 0, n);
                }
            }
            if (code >= 400) throw new IOException("HTTP " + code);
            return buffer.toString("UTF-8");
        } finally {
            c.disconnect();
        }
    }

    // ---- alarm ----

    private void ring(long ms) {
        if (System.currentTimeMillis() < prefs(this).getLong("mutedUntil", 0)) return;
        main.post(() -> {
            stopRinging();
            try {
                player = new MediaPlayer();
                player.setAudioAttributes(new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_ALARM)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                    .build());
                player.setDataSource(this, Uri.parse("android.resource://" + getPackageName() + "/" + AlertPolicy.soundRes(this)));
                player.setLooping(true);
                player.prepare();
                player.start();
                main.postDelayed(stopRing, ms);
            } catch (Exception e) {
                Log.w(TAG, "alarm sound failed", e);
                stopRinging();
            }
            vibrate(ms >= ALARM_MS ? new long[] {0, 600, 250, 600, 250, 600, 250, 600} : new long[] {0, 200, 150, 200});
        });
    }

    private void stopRinging() {
        main.removeCallbacks(stopRing);
        if (player != null) {
            try {
                player.stop();
            } catch (IllegalStateException ignored) {
            }
            player.release();
            player = null;
        }
    }

    private void vibrate(long[] pattern) {
        Vibrator vibrator = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if (vibrator == null || !vibrator.hasVibrator()) return;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            vibrator.vibrate(VibrationEffect.createWaveform(pattern, -1),
                new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).build());
        } else {
            vibrator.vibrate(pattern, -1);
        }
    }

    // ---- notifications ----

    private void createChannels() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) return;
        NotificationChannel watch = new NotificationChannel(CH_WATCH, "Watching for calls", NotificationManager.IMPORTANCE_LOW);
        watch.setDescription("Shows while the phone listens for calls in the background");
        watch.setShowBadge(false);
        notifications.createNotificationChannel(watch);
        // The alarm sound is played by the service (alarm volume, length under our control),
        // so the channel itself is silent and does not vibrate twice.
        NotificationChannel alarm = new NotificationChannel(CH_ALARM, "Calls", NotificationManager.IMPORTANCE_HIGH);
        alarm.setDescription("A call button was pressed");
        alarm.setSound(null, null);
        alarm.enableVibration(false);
        alarm.setLockscreenVisibility(Notification.VISIBILITY_PUBLIC);
        alarm.setBypassDnd(true);
        notifications.createNotificationChannel(alarm);
    }

    private PendingIntent openAppIntent() {
        Intent open = getPackageManager().getLaunchIntentForPackage(getPackageName());
        if (open == null) open = new Intent(this, MainActivity.class);
        open.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_NEW_TASK);
        return PendingIntent.getActivity(this, 0, open, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    private Notification watchNotification(String text) {
        Intent stop = new Intent(this, NurseAlertService.class).setAction(ACTION_STOP);
        PendingIntent stopPi = PendingIntent.getService(this, 1, stop, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        return new NotificationCompat.Builder(this, CH_WATCH)
            .setSmallIcon(R.drawable.ic_stat_nurse)
            .setContentTitle("Jenix SmartCall is listening")
            .setContentText(text)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .setShowWhen(false)
            .setPriority(NotificationCompat.PRIORITY_LOW)
            .setContentIntent(openAppIntent())
            .addAction(0, "Stop listening", stopPi)
            .build();
    }

    private String lastWatchText = "";

    private void updateWatch(String text) {
        if (text.equals(lastWatchText)) return;
        lastWatchText = text;
        notifications.notify(ID_WATCH, watchNotification(text));
    }

    private void toast(String text) {
        main.post(() -> Toast.makeText(getApplicationContext(), text, Toast.LENGTH_SHORT).show());
    }

    // ---- state across restarts ----

    private Map<String, int[]> loadSnapshot() {
        String raw = prefs(this).getString("snapshot", null);
        if (raw == null) return null;
        Map<String, int[]> out = new HashMap<>();
        try {
            JSONObject json = new JSONObject(raw);
            JSONArray names = json.names();
            if (names != null) {
                for (int i = 0; i < names.length(); i++) {
                    String id = names.getString(i);
                    JSONArray v = json.getJSONArray(id);
                    out.put(id, new int[] {v.getInt(0), v.getInt(1)});
                }
            }
        } catch (Exception e) {
            return null;
        }
        return out;
    }

    private void saveSnapshot(Map<String, int[]> snapshot) {
        JSONObject json = new JSONObject();
        try {
            for (Map.Entry<String, int[]> e : snapshot.entrySet()) {
                json.put(e.getKey(), new JSONArray().put(e.getValue()[0]).put(e.getValue()[1]));
            }
        } catch (Exception ignored) {
        }
        prefs(this).edit().putString("snapshot", json.toString()).apply();
    }

    // ---- "receiver not reachable" alert (also used for the cloud "offline" push) ----

    /** Off duty (like a disarmed alarm system): this phone does not ring or notify for calls. */
    static boolean onDuty(Context c) {
        long until = prefs(c).getLong("offDutyUntil", 0);
        return until == 0 || (until > 0 && System.currentTimeMillis() >= until);
    }

    /** "sound" (at most once per 12 h), "silent" or "off"; "off" while snoozed or off duty. */
    static String offlineAlertMode(Context c) {
        if (!onDuty(c)) return "off";
        if (System.currentTimeMillis() < prefs(c).getLong("offlineSnoozeUntil", 0)) return "off";
        return prefs(c).getString("offlineAlert", "sound");
    }

    /** True (and remembered) when this offline alert may make a sound. */
    static boolean offlineSoundDue(Context c) {
        if (!"sound".equals(offlineAlertMode(c))) return false;
        long now = System.currentTimeMillis();
        if (now - prefs(c).getLong("offlineRangAt", 0) < OFFLINE_SOUND_GAP_MS) return false;
        prefs(c).edit().putLong("offlineRangAt", now).apply();
        return true;
    }

    static void snoozeOffline(Context c) {
        prefs(c).edit().putLong("offlineSnoozeUntil", System.currentTimeMillis() + OFFLINE_SNOOZE_MS).apply();
        NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
        nm.cancel(ID_OFFLINE);
        Toast.makeText(c.getApplicationContext(), "No “not reachable” alerts for 8 hours", Toast.LENGTH_SHORT).show();
    }

    // ---- labels (same as the app) ----

    static String bedLabel(String place, String bedId, String fallback) {
        String bed = bedId.trim();
        if (bed.isEmpty()) return fallback.isEmpty() ? "Unknown " + place.toLowerCase() : fallback;
        return bed.toLowerCase().startsWith(place.toLowerCase()) ? bed : place + " " + bed;
    }

    static String buttonLabel(String labelsJson, int type) {
        try {
            String label = new JSONObject(labelsJson).optString(String.valueOf(type), "");
            if (!label.isEmpty()) return label;
        } catch (org.json.JSONException ignored) {
            // fall back to the built-in names
        }
        switch (type) {
            case 1: return "SOS / emergency";
            case 3: return "Service";
            case 4: return "Food";
            case 5: return "Water";
            case 6: return "Toilet help";
            case 7: return "Housekeeping";
            case 8: return "Other";
            case 15: return "Medicine";
            default: return "Call";
        }
    }
}
