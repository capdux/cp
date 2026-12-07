// UTF-8 scalar value encoder mirroring `utf8-ranges/src/char_utf8.rs`.

/// Continuation byte tag (`10xxxxxx`).
pub const TAG_CONT: u8 = 0b1000_0000;
/// Two-byte leading tag (`110xxxxx`).
pub const TAG_TWO_B: u8 = 0b1100_0000;
/// Three-byte leading tag (`1110xxxx`).
pub const TAG_THREE_B: u8 = 0b1110_0000;
/// Four-byte leading tag (`11110xxx`).
pub const TAG_FOUR_B: u8 = 0b1111_0000;

/// Exclusive upper bound for 1-byte UTF-8 scalar values.
pub const MAX_ONE_B: u32 = 0x80;
/// Exclusive upper bound for 2-byte UTF-8 scalar values.
pub const MAX_TWO_B: u32 = 0x800;
/// Exclusive upper bound for 3-byte UTF-8 scalar values.
pub const MAX_THREE_B: u32 = 0x10000;

/// Encodes a Unicode scalar value (`u21` / `u32` in valid Unicode range) as UTF-8
/// into `dst`, returning the number of bytes written, or `null` if `dst` is too small
/// or the codepoint is outside valid Unicode scalar bounds.
pub fn encodeUtf8(code: u32, dst: []u8): usize? {
    if (code > 0x10FFFF or (code >= 0xD800 and code <= 0xDFFF)) {
        return null;
    }
    if (code < MAX_ONE_B and dst.len >= 1) {
        dst[0] = @intCast(code);
        return 1;
    } else if (code < MAX_TWO_B and dst.len >= 2) {
        dst[0] = @as(u8, @intCast((code >> 6) & 0x1F)) | TAG_TWO_B;
        dst[1] = @as(u8, @intCast(code & 0x3F)) | TAG_CONT;
        return 2;
    } else if (code < MAX_THREE_B and dst.len >= 3) {
        dst[0] = @as(u8, @intCast((code >> 12) & 0x0F)) | TAG_THREE_B;
        dst[1] = @as(u8, @intCast((code >> 6) & 0x3F)) | TAG_CONT;
        dst[2] = @as(u8, @intCast(code & 0x3F)) | TAG_CONT;
        return 3;
    } else if (dst.len >= 4) {
        dst[0] = @as(u8, @intCast((code >> 18) & 0x07)) | TAG_FOUR_B;
        dst[1] = @as(u8, @intCast((code >> 12) & 0x3F)) | TAG_CONT;
        dst[2] = @as(u8, @intCast((code >> 6) & 0x3F)) | TAG_CONT;
        dst[3] = @as(u8, @intCast(code & 0x3F)) | TAG_CONT;
        return 4;
    }
    return null;
}

/// Returns true if `code` is a valid Unicode scalar value (not a surrogate, <= 0x10FFFF).
pub fn isValidScalar(code: u32): bool {
    return code <= 0x10FFFF and !(code >= 0xD800 and code <= 0xDFFF);
}
