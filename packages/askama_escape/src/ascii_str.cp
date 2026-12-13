// Pure CP port of askama_escape::ascii_str (crates.io/askama_escape@0.16.1)
//
// Provides ASCII-validated character (`AsciiChar`) and ASCII slice (`AsciiStr`)
// primitives used by the HTML escaping lookup tables.

const std = @import("std");

/// A character that is known to be in the 7-bit ASCII range (0x00..=0x7F),
/// sharing the same representation as `u8`.
pub struct AsciiChar {
    value: u8;

    /// The NUL ASCII character (`0x00`).
    pub const NULL: AsciiChar = AsciiChar { value: 0 };

    /// Constructs a new `AsciiChar` from a `u8`. Panics if `c > 0x7F`.
    pub static fn new(c: u8): AsciiChar {
        if (c > 0x7F) {
            @panic("AsciiChar.new: byte is not valid ASCII");
        }
        return AsciiChar { value: c };
    }

    /// Fallible constructor returning `null` when `c` is outside 7-bit ASCII.
    pub static fn tryNew(c: u8): AsciiChar? {
        if (c > 0x7F) {
            return null;
        }
        return AsciiChar { value: c };
    }

    /// Returns the underlying `u8` byte value.
    pub fn asByte(): u8 {
        return _.value;
    }

    /// Compares two `AsciiChar` values for equality.
    pub fn eql(other: AsciiChar): bool {
        return _.value == other.value;
    }

    /// Returns true if the character is the NUL byte.
    pub fn isNull(): bool {
        return _.value == 0;
    }

    /// Returns true if the character is an ASCII decimal digit (`0`-`9`).
    pub fn isDigit(): bool {
        return _.value >= 0x30 and _.value <= 0x39;
    }

    /// Returns true if the character is an ASCII hexadecimal digit.
    pub fn isHexDigit(): bool {
        if (_.value >= 0x30 and _.value <= 0x39) return true;
        if (_.value >= 0x41 and _.value <= 0x46) return true;
        if (_.value >= 0x61 and _.value <= 0x66) return true;
        return false;
    }

    /// Formats a value `0 <= d < 100` as two ASCII decimal digits.
    pub static fn twoDigits(d: u32): [2]AsciiChar {
        const alphabet = "0123456789";
        if (d >= 100) {
            @panic("AsciiChar.twoDigits: value must be < 100");
        }
        const hi: usize = (d / 10) as usize;
        const lo: usize = (d % 10) as usize;
        let out: [2]AsciiChar = undefined;
        out[0] = AsciiChar.new(alphabet[hi]);
        out[1] = AsciiChar.new(alphabet[lo]);
        return out;
    }

    /// Formats a value `0 <= d < 256` as two lowercase ASCII hexadecimal digits.
    pub static fn twoHexDigits(d: u32): [2]AsciiChar {
        const alphabet = "0123456789abcdef";
        if (d >= 256) {
            @panic("AsciiChar.twoHexDigits: value must be < 256");
        }
        const hi: usize = (d / 16) as usize;
        const lo: usize = (d % 16) as usize;
        let out: [2]AsciiChar = undefined;
        out[0] = AsciiChar.new(alphabet[hi]);
        out[1] = AsciiChar.new(alphabet[lo]);
        return out;
    }
}

/// Checks whether every byte in `src` is valid 7-bit ASCII (`<= 0x7F`).
pub fn isAsciiStr(src: []const u8): bool {
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] > 0x7F) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// A validated ASCII string slice backed by `[]const u8`.
pub struct AsciiStr {
    bytes: []const u8;

    /// Creates an empty `AsciiStr`.
    pub static fn empty(): AsciiStr {
        return AsciiStr { bytes: "" };
    }

    /// Wraps a byte slice after validating that all bytes are ASCII.
    pub static fn fromBytes(src: []const u8): AsciiStr {
        if (!isAsciiStr(src)) {
            @panic("AsciiStr.fromBytes: non-ASCII byte encountered");
        }
        return AsciiStr { bytes: src };
    }

    /// Fallible wrapper returning `null` if `src` contains non-ASCII bytes.
    pub static fn tryFromBytes(src: []const u8): AsciiStr? {
        if (!isAsciiStr(src)) {
            return null;
        }
        return AsciiStr { bytes: src };
    }

    /// Returns the underlying UTF-8 / ASCII byte slice.
    pub fn asStr(): []const u8 {
        return _.bytes;
    }

    /// Returns the byte length of the ASCII string.
    pub fn len(): usize {
        return _.bytes.len;
    }

    /// Returns true if the ASCII string is empty.
    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Returns the `AsciiChar` at `index`.
    pub fn at(index: usize): AsciiChar {
        return AsciiChar.new(_.bytes[index]);
    }

    /// Checks byte-for-byte equality with another `AsciiStr`.
    pub fn eql(other: AsciiStr): bool {
        return std.mem.eql(u8, _.bytes, other.bytes);
    }
}

/// Fills a fixed 8-byte ASCII register buffer from a short ASCII template.
pub fn newSized8(src: []const u8): [8]AsciiChar {
    if (!isAsciiStr(src) or src.len > 8) {
        @panic("newSized8: invalid ASCII template");
    }
    let result: [8]AsciiChar = [
        AsciiChar.NULL, AsciiChar.NULL, AsciiChar.NULL, AsciiChar.NULL,
        AsciiChar.NULL, AsciiChar.NULL, AsciiChar.NULL, AsciiChar.NULL,
    ];
    let i: usize = 0;
    while (i < src.len) {
        result[i] = AsciiChar.new(src[i]);
        i += 1;
    }
    return result;
}
