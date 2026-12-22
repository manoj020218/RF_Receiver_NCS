/**
 * The receiver's local REST API (firmware 0.2.1+, see firmware/LOCAL_REST_API.md).
 * The app talks to it directly: on its own hotspot (192.168.4.1) or on the hospital
 * Wi-Fi. No account, no server.
 */

import { buttonName, type ServiceMode } from "./modes";
import { listReceivers } from "./saved";

export class ApiError extends Error {
  constructor(
    message: string,
    public readonly status?: number
  ) {
    super(message);
    this.name = "ApiError";
  }
}

export const HOTSPOT_HOST = "192.168.4.1";

export type Device = {
  productName: string;
  pid: string;
  firmwareVersion: string;
  hardwareRevision: string;
  deviceId: string;
  macAddress: string;
  hostName: string;
  /** Firmware 0.5.0+: the receiver has an access PIN; every other call needs the key. */
  pinRequired?: boolean;
};

export type TimeInfo = {
  epoch: number;
  source: "internet" | "phone_or_pc" | "not_set";
  lastSyncAgeS: number;
  tzOffsetMinutes: number;
};

export type Status = {
  apMode: boolean;
  wifiConnected: boolean;
  apSsid?: string;
  stationSsid?: string;
  stationIp?: string;
  activeCalls: number;
  pairedRemotes: number;
  relayAvailable?: boolean;
  relayOn?: boolean;
  time?: TimeInfo;
  learningActive: boolean;
  learningCandidateReady: boolean;
  learningSecondsRemaining?: number;
};

export type Call = {
  callId: string;
  remoteSlot: number;
  statusName: string;
  pressCount: number;
  firstPressedAgeMs: number;
  lastPressedAgeMs: number;
  remoteName: string;
  bedId: string;
  wardId: string;
  createdAt: number;
  lastPressedAt: number;
  overdue: boolean;
  buttonType: number;
  buttonTypeName: string;
};

export type AttendMethod = "hold" | "app" | "web" | "remote" | "button" | "unknown";

export type HistoryEntry = {
  callId: string;
  remoteSlot: number;
  remoteName: string;
  bedId: string;
  wardId: string;
  buttonType: number;
  responseDurationMs: number;
  pressCount: number;
  createdAt: number;
  attendedAt: number;
  overdue: boolean;
  attendMethod: AttendMethod;
  attendedBy: string;
};

export type Remote = {
  slot: number;
  name: string;
  type: number;
  typeName: string;
  wardId: string;
  roomId: string;
  bedId: string;
  enabled: boolean;
  pressCountLifetime: number;
};

export type CloudConfig = {
  enabled: boolean;
  host: string;
  port: number;
  username: string;
  passwordSet: boolean;
  connected: boolean;
  clockSet: boolean;
};

export type CloudPatch = { enabled?: boolean; host?: string; port?: number; username?: string; password?: string };

export type RelayMode = "pulse" | "timed" | "until_attended" | "off";

export type NurseSettings = {
  relay: {
    mode: RelayMode;
    pulseMs: number;
    pulseCount: number;
    pulseGapMs: number;
    onSeconds: number;
    onRepeat: boolean;
    onOverdue: boolean;
  };
  /** Firmware 0.3.0+; older receivers have no mode (hospital). */
  mode?: ServiceMode;
  holdAttendSeconds: number;
  overdueMinutes: number;
  tzOffsetMinutes: number;
  wards: string[];
};

export type NurseSettingsPatch = Partial<Omit<NurseSettings, "relay">> & {
  relay?: Partial<NurseSettings["relay"]>;
};

export type RemoteDetails = { name: string; bedId: string; wardId: string; roomId?: string; type: number };

/** Button names follow the receiver's service mode (modes.ts). */
export const buttonTypeLabel = (value: number): string => buttonName(value);

const TIMEOUT_MS = 4000;

/** Keys to try for an address before the receiver is saved (while adding it). */
const pendingKeys = new Map<string, string>();
export function setPendingKey(host: string, key: string | undefined): void {
  if (key) pendingKeys.set(host, key);
  else pendingKeys.delete(host);
}

/** The access key for whichever saved receiver answers at this address. */
export function accessKeyFor(host: string): string | undefined {
  const pending = pendingKeys.get(host);
  if (pending) return pending;
  return listReceivers().find((r) => r.host === host || r.lanIp === host)?.accessKey;
}

const withKey = (host: string, init: RequestInit): RequestInit => {
  const key = accessKeyFor(host);
  if (!key) return init;
  return { ...init, headers: { ...(init.headers as Record<string, string> | undefined), "X-Access-Key": key } };
};

