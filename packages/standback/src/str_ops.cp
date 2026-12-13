// standback::str_ops — Rust 1.40 - 1.60 &str and char backports (strip_prefix/suffix, split_once, rsplit_once, char boundaries)
const std = @import("std");
import { findStr, rfindStr } from "./pattern.cp";

/// Pair of string slices returned by `splitOnce` / `rsplitOnce` (`str::split_once`, Rust 1.52).
pub struct SplitOnceResult {
    pub before: []const u8,
    pub after: []const u8,
}

/// Strip `prefix` from `s` if present (`str::strip_prefix`, Rust 1.45).
pub fn stripPrefixStr(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (!std.mem.startsWith(u8, s, prefix)) return null;
    return s[prefix.len..];
}

/// Strip `suffix` from `s` if present (`str::strip_suffix`, Rust 1.45).
pub fn stripSuffixStr(s: []const u8, suffix: []const u8): ([]const u8)? {
    if (!std.mem.endsWith(u8, s, suffix)) return null;
    return s[0 .. s.len - suffix.len];
}

/// Split `s` on the first occurrence of `delim` (`str::split_once`, Rust 1.52).
pub fn splitOnceStr(s: []const u8, delim: []const u8): SplitOnceResult? {
    const idx = findStr(s, delim) orelse return null;
    return .{
        .before = s[0..idx],
        .after = s[idx + delim.len ..],
    };
}

/// Split `s` on the last occurrence of `delim` (`str::rsplit_once`, Rust 1.52).
pub fn rsplitOnceStr(s: []const u8, delim: []const u8): SplitOnceResult? {
    const idx = rfindStr(s, delim) orelse return null;
    return .{
        .before = s[0..idx],
        .after = s[idx + delim.len ..],
    };
}

/// Check if byte `index` lies on a UTF-8 codepoint boundary (`str::is_char_boundary`).
pub fn isCharBoundary(s: []const u8, index: usize): bool {
    if (index == 0 or index == s.len) return true;
    if (index > s.len) return false;
    return (s[index] & 0xC0) != 0x80;
}

/// Find the largest UTF-8 char boundary `<= index` (`str::floor_char_boundary`).
pub fn floorCharBoundary(s: []const u8, index: usize): usize {
    let i = if (index >= s.len) s.len else index;
    while (i > 0 and !isCharBoundary(s, i)) : (i -= 1) {}
    return i;
}

/// Find the smallest UTF-8 char boundary `>= index` (`str::ceil_char_boundary`).
pub fn ceilCharBoundary(s: []const u8, index: usize): usize {
    if (index >= s.len) return s.len;
    let i = index;
    while (i < s.len and !isCharBoundary(s, i)) : (i += 1) {}
    return i;
}

/// Check if `b` is an ASCII whitespace byte (`u8::is_ascii_whitespace`).
pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '\r' or b == 0x0C;
}

/// Split a string by ASCII whitespace, omitting empty tokens (`str::split_ascii_whitespace`, Rust 1.34).
pub fn splitAsciiWhitespace(allocator: std.mem.Allocator, s: []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len and isAsciiWhitespace(s[i])) : (i += 1) {}
        if (i >= s.len) break;
        const start = i;
        while (i < s.len and !isAsciiWhitespace(s[i])) : (i += 1) {}
        try out.append(allocator, s[start..i]);
    }
    return try out.toOwnedSlice(allocator);
}

/// Convert an ASCII digit character in `radix` (2..=36) to its numeric value (`char::to_digit`).
pub fn charToDigit(ch: u8, radix: u32): u32? {
    if (radix < 2 or radix > 36) return null;
    let v: u32 = 99;
    if (ch >= '0' and ch <= '9') {
        v = @as(u32, ch - '0');
    } else if (ch >= 'a' and ch <= 'z') {
        v = @as(u32, ch - 'a') + 10;
    } else if (ch >= 'A' and ch <= 'Z') {
        v = @as(u32, ch - 'A') + 10;
    }
    return if (v < radix) v else null;
}

/// Escape ASCII control characters and quotes for debug formatting (`str::escape_debug`).
pub fn escapeDebugStr(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (b of s) {
        switch (b) {
            '\t' => try out.appendSlice(allocator, "\\t"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '"' => try out.appendSlice(allocator, "\\\""),
            '\'' => try out.appendSlice(allocator, "\\'"),
            0 => try out.appendSlice(allocator, "\\0"),
            else => {
                if (b >= 0x20 and b <= 0x7E) {
                    try out.append(allocator, b);
                } else {
                    const hex = try std.fmt.allocPrint(allocator, "\\x{x:0>2}", .{b});
                    defer allocator.free(hex);
                    try out.appendSlice(allocator, hex);
                }
            },
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Trim leading bytes matching any character in `chars` (`str::trim_start_matches`).
pub fn trimStartChars(s: []const u8, chars: []const u8): []const u8 {
    return std.mem.trimStart(u8, s, chars);
}

/// Trim trailing bytes matching any character in `chars` (`str::trim_end_matches`).
pub fn trimEndChars(s: []const u8, chars: []const u8): []const u8 {
    return std.mem.trimEnd(u8, s, chars);
}

/// Make an ASCII string lowercase in-place (`str::make_ascii_lowercase`).
pub fn makeAsciiLowercase(s: []u8) {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        s[i] = std.ascii.toLower(s[i]);
    }
}

/// Make an ASCII string uppercase in-place (`str::make_ascii_uppercase`).
pub fn makeAsciiUppercase(s: []u8) {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        s[i] = std.ascii.toUpper(s[i]);
    }
}
