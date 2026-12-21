// Source: npm/wide-align@1.1.5 (https://github.com/iarna/wide-align, ISC) | Upstream LOC: 65 -> CP LOC: 67 (103.1%)
const std = @import("std");
import { stringWidth } from "../../string-width/src/index.cp";

fn isSpace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0B || ch == 0x0C;
}

fn trimLeft(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isSpace(s[i])) {
        i += 1;
    }
    return s[i..];
}

fn trimRight(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 && isSpace(s[end - 1])) {
        end -= 1;
    }
    return s[0..end];
}

fn trimBoth(s: []const u8): []const u8 {
    return trimRight(trimLeft(s));
}

pub fn createPadding(alloc: std.mem.Allocator, width: usize): ![]u8 {
    let buf = try unsafe { alloc.alloc(u8, width) };
    @memset(buf, ' ');
    return buf;
}

fn buildAligned(alloc: std.mem.Allocator, pad_left: usize, body: []const u8, pad_right: usize): ![]u8 {
    const total = pad_left + body.len + pad_right;
    let out = try unsafe { alloc.alloc(u8, total) };
    if (pad_left > 0) @memset(out[0..pad_left], ' ');
    if (body.len > 0) @memcpy(out[pad_left .. pad_left + body.len], body);
    if (pad_right > 0) @memset(out[pad_left + body.len .. total], ' ');
    return out;
}

pub fn left(alloc: std.mem.Allocator, str: []const u8, width: usize): ![]u8 {
    const trimmed = trimRight(str);
    if (trimmed.len == 0 && str.len >= width) return unsafe { alloc.dupe(u8, str) };
    const str_width = stringWidth(trimmed);
    const pad_right: usize = if (str_width < width) width - str_width else 0;
    return buildAligned(alloc, 0, trimmed, pad_right);
}

pub fn right(alloc: std.mem.Allocator, str: []const u8, width: usize): ![]u8 {
    const trimmed = trimLeft(str);
    if (trimmed.len == 0 && str.len >= width) return unsafe { alloc.dupe(u8, str) };
    const str_width = stringWidth(trimmed);
    const pad_left: usize = if (str_width < width) width - str_width else 0;
    return buildAligned(alloc, pad_left, trimmed, 0);
}

pub fn center(alloc: std.mem.Allocator, str: []const u8, width: usize): ![]u8 {
    const trimmed = trimBoth(str);
    if (trimmed.len == 0 && str.len >= width) return unsafe { alloc.dupe(u8, str) };
    const str_width = stringWidth(trimmed);
    const pad_left: usize = if (str_width < width) (width - str_width) / 2 else 0;
    const pad_right: usize = if (str_width < width) width - (str_width + pad_left) else 0;
    return buildAligned(alloc, pad_left, trimmed, pad_right);
}
