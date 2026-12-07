// Tests for env-home (crates.io/env_home@0.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { Platform, envHomeDir, envHomeDirWith } from "env-home";

test("env-home: platform resolution with explicit env values", () => {
    const unix_home = envHomeDirWith(Platform.Unix, "/home/alice", "C:\\Users\\Alice");
    expect(unix_home != null).toBe(true);
    expect(std.mem.eql(u8, unix_home.?, "/home/alice")).toBe(true);

    const win_home = envHomeDirWith(Platform.Windows, "/home/alice", "C:\\Users\\Alice");
    expect(win_home != null).toBe(true);
    expect(std.mem.eql(u8, win_home.?, "C:\\Users\\Alice")).toBe(true);

    // Unset returns null
    expect(envHomeDirWith(Platform.Unix, null, "C:\\Users\\Alice") == null).toBe(true);
    expect(envHomeDirWith(Platform.Windows, "/home/alice", null) == null).toBe(true);

    // Empty string returns null (differs from home::home_dir)
    expect(envHomeDirWith(Platform.Unix, "", "C:\\Users\\Alice") == null).toBe(true);
    expect(envHomeDirWith(Platform.Windows, "/home/alice", "") == null).toBe(true);

    // Other platforms always return null
    expect(envHomeDirWith(Platform.Other, "/home/alice", "C:\\Users\\Alice") == null).toBe(true);
});

test("env-home: live process HOME lookup", () => {
    const raw = std.c.getenv("HOME");
    const res = envHomeDir();
    if (ptr := raw) {
        const expected = std.mem.span(ptr);
        if (expected.len == 0) {
            expect(res == null).toBe(true);
        } else {
            expect(res != null).toBe(true);
            expect(std.mem.eql(u8, res.?, expected)).toBe(true);
        }
    } else {
        expect(res == null).toBe(true);
    }
});
