import { buildCommand, detectPlatform, escapeWindowsArg, OpenerOptions } from "../../packages/opener/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Linux default
    const urls: [1][]const u8 = ["https://example.com/?a=1&b=2^3"];
    let linux_cmd = try buildCommand(alloc, &urls, OpenerOptions{ platform_override: "linux" });
    defer linux_cmd.deinit(alloc);
    try std.testing.expectEqualStrings("xdg-open", linux_cmd.program);
    try std.testing.expectEqual(@as(usize, 1), linux_cmd.args.items.len);

    // macOS with custom command
    let mac_cmd = try buildCommand(alloc, &urls, OpenerOptions{ platform_override: "darwin", command: "google-chrome" });
    defer mac_cmd.deinit(alloc);
    try std.testing.expectEqualStrings("google-chrome", mac_cmd.program);

    // Windows / WSL escaping
    try std.testing.expectEqualStrings("win32", detectPlatform(OpenerOptions{
        platform_override: "linux",
        os_release_override: "5.15.0-Microsoft-standard",
    }));
    const esc = try escapeWindowsArg(alloc, "a&b^c");
    defer alloc.free(esc);
    try std.testing.expectEqualStrings("a^&b^^c", esc);

    let win_cmd = try buildCommand(alloc, &urls, OpenerOptions{ platform_override: "win32", command: "firefox" });
    defer win_cmd.deinit(alloc);
    try std.testing.expectEqualStrings("cmd.exe", win_cmd.program);
    try std.testing.expectEqualStrings("/c", win_cmd.args.items[0]);
    try std.testing.expectEqualStrings("start", win_cmd.args.items[1]);
    try std.testing.expectEqualStrings("\"\"", win_cmd.args.items[2]);
    try std.testing.expectEqualStrings("firefox", win_cmd.args.items[3]);
    try std.testing.expectEqualStrings("https://example.com/?a=1^&b=2^^3", win_cmd.args.items[4]);
}
