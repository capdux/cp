// Pure CP port of askama_escape::html (crates.io/askama_escape@0.16.1)
//
// Fast lookup-table HTML/XML escaping for `&`, `"`, `'`, `<`, `>` into numeric
// decimal entities (`&#38;`, `&#34;`, `&#39;`, `&#60;`, `&#62;`).

const std = @import("std");
import { AsciiChar } from "./ascii_str.cp";

/// Lowest ASCII codepoint requiring HTML escaping (`"` = 34).
pub const MIN_CHAR: u8 = 34;

/// Highest ASCII codepoint requiring HTML escaping (`>` = 62).
pub const MAX_CHAR: u8 = 62;

/// Number of entries in the compact HTML escaping lookup table (`62 - 34 + 1 = 29`).
pub const CHAR_RANGE: usize = 29;

/// Length of a formatted numeric entity such as `&#60;`.
pub const ESCAPED_BUF_LEN: usize = 5;

/// Unescaped sentinel pair (`0x00, 0x00`).
const UNESCAPED_HI: u8 = 0;
const UNESCAPED_LO: u8 = 0;

/// Compact table mapping `(byte - MIN_CHAR)` to two decimal ASCII digit bytes,
/// or `[0, 0]` when the byte does not need escaping.
/// Escaped bytes: `"` (34), `&` (38), `'` (39), `<` (60), `>` (62).
pub struct EscapeTable {
    entries: [29][2]u8;

    /// Builds the lookup table for `"`, `&`, `'`, `<`, `>`.
    pub static fn init(): EscapeTable {
        let tbl: [29][2]u8 = undefined;
        let i: usize = 0;
        while (i < 29) {
            tbl[i][0] = 0;
            tbl[i][1] = 0;
            i += 1;
        }
        const chars = "\"&'<>";
        let j: usize = 0;
        while (j < chars.len) {
            const c = chars[j];
            const digits = AsciiChar.twoDigits(c as u32);
            const slot: usize = (c - MIN_CHAR) as usize;
            tbl[slot][0] = digits[0].asByte();
            tbl[slot][1] = digits[1].asByte();
            j += 1;
        }
        return EscapeTable { entries: tbl };
    }
}

/// Returns the two decimal ASCII digits for `byte` if it must be HTML-escaped,
/// or `null` if it can pass through unchanged.
pub fn getEscaped(byte: u8): ([2]u8)? {
    if (byte < MIN_CHAR or byte > MAX_CHAR) {
        return null;
    }
    const tbl = EscapeTable.init();
    const entry = tbl.entries[(byte - MIN_CHAR) as usize];
    if (entry[0] == UNESCAPED_HI and entry[1] == UNESCAPED_LO) {
        return null;
    }
    return entry;
}

/// Writes `input` into `out` if it is non-empty.
fn writeStrIfNonempty(out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, input: []const u8): void! {
    if (input.len > 0) {
        try out.appendSlice(allocator, input);
    }
}

/// HTML/XML-escapes `src` and appends the result into `out`.
pub fn writeEscapedStr(out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: []const u8): void! {
    let escaped_buf: [5]u8 = [38, 35, 95, 95, 59]; // "&#__;"
    let last: usize = 0;
    let index: usize = 0;

    while (index < src.len) {
        const byte = src[index];
        if (escaped := getEscaped(byte)) {
            escaped_buf[2] = escaped[0];
            escaped_buf[3] = escaped[1];
            try writeStrIfNonempty(out, allocator, src[last..index]);
            try out.appendSlice(allocator, escaped_buf[0..ESCAPED_BUF_LEN]);
            last = index + 1;
        }
        index += 1;
    }
    try writeStrIfNonempty(out, allocator, src[last..src.len]);
}

/// HTML/XML-escapes a single Unicode scalar codepoint `cp` and appends it to `out`.
pub fn writeEscapedChar(out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): void! {
    if (cp <= 0x7F) {
        const b: u8 = cp as u8;
        if (escaped := getEscaped(b)) {
            const buf: [5]u8 = [38, 35, escaped[0], escaped[1], 59];
            try out.appendSlice(allocator, buf[0..5]);
            return;
        }
        try out.append(allocator, b);
        return;
    }
    let utf8_buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
    if (len > 0) {
        try out.appendSlice(allocator, utf8_buf[0..len]);
    }
}

/// Computes the exact escaped byte length of `src` without allocating.
pub fn escapedHtmlLen(src: []const u8): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        if (getEscaped(src[i]) != null) {
            total += ESCAPED_BUF_LEN;
        } else {
            total += 1;
        }
        i += 1;
    }
    return total;
}

/// Returns true if `src` contains at least one character requiring HTML escaping.
pub fn needsHtmlEscape(src: []const u8): bool {
    let i: usize = 0;
    while (i < src.len) {
        if (getEscaped(src[i]) != null) {
            return true;
        }
        i += 1;
    }
    return false;
}
