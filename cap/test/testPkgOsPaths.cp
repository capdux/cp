// Unit tests for packages/os-paths (npm/os-paths@7.4.0)
const std = @import("std");
import { EnvEntry, OsPaths, Platform, home, temp } from "../../packages/os-paths/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // POSIX env adapter
    let posix_env: [2]EnvEntry = undefined;
    posix_env[0] = .{ .key = "HOME", .value = "/home/alice///" };
    posix_env[1] = .{ .key = "TMPDIR", .value = "/var/tmp/" };
    const p = OsPaths.withAdapter(.posix, &posix_env, null, null);
    const ph = (try p.home(alloc)).?;
    defer alloc.free(ph);
    try std.testing.expectEqualStrings("/home/alice", ph);
    const pt = try p.temp(alloc);
    defer alloc.free(pt);
    try std.testing.expectEqualStrings("/var/tmp", pt);

    // Windows env adapter (USERPROFILE + LOCALAPPDATA fallback for temp)
    let win_env: [2]EnvEntry = undefined;
    win_env[0] = .{ .key = "USERPROFILE", .value = "C:\\Users\\Alice\\" };
    win_env[1] = .{ .key = "LOCALAPPDATA", .value = "C:\\Users\\Alice\\AppData\\Local" };
    const w = OsPaths.withAdapter(.windows, &win_env, null, null);
    const wh = (try w.home(alloc)).?;
    defer alloc.free(wh);
    try std.testing.expectEqualStrings("C:\\Users\\Alice", wh);
    const wt = try w.temp(alloc);
    defer alloc.free(wt);
    try std.testing.expectEqualStrings("C:\\Users\\Alice\\AppData\\Local\\Temp", wt);

    // Default host temp always returns non-empty path
    const host_tmp = try temp(alloc);
    defer alloc.free(host_tmp);
    try std.testing.expect(host_tmp.len > 0);
    if (hh := try home(alloc)) alloc.free(hh);
    std.debug.print("PASS testPkgOsPaths\n", .{});
}
