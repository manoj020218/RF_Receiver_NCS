package one.jenix.nursecall;

import android.content.Context;
import android.media.AudioManager;
import com.getcapacitor.JSObject;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;

/** Tells the app whether the phone is on silent/vibrate, so button sounds stay quiet then. */
@CapacitorPlugin(name = "RingerMode")
public class RingerModePlugin extends Plugin {
    @PluginMethod
    public void get(PluginCall call) {
        AudioManager audio = (AudioManager) getContext().getSystemService(Context.AUDIO_SERVICE);
        int mode = audio == null ? AudioManager.RINGER_MODE_NORMAL : audio.getRingerMode();
        JSObject out = new JSObject();
        out.put("silent", mode != AudioManager.RINGER_MODE_NORMAL);
        call.resolve(out);
    }
}
