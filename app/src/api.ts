/**
 * The receiver's local REST API (firmware 0.2.1+, see firmware/LOCAL_REST_API.md).
 * The app talks to it directly: on its own hotspot (192.168.4.1) or on the hospital
 * Wi-Fi. No account, no server.
 */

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

export type AttendMethod = "hold" | "app" | "web" | "remote" | "unknown";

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
  holdAttendSeconds: number;
  overdueMinutes: number;
  tzOffsetMinutes: number;
  wards: string[];
};

export type NurseSettingsPatch = Partial<Omit<NurseSettings, "relay">> & {
  relay?: Partial<NurseSettings["relay"]>;
};

export type RemoteDetails = { name: string; bedId: string; wardId: string; roomId?: string; type: number };

/** Button types the receiver knows (RemoteButtonType). */
export const BUTTON_TYPES: Array<{ value: number; label: string }> = [
  { value: 2, label: "Nurse call" },
  { value: 1, label: "SOS / emergency" },
  { value: 6, label: "Toilet help" },
  { value: 5, label: "Water" },
  { value: 4, label: "Food" },
  { value: 3, label: "Service" },
  { value: 7, label: "Housekeeping" },
  { value: 8, label: "Other" }
];

export function buttonTypeLabel(value: number): string {
  return BUTTON_TYPES.find((t) => t.value === value)?.label ?? "Call";
}

const TIMEOUT_MS = 4000;

async function request<T>(host: string, path: string, init: RequestInit = {}, timeoutMs = TIMEOUT_MS): Promise<T> {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  let response: Response;
  try {
    response = await fetch(`http://${host}/api/v1${path}`, { ...init, signal: controller.signal });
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
    joinWifi: (ssid: string, password: string) => put<unknown>(host, "/network", { wifiSsid: ssid, wifiPassword: password })
  };
}

export type ReceiverApi = ReturnType<typeof receiverApi>;
