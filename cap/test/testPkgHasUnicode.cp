// Tests for has-unicode (npm/has-unicode@2.0.1)
import { test, expect } from "cap:test";
import { hasUnicode, hasUnicodeWithEnv } from "has-unicode";

test("has-unicode: detects UTF-8 / UTF8 locales case-insensitively", () => {
    expect(hasUnicodeWithEnv(false, "en_US.UTF-8", null, null)).toBe(true);
    expect(hasUnicodeWithEnv(false, null, "C.utf8", null)).toBe(true);
    expect(hasUnicodeWithEnv(false, null, null, "zh_CN.utf-8")).toBe(true);
    expect(hasUnicodeWithEnv(false, null, null, "en_GB.UTF8")).toBe(true);
});

test("has-unicode: rejects non-UTF8 locales, empty env, and Windows", () => {
    expect(hasUnicodeWithEnv(false, "C", null, null)).toBe(false);
    expect(hasUnicodeWithEnv(false, "POSIX", "en_US.UTF-8", "en_US.UTF-8")).toBe(false);
    expect(hasUnicodeWithEnv(false, null, null, null)).toBe(false);
    expect(hasUnicodeWithEnv(true, "en_US.UTF-8", "en_US.UTF-8", "en_US.UTF-8")).toBe(false);
});

test("has-unicode: runtime hasUnicode() executes cleanly", () => {
    const res = hasUnicode();
    expect(res == true || res == false).toBe(true);
});
