// Byte-slice and ASCII comparison, search, trimming, and concatenation utilities.

const std = @import("std");

/// Ordering result matching Rust `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,

    pub fn isLt(): bool { return _ == .Less; }
    pub fn isEq(): bool { return _ == .Equal; }
    pub fn isGt(): bool { return _ == .Greater; }
    pub fn reverse(): Ordering {
        return switch (_) {
            .Less => .Greater,
            .Equal => .Equal,
            .Greater => .Less,
        };
    }
}

/// Returns true if two byte slices are byte-for-byte equal.
pub fn equal(lhs: []const u8, rhs: []const u8): bool {
    if (lhs.len != rhs.len) return false;
    for (i of 0..lhs.len) {
        if (lhs[i] != rhs[i]) return false;
    }
    return true;
}

/// Lexicographically compares two byte slices.
pub fn compare(lhs: []const u8, rhs: []const u8): Ordering {
    const min_len = if (lhs.len < rhs.len) lhs.len else rhs.len;
    for (i of 0..min_len) {
        if (lhs[i] < rhs[i]) return .Less;
        if (lhs[i] > rhs[i]) return .Greater;
    }
    if (lhs.len < rhs.len) return .Less;
    if (lhs.len > rhs.len) return .Greater;
    return .Equal;
}

/// Returns true if two byte slices are equal ignoring ASCII case.
pub fn eqIgnoreAsciiCase(lhs: []const u8, rhs: []const u8): bool {
    if (lhs.len != rhs.len) return false;
    for (i of 0..lhs.len) {
        if (asciiToLower(lhs[i]) != asciiToLower(rhs[i])) return false;
    }
    return true;
}

/// Compares two byte slices ignoring ASCII case.
pub fn cmpIgnoreAsciiCase(lhs: []const u8, rhs: []const u8): Ordering {
    const min_len = if (lhs.len < rhs.len) lhs.len else rhs.len;
    for (i of 0..min_len) {
        const a = asciiToLower(lhs[i]);
        const b = asciiToLower(rhs[i]);
        if (a < b) return .Less;
        if (a > b) return .Greater;
    }
    if (lhs.len < rhs.len) return .Less;
    if (lhs.len > rhs.len) return .Greater;
    return .Equal;
}

/// Returns true if `haystack` starts with `prefix`.
pub fn startsWith(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return equal(haystack[0..prefix.len], prefix);
}

/// Returns true if `haystack` ends with `suffix`.
pub fn endsWith(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return equal(haystack[haystack.len - suffix.len ..], suffix);
}

/// Returns true if `haystack` starts with `prefix` ignoring ASCII case.
pub fn startsWithIgnoreAsciiCase(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return eqIgnoreAsciiCase(haystack[0..prefix.len], prefix);
}

/// Returns true if `haystack` ends with `suffix` ignoring ASCII case.
pub fn endsWithIgnoreAsciiCase(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return eqIgnoreAsciiCase(haystack[haystack.len - suffix.len ..], suffix);
}

/// Returns `haystack` without `prefix`, or `null` if it does not start with `prefix`.
pub fn stripPrefix(haystack: []const u8, prefix: []const u8): ([]const u8)? {
    if (!startsWith(haystack, prefix)) return null;
    return haystack[prefix.len..];
}

/// Returns `haystack` without `suffix`, or `null` if it does not end with `suffix`.
pub fn stripSuffix(haystack: []const u8, suffix: []const u8): ([]const u8)? {
    if (!endsWith(haystack, suffix)) return null;
    return haystack[0 .. haystack.len - suffix.len];
}

/// Returns the first byte index of `needle` in `haystack`, or `null`.
pub fn find(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len + 1;
    for (i of 0..limit) {
        if (equal(haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

/// Returns the last byte index of `needle` in `haystack`, or `null`.
pub fn rfind(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return haystack.len;
    if (needle.len > haystack.len) return null;
    let i = haystack.len - needle.len;
    while (true) {
        if (equal(haystack[i .. i + needle.len], needle)) return i;
        if (i == 0) break;
        i -= 1;
    }
    return null;
}

/// Returns true if `haystack` contains `needle`.
pub fn contains(haystack: []const u8, needle: []const u8): bool {
    return find(haystack, needle) != null;
}

/// Counts non-overlapping occurrences of `needle` in `haystack`.
pub fn countOccurrences(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0) return haystack.len + 1;
    if (needle.len > haystack.len) return 0;
    let total: usize = 0;
    let pos: usize = 0;
    while (pos + needle.len <= haystack.len) {
        if (equal(haystack[pos .. pos + needle.len], needle)) {
            total += 1;
            pos += needle.len;
        } else {
            pos += 1;
        }
    }
    return total;
}

/// Returns the first index of byte `b` in `haystack`.
pub fn indexOfByte(haystack: []const u8, b: u8): usize? {
    for (i of 0..haystack.len) {
        if (haystack[i] == b) return i;
    }
    return null;
}

/// Returns the last index of byte `b` in `haystack`.
pub fn lastIndexOfByte(haystack: []const u8, b: u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == b) return i;
    }
    return null;
}

/// Returns the first index of any byte from `set` in `haystack`.
pub fn indexOfAny(haystack: []const u8, set: []const u8): usize? {
    for (i of 0..haystack.len) {
        if (indexOfByte(set, haystack[i]) != null) return i;
    }
    return null;
}

/// Returns true if all bytes in `s` are ASCII (`<= 0x7F`).
pub fn isAscii(s: []const u8): bool {
    for (b of s) {
        if (b > 0x7F) return false;
    }
    return true;
}

pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '\r' or b == 0x0C;
}

