// Unit tests for packages/xdg-portable (npm/xdg-portable@10.6.0)
const std = @import("std");
import { EnvEntry, Platform, Xdg } from "../../packages/xdg-portable/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Linux defaults + XDG_CONFIG_DIRS
    let linux_env: [3]EnvEntry = undefined;
    linux_env[0] = .{ .key = "HOME", .value = "/home/bob" };
    linux_env[1] = .{ .key = "XDG_CONFIG_DIRS", .value = "/etc/xdg:/opt/xdg" };
    linux_env[2] = .{ .key = "XDG_RUNTIME_DIR", .value = "/run/user/1000" };
    const lx = Xdg.withAdapter(.linux, &linux_env, null, null);
    const lc = try lx.cache(alloc);
    defer alloc.free(lc);
    try std.testing.expectEqualStrings("/home/bob/.cache", lc);
    const lcfg = try lx.config(alloc);
    defer alloc.free(lcfg);
    try std.testing.expectEqualStrings("/home/bob/.config", lcfg);
    const ldata = try lx.data(alloc);
    defer alloc.free(ldata);
    try std.testing.expectEqualStrings("/home/bob/.local/share", ldata);
    const lstate = try lx.state(alloc);
    defer alloc.free(lstate);
    try std.testing.expectEqualStrings("/home/bob/.local/state", lstate);
    const lrt = (try lx.runtime(alloc)).?;
    defer alloc.free(lrt);
    try std.testing.expectEqualStrings("/run/user/1000", lrt);

    const dirs = try lx.configDirs(alloc);
    defer {
        for (d in dirs) alloc.free(d);
        alloc.free(dirs);
    }
    try std.testing.expectEqual(@as(usize, 3), dirs.len);
    try std.testing.expectEqualStrings("/home/bob/.config", dirs[0]);
    try std.testing.expectEqualStrings("/etc/xdg", dirs[1]);
    try std.testing.expectEqualStrings("/opt/xdg", dirs[2]);

    // macOS defaults
    const mac = Xdg.withAdapter(.macos, &.{}, "/Users/bob", null);
    const mdata = try mac.data(alloc);
    defer alloc.free(mdata);
    try std.testing.expectEqualStrings("/Users/bob/Library/Application Support", mdata);

    // Windows defaults
    let win_env: [1]EnvEntry = undefined;
    win_env[0] = .{ .key = "USERPROFILE", .value = "C:\\Users\\Bob" };
    const wx = Xdg.withAdapter(.windows, &win_env, null, null);
    const wcache = try wx.cache(alloc);
    defer alloc.free(wcache);
    try std.testing.expectEqualStrings("C:\\Users\\Bob\\AppData\\Local\\xdg.cache", wcache);

    std.debug.print("PASS testPkgXdgPortable\n", .{});
}
