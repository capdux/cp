// Case conversion utilities for inflections (crates.io/inflections@1.1.1)
// Mirrors upstream `src/case.rs` plus ordinalize/deordinalize helpers.

const std = @import("std");
import { isDigit } from "cap:ascii";
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";

// ---------------------------------------------------------------------------
// Unicode-aware Codepoint Case & Classification Helpers
// ---------------------------------------------------------------------------

/// Returns true if a Unicode scalar value is considered a lowercase letter.
pub fn isLowerCodepoint(cp: u32): bool {
    if (cp >= 0x61 && cp <= 0x7A) {
        return true;
    }
    if ((cp >= 0x00DF && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FF)) {
        return true;
    }
    if (cp >= 0x0101 && cp <= 0x0137 && (cp & 1) == 1) {
        return true;
    }
    if (cp >= 0x013A && cp <= 0x0148 && (cp & 1) == 0) {
        return true;
    }
    if (cp >= 0x014B && cp <= 0x0177 && (cp & 1) == 1) {
        return true;
    }
    if (cp >= 0x017A && cp <= 0x017E && (cp & 1) == 0) {
        return true;
    }
    if (cp >= 0x03B1 && cp <= 0x03C9) {
        return true;
    }
    if (cp >= 0x0430 && cp <= 0x044F) {
        return true;
    }
    return false;
}

/// Returns true if a Unicode scalar value is considered an uppercase letter.
pub fn isUpperCodepoint(cp: u32): bool {
    if (cp >= 0x41 && cp <= 0x5A) {
        return true;
    }
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return true;
    }
    if (cp >= 0x0100 && cp <= 0x0136 && (cp & 1) == 0) {
        return true;
    }
    if (cp >= 0x0139 && cp <= 0x0147 && (cp & 1) == 1) {
        return true;
    }
    if (cp >= 0x014A && cp <= 0x0176 && (cp & 1) == 0) {
        return true;
    }
    if (cp == 0x0178) {
        return true;
    }
    if (cp >= 0x0179 && cp <= 0x017D && (cp & 1) == 1) {
        return true;
    }
    if (cp >= 0x0391 && cp <= 0x03A9 && cp != 0x03A2) {
        return true;
    }
    if (cp >= 0x0410 && cp <= 0x042F) {
        return true;
    }
    return false;
}

/// Converts a Unicode scalar value to its simple lowercase equivalent.
pub fn toLowerCodepoint(cp: u32): u32 {
    if (cp >= 0x41 && cp <= 0x5A) {
        return cp + 32;
    }
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        return cp + 32;
    }
    if (cp >= 0x0100 && cp <= 0x0136 && (cp & 1) == 0) {
        return cp + 1;
    }
    if (cp >= 0x0139 && cp <= 0x0147 && (cp & 1) == 1) {
        return cp + 1;
    }
    if (cp >= 0x014A && cp <= 0x0176 && (cp & 1) == 0) {
        return cp + 1;
    }
    if (cp == 0x0178) {
        return 0x00FF;
    }
    if (cp >= 0x0179 && cp <= 0x017D && (cp & 1) == 1) {
        return cp + 1;
    }
    if (cp >= 0x0391 && cp <= 0x03A9 && cp != 0x03A2) {
        return cp + 32;
    }
    if (cp >= 0x0410 && cp <= 0x042F) {
        return cp + 32;
    }
    return cp;
}

/// Converts a Unicode scalar value to its simple uppercase equivalent.
pub fn toUpperCodepoint(cp: u32): u32 {
    if (cp >= 0x61 && cp <= 0x7A) {
        return cp - 32;
    }
    if ((cp >= 0x00E0 && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FE)) {
        return cp - 32;
    }
    if (cp == 0x00FF) {
        return 0x0178;
    }
    if (cp >= 0x0101 && cp <= 0x0137 && (cp & 1) == 1) {
        return cp - 1;
    }
    if (cp >= 0x013A && cp <= 0x0148 && (cp & 1) == 0) {
        return cp - 1;
    }
    if (cp >= 0x014B && cp <= 0x0177 && (cp & 1) == 1) {
        return cp - 1;
    }
    if (cp >= 0x017A && cp <= 0x017E && (cp & 1) == 0) {
        return cp - 1;
    }
    if (cp >= 0x03B1 && cp <= 0x03C9 && cp != 0x03C2) {
        return cp - 32;
    }
    if (cp == 0x03C2) {
        return 0x03A3;
    }
    if (cp >= 0x0430 && cp <= 0x044F) {
        return cp - 32;
    }
    return cp;
}

