// Tests for is-regexp (npm is-regexp@3.1.0 1:1 port)

import { test, expect } from "cap:test";
import { isRegexp } from "../../packages/is-regexp/src/index.cp";

test("isRegexp detects [object RegExp] and rejects other tags", () => {
    expect(isRegexp("[object RegExp]")).toBe(true);
    expect(isRegexp("[object regexp]")).toBe(false);
    expect(isRegexp("[object Object]")).toBe(false);
    expect(isRegexp("[object String]")).toBe(false);
    expect(isRegexp("[object Array]")).toBe(false);
    expect(isRegexp("")).toBe(false);
});
