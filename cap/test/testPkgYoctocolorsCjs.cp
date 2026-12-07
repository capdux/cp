// Tests for yoctocolors-cjs (npm/yoctocolors-cjs@2.1.3)
const std = @import("std");
import {
    setHasColors,
    hasColors,
    red,
    blue,
    bold,
    dim,
    overline,
    bgGreen,
    cyanBright,
    bgWhiteBright,
} from "yoctocolors-cjs";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Disabled colors returns unmodified input
    setHasColors(false);
    try std.testing.expect(!hasColors());
    const plain = try red(alloc, "hello");
    defer alloc.free(plain);
    try std.testing.expectEqualStrings("hello", plain);

    // 2. Enabled basic foreground, background, modifier, bright styles
    setHasColors(true);
    try std.testing.expect(hasColors());

    const r = try red(alloc, "hello");
    defer alloc.free(r);
    try std.testing.expectEqualStrings("\x1b[31mhello\x1b[39m", r);

    const bg = try bgGreen(alloc, "ok");
    defer alloc.free(bg);
    try std.testing.expectEqualStrings("\x1b[42mok\x1b[49m", bg);

    const ov = try overline(alloc, "top");
    defer alloc.free(ov);
    try std.testing.expectEqualStrings("\x1b[53mtop\x1b[55m", ov);

    const cb = try cyanBright(alloc, "sky");
    defer alloc.free(cb);
    try std.testing.expectEqualStrings("\x1b[96msky\x1b[39m", cb);

    const bwb = try bgWhiteBright(alloc, "snow");
    defer alloc.free(bwb);
    try std.testing.expectEqualStrings("\x1b[107msnow\x1b[49m", bwb);

    // 3. Nested color replacement (close != 22)
    const inner_blue = try blue(alloc, "world");
    defer alloc.free(inner_blue);
    const nested_in = try std.mem.concat(alloc, u8, &.{ "hello ", inner_blue, "!" });
    defer alloc.free(nested_in);
    const nested_red = try red(alloc, nested_in);
    defer alloc.free(nested_red);
    try std.testing.expectEqualStrings("\x1b[31mhello \x1b[34mworld\x1b[31m!\x1b[39m", nested_red);

    // 4. Nested SGR 22 (bold + dim) reopens outer after closeCode
    const inner_dim = try dim(alloc, "mid");
    defer alloc.free(inner_dim);
    const nested_bd_in = try std.mem.concat(alloc, u8, &.{ "a ", inner_dim, " b" });
    defer alloc.free(nested_bd_in);
    const nested_bold = try bold(alloc, nested_bd_in);
    defer alloc.free(nested_bold);
    try std.testing.expectEqualStrings("\x1b[1ma \x1b[2mmid\x1b[22m\x1b[1m b\x1b[22m", nested_bold);

    setHasColors(null);
}