/// Checks if a character is a separator (' ', '-', or '_').
pub fn isSeparator(cp: u32): bool {
    return cp == 0x20 || cp == 0x2D || cp == 0x5F;
}

/// Swaps the current character (if it is a separator) with `sep`.
pub fn swapSeparator(cp: u32, sep: u32): u32 {
    if (isSeparator(cp)) {
        return sep;
    }
    return cp;
}

// ---------------------------------------------------------------------------
// Streaming UTF-8 Codepoint Iterator & Pipeline Iterators
// ---------------------------------------------------------------------------

/// Peekable UTF-8 codepoint iterator over a byte slice.
pub struct CharIter {
    data: []const u8,
    pos: usize,

    pub static fn init(s: []const u8): CharIter {
        return CharIter{ data: s, pos: 0 };
    }

    pub fn peek(): u32? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const d = decodeCodepoint(_.data, _.pos);
        return d.codepoint;
    }

    pub fn next(*_): u32? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const d = decodeCodepoint(_.data, _.pos);
        if (d.len == 0) {
            _.pos += 1;
        } else {
            _.pos += d.len;
        }
        return d.codepoint;
    }
}

/// Iterator that swaps separators and breaks apart camelCase transitions
/// (lowercase followed by uppercase) by inserting `sep`.
pub struct BreakCamelIter {
    iter: CharIter,
    sep: u32,
    pending_break: bool,

    pub static fn init(s: []const u8, sep: u32): BreakCamelIter {
        return BreakCamelIter{
            iter: CharIter.init(s),
            sep: sep,
            pending_break: false,
        };
    }

    pub fn peek(): u32? {
        if (_.pending_break) {
            return _.sep;
        }
        if (c := _.iter.peek()) {
            return swapSeparator(c, _.sep);
        }
        return null;
    }

    pub fn next(*_): u32? {
        if (_.pending_break) {
            _.pending_break = false;
            return _.sep;
        }
        const raw_curr = _.iter.next() ?? return null;
        const curr = swapSeparator(raw_curr, _.sep);
        if (raw_next := _.iter.peek()) {
            const nxt = swapSeparator(raw_next, _.sep);
            if (isLowerCodepoint(curr) && isUpperCodepoint(nxt)) {
                _.pending_break = true;
            }
        }
        return curr;
    }
}

fn pushCodepoint(list: *std.ArrayList(u8), alloc: std.mem.Allocator, cp: u32): !void {
    let buf: [4]u8 = undefined;
    const n = encodeCodepoint(cp, &buf);
    if (n > 0) {
        try list.appendSlice(alloc, buf[0..n]);
    }
}

fn pushUpperCodepoint(list: *std.ArrayList(u8), alloc: std.mem.Allocator, cp: u32): !void {
    if (cp == 0x00DF) {
        try list.appendSlice(alloc, "SS");
        return;
    }
    try pushCodepoint(list, alloc, toUpperCodepoint(cp));
}

fn pushLowerCodepoint(list: *std.ArrayList(u8), alloc: std.mem.Allocator, cp: u32): !void {
    try pushCodepoint(list, alloc, toLowerCodepoint(cp));
}

// ---------------------------------------------------------------------------
// Core Case Conversion Functions (1:1 port of inflections::case)
// ---------------------------------------------------------------------------

/// Converts any case into lower case ignoring separators.
pub fn toLowerCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, input.len);

    let it = CharIter.init(input);
    while (cp := it.next()) {
        try pushLowerCodepoint(&out, alloc, cp);
    }
    return try out.toOwnedSlice(alloc);
}

