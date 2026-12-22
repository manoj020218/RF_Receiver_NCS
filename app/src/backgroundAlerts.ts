import { activeMode, buttonNamesJson } from "./modes";
import { Capacitor, registerPlugin } from "@capacitor/core";

import { HOTSPOT_HOST } from "./api";
import { getMyWards, getNurseName, type SavedReceiver } from "./saved";

/**
 * Android only: NurseAlertService keeps watching the receiver with the app closed or
 * the phone locked, rings the alarm and posts an Attend notification. While it runs it
 * is the only thing that rings, so the open app does not ring a second time.
 */
type State = { running: boolean; enabled: boolean; batteryRestricted: boolean; manufacturer?: string };

type NurseAlertPlugin = {
  start(options: { deviceId: string; hosts: string[]; wards: string[]; receiverName: string; nurseName: string; place: string; labels: string; accessKey?: string }): Promise<State>;
  stop(): Promise<State>;
  status(): Promise<State>;
  mute(options: { minutes: number }): Promise<void>;
  setOfflineAlert(options: { mode?: OfflineAlertMode; snoozeHours?: number; alarmSound?: AlarmSound }): Promise<OfflineAlert>;
  getOfflineAlert(): Promise<OfflineAlert>;
  testSound(): Promise<void>;
  setDuty(options: { offHours: number }): Promise<OfflineAlert>;
  openBatterySettings(): Promise<void>;
  openAutostartSettings(): Promise<void>;
};

/** "Receiver not reachable" alert: sound (at most once per 12 h), silent notice, or none. */
export type OfflineAlertMode = "sound" | "silent" | "off";
export type AlarmSound = "alarm" | "gentle";
export type OfflineAlert = { mode: OfflineAlertMode; snoozedUntil: number; offDutyUntil?: number; alarmSound?: AlarmSound };

/**
 * On / off duty (like arming / disarming an alarm system). Off duty: this phone does not ring
 * or notify for calls, open or closed. 0 = on duty, -1 = off until switched on, else epoch ms.
 */
const DUTY_KEY = "smartcall:off-duty-until";

export function offDutyUntil(): number {
  try {
    const v = Number(window.localStorage.getItem(DUTY_KEY) || 0);
    if (v > 0 && Date.now() >= v) return 0;
    return v;
  } catch {
    return 0;
  }
}

export const onDuty = () => offDutyUntil() === 0;

/** offHours: 0 = on duty, -1 = off until switched back on, n = off for n hours. */
export async function setDuty(offHours: number): Promise<void> {
  const until = offHours === 0 ? 0 : offHours < 0 ? -1 : Date.now() + offHours * 3600000;
  try {
    window.localStorage.setItem(DUTY_KEY, String(until));
  } catch {
    /* ignore */
  }
  if (backgroundSupported()) await NurseAlert.setDuty({ offHours }).catch(() => undefined);
}

export function testCallSound(): void {
  if (backgroundSupported()) void NurseAlert.testSound().catch(() => undefined);
}

export async function getOfflineAlert(): Promise<OfflineAlert> {
  if (!backgroundSupported()) return { mode: "sound", snoozedUntil: 0 };
  return NurseAlert.getOfflineAlert().catch(() => ({ mode: "sound" as const, snoozedUntil: 0 }));
}

export async function setOfflineAlert(options: { mode?: OfflineAlertMode; snoozeHours?: number; alarmSound?: AlarmSound }): Promise<OfflineAlert | null> {
  if (!backgroundSupported()) return null;
  return NurseAlert.setOfflineAlert(options).catch(() => null);
}

const NurseAlert = registerPlugin<NurseAlertPlugin>("NurseAlert");
const PREF = "nursecall:background-alarm";

export const backgroundSupported = () => Capacitor.getPlatform() === "android";

/** On by default on Android; the user can switch it off in Settings. */
export function backgroundWanted(): boolean {
  try {
    return backgroundSupported() && window.localStorage.getItem(PREF) !== "0";
  } catch {
    return backgroundSupported();
  }
}

let active = false;
let current: { receiver: SavedReceiver; host: string } | null = null;

/** True while the service does the ringing (the app then stays quiet). */
export const backgroundActive = () => active;

/** Start or update the watch for the receiver open in the app. */
export async function watchReceiver(receiver: SavedReceiver, host: string): Promise<void> {
  current = { receiver, host };
  if (!backgroundWanted()) return;
  const hosts = [host, receiver.lanIp, receiver.host, HOTSPOT_HOST].filter(
    (h, i, all): h is string => Boolean(h) && all.indexOf(h) === i
  );
  try {
    const state = await NurseAlert.start({
      deviceId: receiver.deviceId,
      hosts,
      wards: getMyWards(receiver.deviceId),
      receiverName: receiver.name,
      nurseName: getNurseName(),
      place: activeMode().place,
      labels: buttonNamesJson(),
      accessKey: receiver.accessKey ?? ""
    });
    active = state.running || state.enabled;
  } catch {
    active = false;
  }
}

/** Ward or nurse name changed: pass it on. */
export function refreshWatch(): void {
  if (current) void watchReceiver(current.receiver, current.host);
}

export async function setBackgroundWanted(on: boolean): Promise<void> {
  try {
    window.localStorage.setItem(PREF, on ? "1" : "0");
  } catch {
    // not kept
  }
  if (on) refreshWatch();
  else await stopWatch();
}

export async function stopWatch(): Promise<void> {
  active = false;
  if (!backgroundSupported()) return;
  await NurseAlert.stop().catch(() => undefined);
}

export async function backgroundState(): Promise<State | null> {
  if (!backgroundSupported()) return null;
  return NurseAlert.status().catch(() => null);
}

export function muteBackground(minutes: number): void {
  if (backgroundSupported()) void NurseAlert.mute({ minutes }).catch(() => undefined);
}

export function openBatterySettings(): void {
  void NurseAlert.openBatterySettings().catch(() => undefined);
}

/** Phones that kill the background alarm on "clear all" unless Autostart is allowed. */
export const AUTOSTART_BRANDS = ["xiaomi", "redmi", "poco", "oppo", "realme", "oneplus", "vivo", "iqoo", "huawei", "honor"];

export function openAutostartSettings(): void {
  if (backgroundSupported()) void NurseAlert.openAutostartSettings().catch(() => undefined);
}
