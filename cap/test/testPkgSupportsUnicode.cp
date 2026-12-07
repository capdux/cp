// cap/test/testPkgSupportsUnicode.cp — Tests for supports-unicode package
import { test, expect } from "cap:test";
import { Stream, on, supportsUnicode, supportsUnicodeFromEnv } from "supports-unicode";

test("supports-unicode: unix locale detection", () => {
    expect(supportsUnicodeFromEnv(false, false, false, null, null, "xterm-256color", "en_US.UTF-8", null, null)).toBe(true);
    expect(supportsUnicodeFromEnv(false, false, false, null, null, "xterm-256color", null, "C.utf8", null)).toBe(true);
    expect(supportsUnicodeFromEnv(false, false, false, null, null, "xterm-256color", null, null, "zh_CN.utf-8")).toBe(true);
    expect(supportsUnicodeFromEnv(false, false, false, null, null, "xterm-256color", null, null, "C")).toBe(false);
    expect(supportsUnicodeFromEnv(false, false, false, null, null, "linux", "en_US.UTF-8", null, null)).toBe(false);
});

test("supports-unicode: windows terminal detection", () => {
    expect(supportsUnicodeFromEnv(true, false, false, null, null, null, null, null, null)).toBe(false);
    expect(supportsUnicodeFromEnv(true, true, false, null, null, null, null, null, null)).toBe(true);
    expect(supportsUnicodeFromEnv(true, false, true, null, null, null, null, null, null)).toBe(true);
    expect(supportsUnicodeFromEnv(true, false, false, "{cmd:Cmder}", null, null, null, null, null)).toBe(true);
    expect(supportsUnicodeFromEnv(true, false, false, null, "vscode", null, null, null, null)).toBe(true);
    expect(supportsUnicodeFromEnv(true, false, false, null, null, "xterm-256color", null, null, null)).toBe(true);
    expect(supportsUnicodeFromEnv(true, false, false, null, null, "alacritty", null, null, null)).toBe(true);
});

test("supports-unicode: on() and supportsUnicode() callable", () => {
    const _a = on(Stream.Stdout);
    const _b = on(Stream.Stderr);
    const _c = supportsUnicode();
    expect(_a == true || _a == false).toBe(true);
    expect(_b == true || _b == false).toBe(true);
    expect(_c == true || _c == false).toBe(true);
});