/// Check to see if a string is completely lower case.
pub fn isLowerCase(input: []const u8): bool {
    let it = CharIter.init(input);
    while (cp := it.next()) {
        if (toLowerCodepoint(cp) != cp) {
            return false;
        }
    }
    return true;
}

/// Converts any case into UPPER CASE ignoring separators.
pub fn toUpperCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, input.len);

    let it = CharIter.init(input);
    while (cp := it.next()) {
        try pushUpperCodepoint(&out, alloc, cp);
    }
    return try out.toOwnedSlice(alloc);
}

/// Check to see if a string is completely UPPER CASE.
pub fn isUpperCase(input: []const u8): bool {
    let it = CharIter.init(input);
    while (cp := it.next()) {
        if (cp == 0x00DF || toUpperCodepoint(cp) != cp) {
            return false;
        }
    }
    return true;
}

fn toSeparatedLower(alloc: std.mem.Allocator, input: []const u8, sep: u32): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, input.len + 4);

    let it = BreakCamelIter.init(input, sep);
    while (cp := it.next()) {
        try pushLowerCodepoint(&out, alloc, cp);
    }
    return try out.toOwnedSlice(alloc);
}

fn toSeparatedTitle(alloc: std.mem.Allocator, input: []const u8, sep: u32): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, input.len + 4);

    let it = BreakCamelIter.init(input, sep);
    let cap_next: bool = false;
    if (first := it.peek()) {
        if (!isSeparator(first)) {
            cap_next = true;
        }
    }

    while (cp := it.next()) {
        const lower_cp = toLowerCodepoint(cp);
        if (cap_next) {
            cap_next = false;
            try pushUpperCodepoint(&out, alloc, lower_cp);
        } else {
            if (isSeparator(lower_cp)) {
                if (nxt := it.peek()) {
                    if (!isSeparator(nxt)) {
                        cap_next = true;
                    }
                }
            }
            try pushCodepoint(&out, alloc, lower_cp);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Converts any case into traditional sentence case without capitalizing the first letter.
pub fn toSentenceCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try toSeparatedLower(alloc, input, 0x20);
}

/// Check to see if a string is sentence case.
pub fn isSentenceCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toSentenceCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

/// Converts any case into title case where *every* word is capitalized.
pub fn toTitleCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try toSeparatedTitle(alloc, input, 0x20);
}

/// Check to see if a string is Title Case.
pub fn isTitleCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toTitleCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

fn scanToCamel(alloc: std.mem.Allocator, input: []const u8, initial_cap: bool): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, input.len);

    let cap_next: bool = initial_cap;
    let last_cp: u32? = null;
    let it = CharIter.init(input);

    while (curr := it.next()) {
        const prev = last_cp;
        last_cp = curr;

        if (cap_next) {
            cap_next = false;
            try pushUpperCodepoint(&out, alloc, curr);
        } else if (isSeparator(curr)) {
            cap_next = true;
        } else {
            let prev_is_lower = false;
            if (p := prev) {
                prev_is_lower = isLowerCodepoint(p);
            }
            if (!prev_is_lower) {
                try pushLowerCodepoint(&out, alloc, curr);
            } else {
                try pushCodepoint(&out, alloc, curr);
            }
        }
    }

    return try out.toOwnedSlice(alloc);
}

/// Converts any case into camelCase.
pub fn toCamelCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try scanToCamel(alloc, input, false);
}

/// Check to see if a string is camelCase.
pub fn isCamelCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toCamelCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

/// Converts any case into PascalCase.
pub fn toPascalCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try scanToCamel(alloc, input, true);
}

/// Check to see if a string is PascalCase.
pub fn isPascalCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toPascalCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

/// Converts any case into kebab-case.
pub fn toKebabCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try toSeparatedLower(alloc, input, 0x2D);
}

/// Check to see if a string is kebab-case.
pub fn isKebabCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toKebabCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

