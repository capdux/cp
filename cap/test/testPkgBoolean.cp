// Tests for boolean (npm/boolean@3.2.0)
import { test, expect } from "cap:test";
import { BoolInput, boolean, isBooleanable, booleanStr, isBooleanableStr } from "boolean";

test("boolean: parses truthy strings case-insensitively with trimming", () => {
    expect(booleanStr("true")).toBe(true);
    expect(booleanStr("  TRUE  ")).toBe(true);
    expect(booleanStr("t")).toBe(true);
    expect(booleanStr("T")).toBe(true);
    expect(booleanStr("yes")).toBe(true);
    expect(booleanStr("Y")).toBe(true);
    expect(booleanStr("on")).toBe(true);
    expect(booleanStr(" ON ")).toBe(true);
    expect(booleanStr("1")).toBe(true);
});

test("boolean: parses falsy and non-boolean strings", () => {
    expect(booleanStr("false")).toBe(false);
    expect(booleanStr("f")).toBe(false);
    expect(booleanStr("no")).toBe(false);
    expect(booleanStr("n")).toBe(false);
    expect(booleanStr("off")).toBe(false);
    expect(booleanStr("0")).toBe(false);
    expect(booleanStr("maybe")).toBe(false);
    expect(booleanStr("")).toBe(false);
});

test("boolean: isBooleanableStr covers both truthy and falsy tokens", () => {
    expect(isBooleanableStr("true")).toBe(true);
    expect(isBooleanableStr("false")).toBe(true);
    expect(isBooleanableStr("  No ")).toBe(true);
    expect(isBooleanableStr("OFF")).toBe(true);
    expect(isBooleanableStr("0")).toBe(true);
    expect(isBooleanableStr("1")).toBe(true);
    expect(isBooleanableStr("f")).toBe(true);
    expect(isBooleanableStr("2")).toBe(false);
    expect(isBooleanableStr("invalid")).toBe(false);
});

test("boolean: tagged BoolInput handles Str, Num, Bool, Other", () => {
    expect(boolean(BoolInput { Str: "yes" })).toBe(true);
    expect(boolean(BoolInput { Num: 1.0 })).toBe(true);
    expect(boolean(BoolInput { Num: 0.0 })).toBe(false);
    expect(boolean(BoolInput { Num: 2.0 })).toBe(false);
    expect(boolean(BoolInput { Bool: true })).toBe(true);
    expect(boolean(BoolInput { Bool: false })).toBe(false);
    expect(boolean(BoolInput { Other: {} })).toBe(false);

    expect(isBooleanable(BoolInput { Num: 0.0 })).toBe(true);
    expect(isBooleanable(BoolInput { Num: 1.0 })).toBe(true);
    expect(isBooleanable(BoolInput { Num: 2.0 })).toBe(false);
    expect(isBooleanable(BoolInput { Bool: false })).toBe(true);
    expect(isBooleanable(BoolInput { Other: {} })).toBe(false);
});
