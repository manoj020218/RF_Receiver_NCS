/**
 * Cloud alerts (home care, free, optional): SOS and help calls reach phones anywhere through
 * the SmartCall bridge (https://smartcall.jenix.in/cloud) and Firebase push. Without it the
 * app stays local-only, as before. What this phone follows is kept on this phone:
 * each receiver's id, its key (shared by all phones of that home) and a name.
 */
import { Capacitor, registerPlugin } from "@capacitor/core";
import { LocalNotifications } from "@capacitor/local-notifications";

import type { ReceiverApi } from "./api";
import { getNurseName } from "./saved";

export const CLOUD_BASE = "https://smartcall.jenix.in/cloud";

export type CloudHome = { deviceId: string; key: string; name: string };

export type CloudCall = { callId: string; what: string; where: string; buttonType: number; at: number; repeat: number };

export type CloudStatus = {
  deviceId: string;
  receiverName: string;
  state: "pending" | "linked";
  online: boolean;
  statusAt: number | null;
  phones: Array<{ id: string; name: string }>;
  openCalls: CloudCall[];
  pushEnabled: boolean;
};

interface CloudAlertsPlugin {
  token(): Promise<{ token: string }>;
  setHomes(options: { homes: CloudHome[]; phoneId: string; phoneName: string; baseUrl: string }): Promise<void>;
  dismiss(options: { deviceId: string; callId: string }): Promise<void>;
}

const Native = registerPlugin<CloudAlertsPlugin>("CloudAlerts");

const HOMES = "smartcall:cloud-homes";
const PHONE_ID = "smartcall:cloud-phone-id";

export const cloudSupported = () => Capacitor.getPlatform() === "android";

export class CloudError extends Error {
  constructor(public code: string, message?: string) {
    super(message ?? code);
  }
}

// ---------- this phone ----------

export function cloudHomes(): CloudHome[] {
  try {
    const list = JSON.parse(window.localStorage.getItem(HOMES) ?? "[]") as CloudHome[];
    return Array.isArray(list) ? list.filter((h) => h && h.deviceId && h.key) : [];
  } catch {
    return [];
  }
}

export const cloudHome = (deviceId: string) => cloudHomes().find((h) => h.deviceId === deviceId) ?? null;

function phoneId(): string {
  let id = window.localStorage.getItem(PHONE_ID);
  if (!id) {
    const bytes = crypto.getRandomValues(new Uint8Array(12));
    id = Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join("");
    window.localStorage.setItem(PHONE_ID, id);
  }
  return id;
}

const phoneName = () => getNurseName() || "Phone";

async function saveHomes(list: CloudHome[]): Promise<void> {
  window.localStorage.setItem(HOMES, JSON.stringify(list));
  if (cloudSupported()) {
    await Native.setHomes({ homes: list, phoneId: phoneId(), phoneName: phoneName(), baseUrl: CLOUD_BASE });
  }
}

async function rememberHome(home: CloudHome): Promise<void> {
  await saveHomes([...cloudHomes().filter((h) => h.deviceId !== home.deviceId), home]);
}

async function forgetHome(deviceId: string): Promise<void> {
  await saveHomes(cloudHomes().filter((h) => h.deviceId !== deviceId));
}

/** This phone's push address; asks for notification permission first. */
async function pushToken(): Promise<string> {
  if (!cloudSupported()) throw new CloudError("unsupported", "Alerts away from home need the Android app.");
  const perm = await LocalNotifications.requestPermissions().catch(() => ({ display: "denied" }));
  if (perm.display !== "granted") {
    throw new CloudError("no_notifications", "Allow notifications for SmartCall, or alarms cannot show.");
  }
  try {
    return (await Native.token()).token;
  } catch {
    throw new CloudError("no_push", "This phone cannot get push alerts (Google Play services needed).");
  }
}

// ---------- bridge API ----------

async function call<T>(path: string, body: Record<string, unknown>, key?: string): Promise<T> {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), 15000);
  let response: Response;
  try {
    response = await fetch(`${CLOUD_BASE}${path}`, {
      method: "POST",
      headers: { "content-type": "application/json", ...(key ? { authorization: `Bearer ${key}` } : {}) },
      body: JSON.stringify(body),
      signal: controller.signal,
    });
  } catch {
    throw new CloudError("offline", "No internet on this phone. Try again with mobile data or Wi-Fi with internet.");
  } finally {
    clearTimeout(timer);
  }
  const json = (await response.json().catch(() => ({}))) as T & { error?: string };
  if (!response.ok) throw new CloudError(json.error ?? `http_${response.status}`);
  return json;
}

