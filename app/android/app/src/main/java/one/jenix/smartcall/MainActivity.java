package one.jenix.smartcall;

import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.os.Bundle;
import com.getcapacitor.BridgeActivity;

public class MainActivity extends BridgeActivity {
    private ConnectivityManager connectivity;
    private Network boundWifi;

    /**
     * The receiver hotspot (JNX-RFNC-xxxx) has no internet. Many phones then send app traffic
     * over mobile data, so 192.168.4.1 cannot be reached although the phone shows the Wi-Fi as
     * connected. While the phone is on a Wi-Fi without internet, route this app through that Wi-Fi.
     * Same approach as the Jenix Pixel app.
     */
    private final ConnectivityManager.NetworkCallback wifiCallback = new ConnectivityManager.NetworkCallback() {
        @Override
        public void onCapabilitiesChanged(Network network, NetworkCapabilities capabilities) {
            boolean internet = capabilities.hasCapability(NetworkCapabilities.NET_CAPABILITY_VALIDATED);
            if (!internet && !network.equals(boundWifi)) {
                if (connectivity.bindProcessToNetwork(network)) {
                    boundWifi = network;
                    android.util.Log.i("JenixWifi", "Wi-Fi without internet: app routed through it (receiver hotspot)");
                }
            } else if (internet && network.equals(boundWifi)) {
                connectivity.bindProcessToNetwork(null);
                boundWifi = null;
            }
        }

        @Override
        public void onLost(Network network) {
            if (network.equals(boundWifi)) {
                connectivity.bindProcessToNetwork(null);
                boundWifi = null;
            }
        }
    };

    @Override
    public void onCreate(Bundle savedInstanceState) {
        registerPlugin(RingerModePlugin.class);
        registerPlugin(NurseAlertPlugin.class);
        registerPlugin(AppUpdatePlugin.class);
        registerPlugin(CloudAlertsPlugin.class);
        super.onCreate(savedInstanceState);
        connectivity = getSystemService(ConnectivityManager.class);
        try {
            NetworkRequest wifi = new NetworkRequest.Builder().addTransportType(NetworkCapabilities.TRANSPORT_WIFI).build();
            connectivity.registerNetworkCallback(wifi, wifiCallback);
        } catch (RuntimeException ignored) {
            // No network service: the app still works on phones that keep the Wi-Fi route.
        }
    }

    @Override
    public void onDestroy() {
        try { connectivity.unregisterNetworkCallback(wifiCallback); } catch (RuntimeException ignored) { }
        super.onDestroy();
    }
}
