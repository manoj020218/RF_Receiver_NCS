import { describe, expect, it } from "vitest";

import { checkNumber } from "./numberInput";

describe("checkNumber", () => {
  it("accepts values in range, limits included", () => {
    expect(checkNumber("0.05", 0.05, 10)).toEqual({ value: 0.05 });
    expect(checkNumber("10", 0.05, 10)).toEqual({ value: 10 });
  });
  it("refuses a too large value (30 must never be saved as its first digit, 3)", () => {
    expect(checkNumber("3", 0.05, 10)).toEqual({ value: 3 });
    expect(checkNumber("30", 0.05, 10)).toEqual({ error: "Enter 0.05 to 10" });
  });
  it("refuses empty and non-numeric text", () => {
    expect(checkNumber("", 0, 60)).toHaveProperty("error");
    expect(checkNumber("abc", 0, 60)).toHaveProperty("error");
  });
});
