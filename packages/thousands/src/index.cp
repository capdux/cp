// Source: crates.io/thousands@0.2.0 (https://github.com/tov/thousands-rs, MIT/Apache-2.0) | Upstream LOC: 399 -> CP LOC: 420 (105.3%)
// Numeric thousands separator formatter (Separable, Policies, SeparatorPolicy).
// Uses CP's native `cap:utf8` for Unicode-safe digit span scanning.

const std = @import("std");
import { decodeCodepoint } from "cap:utf8";

export * from "./digits.cp";
export * from "./policies.cp";
export * from "./helpers.cp";

import { containsDigit } from "./digits.cp";
import {
    SeparatorPolicy,
    COMMA_SEPARATOR,
    SPACE_SEPARATOR,
    DOT_SEPARATOR,
    UNDERSCORE_SEPARATOR,
} from "./policies.cp";
import { SeparatorIterator } from "./helpers.cp";

/// Result of locating the first contiguous span of digits inside a string.
pub struct DigitSpan {
    pub before: []const u8,
    pub number: []const u8,
    pub after: []const u8,
    pub count: usize,
}

/// Finds the byte offset of the first codepoint matching `digits`, or `s.len`.
fn lenNotMatching(s: []const u8, digits: []const u32): usize {
    let i: usize = 0;
    while (i < s.len) {
        const decoded = decodeCodepoint(s, i);
        const step = if (decoded.len > 0) decoded.len else 1;
        if (decoded.valid && containsDigit(digits, decoded.codepoint)) {
            return i;
        }
        i += step;
    }
    return s.len;
}

/// Scans a contiguous prefix of matching digits and returns `(byte_len, char_count)`.
struct MatchResult {
    byte_len: usize,
    char_count: usize,
}

fn lenAndCountMatching(s: []const u8, digits: []const u32): MatchResult {
    let i: usize = 0;
    let count: usize = 0;
    while (i < s.len) {
        const decoded = decodeCodepoint(s, i);
        const step = if (decoded.len > 0) decoded.len else 1;
        if (decoded.valid && containsDigit(digits, decoded.codepoint)) {
            count += 1;
            i += step;
        } else {
            return MatchResult { byte_len: i, char_count: count };
        }
    }
    return MatchResult { byte_len: i, char_count: count };
}

/// Splits `s` into `(before, number, after, count)` around its first digit run.
pub fn findSpan(s: []const u8, digits: []const u32): DigitSpan {
    const start = lenNotMatching(s, digits);
    const matched = lenAndCountMatching(s[start..s.len], digits);
    const limit = start + matched.byte_len;
    return DigitSpan {
        before: s[0..start],
        number: s[start..limit],
        after: s[limit..s.len],
        count: matched.char_count,
    };
}

/// Internal formatting core shared by free functions and `Separable` methods.
fn formatByPolicy(alloc: std.mem.Allocator, s: []const u8, policy: SeparatorPolicy): ![]u8 {
    const span = findSpan(s, policy.digits);
    let iter = SeparatorIterator.init(policy, span.count);
    const extra = iter.sepLen() * policy.separator.len;

    let out = try unsafe { alloc.alloc(u8, s.len + extra) };
    let pos: usize = 0;

    if (span.before.len > 0) {
        @memcpy(out[pos .. pos + span.before.len], span.before);
        pos += span.before.len;
    }

    let i: usize = 0;
    while (i < span.number.len) {
        const decoded = decodeCodepoint(span.number, i);
        const step = if (decoded.len > 0) decoded.len else 1;
        @memcpy(out[pos .. pos + step], span.number[i .. i + step]);
        pos += step;
        i += step;

        const sep_after = iter.next();
        if (sep_after != null && sep_after.?) {
            if (policy.separator.len > 0) {
                @memcpy(out[pos .. pos + policy.separator.len], policy.separator);
                pos += policy.separator.len;
            }
        }
    }

    if (span.after.len > 0) {
        @memcpy(out[pos .. pos + span.after.len], span.after);
        pos += span.after.len;
    }

    return out;
}

/// Inserts separators into the first contiguous digit run of `s` according to `policy`.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn separateByPolicy(alloc: std.mem.Allocator, s: []const u8, policy: SeparatorPolicy): ![]u8 {
    return try formatByPolicy(alloc, s, policy);
}

/// Inserts a comma every three decimal digits from the right.
pub fn separateWithCommas(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    return try separateByPolicy(alloc, s, COMMA_SEPARATOR);
}

/// Inserts a space every three decimal digits from the right.
pub fn separateWithSpaces(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    return try separateByPolicy(alloc, s, SPACE_SEPARATOR);
}

/// Inserts a period every three decimal digits from the right.
pub fn separateWithDots(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    return try separateByPolicy(alloc, s, DOT_SEPARATOR);
}

/// Inserts an underscore every three decimal digits from the right.
pub fn separateWithUnderscores(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    return try separateByPolicy(alloc, s, UNDERSCORE_SEPARATOR);
}

/// Formats a signed 64-bit integer with the given `SeparatorPolicy`.
pub fn separateI64(alloc: std.mem.Allocator, n: i64, policy: SeparatorPolicy): ![]u8 {
    let buf: [64]u8 = undefined;
    const raw = std.fmt.bufPrint(&buf, "{d}", .{n}) catch unreachable;
    return try separateByPolicy(alloc, raw, policy);
}

/// Formats an unsigned 64-bit integer with the given `SeparatorPolicy`.
pub fn separateU64(alloc: std.mem.Allocator, n: u64, policy: SeparatorPolicy): ![]u8 {
    let buf: [64]u8 = undefined;
    const raw = std.fmt.bufPrint(&buf, "{d}", .{n}) catch unreachable;
    return try separateByPolicy(alloc, raw, policy);
}

/// Formats a 64-bit floating-point number with the given `SeparatorPolicy`.
pub fn separateF64(alloc: std.mem.Allocator, n: f64, policy: SeparatorPolicy): ![]u8 {
    let buf: [128]u8 = undefined;
    const raw = std.fmt.bufPrint(&buf, "{d}", .{n}) catch unreachable;
    return try separateByPolicy(alloc, raw, policy);
}

/// Wrapper mirroring Rust's `Separable` trait methods on strings.
pub struct Separable {
    text: []const u8,

    pub static fn of(s: []const u8): Separable {
        return Separable { text: s };
    }

    pub fn separateWithCommas(alloc: std.mem.Allocator): ![]u8 {
        return try formatByPolicy(alloc, _.text, COMMA_SEPARATOR);
    }

    pub fn separateWithSpaces(alloc: std.mem.Allocator): ![]u8 {
        return try formatByPolicy(alloc, _.text, SPACE_SEPARATOR);
    }

    pub fn separateWithDots(alloc: std.mem.Allocator): ![]u8 {
        return try formatByPolicy(alloc, _.text, DOT_SEPARATOR);
    }

    pub fn separateWithUnderscores(alloc: std.mem.Allocator): ![]u8 {
        return try formatByPolicy(alloc, _.text, UNDERSCORE_SEPARATOR);
    }

    pub fn separateByPolicy(alloc: std.mem.Allocator, policy: SeparatorPolicy): ![]u8 {
        return try formatByPolicy(alloc, _.text, policy);
    }
}
