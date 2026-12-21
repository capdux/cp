// String splitting, joining, and squishing utilities matching `const-str/__ctfe/{split, squish}.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { equal, find, rfind, isAsciiWhitespace, indexOfByte } from "./bytes.cp";

/// Pair of slices returned by `splitOnce` and `rsplitOnce`.
pub struct SplitPair {
    left: []const u8;
    right: []const u8;
}

/// Splits `s` on the first occurrence of `sep`, returning `{ left, right }` or `null`.
pub fn splitOnce(s: []const u8, sep: []const u8): SplitPair? {
    const idx = find(s, sep) orelse return null;
    return .{ .left = s[0..idx], .right = s[idx + sep.len ..] };
}

/// Splits `s` on the last occurrence of `sep`, returning `{ left, right }` or `null`.
pub fn rsplitOnce(s: []const u8, sep: []const u8): SplitPair? {
    const idx = rfind(s, sep) orelse return null;
    return .{ .left = s[0..idx], .right = s[idx + sep.len ..] };
}

/// Splits `s` by `sep` into a newly allocated slice of substrings.
pub fn split(allocator: std.mem.Allocator, s: []const u8, sep: []const u8): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);

    if (sep.len == 0) {
        try parts.append(allocator, "");
        for (i of 0..s.len) {
            try parts.append(allocator, s[i .. i + 1]);
        }
        try parts.append(allocator, "");
        return parts.toOwnedSlice(allocator);
    }

    let pos: usize = 0;
    while (pos <= s.len) {
        if (rel := find(s[pos..], sep)) {
            try parts.append(allocator, s[pos .. pos + rel]);
            pos += rel + sep.len;
        } else {
            try parts.append(allocator, s[pos..]);
            break;
        }
    }
    return parts.toOwnedSlice(allocator);
}

/// Splits `s` by `sep`, retaining `sep` at the end of each matched piece.
pub fn splitInclusive(allocator: std.mem.Allocator, s: []const u8, sep: []const u8): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    if (s.len == 0) return parts.toOwnedSlice(allocator);
    if (sep.len == 0) {
        for (i of 0..s.len) try parts.append(allocator, s[i .. i + 1]);
        return parts.toOwnedSlice(allocator);
    }

    let pos: usize = 0;
    while (pos < s.len) {
        if (rel := find(s[pos..], sep)) {
            const end = pos + rel + sep.len;
            try parts.append(allocator, s[pos..end]);
            pos = end;
        } else {
            try parts.append(allocator, s[pos..]);
            break;
        }
    }
    return parts.toOwnedSlice(allocator);
}

/// Splits `s` by `sep`, dropping an empty trailing element if `s` ends with `sep`.
pub fn splitTerminator(allocator: std.mem.Allocator, s: []const u8, sep: []const u8): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    if (s.len == 0) return parts.toOwnedSlice(allocator);
    if (sep.len == 0) return split(allocator, s, sep);

    let pos: usize = 0;
    while (pos < s.len) {
        if (rel := find(s[pos..], sep)) {
            try parts.append(allocator, s[pos .. pos + rel]);
            pos += rel + sep.len;
        } else {
            try parts.append(allocator, s[pos..]);
            break;
        }
    }
    return parts.toOwnedSlice(allocator);
}

/// Splits `s` by `sep` into at most `max_parts` pieces.
pub fn splitN(allocator: std.mem.Allocator, s: []const u8, sep: []const u8, max_parts: usize): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    if (max_parts == 0) return parts.toOwnedSlice(allocator);
    if (max_parts == 1 or sep.len == 0) {
        try parts.append(allocator, s);
        return parts.toOwnedSlice(allocator);
    }

    let pos: usize = 0;
    while (parts.items.len + 1 < max_parts) {
        if (rel := find(s[pos..], sep)) {
            try parts.append(allocator, s[pos .. pos + rel]);
            pos += rel + sep.len;
        } else {
            break;
        }
    }
    try parts.append(allocator, s[pos..]);
    return parts.toOwnedSlice(allocator);
}

/// Splits `s` by `sep` from the right into a newly allocated slice (right-to-left order).
pub fn rsplit(allocator: std.mem.Allocator, s: []const u8, sep: []const u8): ([][]const u8)! {
    let fwd = try split(allocator, s, sep);
    let i: usize = 0;
    let j = fwd.len;
    while (i + 1 < j) {
        j -= 1;
        const tmp = fwd[i];
        fwd[i] = fwd[j];
        fwd[j] = tmp;
        i += 1;
    }
    return fwd;
}

