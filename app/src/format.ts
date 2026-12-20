import { activeMode } from "./modes";

/** Times from the receiver are UTC epoch seconds; shown in the receiver's time zone. */

const MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];

function shifted(epoch: number, tzMinutes: number): Date {
  return new Date((epoch + tzMinutes * 60) * 1000);
}

/** "10:42" (24 h), or "" when the receiver's clock was not set at that time. */
export function clockTime(epoch: number, tzMinutes: number): string {
  if (!epoch) return "";
  const d = shifted(epoch, tzMinutes);
  return `${String(d.getUTCHours()).padStart(2, "0")}:${String(d.getUTCMinutes()).padStart(2, "0")}`;
}

/** "12 Dec" */
export function dayLabel(epoch: number, tzMinutes: number): string {
  if (!epoch) return "";
  const d = shifted(epoch, tzMinutes);
  return `${d.getUTCDate()} ${MONTHS[d.getUTCMonth()]}`;
}

/** Same calendar day in the receiver's zone. */
export function sameDay(a: number, b: number, tzMinutes: number): boolean {
  return Boolean(a && b) && dayLabel(a, tzMinutes) === dayLabel(b, tzMinutes) &&
    shifted(a, tzMinutes).getUTCFullYear() === shifted(b, tzMinutes).getUTCFullYear();
}

/** "45 s", "3 min", "1 h 05 min" */
export function ago(ms: number): string {
  const s = Math.max(0, Math.floor(ms / 1000));
  if (s < 60) return `${s} s`;
  const m = Math.floor(s / 60);
  if (m < 60) return `${m} min`;
  return `${Math.floor(m / 60)} h ${String(m % 60).padStart(2, "0")} min`;
}

/** "3 min 20 s", "40 s" */
export function duration(ms: number): string {
  const s = Math.max(0, Math.round(ms / 1000));
  if (s < 60) return `${s} s`;
  const m = Math.floor(s / 60);
  const rest = s % 60;
  if (m < 60) return rest ? `${m} min ${rest} s` : `${m} min`;
  return `${Math.floor(m / 60)} h ${String(m % 60).padStart(2, "0")} min`;
}

/** Place label for lists and alerts: "Bed 12", "Table 5", "Room 204" (or the remote's name when no number). */
export function bedLabel(bedId: string, fallback: string): string {
  const place = activeMode().place;
  const bed = bedId.trim();
  if (!bed) return fallback || `Unknown ${place.toLowerCase()}`;
  return bed.toLowerCase().startsWith(place.toLowerCase()) ? bed : `${place} ${bed}`;
}

/** Phone's time zone offset in minutes east of UTC (India: 330). */
export function phoneTzMinutes(): number {
  return -new Date().getTimezoneOffset();
}
