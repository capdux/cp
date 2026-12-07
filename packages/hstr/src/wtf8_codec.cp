// Low-level WTF-8 & UTF-16 encoding/decoding primitives (mirroring hstr/src/wtf8/not_quite_std.rs).
const std = @import("std");

pub const TAG_CONT: u8 = 0b1000_0000;
pub const TAG_TWO_B: u8 = 0b1100_0000;
pub const TAG_THREE_B: u8 = 0b1110_0000;
pub const TAG_FOUR_B: u8 = 0b1111_0000;
pub const CONT_MASK: u8 = 0b0011_1111;

pub const MAX_ONE_B: u32 = 0x80;
pub const MAX_TWO_B: u32 = 0x800;
pub const MAX_THREE_B: u32 = 0x10000;
pub const MAX_CODE_POINT: u32 = 0x10FFFF;

pub const LEAD_SURROGATE_MIN: u32 = 0xD800;
pub const LEAD_SURROGATE_MAX: u32 = 0xDBFF;
pub const TRAIL_SURROGATE_MIN: u32 = 0xDC00;
pub const TRAIL_SURROGATE_MAX: u32 = 0xDFFF;

/// Returns the WTF-8 byte length required to encode `code` (0..=0x10FFFF).
pub fn codePointLenUtf8(code: u32): usize {
    if (code < MAX_ONE_B) return 1;
    if (code < MAX_TWO_B) return 2;
    if (code < MAX_THREE_B) return 3;
    return 4;
}

/// Returns the UTF-16 code unit count required to encode `code`.
pub fn codePointLenUtf16(code: u32): usize {
    if (code <= 0xFFFF) return 1;
    return 2;
}

/// Encodes a WTF-8 code point (including surrogates 0xD800..=0xDFFF) into `dst`.
/// Returns the number of bytes written, or null if `dst` is too small or `code > 0x10FFFF`.
pub fn encodeUtf8Raw(code: u32, dst: []u8): usize? {
    if (code > MAX_CODE_POINT) return null;
    const n = codePointLenUtf8(code);
    if (dst.len < n) return null;
    if (n == 1) {
        dst[0] = @as(u8, @truncate(code));
    } else if (n == 2) {
        dst[0] = @as(u8, @truncate((code >> 6) & 0x1F)) | TAG_TWO_B;
        dst[1] = @as(u8, @truncate(code & 0x3F)) | TAG_CONT;
    } else if (n == 3) {
        dst[0] = @as(u8, @truncate((code >> 12) & 0x0F)) | TAG_THREE_B;
        dst[1] = @as(u8, @truncate((code >> 6) & 0x3F)) | TAG_CONT;
        dst[2] = @as(u8, @truncate(code & 0x3F)) | TAG_CONT;
    } else {
        dst[0] = @as(u8, @truncate((code >> 18) & 0x07)) | TAG_FOUR_B;
        dst[1] = @as(u8, @truncate((code >> 12) & 0x3F)) | TAG_CONT;
        dst[2] = @as(u8, @truncate((code >> 6) & 0x3F)) | TAG_CONT;
        dst[3] = @as(u8, @truncate(code & 0x3F)) | TAG_CONT;
    }
    return n;
}

/// Encodes a code point into UTF-16 code units in `dst`.
pub fn encodeUtf16Raw(code: u32, dst: []u16): usize? {
    if (code > MAX_CODE_POINT) return null;
    if (code <= 0xFFFF) {
        if (dst.len < 1) return null;
        dst[0] = @intCast(code);
        return 1;
    }
    if (dst.len < 2) return null;
    const adj = code - 0x10000;
    dst[0] = @intCast(0xD800 + (adj >> 10));
    dst[1] = @intCast(0xDC00 + (adj & 0x3FF));
    return 2;
}

/// Returns true if `b` is a UTF-8/WTF-8 continuation byte (0b10xx_xxxx).
pub fn isContinuationByte(b: u8): bool {
    return (b & 0b1100_0000) == TAG_CONT;
}

/// Returns true if `index` is a valid code-point boundary in `bytes`.
pub fn isCodePointBoundaryBytes(bytes: []const u8, index: usize): bool {
    if (index == 0 || index == bytes.len) return true;
    if (index > bytes.len) return false;
    return !isContinuationByte(bytes[index]);
}

/// Extract the value bits from the leading byte of a multi-byte sequence of width `width`.
pub fn utf8FirstByte(byte: u8, width: u3): u32 {
    const mask: u8 = @truncate(@as(u16, 0x7F) >> width);
    return @as(u32, byte & mask);
}

/// Accumulate a continuation byte into `ch`.
pub fn utf8AccContByte(ch: u32, byte: u8): u32 {
    return (ch << 6) | @as(u32, byte & CONT_MASK);
}

pub struct DecodedCodePoint {
    pub code: u32,
    pub len: usize,
}

/// Decode the next WTF-8 code point starting at `bytes[pos]`.
/// Assumes `bytes` is valid WTF-8 and `pos < bytes.len`.
pub fn nextCodePointAt(bytes: []const u8, pos: usize): DecodedCodePoint? {
    if (pos >= bytes.len) return null;
    const x = bytes[pos];
    if (x < 128) {
        return DecodedCodePoint { code: @as(u32, x), len: 1 };
    }
    const init_val = utf8FirstByte(x, 2);
    const y = if (pos + 1 < bytes.len) bytes[pos + 1] else 0;
    let ch = utf8AccContByte(init_val, y);
    if (x >= 0xE0) {
        const z = if (pos + 2 < bytes.len) bytes[pos + 2] else 0;
        const y_z = utf8AccContByte(@as(u32, y & CONT_MASK), z);
        ch = (init_val << 12) | y_z;
        if (x >= 0xF0) {
            const w = if (pos + 3 < bytes.len) bytes[pos + 3] else 0;
            ch = ((init_val & 7) << 18) | utf8AccContByte(y_z, w);
            return DecodedCodePoint { code: ch, len: 4 };
        }
        return DecodedCodePoint { code: ch, len: 3 };
    }
    return DecodedCodePoint { code: ch, len: 2 };
}