/// Splits `s` by `sep` from the right into at most `max_parts` pieces.
pub fn rsplitN(allocator: std.mem.Allocator, s: []const u8, sep: []const u8, max_parts: usize): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    if (max_parts == 0) return parts.toOwnedSlice(allocator);
    if (max_parts == 1 or sep.len == 0) {
        try parts.append(allocator, s);
        return parts.toOwnedSlice(allocator);
    }

    let end = s.len;
    while (parts.items.len + 1 < max_parts) {
        if (idx := rfind(s[0..end], sep)) {
            try parts.append(allocator, s[idx + sep.len .. end]);
            end = idx;
        } else {
            break;
        }
    }
    try parts.append(allocator, s[0..end]);
    return parts.toOwnedSlice(allocator);
}

/// Splits `s` on any single byte present in `delims`.
pub fn splitAny(allocator: std.mem.Allocator, s: []const u8, delims: []const u8): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    let start: usize = 0;
    for (i of 0..s.len) {
        if (indexOfByte(delims, s[i]) != null) {
            try parts.append(allocator, s[start..i]);
            start = i + 1;
        }
    }
    try parts.append(allocator, s[start..]);
    return parts.toOwnedSlice(allocator);
}

/// Splits `s` on runs of ASCII whitespace, discarding empty segments.
pub fn splitAsciiWhitespace(allocator: std.mem.Allocator, s: []const u8): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len and isAsciiWhitespace(s[i])) : (i += 1) {}
        if (i >= s.len) break;
        const start = i;
        while (i < s.len and !isAsciiWhitespace(s[i])) : (i += 1) {}
        try parts.append(allocator, s[start..i]);
    }
    return parts.toOwnedSlice(allocator);
}

/// Splits `s` into lines (`\n` or `\r\n`), excluding line terminators.
pub fn splitLines(allocator: std.mem.Allocator, s: []const u8): ([][]const u8)! {
    let parts = std.ArrayList([]const u8).empty;
    errdefer parts.deinit(allocator);
    if (s.len == 0) return parts.toOwnedSlice(allocator);

    let start: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\n') {
            const line_end = if (i > start and s[i - 1] == '\r') i - 1 else i;
            try parts.append(allocator, s[start..line_end]);
            start = i + 1;
        }
        i += 1;
    }
    if (start < s.len) {
        const line_end = if (s[s.len - 1] == '\r') s.len - 1 else s.len;
        try parts.append(allocator, s[start..line_end]);
    }
    return parts.toOwnedSlice(allocator);
}

/// Counts lines in `s` without allocating.
pub fn countLines(s: []const u8): usize {
    if (s.len == 0) return 0;
    let count: usize = 0;
    let start: usize = 0;
    for (i of 0..s.len) {
        if (s[i] == '\n') {
            count += 1;
            start = i + 1;
        }
    }
    if (start < s.len) count += 1;
    return count;
}

/// Counts ASCII whitespace-delimited words in `s` without allocating.
pub fn countWords(s: []const u8): usize {
    let count: usize = 0;
    let in_word = false;
    for (c of s) {
        if (isAsciiWhitespace(c)) {
            in_word = false;
        } else if (!in_word) {
            count += 1;
            in_word = true;
        }
    }
    return count;
}

/// Joins a slice of strings with `sep`.
pub fn join(allocator: std.mem.Allocator, parts: []const []const u8, sep: []const u8): ([]u8)! {
    if (parts.len == 0) return unsafe { allocator.alloc(u8, 0) };
    let total: usize = sep.len * (parts.len - 1);
    for (p of parts) total += p.len;
    let out = try unsafe { allocator.alloc(u8, total) };
    let pos: usize = 0;
    for (i of 0..parts.len) {
        if (i > 0 and sep.len > 0) {
            @memcpy(out[pos .. pos + sep.len], sep);
            pos += sep.len;
        }
        @memcpy(out[pos .. pos + parts[i].len], parts[i]);
        pos += parts[i].len;
    }
    return out;
}

/// Collapses runs of ASCII whitespace into a single space and trims leading/trailing whitespace (`squish!`).
pub fn squish(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    let need_space = false;
    while (i < s.len) {
        if (isAsciiWhitespace(s[i])) {
            if (out.items.len > 0) need_space = true;
            while (i < s.len and isAsciiWhitespace(s[i])) : (i += 1) {}
        } else {
            if (need_space) {
                try out.appendByte(' ');
                need_space = false;
            }
            try out.appendByte(s[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// Zero-allocation iterator over `sep`-delimited pieces of `s`.
pub struct SplitIter {
    src: []const u8;
    sep: []const u8;
    pos: usize = 0;
    done: bool = false;

    pub static fn init(src: []const u8, sep: []const u8): SplitIter {
        return .{ .src = src, .sep = sep, .pos = 0, .done = false };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.done) return null;
        if (_.sep.len == 0) {
            _.done = true;
            return _.src;
        }
        if (rel := find(_.src[_.pos..], _.sep)) {
            const slice = _.src[_.pos .. _.pos + rel];
            _.pos += rel + _.sep.len;
            return slice;
        }
        _.done = true;
        return _.src[_.pos..];
    }
}
