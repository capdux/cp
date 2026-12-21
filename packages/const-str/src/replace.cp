// String replacement, repetition, concatenation, and padding utilities matching `const-str/__ctfe/{replace, repeat, concat}.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { equal, find, rfind, startsWith, endsWith } from "./bytes.cp";

/// Replaces all non-overlapping occurrences of `needle` in `s` with `to`.
pub fn replace(allocator: std.mem.Allocator, s: []const u8, needle: []const u8, to: []const u8): ([]u8)! {
    if (needle.len == 0) {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, to);
        for (c of s) {
            try out.append(allocator, c);
            try out.appendSlice(allocator, to);
        }
        return out.toOwnedSlice(allocator);
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;
    while (pos <= s.len) {
        if (rel := find(s[pos..], needle)) {
            try out.appendSlice(allocator, s[pos .. pos + rel]);
            try out.appendSlice(allocator, to);
            pos += rel + needle.len;
        } else {
            try out.appendSlice(allocator, s[pos..]);
            break;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Replaces at most `count` occurrences of `needle` in `s` with `to`.
pub fn replacen(allocator: std.mem.Allocator, s: []const u8, needle: []const u8, to: []const u8, count: usize): ([]u8)! {
    if (count == 0 or needle.len == 0) return unsafe { allocator.dupe(u8, s) };
    let out = OwnedBytes.init(allocator);
    let pos: usize = 0;
    let done: usize = 0;
    while (pos <= s.len) {
        if (done < count) {
            if (rel := find(s[pos..], needle)) {
                try out.appendSlice(s[pos .. pos + rel]);
                try out.appendSlice(to);
                pos += rel + needle.len;
                done += 1;
                continue;
            }
        }
        try out.appendSlice(s[pos..]);
        break;
    }
    return out.toOwnedSlice();
}

/// Replaces only the first occurrence of `needle` in `s` with `to`.
pub fn replaceFirst(allocator: std.mem.Allocator, s: []const u8, needle: []const u8, to: []const u8): ([]u8)! {
    return replacen(allocator, s, needle, to, 1);
}

/// Replaces only the last occurrence of `needle` in `s` with `to`.
pub fn replaceLast(allocator: std.mem.Allocator, s: []const u8, needle: []const u8, to: []const u8): ([]u8)! {
    if (needle.len == 0) return unsafe { allocator.dupe(u8, s) };
    const idx = rfind(s, needle) orelse return unsafe { allocator.dupe(u8, s) };
    let out = try unsafe { allocator.alloc(u8, s.len - needle.len + to.len) };
    @memcpy(out[0..idx], s[0..idx]);
    @memcpy(out[idx .. idx + to.len], to);
    @memcpy(out[idx + to.len ..], s[idx + needle.len ..]);
    return out;
}

/// Replaces every occurrence of byte `old_b` with `new_b`.
pub fn replaceByte(allocator: std.mem.Allocator, s: []const u8, old_b: u8, new_b: u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) {
        out[i] = if (s[i] == old_b) new_b else s[i];
    }
    return out;
}

/// Replaces byte range `s[start..end]` with `replacement`.
pub fn replaceRange(allocator: std.mem.Allocator, s: []const u8, start: usize, end: usize, replacement: []const u8): ([]u8)! {
    const s_idx = if (start > s.len) s.len else start;
    const e_idx = if (end > s.len) s.len else if (end < s_idx) s_idx else end;
    let out = try unsafe { allocator.alloc(u8, s_idx + replacement.len + (s.len - e_idx)) };
    @memcpy(out[0..s_idx], s[0..s_idx]);
    @memcpy(out[s_idx .. s_idx + replacement.len], replacement);
    @memcpy(out[s_idx + replacement.len ..], s[e_idx..]);
    return out;
}

/// Removes all occurrences of `needle` from `s`.
pub fn removeAll(allocator: std.mem.Allocator, s: []const u8, needle: []const u8): ([]u8)! {
    return replace(allocator, s, needle, "");
}

/// Repeats string `s` `n` times (`const_str::repeat!`).
pub fn repeat(allocator: std.mem.Allocator, s: []const u8, n: usize): ([]u8)! {
    if (n == 0 or s.len == 0) return unsafe { allocator.alloc(u8, 0) };
    let out = try unsafe { allocator.alloc(u8, s.len * n) };
    for (i of 0..n) {
        @memcpy(out[i * s.len .. (i + 1) * s.len], s);
    }
    return out;
}

/// Concatenates an arbitrary slice of strings (`const_str::concat!`).
pub fn concat(allocator: std.mem.Allocator, parts: []const []const u8): ([]u8)! {
    let total: usize = 0;
    for (p of parts) total += p.len;
    let out = try unsafe { allocator.alloc(u8, total) };
    let pos: usize = 0;
    for (p of parts) {
        @memcpy(out[pos .. pos + p.len], p);
        pos += p.len;
    }
    return out;
}

/// Concatenates two strings.
pub fn concat2(allocator: std.mem.Allocator, a: []const u8, b: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, a.len + b.len) };
    @memcpy(out[0..a.len], a);
    @memcpy(out[a.len..], b);
    return out;
}

