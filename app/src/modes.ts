/**
 * Jenix SmartCall service modes (receiver firmware 0.3.0+, nurse settings "mode").
 * One receiver and one app for hospitals, hotels, restaurants, offices and home care: only the
 * wording and the button meanings change. The mode is stored on the receiver, so every
 * phone shows the same words.
 */
export type ServiceMode = "hospital" | "hotel" | "restaurant" | "office" | "home";

export type ModeInfo = {
  mode: ServiceMode;
  label: string;
  /** Shown under the mode when choosing it. */
  blurb: string;
  /** Where a button is: Bed 12, Room 204, Table 5, Desk 3. */
  place: string;
  /** Groups of places: wards, floors, sections, departments. */
  area: string;
  areas: string;
  areaExample: string;
  /** Who answers: nurse, staff, waiter, peon (lower case, used in sentences). */
  staff: string;
  staffExample: string;
  /** Who presses: patient, guest, customer, employee. */
  caller: string;
  /** Button meanings offered when a button is set up, most common first. */
  buttons: number[];
  /** Mode-specific names for button types (else the common name). */
  names?: Partial<Record<number, string>>;
};

/** Button types the receiver knows (firmware RemoteButtonType). */
export const BUTTON = {
  sos: 1,
  nurse: 2,
  service: 3,
  food: 4,
  water: 5,
  toilet: 6,
  housekeeping: 7,
  other: 8,
  cancel: 9,
  bill: 10,
  roomService: 11,
  laundry: 12,
  waiter: 13,
  teaCoffee: 14,
  medicine: 15
} as const;

const COMMON_NAMES: Record<number, string> = {
  1: "SOS / emergency",
  2: "Nurse call",
  3: "Service",
  4: "Food",
  5: "Water",
  6: "Toilet help",
  7: "Housekeeping",
  8: "Other",
  9: "Cancel (closes the call)",
  10: "Bill",
  11: "Room service",
  12: "Laundry",
  13: "Waiter",
  14: "Tea / coffee",
  15: "Medicine"
};

export const MODES: Record<ServiceMode, ModeInfo> = {
  hospital: {
    mode: "hospital",
    label: "Hospital",
    blurb: "Nurse call from each bed, toilet and SOS",
    place: "Bed",
    area: "Ward",
    areas: "Wards",
    areaExample: "e.g. ICU, Ward A",
    staff: "nurse",
    staffExample: "e.g. Sr. Anita",
    caller: "patient",
    buttons: [2, 1, 6, 5, 4, 7, 9, 8]
  },
  hotel: {
    mode: "hotel",
    label: "Hotel",
    blurb: "Room service, laundry and housekeeping calls from each room",
    place: "Room",
    area: "Floor",
    areas: "Floors",
    areaExample: "e.g. 1st floor, Wing B",
    staff: "staff member",
    staffExample: "e.g. Ravi",
    caller: "guest",
    buttons: [11, 12, 7, 5, 4, 1, 9, 8],
    names: { 4: "Food order" }
  },
  restaurant: {
    mode: "restaurant",
    label: "Restaurant",
    blurb: "Call the waiter, ask for the bill or water from each table",
    place: "Table",
    area: "Section",
    areas: "Sections",
    areaExample: "e.g. Ground floor, Terrace",
    staff: "waiter",
    staffExample: "e.g. Suresh",
    caller: "customer",
    buttons: [13, 10, 5, 9, 4, 8],
    names: { 4: "Order food" }
  },
  office: {
    mode: "office",
    label: "Office",
    blurb: "Call the peon for tea, water or cleaning from each desk or cabin",
    place: "Desk",
    area: "Department",
    areas: "Departments",
    areaExample: "e.g. Accounts, 2nd floor",
    staff: "peon",
    staffExample: "e.g. Ramesh",
    caller: "employee",
    buttons: [3, 14, 5, 7, 9, 8],
    names: { 3: "Peon call", 7: "Cleaning" }
  },
  home: {
    mode: "home",
    label: "Home care",
    blurb: "SOS and bathroom help for elders at home; family phones ring anywhere",
    place: "Room",
    area: "Floor",
    areas: "Floors",
    areaExample: "e.g. Ground floor",
    staff: "caretaker",
    staffExample: "e.g. Priya",
    caller: "elder",
    buttons: [1, 6, 2, 15, 5, 4, 9, 8],
    names: { 1: "SOS", 2: "Help needed", 6: "Bathroom help", 9: "Cancel (I am fine)" }
  }
};

export const MODE_ORDER: ServiceMode[] = ["hospital", "hotel", "restaurant", "office", "home"];

export function isServiceMode(value: unknown): value is ServiceMode {
  return typeof value === "string" && value in MODES;
}

// ---- the mode of the receiver on screen ----

let active: ServiceMode = "hospital";
const KEY = "smartcall:mode:";

/** Last mode seen for a receiver, so the first screen already has the right words. */
export function rememberedMode(deviceId: string): ServiceMode {
  try {
    const v = window.localStorage.getItem(KEY + deviceId);
    return isServiceMode(v) ? v : "hospital";
  } catch {
    return "hospital";
  }
}

export function hasRememberedMode(deviceId: string): boolean {
  try {
    return window.localStorage.getItem(KEY + deviceId) !== null;
  } catch {
    return true;
  }
}

export function setActiveMode(mode: ServiceMode, deviceId?: string): void {
  active = mode;
  if (deviceId) {
    try {
      window.localStorage.setItem(KEY + deviceId, mode);
    } catch {
      // Storage blocked: the receiver still knows the mode.
    }
  }
}

export const activeMode = (): ModeInfo => MODES[active];

export function buttonName(type: number, mode: ModeInfo = activeMode()): string {
  return mode.names?.[type] ?? COMMON_NAMES[type] ?? "Call";
}

/** Button types offered when setting up a button: this mode's first, then the rest. */
export function buttonChoices(mode: ModeInfo = activeMode()): Array<{ value: number; label: string }> {
  const rest = Object.keys(COMMON_NAMES)
    .map(Number)
    .filter((t) => !mode.buttons.includes(t));
  return [...mode.buttons, ...rest].map((value) => ({ value, label: buttonName(value, mode) }));
}

/** For the background alarm (native): every button name in this mode. */
export function buttonNamesJson(mode: ModeInfo = activeMode()): string {
  const all: Record<string, string> = {};
  for (const t of Object.keys(COMMON_NAMES).map(Number)) all[String(t)] = buttonName(t, mode).replace(/ \(closes the call\)| \(I am fine\)/, "");
  return JSON.stringify(all);
}

export const capitalize = (s: string) => s.charAt(0).toUpperCase() + s.slice(1);
