// Configuration, marker byte encoding, error types, and UTF-8 boundary helpers
// for smartstring (crates.io/smartstring@2.0.0).
// Mirrors upstream src/config.rs and src/marker_byte.rs.

const std = @import("std");

/// Maximum inline byte capacity on 64-bit platforms (`size_of::<String>() - 1 == 23`).
pub const MAX_INLINE: usize = 23;

/// Storage compaction strategy (mirrors upstream `Compact` and `LazyCompact` modes).
pub enum SmartStringMode {
    /// Automatically demotes heap-allocated strings back to inline storage whenever
    /// their length shrinks to `<= MAX_INLINE` (`DEALLOC = true`).
    Compact,
    /// Keeps heap-allocated strings on the heap once promoted (`DEALLOC = false`),
    /// avoiding repeated re-allocation on oscillating workloads.
    LazyCompact,

    /// Returns true if shrinking/truncating should re-inline a boxed string.
    pub fn shouldDealloc(): bool {
        return switch (_) {
            .Compact => true,
            .LazyCompact => false,
        };
    }

    /// Returns the maximum inline capacity in bytes for this mode.
    pub fn maxInline(): usize {
        return MAX_INLINE;
    }
}

/// Discriminant bit stored in bit 0 of `Marker` (mirrors upstream `marker_byte::Discriminant`).
pub enum Discriminant {
    Boxed,
    Inline,

    pub static fn fromBit(bit_set: bool): Discriminant {
        return if (bit_set) .Inline else .Boxed;
    }

    pub fn bit(): u8 {
        return switch (_) {
            .Boxed => 0,
            .Inline => 1,
        };
    }
}

/// Single-byte SSO header encoding discriminant in bit 0 and 7-bit length in bits 1..7.
/// Mirrors upstream `marker_byte::Marker`.
pub struct Marker {
    raw: u8 = 1,

    static fn assemble(disc: Discriminant, data_val: u8): u8 {
        return (data_val << 1) | disc.bit();
    }

    /// Creates an inline marker with length 0.
    pub static fn empty(): Marker {
        return Marker{
            raw: Marker.assemble(.Inline, 0),
        };
    }

    /// Creates an inline marker storing `length` (must be `<= MAX_INLINE < 128`).
    pub static fn newInline(length: u8): Marker {
        return Marker{
            raw: Marker.assemble(.Inline, length & 0x7F),
        };
    }

    /// Creates a boxed marker with bit 0 cleared.
    pub static fn newBoxed(data_val: u8): Marker {
        return Marker{
            raw: Marker.assemble(.Boxed, data_val & 0x7F),
        };
    }

    /// Returns `.Inline` or `.Boxed`.
    pub fn discriminant(): Discriminant {
        return Discriminant.fromBit((_.raw & 0x01) != 0);
    }

    /// Returns true if this marker represents inline SSO storage.
    pub fn isInline(): bool {
        return (_.raw & 0x01) != 0;
    }

    /// Returns true if this marker represents heap-boxed storage.
    pub fn isBoxed(): bool {
        return (_.raw & 0x01) == 0;
    }

    /// Extracts the 7-bit payload (inline byte length).
    pub fn data(): u8 {
        return _.raw >> 1;
    }

    /// Updates the 7-bit payload while preserving the discriminant bit.
    pub fn setData(*_, byte_val: u8) {
        _.raw = Marker.assemble(_.discriminant(), byte_val & 0x7F);
    }
}

/// Errors returned by fallible `SmartString` operations.
pub const SmartStringError = error {
    OutOfMemory,
    InvalidUtf8,
    InvalidCharBoundary,
    IndexOutOfBounds,
    CapacityOverflow,
    InlineCapacityExceeded,
    InvalidJsonValue,
};

/// Returns true if `idx` is a valid UTF-8 character boundary in `s` (`0 <= idx <= s.len`).
pub fn isCharBoundary(s: []const u8, idx: usize): bool {
    if (idx == 0 || idx == s.len) return true;
    if (idx > s.len) return false;
    // UTF-8 continuation bytes have top two bits == 0b10 (0x80..0xBF)
    return (s[idx] & 0xC0) != 0x80;
}

/// Returns the UTF-8 byte length of a codepoint starting at `first_byte`, or `null` if invalid.
pub fn utf8CharLen(first_byte: u8): usize? {
    if (first_byte < 0x80) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    if ((first_byte & 0xF8) == 0xF0) return 4;
    return null;
}

/// Decodes one UTF-8 scalar codepoint starting at `s[idx]`, returning `(codepoint, byte_len)`.
pub struct DecodedChar {
    codepoint: u21,
    byte_len: usize,
}

pub fn decodeUtf8At(s: []const u8, idx: usize): SmartStringError!DecodedChar {
    if (idx >= s.len) return SmartStringError.IndexOutOfBounds;
    const seq_len = utf8CharLen(s[idx]) orelse return SmartStringError.InvalidUtf8;
    if (idx + seq_len > s.len) return SmartStringError.InvalidUtf8;
    const cp = std.unicode.utf8Decode(s[idx .. idx + seq_len]) catch {
        return SmartStringError.InvalidUtf8;
    };
    return DecodedChar{
        codepoint: cp,
        byte_len: seq_len,
    };
}

/// Finds the start index of the UTF-8 codepoint immediately preceding `idx`.
pub fn prevCharBoundary(s: []const u8, idx: usize): usize? {
    if (idx == 0 || idx > s.len) return null;
    let pos: usize = idx - 1;
    while (pos > 0 && (s[pos] & 0xC0) == 0x80) {
        pos -= 1;
    }
    return pos;
}

/// Finds the start index of the UTF-8 codepoint immediately following `idx`.
pub fn nextCharBoundary(s: []const u8, idx: usize): usize? {
    if (idx >= s.len) return null;
    let pos: usize = idx + 1;
    while (pos < s.len && (s[pos] & 0xC0) == 0x80) {
        pos += 1;
    }
    return pos;
}

/// Validates that `bytes` is well-formed UTF-8.
pub fn validateUtf8(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

/// Encodes a Unicode scalar `cp` into `out_buf` (4 bytes), returning encoded length.
pub fn encodeUtf8Char(cp: u21, out_buf: *[4]u8): SmartStringError!usize {
    const n = std.unicode.utf8Encode(cp, out_buf) catch {
        return SmartStringError.InvalidUtf8;
    };
    return n;
}
