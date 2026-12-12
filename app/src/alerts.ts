import type { Call } from "./api";

/**
 * What changed between two polls of the open-call list. Drives the alarm sound,
 * vibration and notifications. The first poll after opening the app gives no
 * alerts (the calls are shown, nothing rings for old news).
 */
export type AlertKind = "new" | "repeat" | "overdue" | "closed";

export type Alert = { kind: AlertKind; call: Call };

export function diffCalls(previous: Call[] | null, next: Call[]): Alert[] {
  if (previous === null) return [];
  const before = new Map(previous.map((c) => [c.callId, c]));
  const now = new Set(next.map((c) => c.callId));
  const alerts: Alert[] = [];
  for (const call of next) {
    const old = before.get(call.callId);
    if (!old) alerts.push({ kind: "new", call });
    else {
      if (call.overdue && !old.overdue) alerts.push({ kind: "overdue", call });
      if (call.pressCount > old.pressCount) alerts.push({ kind: "repeat", call });
    }
  }
  for (const old of previous) {
    if (!now.has(old.callId)) alerts.push({ kind: "closed", call: old });
  }
  return alerts;
}

/** Ward filter: a nurse following some wards only hears those (empty = all wards). */
export function forMyWards(alerts: Alert[], myWards: string[]): Alert[] {
  if (myWards.length === 0) return alerts;
  return alerts.filter((a) => !a.call.wardId || myWards.includes(a.call.wardId));
}

/** Loudest first: new and overdue ring the alarm, a repeat rings it shorter, closed is quiet. */
export function alarmLevel(alerts: Alert[]): "alarm" | "reminder" | "none" {
  if (alerts.some((a) => a.kind === "new" || a.kind === "overdue")) return "alarm";
  if (alerts.some((a) => a.kind === "repeat")) return "reminder";
  return "none";
}

/** Open calls oldest first, overdue on top. */
export function sortCalls(calls: Call[]): Call[] {
  return [...calls].sort((a, b) => {
    if (a.overdue !== b.overdue) return a.overdue ? -1 : 1;
    return b.firstPressedAgeMs - a.firstPressedAgeMs;
  });
}