/// Decode a 3-byte surrogate sequence given its 2nd and 3rd bytes (first byte is 0xED).
pub fn decodeSurrogate(second_byte: u8, third_byte: u8): u16 {
    return 0xD000 | (@as(u16, second_byte & CONT_MASK) << 6) | @as(u16, third_byte & CONT_MASK);
}

/// Combine a lead surrogate (0xD800..=0xDBFF) and trail surrogate (0xDC00..=0xDFFF) into a scalar value.
pub fn decodeSurrogatePair(lead: u16, trail: u16): u32 {
    return 0x10000 + ((@as(u32, lead - 0xD800) << 10) | @as(u32, trail - 0xDC00));
}

/// Returns true if `bytes` has a lead surrogate immediately followed by a trail surrogate at `pos`.
pub fn isSurrogatePairAt(bytes: []const u8, pos: usize): bool {
    if (pos + 6 > bytes.len) return false;
    // Lead surrogate: ED A0..AF 80..BF
    const is_lead = bytes[pos] == 0xED &&
        bytes[pos + 1] >= 0xA0 && bytes[pos + 1] <= 0xAF &&
        isContinuationByte(bytes[pos + 2]);
    if (!is_lead) return false;
    // Trail surrogate: ED B0..BF 80..BF
    return bytes[pos + 3] == 0xED &&
        bytes[pos + 4] >= 0xB0 && bytes[pos + 4] <= 0xBF &&
        isContinuationByte(bytes[pos + 5]);
}

/// Validates that `bytes` is well-formed WTF-8:
/// - Valid UTF-8 sequences OR unpaired surrogates (0xD800..=0xDFFF)
/// - Never a lead surrogate immediately followed by a trail surrogate (must be merged into 4-byte UTF-8)
/// - No overlong encodings and no code points > 0x10FFFF.
pub fn validateWtf8(bytes: []const u8): bool {
    let i: usize = 0;
    let prev_was_lead = false;
    while (i < bytes.len) {
        const b0 = bytes[i];
        if (b0 < 0x80) {
            prev_was_lead = false;
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= bytes.len || !isContinuationByte(bytes[i + 1])) return false;
            prev_was_lead = false;
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= bytes.len) return false;
            const b1 = bytes[i + 1];
            const b2 = bytes[i + 2];
            if (!isContinuationByte(b1) || !isContinuationByte(b2)) return false;
            if (b0 == 0xE0 && b1 < 0xA0) return false; // overlong
            if (b0 == 0xED && b1 >= 0xA0 && b1 <= 0xAF) {
                // Lead surrogate
                prev_was_lead = true;
            } else if (b0 == 0xED && b1 >= 0xB0 && b1 <= 0xBF) {
                // Trail surrogate: forbidden immediately after lead surrogate
                if (prev_was_lead) return false;
                prev_was_lead = false;
            } else {
                prev_was_lead = false;
            }
            i += 3;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= bytes.len) return false;
            const b1 = bytes[i + 1];
            const b2 = bytes[i + 2];
            const b3 = bytes[i + 3];
            if (!isContinuationByte(b1) || !isContinuationByte(b2) || !isContinuationByte(b3)) return false;
            if (b0 == 0xF0 && b1 < 0x90) return false; // overlong
            if (b0 == 0xF4 && b1 > 0x8F) return false; // > 0x10FFFF
            prev_was_lead = false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

/// Validates strict UTF-8 (no surrogates allowed).
pub fn validateUtf8(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

/// Result of decoding one item from a UTF-16 slice (either a valid Unicode scalar or an unpaired surrogate).
pub struct Utf16Decoded {
    pub is_valid_scalar: bool,
    pub value: u32,
}

/// Iterator that decodes a slice of UTF-16 code units into Unicode scalars and unpaired surrogates.
pub struct DecodeUtf16 {
    pub units: []const u16,
    pub index: usize,

    pub static fn init(units: []const u16): DecodeUtf16 {
        return DecodeUtf16 { units: units, index: 0 };
    }

    pub fn next(*_): Utf16Decoded? {
        if (_.index >= _.units.len) return null;
        const u = _.units[_.index];
        _.index += 1;
        if (u < 0xD800 || u > 0xDFFF) {
            return Utf16Decoded { is_valid_scalar: true, value: @as(u32, u) };
        }
        if (u >= 0xDC00) {
            // Unpaired trail surrogate
            return Utf16Decoded { is_valid_scalar: false, value: @as(u32, u) };
        }
        // Lead surrogate: check if followed by trail surrogate
        if (_.index < _.units.len) {
            const u_next = _.units[_.index];
            if (u_next >= 0xDC00 && u_next <= 0xDFFF) {
                _.index += 1;
                return Utf16Decoded {
                    is_valid_scalar: true,
                    value: decodeSurrogatePair(u, u_next),
                };
            }
        }
        return Utf16Decoded { is_valid_scalar: false, value: @as(u32, u) };
    }
}

pub fn decodeUtf16(units: []const u16): DecodeUtf16 {
    return DecodeUtf16.init(units);
}
