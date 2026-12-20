/**
 * App updates from Google Play (native AppUpdatePlugin, Play In-App Updates API).
 * Only reports updates when the app was installed from Google Play; on other
 * builds check() simply says "no update".
 */
import { App as CapApp } from "@capacitor/app";
import { Capacitor, registerPlugin } from "@capacitor/core";
import { useCallback, useEffect, useState } from "react";

interface AppUpdateNative {
  check(): Promise<{ available: boolean; availableVersionCode?: number; immediateAllowed?: boolean; error?: string }>;
  start(): Promise<void>;
  openStore(): Promise<void>;
  notificationsAllowed(): Promise<{ allowed: boolean }>;
  requestNotifications(): Promise<void>;
  clearNotice(): Promise<void>;
}

const AppUpdate = registerPlugin<AppUpdateNative>("AppUpdate");
const native = () => Capacitor.isNativePlatform();

export function startUpdate(): void {
  if (native()) void AppUpdate.start().catch(() => undefined);
}

export async function notificationsAllowed(): Promise<boolean> {
  if (!native()) return false;
  try {
    return (await AppUpdate.notificationsAllowed()).allowed;
  } catch {
    return false;
  }
}

export async function requestNotifications(): Promise<void> {
  if (native()) await AppUpdate.requestNotifications().catch(() => undefined);
}

/** Checks Play when the app starts and whenever it comes back to the front. */
export function useAppUpdate(): { available: boolean; versionCode?: number } {
  const [state, setState] = useState<{ available: boolean; versionCode?: number }>({ available: false });
  const check = useCallback(() => {
    if (!native()) return;
    AppUpdate.check()
      .then((r) => setState({ available: r.available, versionCode: r.availableVersionCode }))
      .catch(() => undefined);
  }, []);
  useEffect(() => {
    check();
    if (!native()) return;
    const sub = CapApp.addListener("resume", check);
    return () => {
      void sub.then((s) => s.remove());
    };
  }, [check]);
  return state;
}
