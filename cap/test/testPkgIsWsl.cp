// Tests for is-wsl (crates.io/is-wsl@0.4.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { isWsl, isWslFrom, containsMicrosoft, getOsRelease } from "is-wsl";

test("is-wsl: containsMicrosoft is case-insensitive", () => {
    expect(containsMicrosoft("5.15.90.1-microsoft-standard-WSL2")).toBe(true);
    expect(containsMicrosoft("Linux version 4.4.0-19041-Microsoft")).toBe(true);
    expect(containsMicrosoft("6.1.0-18-amd64")).toBe(false);
});

test("is-wsl: isWslFrom handles Linux/non-Linux, WSL1/WSL2, and Docker exclusion", () => {
    expect(isWslFrom(false, "5.15.90.1-microsoft-standard-WSL2", null, false)).toBe(false);
    expect(isWslFrom(true, "5.15.90.1-microsoft-standard-WSL2", null, false)).toBe(true);
    expect(isWslFrom(true, "5.15.90.1-microsoft-standard-WSL2", null, true)).toBe(false);
    expect(isWslFrom(true, "6.1.0-generic", "Linux version 4.4.0-Microsoft", false)).toBe(true);
    expect(isWslFrom(true, "6.1.0-generic", "Linux version 4.4.0-Microsoft", true)).toBe(false);
    expect(isWslFrom(true, "6.1.0-generic", "Linux version 6.1.0-generic", false)).toBe(false);
});

test("is-wsl: isWsl returns consistent cached boolean and getOsRelease reads kernel release", () => {
    const first = isWsl();
    const second = isWsl();
    expect(first == second).toBe(true);
    const alloc = std.testing.allocator;
    const rel = try getOsRelease(alloc);
    defer alloc.free(rel);
    expect(rel.len > 0).toBe(true);
    expect(rel[rel.len - 1] != '\n').toBe(true);
});
