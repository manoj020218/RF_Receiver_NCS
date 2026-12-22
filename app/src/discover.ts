import { Capacitor, registerPlugin } from "@capacitor/core";

import { receiverApi, type Device } from "./api";

type WifiPlugin = { wifiAddress(): Promise<{ ip?: string; prefix?: number }> };
const Wifi = registerPlugin<WifiPlugin>("NurseAlert");

export type Found = { host: string; device: Device };

/** The phone's own Wi-Fi IPv4 address (Android), or null. */
export async function phoneWifiIp(): Promise<string | null> {
  if (Capacitor.getPlatform() !== "android") return null;
  try {
    const r = await Wifi.wifiAddress();
    return r.ip ?? null;
  } catch {
    return null;
  }
}

/**
 * Finds SmartCall receivers on the phone's Wi-Fi: asks every address of its /24 network for
 * /api/v1/device (always open, even with an access PIN), 32 at a time. About 5-10 s.
 */
export async function findReceivers(onProgress?: (fraction: number) => void, extraHosts: string[] = []): Promise<Found[]> {
  const ip = await phoneWifiIp();
  const hosts = new Set<string>(extraHosts);
  if (ip) {
    const base = ip.split(".").slice(0, 3).join(".");
    for (let i = 1; i < 255; i += 1) if (`${base}.${i}` !== ip) hosts.add(`${base}.${i}`);
  }
  const list = [...hosts];
  const found: Found[] = [];
  let done = 0;
  let next = 0;
  const worker = async () => {
    while (next < list.length) {
      const host = list[next++]!;
      try {
        const device = await receiverApi(host).probeQuick();
        if (device?.deviceId && /smartcall/i.test(device.productName ?? "")) found.push({ host, device });
      } catch {
        // nothing there
      }
      done += 1;
      onProgress?.(done / list.length);
    }
  };
  await Promise.all(Array.from({ length: Math.min(32, list.length) }, worker));
  return found.sort((a, b) => a.device.deviceId.localeCompare(b.device.deviceId));
}
