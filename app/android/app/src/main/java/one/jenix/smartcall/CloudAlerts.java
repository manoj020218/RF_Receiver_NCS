package one.jenix.smartcall;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.media.AudioAttributes;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.util.Log;
import androidx.core.app.NotificationCompat;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Cloud alerts (home care): what a push from the SmartCall bridge does on this phone.
 * The alarm is played by the app on the ALARM stream (Xiaomi / HyperOS keep notification
 * sounds of new apps silent; the alarm stream is not muted that way), with a notification
 * carrying Attend and Silence. Homes (receivers) this phone follows are stored by the app
 * through CloudAlertsPlugin.
 */
final class CloudAlerts {
    static final String TAG = "CloudAlerts";
    static final String PREFS = "cloud_alerts";
    static final String CH_CLOUD = "cloud-alarm";
    static final String CH_STATUS = "cloud-status";
    static final String ACTION_ATTEND = "one.jenix.smartcall.CLOUD_ATTEND";
    static final String ACTION_SILENCE = "one.jenix.smartcall.CLOUD_SILENCE";
    static final String ACTION_SNOOZE_OFFLINE = "one.jenix.smartcall.CLOUD_SNOOZE_OFFLINE";
    static final long ALARM_MS = 8000;
    static final long SHORT_MS = 2500;

    private static final Handler main = new Handler(Looper.getMainLooper());
    private static MediaPlayer player;
    private static PowerManager.WakeLock wake;
    private static final Runnable stopper = CloudAlerts::stopRinging;

    private CloudAlerts() {}

    static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    static String baseUrl(Context c) {
        return prefs(c).getString("baseUrl", "https://smartcall.jenix.in/cloud");
    }

    /** The followed home for this receiver, or null: {deviceId, key, name}. */
    static JSONObject home(Context c, String deviceId) {
        try {
            JSONArray homes = new JSONArray(prefs(c).getString("homes", "[]"));
            for (int i = 0; i < homes.length(); i++) {
                JSONObject h = homes.optJSONObject(i);
                if (h != null && deviceId != null && deviceId.equals(h.optString("deviceId"))) return h;
            }
        } catch (Exception ignored) {
        }
        return null;
    }

    static int notificationId(String deviceId, String callId) {
        return 2000 + ((deviceId + "/" + callId).hashCode() & 0xffff);
    }

    // ---- alarm ----