/// Converts any case into Train-Case.
pub fn toTrainCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try toSeparatedTitle(alloc, input, 0x2D);
}

/// Check to see if a string is Train-Case.
pub fn isTrainCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toTrainCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

/// Converts any case into snake_case.
pub fn toSnakeCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try toSeparatedLower(alloc, input, 0x5F);
}

/// Check to see if a string is snake_case.
pub fn isSnakeCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toSnakeCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

/// Converts any case into CONSTANT_CASE.
pub fn toConstantCase(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, input.len + 4);

    let it = BreakCamelIter.init(input, 0x5F);
    while (cp := it.next()) {
        try pushUpperCodepoint(&out, alloc, cp);
    }
    return try out.toOwnedSlice(alloc);
}

/// Check to see if a string is CONSTANT_CASE.
pub fn isConstantCase(alloc: std.mem.Allocator, input: []const u8): !bool {
    const converted = try toConstantCase(alloc, input);
    defer { unsafe { alloc.free(converted); } }
    return std.mem.eql(u8, input, converted);
}

// ---------------------------------------------------------------------------
// Ordinalize & Deordinalize Helpers
// ---------------------------------------------------------------------------

/// Computes the English ordinal suffix ("st", "nd", "rd", "th") for an integer.
pub fn ordinalSuffix(n: i64): []const u8 {
    const abs_n: u64 = if (n < 0) (0 - (n + 1)) as u64 + 1 else n as u64;
    const mod100 = abs_n % 100;
    if (mod100 == 11 || mod100 == 12 || mod100 == 13) {
        return "th";
    }
    const mod10 = abs_n % 10;
    if (mod10 == 1) return "st";
    if (mod10 == 2) return "nd";
    if (mod10 == 3) return "rd";
    return "th";
}

/// Converts a numeric string into its English ordinal form ("1" -> "1st").
pub fn ordinalize(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len == 0) {
        return try unsafe { alloc.dupe(u8, input) };
    }

    let start: usize = 0;
    if (input[0] == '-' || input[0] == '+') {
        if (input.len == 1) {
            return try unsafe { alloc.dupe(u8, input) };
        }
        start = 1;
    }

    for (i of start..input.len) {
        if (!isDigit(input[i])) {
            return try unsafe { alloc.dupe(u8, input) };
        }
    }

    let last2: u64 = 0;
    const digit_count = input.len - start;
    if (digit_count >= 2) {
        const d1 = (input[input.len - 2] - '0') as u64;
        const d0 = (input[input.len - 1] - '0') as u64;
        last2 = d1 * 10 + d0;
    } else {
        last2 = (input[input.len - 1] - '0') as u64;
    }

    const suffix = ordinalSuffix(last2 as i64);
    let out = try unsafe { alloc.alloc(u8, input.len + suffix.len) };
    @memcpy(out[0..input.len], input);
    @memcpy(out[input.len..], suffix);
    return out;
}

/// Strips a trailing English ordinal suffix ("st", "nd", "rd", "th") from a numeric string.
pub fn deordinalize(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len < 3) {
        return try unsafe { alloc.dupe(u8, input) };
    }
    const stem = input[0 .. input.len - 2];
    const tail = input[input.len - 2 ..];

    let start: usize = 0;
    if (stem[0] == '-' || stem[0] == '+') {
        if (stem.len == 1) {
            return try unsafe { alloc.dupe(u8, input) };
        }
        start = 1;
    }

    for (i of start..stem.len) {
        if (!isDigit(stem[i])) {
            return try unsafe { alloc.dupe(u8, input) };
        }
    }

    const is_valid_suffix =
        std.mem.eql(u8, tail, "st") ||
        std.mem.eql(u8, tail, "nd") ||
        std.mem.eql(u8, tail, "rd") ||
        std.mem.eql(u8, tail, "th");

    if (!is_valid_suffix) {
        return try unsafe { alloc.dupe(u8, input) };
    }
    return try unsafe { alloc.dupe(u8, stem) };
}