/// Concatenates three strings.
pub fn concat3(allocator: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, a.len + b.len + c.len) };
    @memcpy(out[0..a.len], a);
    @memcpy(out[a.len .. a.len + b.len], b);
    @memcpy(out[a.len + b.len ..], c);
    return out;
}

/// Ensures `s` begins with `prefix`, prepending it if absent.
pub fn ensurePrefix(allocator: std.mem.Allocator, s: []const u8, prefix: []const u8): ([]u8)! {
    if (startsWith(s, prefix)) return unsafe { allocator.dupe(u8, s) };
    return concat2(allocator, prefix, s);
}

/// Ensures `s` ends with `suffix`, appending it if absent.
pub fn ensureSuffix(allocator: std.mem.Allocator, s: []const u8, suffix: []const u8): ([]u8)! {
    if (endsWith(s, suffix)) return unsafe { allocator.dupe(u8, s) };
    return concat2(allocator, s, suffix);
}

/// Inserts `ins` into `s` at byte index `idx` (clamped to `s.len`).
pub fn insertAt(allocator: std.mem.Allocator, s: []const u8, idx: usize, ins: []const u8): ([]u8)! {
    const pos = if (idx > s.len) s.len else idx;
    return replaceRange(allocator, s, pos, pos, ins);
}

/// Left-pads `s` with `pad_char` to reach `width` bytes.
pub fn padLeft(allocator: std.mem.Allocator, s: []const u8, width: usize, pad_char: u8): ([]u8)! {
    if (s.len >= width) return unsafe { allocator.dupe(u8, s) };
    const pad_len = width - s.len;
    let out = try unsafe { allocator.alloc(u8, width) };
    @memset(out[0..pad_len], pad_char);
    @memcpy(out[pad_len..], s);
    return out;
}

/// Right-pads `s` with `pad_char` to reach `width` bytes.
pub fn padRight(allocator: std.mem.Allocator, s: []const u8, width: usize, pad_char: u8): ([]u8)! {
    if (s.len >= width) return unsafe { allocator.dupe(u8, s) };
    let out = try unsafe { allocator.alloc(u8, width) };
    @memcpy(out[0..s.len], s);
    @memset(out[s.len..], pad_char);
    return out;
}

/// Centers `s` with `pad_char` to reach `width` bytes.
pub fn padCenter(allocator: std.mem.Allocator, s: []const u8, width: usize, pad_char: u8): ([]u8)! {
    if (s.len >= width) return unsafe { allocator.dupe(u8, s) };
    const total_pad = width - s.len;
    const left_pad = total_pad / 2;
    const right_pad = total_pad - left_pad;
    let out = try unsafe { allocator.alloc(u8, width) };
    @memset(out[0..left_pad], pad_char);
    @memcpy(out[left_pad .. left_pad + s.len], s);
    @memset(out[left_pad + s.len .. left_pad + s.len + right_pad], pad_char);
    return out;
}

/// Truncates `s` to at most `max_len` bytes, appending `ellipsis` if truncated.
pub fn truncateWithEllipsis(allocator: std.mem.Allocator, s: []const u8, max_len: usize, ellipsis: []const u8): ([]u8)! {
    if (s.len <= max_len) return unsafe { allocator.dupe(u8, s) };
    if (ellipsis.len >= max_len) return unsafe { allocator.dupe(u8, ellipsis[0..max_len]) };
    const keep = max_len - ellipsis.len;
    return concat2(allocator, s[0..keep], ellipsis);
}
