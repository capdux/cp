// UUID parsing implementations (fallback + SIMD swizzle paths).
// Ported 1:1 from `uuid-simd@0.8.0/src/parse.rs`.

import { UuidErrorKind, ParseResult } from "./error.cp";
import { V256, unhex, u8x16x2Swizzle, i16x16SetLane7, i32x8SetLane7, decodeAscii32 } from "./spec.cp";

/// Shifts a nibble left by 4 bits.
fn shl4(x: u8): u8 {
    return (x & 0x0f) << 4;
}

/// SWIZZLE table for compacting 36-byte hyphenated UUID into 32 hex bytes.
/// Exact byte-for-byte port of `SWIZZLE` in `uuid-simd@0.8.0/src/parse.rs`.
pub const PARSE_HYPHENATED_SWIZZLE: [32]u8 = [
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x09, 0x0a, 0x0b, 0x0c, 0x0e, 0x0f, 0x80, 0x80,
    0x03, 0x04, 0x05, 0x06, 0x08, 0x09, 0x0a, 0x0b,
    0x0c, 0x0d, 0x0e, 0x0f, 0x80, 0x80, 0x80, 0x80,
];

/// Scalar fallback for parsing a 32-byte simple UUID (`parse_simple_fallback`).
pub fn parseSimpleFallback(src: []const u8, offset: usize): ParseResult {
    if (src.len < offset + 32) {
        return ParseResult.failure(UuidErrorKind.InvalidLength);
    }
    let dst: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let flag: u8 = 0;
    let i: usize = 0;
    while (i < 16) {
        const h1 = unhex(src[offset + i * 2]);
        const h2 = unhex(src[offset + i * 2 + 1]);
        flag = flag | h1 | h2;
        dst[i] = shl4(h1) | (h2 & 0x0f);
        i += 1;
    }
    if (flag == 0xff) {
        return ParseResult.failure(UuidErrorKind.InvalidHexChar);
    }
    return ParseResult.success(dst);
}

/// Scalar fallback for parsing a 36-byte hyphenated UUID (`parse_hyphenated_fallback`).
pub fn parseHyphenatedFallback(src: []const u8, offset: usize): ParseResult {
    if (src.len < offset + 36) {
        return ParseResult.failure(UuidErrorKind.InvalidLength);
    }
    if (src[offset + 8] != '-' || src[offset + 13] != '-' || src[offset + 18] != '-' || src[offset + 23] != '-') {
        return ParseResult.failure(UuidErrorKind.InvalidSeparator);
    }

    let dst: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let flag: u8 = 0;
    const positions: [8]usize = [0, 4, 9, 14, 19, 24, 28, 32];
    let j: usize = 0;
    while (j < 8) {
        const pos = offset + positions[j];
        const h1 = unhex(src[pos]);
        const h2 = unhex(src[pos + 1]);
        const h3 = unhex(src[pos + 2]);
        const h4 = unhex(src[pos + 3]);
        flag = flag | h1 | h2 | h3 | h4;
        dst[j * 2] = shl4(h1) | (h2 & 0x0f);
        dst[j * 2 + 1] = shl4(h3) | (h4 & 0x0f);
        j += 1;
    }
    if (flag == 0xff) {
        return ParseResult.failure(UuidErrorKind.InvalidHexChar);
    }
    return ParseResult.success(dst);
}

/// SIMD-vectorized path for parsing a 32-byte simple UUID (`parse_simple_simd`).
pub fn parseSimpleSimd(src: []const u8, offset: usize): ParseResult {
    if (src.len < offset + 32) {
        return ParseResult.failure(UuidErrorKind.InvalidLength);
    }
    const x = V256.loadUnaligned(src, offset);
    const decoded = decodeAscii32(x);
    if (!decoded.ok) {
        return ParseResult.failure(UuidErrorKind.InvalidHexChar);
    }
    return ParseResult.success(decoded.value.lanes);
}

/// SIMD-vectorized path for parsing a 36-byte hyphenated UUID (`parse_hyphenated_simd`).
pub fn parseHyphenatedSimd(src: []const u8, offset: usize): ParseResult {
    if (src.len < offset + 36) {
        return ParseResult.failure(UuidErrorKind.InvalidLength);
    }
    if (src[offset + 8] != '-' || src[offset + 13] != '-' || src[offset + 18] != '-' || src[offset + 23] != '-') {
        return ParseResult.failure(UuidErrorKind.InvalidSeparator);
    }

    const a0 = V256.loadUnaligned(src, offset);
    const a1 = u8x16x2Swizzle(a0, PARSE_HYPHENATED_SWIZZLE);
    const a2 = i16x16SetLane7(a1, src[offset + 16], src[offset + 17]);
    const a3 = i32x8SetLane7(a2, src[offset + 32], src[offset + 33], src[offset + 34], src[offset + 35]);

    const decoded = decodeAscii32(a3);
    if (!decoded.ok) {
        return ParseResult.failure(UuidErrorKind.InvalidHexChar);
    }
    return ParseResult.success(decoded.value.lanes);
}
