// Literal context modeling matching brotli.js `dec/context.js` (RFC 7932 Section 7.1).
// Reuses BROTLI_CONTEXT_LUT from cap:pack (`lib/pack/_brotliDict.cp`).

import { BROTLI_CONTEXT_LUT } from "../../../lib/pack/_brotliDict.cp";

pub const CONTEXT_LSB6: u8 = 0;
pub const CONTEXT_MSB6: u8 = 1;
pub const CONTEXT_UTF8: u8 = 2;
pub const CONTEXT_SIGNED: u8 = 3;

pub enum ContextMode: u8 {
    Lsb6 = 0,
    Msb6 = 1,
    Utf8 = 2,
    Signed = 3,
}

/// Lookup offsets into `BROTLI_CONTEXT_LUT` for `(p1, p2)` per context mode.
pub const kContextLookupOffsets: [8]usize = [
    0, 256,
    512, 768,
    1024, 1280,
    1536, 1792,
];

/// Computes the 6-bit literal context ID (0..63) given the mode and last two bytes `(p1, p2)`.
pub fn computeLiteralContext(mode: u8, p1: u8, p2: u8): u8 {
    const m: usize = @as(usize, mode & 3);
    const lut1_off = kContextLookupOffsets[m * 2];
    const lut2_off = kContextLookupOffsets[m * 2 + 1];
    return BROTLI_CONTEXT_LUT[lut1_off + @as(usize, p1)] |
        BROTLI_CONTEXT_LUT[lut2_off + @as(usize, p2)];
}

/// Computes the distance context ID (0..3) from copy length per RFC 7932 Section 7.1.
pub fn computeDistanceContext(copy_length: usize): u8 {
    if (copy_length <= 2) return 0;
    if (copy_length == 3) return 1;
    if (copy_length == 4) return 2;
    return 3;
}

/// Returns a slice of the 2048-byte RFC 7932 context lookup table.
pub fn contextLookupTable(): []const u8 {
    return &BROTLI_CONTEXT_LUT;
}
