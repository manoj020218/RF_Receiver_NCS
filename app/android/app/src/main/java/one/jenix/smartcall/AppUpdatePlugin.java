package one.jenix.smartcall;

import android.Manifest;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import androidx.core.app.ActivityCompat;
import androidx.core.app.NotificationManagerCompat;
import androidx.core.content.ContextCompat;
import com.getcapacitor.JSObject;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import com.google.android.play.core.appupdate.AppUpdateInfo;
import com.google.android.play.core.appupdate.AppUpdateManager;
import com.google.android.play.core.appupdate.AppUpdateManagerFactory;
import com.google.android.play.core.appupdate.AppUpdateOptions;
import com.google.android.play.core.install.model.AppUpdateType;
import com.google.android.play.core.install.model.UpdateAvailability;

/**
 * App updates from Google Play (Play In-App Updates API).
 * check()  - is a newer version on Play? (only works when the app was installed from Play)
 * start()  - Play's full-screen update; falls back to the store page
 * openStore(), notificationsAllowed(), requestNotifications(), clearNotice()
 */
@CapacitorPlugin(name = "AppUpdate")
public class AppUpdatePlugin extends Plugin {
    private AppUpdateInfo lastInfo;

    private AppUpdateManager manager() {
        return AppUpdateManagerFactory.create(getContext());
    }

    @PluginMethod
    public void check(PluginCall call) {
        manager().getAppUpdateInfo()
            .addOnSuccessListener(info -> {
                lastInfo = info;
                boolean available = info.updateAvailability() == UpdateAvailability.UPDATE_AVAILABLE
                    || info.updateAvailability() == UpdateAvailability.DEVELOPER_TRIGGERED_UPDATE_IN_PROGRESS;
                JSObject out = new JSObject();
                out.put("available", available);
                out.put("availableVersionCode", info.availableVersionCode());
                out.put("immediateAllowed", info.isUpdateTypeAllowed(AppUpdateType.IMMEDIATE));
                call.resolve(out);
                // (no background update notice in SmartCall)
            })
            .addOnFailureListener(e -> {
                // Not installed from Play, no Play Store, offline: just "no update".
                JSObject out = new JSObject();
                out.put("available", false);
                out.put("error", e.getMessage());
                call.resolve(out);
            });
    }

    @PluginMethod
    public void start(PluginCall call) {
        if (lastInfo != null && lastInfo.isUpdateTypeAllowed(AppUpdateType.IMMEDIATE) && getActivity() != null) {
            try {
                manager().startUpdateFlow(lastInfo, getActivity(), AppUpdateOptions.newBuilder(AppUpdateType.IMMEDIATE).build());
                call.resolve();
                return;
            } catch (RuntimeException ignored) {
                // Fall through to the store page.
            }
        }
        openStorePage();
        call.resolve();
    }

    @PluginMethod
    public void openStore(PluginCall call) {
        openStorePage();
        call.resolve();
    }

    private void openStorePage() {
        String pkg = getContext().getPackageName();
        Intent intent = new Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=" + pkg));
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            getContext().startActivity(intent);
        } catch (RuntimeException e) {
            Intent web = new Intent(Intent.ACTION_VIEW, Uri.parse("https://play.google.com/store/apps/details?id=" + pkg));
            web.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            getContext().startActivity(web);
        }
    }

    @PluginMethod
    public void notificationsAllowed(PluginCall call) {
        JSObject out = new JSObject();
        out.put("allowed", NotificationManagerCompat.from(getContext()).areNotificationsEnabled());
        call.resolve(out);
    }

    /** Android 13+: shows the system "Allow notifications?" dialog. */
    @PluginMethod
    public void requestNotifications(PluginCall call) {
        if (Build.VERSION.SDK_INT >= 33 && getActivity() != null
            && ContextCompat.checkSelfPermission(getContext(), Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            ActivityCompat.requestPermissions(getActivity(), new String[] { Manifest.permission.POST_NOTIFICATIONS }, 4201);
        }
        call.resolve();
    }

    @PluginMethod
    public void clearNotice(PluginCall call) {
        // (no background update notice in SmartCall)
        call.resolve();
    }
}
