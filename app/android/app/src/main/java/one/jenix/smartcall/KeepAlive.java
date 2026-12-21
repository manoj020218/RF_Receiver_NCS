package one.jenix.smartcall;

import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.SystemClock;

/**
 * Brings the background call watch back when Android or the phone maker kills it (same approach as Guard Patrol):
 *  - about 2 s after the app is swiped away from Recents (onTaskRemoved),
 *  - and a check every 15 minutes while "Ring when the app is closed" is on.
 * Starting a foreground service from the background needs the battery exemption (Android 12+), and on
 * Xiaomi / Oppo / Vivo phones "Autostart" must be allowed. "Force stop" in Android settings blocks all of this
 * until the app is opened again; nothing can work around that.
 */
final class KeepAlive {
    static final String ACTION = "one.jenix.smartcall.KEEPALIVE";

    private KeepAlive() {}

    private static PendingIntent pending(Context ctx, int code) {
        Intent i = new Intent(ctx, BootReceiver.class).setAction(ACTION);
        return PendingIntent.getBroadcast(ctx, code, i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    static void restartSoon(Context ctx) {
        AlarmManager am = (AlarmManager) ctx.getSystemService(Context.ALARM_SERVICE);
        if (am == null) return;
        long at = SystemClock.elapsedRealtime() + 2_000;
        if (Build.VERSION.SDK_INT >= 23) am.setAndAllowWhileIdle(AlarmManager.ELAPSED_REALTIME_WAKEUP, at, pending(ctx, 1));
        else am.set(AlarmManager.ELAPSED_REALTIME_WAKEUP, at, pending(ctx, 1));
    }

    static void scheduleChecks(Context ctx) {
        AlarmManager am = (AlarmManager) ctx.getSystemService(Context.ALARM_SERVICE);
        if (am == null) return;
        am.setInexactRepeating(AlarmManager.ELAPSED_REALTIME_WAKEUP,
                SystemClock.elapsedRealtime() + AlarmManager.INTERVAL_FIFTEEN_MINUTES,
                AlarmManager.INTERVAL_FIFTEEN_MINUTES, pending(ctx, 2));
    }

    static void cancelChecks(Context ctx) {
        AlarmManager am = (AlarmManager) ctx.getSystemService(Context.ALARM_SERVICE);
        if (am != null) am.cancel(pending(ctx, 2));
    }
}
