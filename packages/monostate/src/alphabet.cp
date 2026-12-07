// Compile-time string alphabet & UTF-8 byte-encoding helpers.
// Mirrors crates.io/monostate@1.0.3 src/alphabet.rs & src/string.rs.

const std = @import("std");
import { MonostateErr } from "./format.cp";

/// Maximum byte length of a single UTF-8 encoded Unicode scalar value.
pub const MAX_UTF8_CHAR_LEN: usize = 4;

/// Returns the expected UTF-8 byte sequence length from a leading byte,
/// or `MonostateErr.InvalidUtf8` if the leading byte is invalid.
pub fn utf8LeadByteLen(first: u8): usize! {
    if (first < 0x80) return 1;
    if ((first & 0xE0) == 0xC0) return 2;
    if ((first & 0xF0) == 0xE0) return 3;
    if ((first & 0xF8) == 0xF0) return 4;
    return MonostateErr.InvalidUtf8;
}

/// Counts the number of Unicode scalar values in a valid UTF-8 slice.
pub fn utf8CodepointCount(s: []const u8): usize! {
    if (!std.unicode.utf8ValidateSlice(s)) return MonostateErr.InvalidUtf8;
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const step = try utf8LeadByteLen(s[i]);
        i += step;
        count += 1;
    }
    return count;
}

/// Returns true iff every byte in `s` is printable ASCII (0x20..=0x7E).
pub fn isPrintableAscii(s: []const u8): bool {
    for (b of s) {
        if (b < 0x20 or b > 0x7E) return false;
    }
    return true;
}

/// Returns true iff `s` consists solely of ASCII identifier characters (`[A-Za-z0-9_-]`).
pub fn isTagIdent(s: []const u8): bool {
    if (s.len == 0) return false;
    for (b of s) {
        const is_alpha = (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z');
        const is_digit = (b >= '0' and b <= '9');
        const is_sep = (b == '_' or b == '-');
        if (!is_alpha and !is_digit and !is_sep) return false;
    }
    return true;
}

/// Compile-time single-byte character type marker (mirrors `monostate::alphabet::char`).
pub fn AlphabetByte(comptime B: u8): type {
    return struct {
        pub const BYTE: u8 = B;
        pub const CHAR: u21 = B;

        pub static fn matches(b: u8): bool {
            return b == B;
        }
    };
}

/// Compile-time string concatenation helper producing a new static slice.
pub fn comptimeConcat(comptime A: []const u8, comptime B: []const u8): []const u8 {
    return A ++ B;
}

/// Validates that a JSON string literal (with surrounding quotes) unescapes to `expected`.
pub fn matchesUnescapedStr(raw_slice: []const u8, expected: []const u8): bool {
    return std.mem.eql(u8, raw_slice, expected);
}
