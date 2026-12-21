package one.jenix.smartcall;

import android.content.Context;
import android.content.SharedPreferences;

/**
 * Keeps the phone calm when many calls come in: a full alarm at most once a minute, then a
 * short chime at most every 20 s; repeat presses and reminders chime at most every 2 min.
 * Everything else still shows as a notification. Shared by the local watch and cloud pushes.
 */
final class AlertPolicy {
    static final long FULL_GAP_MS = 60_000;
    static final long ANY_GAP_MS = 20_000;
    static final long REPEAT_GAP_MS = 120_000;
    static final long GENTLE_MAX_MS = 3_000;

    private AlertPolicy() { }

    /** How long to sound for this alert: fullMs, shortMs or 0 (notification only). */
    static synchronized long decide(Context c, boolean newCall, long fullMs, long shortMs) {
        SharedPreferences p = NurseAlertService.prefs(c);
        long now = System.currentTimeMillis();
        long lastFull = p.getLong("lastFullRingAt", 0);
        long lastAny = p.getLong("lastRingAt", 0);
        long ms;
        if (newCall && now - lastFull >= FULL_GAP_MS) ms = fullMs;
        else if (newCall && now - lastAny >= ANY_GAP_MS) ms = shortMs;
        else if (!newCall && now - lastAny >= REPEAT_GAP_MS) ms = shortMs;
        else return 0;
        SharedPreferences.Editor e = p.edit().putLong("lastRingAt", now);
        if (ms == fullMs) e.putLong("lastFullRingAt", now);
        e.apply();
        return gentle(c) ? Math.min(ms, GENTLE_MAX_MS) : ms;
    }

    /** "gentle" = soft two-note chime instead of the alarm tone. */
    static boolean gentle(Context c) {
        return "gentle".equals(NurseAlertService.prefs(c).getString("alarmSound", "alarm"));
    }

    static int soundRes(Context c) {
        return gentle(c) ? R.raw.nurse_chime : R.raw.nurse_alarm;
    }
}