pub fn isAsciiDigit(b: u8): bool {
    return b >= '0' and b <= '9';
}

pub fn isAsciiHexdigit(b: u8): bool {
    return (b >= '0' and b <= '9') or (b >= 'a' and b <= 'f') or (b >= 'A' and b <= 'F');
}

pub fn isAsciiLowercase(b: u8): bool {
    return b >= 'a' and b <= 'z';
}

pub fn isAsciiUppercase(b: u8): bool {
    return b >= 'A' and b <= 'Z';
}

pub fn isAsciiAlphabetic(b: u8): bool {
    return isAsciiLowercase(b) or isAsciiUppercase(b);
}

pub fn isAsciiAlphanumeric(b: u8): bool {
    return isAsciiAlphabetic(b) or isAsciiDigit(b);
}

pub fn isAsciiControl(b: u8): bool {
    return b <= 0x1F or b == 0x7F;
}

pub fn isAsciiGraphic(b: u8): bool {
    return b >= 0x21 and b <= 0x7E;
}

pub fn isAsciiPunctuation(b: u8): bool {
    return (b >= 0x21 and b <= 0x2F) or (b >= 0x3A and b <= 0x40) or (b >= 0x5B and b <= 0x60) or (b >= 0x7B and b <= 0x7E);
}

pub fn asciiToLower(b: u8): u8 {
    if (b >= 'A' and b <= 'Z') return b + 32;
    return b;
}

pub fn asciiToUpper(b: u8): u8 {
    if (b >= 'a' and b <= 'z') return b - 32;
    return b;
}

/// Trims leading ASCII whitespace from `s`.
pub fn trimAsciiStart(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and isAsciiWhitespace(s[start])) : (start += 1) {}
    return s[start..];
}

/// Trims trailing ASCII whitespace from `s`.
pub fn trimAsciiEnd(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 and isAsciiWhitespace(s[end - 1])) : (end -= 1) {}
    return s[0..end];
}

/// Trims leading and trailing ASCII whitespace from `s`.
pub fn trimAscii(s: []const u8): []const u8 {
    return trimAsciiEnd(trimAsciiStart(s));
}

/// Trims any leading bytes present in `chars`.
pub fn trimStartMatches(s: []const u8, chars: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and indexOfByte(chars, s[start]) != null) : (start += 1) {}
    return s[start..];
}

/// Trims any trailing bytes present in `chars`.
pub fn trimEndMatches(s: []const u8, chars: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 and indexOfByte(chars, s[end - 1]) != null) : (end -= 1) {}
    return s[0..end];
}

/// Trims leading and trailing bytes present in `chars`.
pub fn trimMatches(s: []const u8, chars: []const u8): []const u8 {
    return trimEndMatches(trimStartMatches(s, chars), chars);
}

/// Concatenates a slice of byte slices into a newly allocated buffer.
pub fn concatBytes(allocator: std.mem.Allocator, parts: []const []const u8): ([]u8)! {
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

/// Reverses a byte slice into a newly allocated buffer.
pub fn reverseBytes(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    for (i of 0..s.len) {
        out[i] = s[s.len - 1 - i];
    }
    return out;
}

/// Copies a byte slice into a fixed-size array of length `N` (zero-padded or truncated).
pub fn toFixedByteArray(comptime N: usize, s: []const u8): [N]u8 {
    let out: [N]u8 = undefined;
    const copy_len = if (s.len < N) s.len else N;
    for (i of 0..copy_len) out[i] = s[i];
    for (i of copy_len..N) out[i] = 0;
    return out;
}

/// Computes the common byte prefix of two slices.
pub fn commonPrefix(a: []const u8, b: []const u8): []const u8 {
    const limit = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < limit and a[i] == b[i]) : (i += 1) {}
    return a[0..i];
}

/// Computes the common byte suffix of two slices.
pub fn commonSuffix(a: []const u8, b: []const u8): []const u8 {
    const limit = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < limit and a[a.len - 1 - i] == b[b.len - 1 - i]) : (i += 1) {}
    return a[a.len - i ..];
}