    static void ring(Context context, long ms) {
        Context c = context.getApplicationContext();
        if (System.currentTimeMillis() < NurseAlertService.prefs(c).getLong("mutedUntil", 0)) return;
        main.post(() -> {
            stopRinging();
            PowerManager pm = (PowerManager) c.getSystemService(Context.POWER_SERVICE);
            wake = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "jenix:cloud-alarm");
            wake.acquire(ms + 2000);
            try {
                AudioManager am = (AudioManager) c.getSystemService(Context.AUDIO_SERVICE);
                int max = am.getStreamMaxVolume(AudioManager.STREAM_ALARM);
                if (am.getStreamVolume(AudioManager.STREAM_ALARM) < max * 0.6) {
                    am.setStreamVolume(AudioManager.STREAM_ALARM, (int) Math.ceil(max * 0.6), 0);
                }
            } catch (Exception ignored) {
                // some phones refuse in Do Not Disturb
            }
            try {
                player = new MediaPlayer();
                player.setAudioAttributes(new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_ALARM)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                    .build());
                player.setDataSource(c, Uri.parse("android.resource://" + c.getPackageName() + "/" + AlertPolicy.soundRes(c)));
                player.setLooping(true);
                player.prepare();
                player.start();
                main.postDelayed(stopper, ms);
            } catch (Exception e) {
                Log.w(TAG, "alarm sound failed", e);
                stopRinging();
            }
            Vibrator v = (Vibrator) c.getSystemService(Context.VIBRATOR_SERVICE);
            if (v != null && v.hasVibrator()) {
                long[] pattern = ms >= ALARM_MS ? new long[] {0, 700, 300, 700, 300, 700, 300, 700, 300, 700} : new long[] {0, 250, 150, 250};
                if (Build.VERSION.SDK_INT >= 26) {
                    v.vibrate(VibrationEffect.createWaveform(pattern, -1),
                        new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).build());
                } else {
                    v.vibrate(pattern, -1);
                }
            }
        });
    }

    static void stopRinging() {
        main.removeCallbacks(stopper);
        if (player != null) {
            try {
                player.stop();
            } catch (IllegalStateException ignored) {
            }
            player.release();
            player = null;
        }
        if (wake != null && wake.isHeld()) wake.release();
        wake = null;
    }

    // ---- notifications ----

    static void channels(Context c) {
        if (Build.VERSION.SDK_INT < 26) return;
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        if (nm.getNotificationChannel(CH_CLOUD) == null) {
            NotificationChannel ch = new NotificationChannel(CH_CLOUD, "Calls from home (cloud)", NotificationManager.IMPORTANCE_HIGH);
            ch.setDescription("SOS and help calls arriving over the internet (sound played by the app on the alarm volume)");
            ch.setSound(null, null);
            ch.enableVibration(false);
            ch.setLockscreenVisibility(Notification.VISIBILITY_PUBLIC);
            ch.setBypassDnd(true);
            nm.createNotificationChannel(ch);
        }
        if (nm.getNotificationChannel(CH_STATUS) == null) {
            NotificationChannel ch = new NotificationChannel(CH_STATUS, "Receiver online / offline", NotificationManager.IMPORTANCE_DEFAULT);
            ch.setDescription("The receiver at home lost or got back its internet or power");
            nm.createNotificationChannel(ch);
        }
    }

    static PendingIntent openApp(Context c) {
        Intent open = c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());
        if (open == null) open = new Intent(c, MainActivity.class);
        open.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_NEW_TASK);
        return PendingIntent.getActivity(c, 40, open, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    static void postCall(Context c, String deviceId, String callId, String title, String body, boolean silent) {
        channels(c);
        int id = notificationId(deviceId, callId);
        Intent attend = new Intent(c, CloudActionReceiver.class).setAction(ACTION_ATTEND)
            .putExtra("deviceId", deviceId).putExtra("callId", callId);
        Intent silence = new Intent(c, CloudActionReceiver.class).setAction(ACTION_SILENCE)
            .putExtra("deviceId", deviceId).putExtra("callId", callId)
            .putExtra("title", title).putExtra("body", body);
        int flags = PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE;
        NotificationCompat.Builder b = new NotificationCompat.Builder(c, CH_CLOUD)
            .setSmallIcon(R.drawable.ic_stat_nurse)
            .setColor(0xFFEB5757)
            .setContentTitle(title)
            .setContentText(body)
            .setStyle(new NotificationCompat.BigTextStyle().bigText(body))
            .setPriority(NotificationCompat.PRIORITY_MAX)
            .setCategory(NotificationCompat.CATEGORY_ALARM)
            .setVisibility(NotificationCompat.VISIBILITY_PUBLIC)
            .setContentIntent(openApp(c))
            .setDeleteIntent(PendingIntent.getBroadcast(c, id + 1, new Intent(c, CloudActionReceiver.class).setAction(ACTION_SILENCE), flags))
            .addAction(0, "Attend", PendingIntent.getBroadcast(c, id, attend, flags))
            .setSilent(silent);
        if (!silent) b.addAction(0, "Silence", PendingIntent.getBroadcast(c, id + 2, silence, flags));
        notify(c, id, b.build());
    }

    static void postStatus(Context c, int id, String title, String body) {
        postStatus(c, id, title, body, false);
    }

    static void postStatus(Context c, int id, String title, String body, boolean snoozable) {
        channels(c);
        NotificationCompat.Builder b = new NotificationCompat.Builder(c, CH_STATUS)
            .setSmallIcon(R.drawable.ic_stat_nurse)
            .setContentTitle(title)
            .setContentText(body)
            .setStyle(new NotificationCompat.BigTextStyle().bigText(body))
            .setContentIntent(openApp(c))
            .setAutoCancel(true);
        if (snoozable) {
            Intent snooze = new Intent(c, CloudActionReceiver.class).setAction(ACTION_SNOOZE_OFFLINE).putExtra("notificationId", id);
            b.addAction(0, "Snooze 8 h", PendingIntent.getBroadcast(c, id, snooze, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE));
        }
        notify(c, id, b.build());
    }

    static void cancel(Context c, int id) {
        ((NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE)).cancel(id);
    }

    private static void notify(Context c, int id, Notification n) {
        try {
            ((NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE)).notify(id, n);
        } catch (SecurityException ignored) {
            // notifications not allowed
        }
    }

    // ---- bridge API ----

    static String post(Context c, String path, String key, JSONObject body) throws IOException {
        HttpURLConnection conn = (HttpURLConnection) new URL(baseUrl(c) + path).openConnection();
        try {
            byte[] bytes = body.toString().getBytes(StandardCharsets.UTF_8);
            conn.setConnectTimeout(8000);
            conn.setReadTimeout(8000);
            conn.setRequestMethod("POST");
            conn.setDoOutput(true);
            conn.setRequestProperty("Content-Type", "application/json");
            if (key != null) conn.setRequestProperty("Authorization", "Bearer " + key);
            conn.setFixedLengthStreamingMode(bytes.length);
            try (OutputStream out = conn.getOutputStream()) {
                out.write(bytes);
            }
            int code = conn.getResponseCode();
            InputStream in = code < 400 ? conn.getInputStream() : conn.getErrorStream();
            ByteArrayOutputStream buf = new ByteArrayOutputStream();
            if (in != null) {
                try (InputStream s = in) {
                    byte[] chunk = new byte[2048];
                    int n;
                    while ((n = s.read(chunk)) > 0) buf.write(chunk, 0, n);
                }
            }
            if (code >= 400) throw new IOException("HTTP " + code + " " + buf.toString("UTF-8"));
            return buf.toString("UTF-8");
        } finally {
            conn.disconnect();
        }
    }
}
