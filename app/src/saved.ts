/**
 * Kept on this phone only (no account, no server): the receivers set up here,
 * the nurse's name (written into "attended by") and the wards this phone follows.
 */
export type SavedReceiver = {
  deviceId: string;
  name: string;
  /** Address that answered last (192.168.4.1 on its hotspot, or the hospital Wi-Fi IP). */
  host: string;
  /** Hospital Wi-Fi IP the receiver reported, tried when `host` stops answering. */
  lanIp?: string;
  /** Receiver access PIN as its key (sha256 of "deviceId:PIN"), when the receiver has a PIN. */
  accessKey?: string;
};

const RECEIVERS = "nursecall:receivers";
const LAST = "nursecall:last";
const NURSE = "nursecall:nurse-name";
const WARDS = "nursecall:my-wards";

function read(key: string): string | null {
  try {
    return window.localStorage.getItem(key);
  } catch {
    return null;
  }
}

function write(key: string, value: string): void {
  try {
    window.localStorage.setItem(key, value);
  } catch {
    // Storage blocked: works for this session only.
  }
}

export function listReceivers(): SavedReceiver[] {
  try {
    const parsed = JSON.parse(read(RECEIVERS) ?? "[]") as unknown;
    return Array.isArray(parsed)
      ? parsed.filter((r): r is SavedReceiver => typeof r?.deviceId === "string" && typeof r?.host === "string")
      : [];
  } catch {
    return [];
  }
}

export function saveReceiver(receiver: SavedReceiver): SavedReceiver[] {
  const old = listReceivers().find((r) => r.deviceId === receiver.deviceId);
  // Keep the stored PIN key unless the caller sets (or clears) it explicitly.
  const merged = "accessKey" in receiver ? receiver : { ...receiver, accessKey: old?.accessKey };
  const next = [...listReceivers().filter((r) => r.deviceId !== receiver.deviceId), merged];
  write(RECEIVERS, JSON.stringify(next));
  return next;
}

export function forgetReceiver(deviceId: string): SavedReceiver[] {
  const next = listReceivers().filter((r) => r.deviceId !== deviceId);
  write(RECEIVERS, JSON.stringify(next));
  return next;
}

export const getLastReceiver = () => read(LAST);
export const setLastReceiver = (id: string) => write(LAST, id);

export const getNurseName = () => read(NURSE) ?? "";
export const setNurseName = (name: string) => write(NURSE, name.trim().slice(0, 23));

export function getMyWards(deviceId: string): string[] {
  try {
    const all = JSON.parse(read(WARDS) ?? "{}") as Record<string, string[]>;
    return Array.isArray(all[deviceId]) ? all[deviceId]! : [];
  } catch {
    return [];
  }
}

export function setMyWards(deviceId: string, wards: string[]): void {
  let all: Record<string, string[]> = {};
  try {
    all = JSON.parse(read(WARDS) ?? "{}") as Record<string, string[]>;
  } catch {
    all = {};
  }
  all[deviceId] = wards;
  write(WARDS, JSON.stringify(all));
}
