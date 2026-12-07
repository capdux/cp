// Tests for os-tmpdir (npm/os-tmpdir@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { osTmpdir, osTmpdirWithEnv, TmpdirEnv, stripTrailingSlash } from "os-tmpdir";

test("os-tmpdir: POSIX and Windows resolution with trailing slash stripping", () => {
    const alloc = std.testing.allocator;

    const p1 = try osTmpdirWithEnv(alloc, TmpdirEnv { is_windows: false, tmpdir: "/var/tmp/" });
    defer alloc.free(p1);
    expect(std.mem.eql(u8, p1, "/var/tmp")).toBe(true);

    const p2 = try osTmpdirWithEnv(alloc, TmpdirEnv { is_windows: false });
    defer alloc.free(p2);
    expect(std.mem.eql(u8, p2, "/tmp")).toBe(true);

    const p_root = try osTmpdirWithEnv(alloc, TmpdirEnv { is_windows: false, tmpdir: "/" });
    defer alloc.free(p_root);
    expect(std.mem.eql(u8, p_root, "/")).toBe(true);

    const w1 = try osTmpdirWithEnv(alloc, TmpdirEnv { is_windows: true, temp: "C:\\Temp\\" });
    defer alloc.free(w1);
    expect(std.mem.eql(u8, w1, "C:\\Temp")).toBe(true);

    const w_drive = stripTrailingSlash("C:\\", true);
    expect(std.mem.eql(u8, w_drive, "C:\\")).toBe(true);

    const w_fallback = try osTmpdirWithEnv(alloc, TmpdirEnv { is_windows: true, system_root: "C:\\Windows" });
    defer alloc.free(w_fallback);
    expect(std.mem.eql(u8, w_fallback, "C:\\Windows\\temp")).toBe(true);

    const host_tmp = try osTmpdir(alloc);
    defer alloc.free(host_tmp);
    expect(host_tmp.len > 0).toBe(true);
});
