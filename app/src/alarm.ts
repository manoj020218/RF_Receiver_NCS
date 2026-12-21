import { Capacitor } from "@capacitor/core";
import { Haptics } from "@capacitor/haptics";
import { LocalNotifications } from "@capacitor/local-notifications";

import { muteBackground } from "./backgroundAlerts";

/**
 * Nurse alert on the phone: a two-tone alarm (generated, no sound files), a long
 * vibration and an Android notification. Plays even when the phone is on silent,
 * like a pager: the nurse station must not miss a call. Mute for a while from the
 * Calls screen.
 */

const CHANNEL = "nurse-calls";
let audio: AudioContext | null = null;
let mutedUntil = 0;
let notifyReady: Promise<boolean> | null = null;
let notifyId = 1;

function ctx(): AudioContext | null {
  try {
    if (!audio) audio = new AudioContext();
    if (audio.state === "suspended") void audio.resume();
    return audio;
  } catch {
    return null;
  }
}

/** Call from a tap once (browsers only allow sound after a user gesture). */
export function unlockAlarmSound(): void {
  ctx();
}

function tone(ac: AudioContext, freq: number, start: number, length: number, volume: number) {
  const osc = ac.createOscillator();
  const gain = ac.createGain();
  osc.type = "square";
  osc.frequency.value = freq;
  gain.gain.setValueAtTime(0, start);
  gain.gain.linearRampToValueAtTime(volume, start + 0.02);
  gain.gain.setValueAtTime(volume, start + length - 0.04);
  gain.gain.linearRampToValueAtTime(0, start + length);
  osc.connect(gain).connect(ac.destination);
  osc.start(start);
  osc.stop(start + length + 0.02);
}

/** "alarm": 3 s high-low; "reminder": two short beeps. */
let lastFullAt = 0;
let lastAnyAt = 0;

export function playAlarm(level: "alarm" | "reminder"): void {
  if (Date.now() < mutedUntil) return;
  // Same calm rules as the background alarm: full sound at most once a minute, then a short
  // chime at most every 20 s; repeats chime at most every 2 min.
  const now = Date.now();
  const isNew = level === "alarm";
  if (isNew && now - lastFullAt >= 60_000) level = "alarm";
  else if (isNew && now - lastAnyAt >= 20_000) level = "reminder";
  else if (!isNew && now - lastAnyAt >= 120_000) level = "reminder";
  else return; // shown on screen, no sound
  lastAnyAt = now;
  if (level === "alarm") lastFullAt = now;
  const ac = ctx();
  if (ac) {
    const t = ac.currentTime + 0.05;
    if (level === "alarm") {
      for (let i = 0; i < 6; i += 1) tone(ac, i % 2 === 0 ? 960 : 720, t + i * 0.5, 0.45, 0.32);
    } else {
      tone(ac, 960, t, 0.18, 0.25);
      tone(ac, 960, t + 0.3, 0.18, 0.25);
    }
  }
  vibrate(level === "alarm" ? [600, 250, 600, 250, 600] : [200, 150, 200]);
}

function vibrate(pattern: number[]): void {
  if (typeof navigator !== "undefined" && "vibrate" in navigator) {
    try {
      navigator.vibrate(pattern);
      return;
    } catch {
      // fall through to Haptics
    }
  }
  void Haptics.vibrate({ duration: pattern[0] ?? 400 }).catch(() => undefined);
}

export function muteAlarm(minutes: number): void {
  mutedUntil = Date.now() + minutes * 60_000;
  muteBackground(minutes);
}

export function unmuteAlarm(): void {
  mutedUntil = 0;
  muteBackground(0);
}

export function alarmMutedUntil(): number {
  return mutedUntil > Date.now() ? mutedUntil : 0;
}

async function ensureNotifications(): Promise<boolean> {
  if (!Capacitor.isNativePlatform()) return false;
  if (!notifyReady) {
    notifyReady = (async () => {
      try {
        let perm = await LocalNotifications.checkPermissions();
        if (perm.display !== "granted") perm = await LocalNotifications.requestPermissions();
        if (perm.display !== "granted") return false;
        await LocalNotifications.createChannel({
          id: CHANNEL,
          name: "Calls",
          description: "A call button was pressed",
          importance: 5,
          visibility: 1,
          vibration: true
        });
        return true;
      } catch {
        return false;
      }
    })();
  }
  return notifyReady;
}

/** Ask for notification permission early (first screen), so the first call is not missed. */
export function prepareNotifications(): void {
  void ensureNotifications();
}

export async function notify(title: string, body: string): Promise<void> {
  if (!(await ensureNotifications())) return;
  try {
    await LocalNotifications.schedule({
      notifications: [{ id: notifyId++, title, body, channelId: CHANNEL }]
    });
  } catch {
    // Notification refused: the in-app alarm still rang.
  }
}