async function request<T>(host: string, path: string, init: RequestInit = {}, timeoutMs = TIMEOUT_MS): Promise<T> {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  let response: Response;
  try {
    response = await fetch(`http://${host}/api/v1${path}`, { ...withKey(host, init), signal: controller.signal });
  } catch (error) {
    const reason = error instanceof Error && error.name === "AbortError" ? "no answer" : "not reachable";
    throw new ApiError(`Receiver ${reason}. Check the phone is on the receiver's Wi-Fi.`);
  } finally {
    clearTimeout(timer);
  }
  const text = await response.text().catch(() => "");
  if (!response.ok) {
    let message = `Receiver answered ${response.status}`;
    try {
      const body = JSON.parse(text) as { error?: string; status?: string };
      message = body.error ?? body.status ?? message;
    } catch {
      if (text) message = text;
    }
    throw new ApiError(message, response.status);
  }
  return (text ? JSON.parse(text) : undefined) as T;
}

function post<T>(host: string, path: string, body?: unknown): Promise<T> {
  return request<T>(host, path, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: body === undefined ? "{}" : JSON.stringify(body)
  });
}

function put<T>(host: string, path: string, body: unknown): Promise<T> {
  return request<T>(host, path, { method: "PUT", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
}

export function receiverApi(host: string) {
  return {
    device: () => request<Device>(host, "/device"),
    probe: () => request<Device>(host, "/device", {}, 2500),
    /** Network search: short timeout, many addresses at once. */
    probeQuick: () => request<Device>(host, "/device", {}, 1200),
    status: () => request<Status>(host, "/status"),
    calls: () => request<{ calls: Call[] }>(host, "/calls/active").then((r) => r.calls ?? []),
    history: () => request<{ history: HistoryEntry[] }>(host, "/calls/history", {}, 8000).then((r) => r.history ?? []),
    remotes: () => request<{ remotes: Remote[] }>(host, "/remotes", {}, 6000).then((r) => r.remotes ?? []),
    settings: () => request<NurseSettings>(host, "/nurse/settings"),
    saveSettings: (patch: NurseSettingsPatch) => put<NurseSettings>(host, "/nurse/settings", patch),
    attend: (callId: string, attendedBy: string) => post<unknown>(host, "/calls/attend", { callId, attendedBy, via: "app" }),
    learnStart: () => post<unknown>(host, "/remotes/learn/start"),
    saveRemote: (details: RemoteDetails) => post<unknown>(host, "/remotes", details),
    updateRemote: (slot: number, details: RemoteDetails) => post<unknown>(host, "/remotes/update", { slot, ...details }),
    deleteRemote: (slot: number) => post<unknown>(host, "/remotes/delete", { slot }),
    relayTest: () => post<unknown>(host, "/relay/test"),
    setTime: (epoch: number, tzOffsetMinutes: number) =>
      post<TimeInfo & { changed: boolean }>(host, "/time", { epoch, tzOffsetMinutes }),
    joinWifi: (ssid: string, password: string) => put<unknown>(host, "/network", { wifiSsid: ssid, wifiPassword: password }),
    /** Cloud alerts broker login (firmware 0.4.0+; older receivers answer 404). Does not touch Wi-Fi. */
    cloud: () => request<CloudConfig>(host, "/cloud"),
    setCloud: (patch: CloudPatch) => put<unknown>(host, "/cloud", patch),
    restart: () => post<unknown>(host, "/system/restart"),
    /** Sets ("" removes) the receiver's access PIN key (firmware 0.5.0+). */
    setAccessKey: (key: string) => put<{ pinRequired: boolean }>(host, "/access", { key }),
    factoryReset: () => post<unknown>(host, "/system/factory-reset", { confirm: "RESET" }),
    otaStatus: () => request<Record<string, unknown>>(host, "/ota/status"),
    /** Local firmware update: the receiver checks the image and restarts (POST /update). */
    uploadFirmware: async (file: Blob, onProgress?: (fraction: number) => void): Promise<string> =>
      new Promise((resolve, reject) => {
        const form = new FormData();
        form.append("firmware", file, "firmware.bin");
        const xhr = new XMLHttpRequest();
        xhr.open("POST", `http://${host}/update`);
        const key = accessKeyFor(host);
        if (key) xhr.setRequestHeader("X-Access-Key", key);
        xhr.timeout = 120000;
        xhr.upload.onprogress = (e) => e.lengthComputable && onProgress?.(e.loaded / e.total);
        xhr.onload = () => (xhr.status === 200 ? resolve(xhr.responseText) : reject(new ApiError(xhr.responseText || `Receiver answered ${xhr.status}`, xhr.status)));
        xhr.onerror = () => reject(new ApiError("Upload failed. Stay near the receiver and try again."));
        xhr.ontimeout = () => reject(new ApiError("Upload took too long."));
        xhr.send(form);
      })
  };
}

export type ReceiverApi = ReturnType<typeof receiverApi>;
