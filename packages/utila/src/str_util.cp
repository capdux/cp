// String utility helpers ported from utila/lib/string.js
const std = @import("std");

pub fn repeat(alloc: std.mem.Allocator, ch: []const u8, count: usize): ![]u8 {
    if (count == 0 || ch.len == 0) {
        return unsafe { alloc.alloc(u8, 0) };
    }
    let out = try unsafe { alloc.alloc(u8, ch.len * count) };
    for (i of 0..count) {
        std.mem.copyForwards(u8, out[i * ch.len .. (i + 1) * ch.len], ch);
    }
    return out;
}

pub fn pad(alloc: std.mem.Allocator, text: []const u8, width: usize, pad_str: []const u8): ![]u8 {
    const z = if (pad_str.len == 0) "0" else pad_str;
    if (text.len >= width) {
        return unsafe { alloc.dupe(u8, text) };
    }
    const diff = width - text.len;
    let out = try unsafe { alloc.alloc(u8, diff * z.len + text.len) };
    for (i of 0..diff) {
        std.mem.copyForwards(u8, out[i * z.len .. (i + 1) * z.len], z);
    }
    std.mem.copyForwards(u8, out[diff * z.len ..], text);
    return out;
}

pub fn padInt(alloc: std.mem.Allocator, n: i64, width: usize, pad_str: []const u8): ![]u8 {
    let num_buf: [64]u8 = undefined;
    const text = try std.fmt.bufPrint(&num_buf, "{d}", .{n});
    return pad(alloc, text, width, pad_str);
}

pub fn padZero(alloc: std.mem.Allocator, text: []const u8, width: usize): ![]u8 {
    return pad(alloc, text, width, "0");
}
