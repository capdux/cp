import {
    PanicInfo,
    formatPanicMessage,
    hook,
    setOnce,
    isInstalled,
    setSink,
    setStackTraceLimit,
    getStackTraceLimit,
    invocationCount,
    resetForTest,
} from "../../packages/console-error-panic-hook/src/index.cp";
const std = @import("std");

let g_captured_len: usize = 0;
let g_captured_buf: [512]u8 = undefined;

fn captureSink(msg: []const u8) {
    const n = if (msg.len < g_captured_buf.len) msg.len else g_captured_buf.len;
    for (i of 0..n) g_captured_buf[i] = msg[i];
    g_captured_len = n;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    resetForTest();

    // setOnce installs atomically once
    try std.testing.expect(!isInstalled());
    try std.testing.expect(setOnce());
    try std.testing.expect(isInstalled());
    try std.testing.expect(!setOnce());

    // Format with location and stack trace limit
    setStackTraceLimit(2);
    try std.testing.expectEqual(@as(u32, 2), getStackTraceLimit());
    const info = PanicInfo{
        .message = "index out of bounds",
        .file = "src/main.cp",
        .line = 42,
        .column = 9,
        .stack = "frame0\nframe1\nframe2",
    };
    const formatted = try formatPanicMessage(alloc, info);
    defer alloc.free(formatted);
    try std.testing.expect(std.mem.indexOf(u8, formatted, "panicked at 'index out of bounds', src/main.cp:42:9") != null);
    try std.testing.expect(std.mem.indexOf(u8, formatted, "Stack:\n\nframe0\nframe1\n\n") != null);
    try std.testing.expect(std.mem.indexOf(u8, formatted, "frame2") == null);

    // Custom sink dispatch
    setSink(captureSink);
    hook(info);
    try std.testing.expectEqual(@as(usize, 1), invocationCount());
    try std.testing.expect(g_captured_len > 0);
    try std.testing.expectEqualStrings(formatted, g_captured_buf[0..g_captured_len]);
    resetForTest();
}
