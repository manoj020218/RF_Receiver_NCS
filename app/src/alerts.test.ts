import { describe, expect, it } from "vitest";

import { alarmLevel, diffCalls, forMyWards, sortCalls } from "./alerts";
import type { Call } from "./api";
import { ago, bedLabel, clockTime, duration } from "./format";

function call(id: string, over: Partial<Call> = {}): Call {
  return {
    callId: id,
    remoteSlot: 1,
    statusName: "active_unattended",
    pressCount: 1,
    firstPressedAgeMs: 1000,
    lastPressedAgeMs: 1000,
    remoteName: "",
    bedId: "12",
    wardId: "ICU",
    createdAt: 0,
    lastPressedAt: 0,
    overdue: false,
    buttonType: 2,
    buttonTypeName: "nurse_call",
    ...over
  };
}

describe("diffCalls", () => {
  it("first poll rings nothing", () => {
    expect(diffCalls(null, [call("A")])).toEqual([]);
  });
  it("finds new, repeat, overdue and closed calls", () => {
    const before = [call("A"), call("B"), call("C")];
    const after = [call("A", { pressCount: 2 }), call("B", { overdue: true }), call("D")];
    const kinds = diffCalls(before, after).map((a) => `${a.kind}:${a.call.callId}`);
    expect(kinds).toEqual(["repeat:A", "overdue:B", "new:D", "closed:C"]);
  });
  it("alarm for new or overdue, reminder for repeat", () => {
    expect(alarmLevel(diffCalls([], [call("A")]))).toBe("alarm");
    expect(alarmLevel(diffCalls([call("A")], [call("A", { pressCount: 3 })]))).toBe("reminder");
    expect(alarmLevel(diffCalls([call("A")], []))).toBe("none");
  });
  it("ward filter keeps calls without a ward", () => {
    const alerts = diffCalls([], [call("A", { wardId: "ICU" }), call("B", { wardId: "General" }), call("C", { wardId: "" })]);
    expect(forMyWards(alerts, ["ICU"]).map((a) => a.call.callId)).toEqual(["A", "C"]);
    expect(forMyWards(alerts, []).length).toBe(3);
  });
  it("sorts overdue first, then oldest", () => {
    const sorted = sortCalls([call("new", { firstPressedAgeMs: 5 }), call("old", { firstPressedAgeMs: 900 }), call("late", { overdue: true, firstPressedAgeMs: 1 })]);
    expect(sorted.map((c) => c.callId)).toEqual(["late", "old", "new"]);
  });
});

describe("format", () => {
  it("shows receiver-zone clock time", () => {
    // 2026-12-12 05:12:00 UTC = 10:42 in India
    expect(clockTime(Date.UTC(2026, 11, 12, 5, 12) / 1000, 330)).toBe("10:42");
    expect(clockTime(0, 330)).toBe("");
  });
  it("formats ages and durations", () => {
    expect(ago(45_000)).toBe("45 s");
    expect(ago(185_000)).toBe("3 min");
    expect(duration(200_000)).toBe("3 min 20 s");
    expect(duration(3_900_000)).toBe("1 h 05 min");
  });
  it("labels beds", () => {
    expect(bedLabel("12", "")).toBe("Bed 12");
    expect(bedLabel("Bed 4A", "")).toBe("Bed 4A");
    expect(bedLabel("", "Room 3 remote")).toBe("Room 3 remote");
  });
});
