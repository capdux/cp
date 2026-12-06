// Tests for is-windows (npm is-windows@1.0.2 1:1 port)

const builtin = @import("builtin");
import { test, expect } from "cap:test";
import {
    WIN32_PLATFORM,
    OSTYPE_MSYS,
    OSTYPE_CYGWIN,
    hostPlatform,
    isWindowsPlatform,
    isMsysOrCygwin,
    isWindowsEnv,
    isWindows,
} from "../../packages/is-windows/src/index.cp";

test("isWindowsPlatform checks win32", () => {
    expect(isWindowsPlatform(WIN32_PLATFORM)).toBe(true);
    expect(isWindowsPlatform("win32")).toBe(true);
    expect(isWindowsPlatform("linux")).toBe(false);
    expect(isWindowsPlatform("darwin")).toBe(false);
    expect(isWindowsPlatform("WIN32")).toBe(false);
    expect(isWindowsPlatform(null)).toBe(false);
});

test("isMsysOrCygwin matches /^(msys|cygwin)$/", () => {
    expect(isMsysOrCygwin(OSTYPE_MSYS)).toBe(true);
    expect(isMsysOrCygwin(OSTYPE_CYGWIN)).toBe(true);
    expect(isMsysOrCygwin("msys2")).toBe(false);
    expect(isMsysOrCygwin("cygwin64")).toBe(false);
    expect(isMsysOrCygwin("linux-gnu")).toBe(false);
    expect(isMsysOrCygwin("")).toBe(false);
    expect(isMsysOrCygwin(null)).toBe(false);
});

test("isWindowsEnv mirrors upstream process.platform || OSTYPE logic", () => {
    expect(isWindowsEnv("win32", null)).toBe(true);
    expect(isWindowsEnv("win32", "linux-gnu")).toBe(true);
    expect(isWindowsEnv("linux", "msys")).toBe(true);
    expect(isWindowsEnv("darwin", "cygwin")).toBe(true);
    expect(isWindowsEnv("linux", "linux-gnu")).toBe(false);
    expect(isWindowsEnv("darwin", null)).toBe(false);
    expect(isWindowsEnv(null, null)).toBe(false);
});

test("hostPlatform and isWindows reflect host environment", () => {
    const plat = hostPlatform();
    expect(plat.len > 0).toBe(true);
    if (builtin.os.tag == .windows) {
        expect(isWindows()).toBe(true);
    } else if (builtin.os.tag == .linux) {
        expect(isWindowsPlatform(plat)).toBe(false);
    }
});
