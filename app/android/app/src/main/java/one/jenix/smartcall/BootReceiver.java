package one.jenix.smartcall;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import androidx.core.content.ContextCompat;

/** Starts the background call watch again after a reboot or an app update, if it was on. */
public class BootReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        String action = intent.getAction();
        if (!Intent.ACTION_BOOT_COMPLETED.equals(action) && !Intent.ACTION_MY_PACKAGE_REPLACED.equals(action)) return;
        if (!NurseAlertService.prefs(context).getBoolean("enabled", false)) return;
        try {
            ContextCompat.startForegroundService(context, new Intent(context, NurseAlertService.class));
        } catch (RuntimeException ignored) {
            // Android refused a background start: it begins again when the app is opened.
        }
    }
}
