// Pure CP port of htmlescape::io_support (crates.io/htmlescape@0.3.1)
//
// Direct UTF-8 encoding and decoding helpers matching upstream `io_support.rs`.

const std = @import("std");

/// Error kind produced when iterating UTF-8 scalars over a byte slice.
pub err CharsError {
    NotUtf8,
}

/// Encodes a Unicode scalar codepoint `c` into `buf` (at least 4 bytes) and
/// returns the number of UTF-8 bytes written (1..4).
pub fn encodeCharUtf8(c: u21, buf: *[4]u8): usize {
    const cp: u32 = c as u32;
    if (cp <= 0x7F) {
        buf.*[0] = cp as u8;
        return 1;
    } else if (cp <= 0x7FF) {
        buf.*[1] = 0x80 | ((cp & 0x3F) as u8);
        buf.*[0] = 0xC0 | (((cp >> 6) & 0x1F) as u8);
        return 2;
    } else if (cp <= 0xFFFF) {
        buf.*[2] = 0x80 | ((cp & 0x3F) as u8);
        buf.*[1] = 0x80 | (((cp >> 6) & 0x3F) as u8);
        buf.*[0] = 0xE0 | (((cp >> 12) & 0x0F) as u8);
        return 3;
    } else {
        buf.*[3] = 0x80 | ((cp & 0x3F) as u8);
        buf.*[2] = 0x80 | (((cp >> 6) & 0x3F) as u8);
        buf.*[1] = 0x80 | (((cp >> 12) & 0x3F) as u8);
        buf.*[0] = 0xF0 | (((cp >> 18) & 0x07) as u8);
        return 4;
    }
}

/// Appends Unicode scalar `c` encoded as UTF-8 to `writer`.
pub fn writeChar(writer: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, c: u21): void! {
    let buf: [4]u8 = [0, 0, 0, 0];
    const n = encodeCharUtf8(c, &buf);
    try writer.appendSlice(allocator, buf[0..n]);
}

/// Returns the expected UTF-8 byte sequence length from the leading byte,
/// or `0` if `first` is not a valid UTF-8 start byte.
pub fn utf8CharBytes(first: u8): usize {
    if ((first & 0x80) == 0) {
        return 1;
    } else if ((first & 0xE0) == 0xC0) {
        return 2;
    } else if ((first & 0xF0) == 0xE0) {
        return 3;
    } else if ((first & 0xF8) == 0xF0) {
        return 4;
    } else {
        return 0;
    }
}

/// Streaming UTF-8 scalar iterator over a byte slice.
pub struct Chars {
    bytes: []const u8;
    offset: usize;

    /// Constructs a new `Chars` iterator over `bytes`.
    pub static fn init(bytes: []const u8): Chars {
        return Chars { bytes: bytes, offset: 0 };
    }

    /// Reads the next Unicode scalar value, returning `null` at EOF or
    /// `CharsError.NotUtf8` on invalid UTF-8 sequences.
    pub fn next(*_): (u21?)! {
        if (_.offset >= _.bytes.len) {
            return null;
        }
        const first = _.bytes[_.offset];
        const width = utf8CharBytes(first);
        if (width == 1) {
            _.offset += 1;
            return first as u21;
        }
        if (width == 0 or _.offset + width > _.bytes.len) {
            return CharsError.NotUtf8;
        }
        const slice = _.bytes[_.offset .. _.offset + width];
        const cp = std.unicode.utf8Decode(slice) catch {
            return CharsError.NotUtf8;
        };
        _.offset += width;
        return cp;
    }
}

/// Creates a `Chars` iterator over `bytes`.
pub fn chars(bytes: []const u8): Chars {
    return Chars.init(bytes);
}