export function cloudErrorText(error: unknown): string {
  if (!(error instanceof CloudError)) return error instanceof Error ? error.message : String(error);
  switch (error.code) {
    case "linked_elsewhere":
      return "This receiver is online and linked to other phones. Ask them for an invite code (Settings → Alerts away from home → Add another phone). Bought it second-hand? Hold its reset button for 10 s, then set it up again.";
    case "not_linked":
      return "This phone no longer gets alerts from this receiver: it was reset and set up by someone else, or this phone was removed. Remove it from this phone.";
    case "bad_code":
      return "That code is wrong or has expired. Codes work once, for 15 minutes.";
    case "too_many_attempts":
      return "Too many tries. Wait 10 minutes and try again.";
    case "too_many_phones":
      return "This receiver already alerts 10 phones. Remove one first.";
    case "receiver_offline":
      return "The receiver is offline (no internet or no power at home).";
    case "receiver_not_seen":
      return "The receiver has not come online yet.";
    default:
      return error.message === error.code ? `Cloud service error (${error.code}).` : error.message;
  }
}

const auth = (home: CloudHome) => ({ deviceId: home.deviceId });

export const cloud = {
  status: (home: CloudHome) => call<CloudStatus>("/v1/status", auth(home), home.key),
  test: (home: CloudHome) => call<{ ok: boolean; phones: number; pushEnabled: boolean }>("/v1/test", auth(home), home.key),
  invite: (home: CloudHome) => call<{ code: string; expiresInSec: number }>("/v1/invite", auth(home), home.key),
  attend: async (home: CloudHome, callId: string) => {
    await call("/v1/attend", { ...auth(home), callId, attendedBy: phoneName() }, home.key);
    if (cloudSupported()) await Native.dismiss({ deviceId: home.deviceId, callId }).catch(() => undefined);
  },
};

// ---------- flows ----------

export type LinkStep = "token" | "link" | "receiver" | "waiting";

/**
 * Links a receiver (this phone is on its network): the bridge gives the receiver its own broker
 * login, the phone hands it over, and the link is confirmed when the receiver comes online.
 */
export async function linkReceiver(
  api: ReceiverApi,
  deviceId: string,
  receiverName: string,
  onStep: (step: LinkStep) => void
): Promise<CloudHome> {
  onStep("token");
  const fcmToken = await pushToken();
  const existing = cloudHome(deviceId);
  onStep("link");
  const linked = await call<{ deviceKey: string; state: string; mqtt: { host: string; port: number; username: string; password: string } }>(
    "/v1/link",
    { deviceId, receiverName, phoneId: phoneId(), phoneName: phoneName(), fcmToken },
    existing?.key
  );
  const home: CloudHome = { deviceId, key: linked.deviceKey, name: receiverName };
  onStep("receiver");
  await api.setCloud({
    enabled: true,
    host: linked.mqtt.host,
    port: linked.mqtt.port,
    username: linked.mqtt.username,
    password: linked.mqtt.password,
  });
  onStep("waiting");
  const until = Date.now() + 90000;
  while (Date.now() < until) {
    await new Promise((r) => setTimeout(r, 3000));
    const st = await cloud.status(home).catch(() => null);
    if (st?.state === "linked" && st.online) {
      await rememberHome(home);
      return home;
    }
  }
  const rc = await api.cloud().catch(() => null);
  if (rc && !rc.clockSet) throw new CloudError("clock", "The receiver's clock is not set yet. Open the Calls tab once (the phone sets it) and try again.");
  throw new CloudError("timeout", "The receiver did not come online. Check that the home Wi-Fi has internet, then try again.");
}

/** Another phone of the family: joins with the 8-character code from a linked phone. */
export async function joinWithCode(code: string): Promise<CloudHome> {
  const fcmToken = await pushToken();
  const joined = await call<{ deviceId: string; deviceKey: string; receiverName: string }>("/v1/join", {
    code: code.trim().toUpperCase(),
    phoneId: phoneId(),
    phoneName: phoneName(),
    fcmToken,
  });
  const home: CloudHome = { deviceId: joined.deviceId, key: joined.deviceKey, name: joined.receiverName || joined.deviceId };
  await rememberHome(home);
  return home;
}

/** This phone stops getting this receiver's alerts (the others keep them). */
export async function leaveHome(home: CloudHome): Promise<void> {
  await call("/v1/phone/remove", { ...auth(home), phoneId: phoneId() }, home.key).catch(() => undefined);
  await forgetHome(home.deviceId);
}

/** Turns cloud alerts off for the receiver and every phone (this phone is on its network). */
export async function unlinkReceiver(api: ReceiverApi, home: CloudHome): Promise<void> {
  await api.setCloud({ enabled: false, password: "" }).catch(() => undefined);
  await call("/v1/unlink", auth(home), home.key);
  await forgetHome(home.deviceId);
}

/** At app start: hand the followed receivers to the native side and refresh this phone's push address. */
export async function syncCloud(): Promise<void> {
  const homes = cloudHomes();
  if (!cloudSupported() || homes.length === 0) return;
  await saveHomes(homes);
  try {
    const fcmToken = (await Native.token()).token;
    await Promise.all(
      homes.map((h) => call("/v1/phone", { ...auth(h), phoneId: phoneId(), phoneName: phoneName(), fcmToken }, h.key).catch(() => undefined))
    );
  } catch {
    // no internet now: the push service sends the new address itself when it changes
  }
}
