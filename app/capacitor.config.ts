import type { CapacitorConfig } from '@capacitor/cli';

// Same shape as the Jenix Pixel app: plain http scheme so the WebView can call
// the bell at http://192.168.4.1 / its LAN IP without mixed-content blocks.
const config: CapacitorConfig = {
  appId: 'one.jenix.nursecall',
  appName: 'Jenix Nurse Call',
  webDir: 'dist',
  server: { androidScheme: 'http', cleartext: true },
  android: { allowMixedContent: true },
};

export default config;
