// faster-hex/src/wide_simd.cp — Wide 32-lane (AVX2-width) and 64-lane (AVX-512-width) portable SIMD kernels.
// Mirrors the multi-width vector algorithms of `src/decode/x86.rs`, `src/decode/aarch64.rs`,
// `src/decode/validate.rs`, and `src/decode/append.rs` in portable CP/Zig `@Vector` code.

import {
    CheckCase,
    NIL,
    UNHEX,
    UNHEX_LOWER,
    UNHEX_UPPER,
    PAIRS_LOWER,
    PAIRS_UPPER,
} from "./tables.cp";
import {
    SimdAppendStatus,
    simdEncodeBlock16,
    simdCheckWithCase,
    simdDecodeShortChecked,
    simdDecodeBoundedChecked,
    simdDecodeCheckedSlice,
} from "./simd.cp";

// ============================================================================
// 8-Byte Short Vector Encode (NEON 8->16 mirror) & 64-Byte Wide Encode
// ============================================================================

/// Vectorized 8-lane nibble-to-ASCII conversion.
fn nibblesToAscii8(nibbles: @Vector(8, u8), upper_case: bool): @Vector(8, u8) {
    const ten: @Vector(8, u8) = @splat(10);
    const zero: @Vector(8, u8) = @splat('0');
    const letter_off: @Vector(8, u8) = @splat(if (upper_case) @as(u8, 'A' - 10) else @as(u8, 'a' - 10));
    const is_digit = nibbles < ten;
    const base = @select(u8, is_digit, zero, letter_off);
    return nibbles + base;
}

/// Encodes an 8-byte input block into 16 ASCII hex bytes using 8-lane SIMD (`encode_neon_8`).
pub fn simdEncodeBlock8(src: []const u8, dst: []u8, upper_case: bool) {
    const v: @Vector(8, u8) = src[0..8].*;
    const mask: @Vector(8, u8) = @splat(0x0F);
    const shift4: @Vector(8, u3) = @splat(4);
    const hi_ascii: [8]u8 = nibblesToAscii8(v >> shift4, upper_case);
    const lo_ascii: [8]u8 = nibblesToAscii8(v & mask, upper_case);
    let i: usize = 0;
    while (i < 8) {
        dst[i * 2] = hi_ascii[i];
        dst[i * 2 + 1] = lo_ascii[i];
        i += 1;
    }
}

/// Vectorized 32-lane nibble-to-ASCII conversion (AVX2 width).
fn nibblesToAscii32(nibbles: @Vector(32, u8), upper_case: bool): @Vector(32, u8) {
    const ten: @Vector(32, u8) = @splat(10);
    const zero: @Vector(32, u8) = @splat('0');
    const letter_off: @Vector(32, u8) = @splat(if (upper_case) @as(u8, 'A' - 10) else @as(u8, 'a' - 10));
    const is_digit = nibbles < ten;
    const base = @select(u8, is_digit, zero, letter_off);
    return nibbles + base;
}

/// Encodes a 32-byte input block into 64 ASCII hex bytes using a single 32-lane SIMD op (`encode_avx2_32`).
pub fn simdEncodeWide32(src: []const u8, dst: []u8, upper_case: bool) {
    const v: @Vector(32, u8) = src[0..32].*;
    const mask: @Vector(32, u8) = @splat(0x0F);
    const shift4: @Vector(32, u3) = @splat(4);
    const hi_ascii: [32]u8 = nibblesToAscii32(v >> shift4, upper_case);
    const lo_ascii: [32]u8 = nibblesToAscii32(v & mask, upper_case);
    let i: usize = 0;
    while (i < 32) {
        dst[i * 2] = hi_ascii[i];
        dst[i * 2 + 1] = lo_ascii[i];
        i += 1;
    }
}

/// Encodes a 64-byte input batch into 128 ASCII hex bytes (`encode_neon_16` x4 / AVX2 x2).
pub fn simdEncodeBatch64(src: []const u8, dst: []u8, upper_case: bool) {
    simdEncodeWide32(src[0..32], dst[0..64], upper_case);
    simdEncodeWide32(src[32..64], dst[64..128], upper_case);
}

/// Wide-vector slice encoder dispatching across 8-byte, 16-byte, 32-byte, and 64-byte tiers.
pub fn simdEncodeWideSlice(src: []const u8, dst: []u8, upper_case: bool) {
    const len = src.len;
    if (len < 8) {
        const tbl = if (upper_case) &PAIRS_UPPER else &PAIRS_LOWER;
        let i: usize = 0;
        while (i < len) {
            const pair = tbl[@as(usize, @intCast(src[i]))];
            dst[i * 2] = pair[0];
            dst[i * 2 + 1] = pair[1];
            i += 1;
        }
        return;
    }
    if (len < 16) {
        simdEncodeBlock8(src[0..8], dst[0..16], upper_case);
        if (len > 8) {
            const tail = len - 8;
            simdEncodeBlock8(src[tail..len], dst[(tail * 2)..(len * 2)], upper_case);
        }
        return;
    }
    if (len < 32) {
        simdEncodeBlock16(src[0..16], dst[0..32], upper_case);
        if (len > 16) {
            const tail = len - 16;
            simdEncodeBlock16(src[tail..len], dst[(tail * 2)..(len * 2)], upper_case);
        }
        return;
    }
    let pos: usize = 0;
    while (pos + 64 <= len) {
        simdEncodeBatch64(src[pos..(pos + 64)], dst[(pos * 2)..(pos * 2 + 128)], upper_case);
        pos += 64;
    }
    while (pos + 32 <= len) {
        simdEncodeWide32(src[pos..(pos + 32)], dst[(pos * 2)..(pos * 2 + 64)], upper_case);
        pos += 32;
    }
    if (pos < len) {
        const tail = len - 32;
        simdEncodeWide32(src[tail..len], dst[(tail * 2)..(len * 2)], upper_case);
    }
}

// ============================================================================
// 64-Lane (AVX-512BW Width) Hex Validation & Checking
// ============================================================================

/// Returns `true` if all 64 bytes in `v` are valid ASCII hex digits under `check_case`.
pub fn simdValidVec64(v: @Vector(64, u8), check_case: CheckCase): bool {
    const zero: @Vector(64, u8) = @splat('0');
    const nine: @Vector(64, u8) = @splat(9);
    const five: @Vector(64, u8) = @splat(5);
    const is_digit = (v -% zero) <= nine;

    if (check_case == CheckCase.None) {
        const lower_bit: @Vector(64, u8) = @splat(0x20);
        const a_vec: @Vector(64, u8) = @splat('a');
        const folded = v | lower_bit;
        const is_letter = (folded -% a_vec) <= five;
        return @reduce(.And, is_digit | is_letter);
    }
    if (check_case == CheckCase.Lower) {
        const a_vec: @Vector(64, u8) = @splat('a');
        const is_letter = (v -% a_vec) <= five;
        return @reduce(.And, is_digit | is_letter);
    }
    const upper_a: @Vector(64, u8) = @splat('A');
    const is_letter = (v -% upper_a) <= five;
    return @reduce(.And, is_digit | is_letter);
}

/// 64-lane SIMD hex checker mirroring `x86::hex_check_avx512_with_case`.
pub fn simdCheckWide64WithCase(src: []const u8, check_case: CheckCase): bool {
    const len = src.len;
    if (len < 64) {
        return simdCheckWithCase(src, check_case);
    }
    if (len == 64) {
        const blk: @Vector(64, u8) = src[0..64].*;
        return simdValidVec64(blk, check_case);
    }
    let pos: usize = 0;
    while (pos + 64 <= len) {
        const blk: @Vector(64, u8) = src[pos..(pos + 64)].*;
        if (!simdValidVec64(blk, check_case)) {
            return false;
        }
        pos += 64;
    }
    if (pos < len) {
        const tail: @Vector(64, u8) = src[(len - 64)..len].*;
        return simdValidVec64(tail, check_case);
    }
    return true;
}

/// 128-byte batched mixed-case validator mirroring `validate::check_mixed_avx2` / `check_mixed_avx512`.
pub fn simdCheckMixedWide(src: []const u8): bool {
    const len = src.len;
    if (len < 64) {
        return simdCheckWithCase(src, CheckCase.None);
    }
    let pos: usize = 0;
    while (pos + 128 <= len) {
        const a: @Vector(64, u8) = src[pos..(pos + 64)].*;
        const b: @Vector(64, u8) = src[(pos + 64)..(pos + 128)].*;
        if (!simdValidVec64(a, CheckCase.None) || !simdValidVec64(b, CheckCase.None)) {
            return false;
        }
        pos += 128;
    }
    while (pos + 64 <= len) {
        const blk: @Vector(64, u8) = src[pos..(pos + 64)].*;
        if (!simdValidVec64(blk, CheckCase.None)) {
            return false;
        }
        pos += 64;
    }
    if (pos < len) {
        const tail: @Vector(64, u8) = src[(len - 64)..len].*;
        return simdValidVec64(tail, CheckCase.None);
    }
    return true;
}

// ============================================================================
// 32-Lane (AVX2-Width) & 64-Lane (AVX-512-Width) Hex Decoding Kernels
// ============================================================================

/// Decodes 32 ASCII hex bytes into 32 nibble values (`0..15`), setting invalid lanes to `0xFF`.
fn simdDecodeNibbles32(v: @Vector(32, u8), check_case: CheckCase): @Vector(32, u8) {
    const zero: @Vector(32, u8) = @splat('0');
    const nine: @Vector(32, u8) = @splat(9);
    const five: @Vector(32, u8) = @splat(5);
    const ten: @Vector(32, u8) = @splat(10);
    const invalid: @Vector(32, u8) = @splat(0xFF);

    const digit_val = v -% zero;
    const is_digit = digit_val <= nine;

    if (check_case == CheckCase.None) {
        const lower_bit: @Vector(32, u8) = @splat(0x20);
        const a_vec: @Vector(32, u8) = @splat('a');
        const folded = v | lower_bit;
        const letter_off = folded -% a_vec;
        const is_letter = letter_off <= five;
        const letter_val = letter_off +% ten;
        const with_letters = @select(u8, is_letter, letter_val, invalid);
        return @select(u8, is_digit, digit_val, with_letters);
    }
    if (check_case == CheckCase.Lower) {
        const a_vec: @Vector(32, u8) = @splat('a');
        const letter_off = v -% a_vec;
        const is_letter = letter_off <= five;
        const letter_val = letter_off +% ten;
        const with_letters = @select(u8, is_letter, letter_val, invalid);
        return @select(u8, is_digit, digit_val, with_letters);
    }
    const upper_a: @Vector(32, u8) = @splat('A');
    const letter_off = v -% upper_a;
    const is_letter = letter_off <= five;
    const letter_val = letter_off +% ten;
    const with_letters = @select(u8, is_letter, letter_val, invalid);
    return @select(u8, is_digit, digit_val, with_letters);
}

/// Returns `true` if all 32 nibble lanes are `<= 15`.
fn nibblesAllValid32(nibbles: @Vector(32, u8)): bool {
    const max_nib: @Vector(32, u8) = @splat(15);
    return @reduce(.And, nibbles <= max_nib);
}

/// Packs 32 validated nibbles into 16 output bytes.
fn packNibbles32To16(nibbles: @Vector(32, u8), dst: []u8) {
    const arr: [32]u8 = nibbles;
    let i: usize = 0;
    while (i < 16) {
        dst[i] = (arr[i * 2] << 4) | arr[i * 2 + 1];
        i += 1;
    }
}

/// Validates and decodes 32 ASCII hex bytes into 16 output bytes atomically (`decode_avx2_32`).
pub fn simdDecodeBlock32(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const nib = simdDecodeNibbles32(src[0..32].*, check_case);
    if (!nibblesAllValid32(nib)) {
        return false;
    }
    packNibbles32To16(nib, dst[0..16]);
    return true;
}

/// Validates and decodes 64 ASCII hex bytes into 32 output bytes atomically (`decode_avx2_64`).
pub fn simdDecodeWide64(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const a_nib = simdDecodeNibbles32(src[0..32].*, check_case);
    const b_nib = simdDecodeNibbles32(src[32..64].*, check_case);
    if (!nibblesAllValid32(a_nib | b_nib)) {
        return false;
    }
    packNibbles32To16(a_nib, dst[0..16]);
    packNibbles32To16(b_nib, dst[16..32]);
    return true;
}

/// Validates and decodes 128 ASCII hex bytes into 64 output bytes atomically (`decode_avx512_128`).
pub fn simdDecodeWide128(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const a_nib = simdDecodeNibbles32(src[0..32].*, check_case);
    const b_nib = simdDecodeNibbles32(src[32..64].*, check_case);
    const c_nib = simdDecodeNibbles32(src[64..96].*, check_case);
    const d_nib = simdDecodeNibbles32(src[96..128].*, check_case);
    if (!nibblesAllValid32((a_nib | b_nib) | (c_nib | d_nib))) {
        return false;
    }
    packNibbles32To16(a_nib, dst[0..16]);
    packNibbles32To16(b_nib, dst[16..32]);
    packNibbles32To16(c_nib, dst[32..48]);
    packNibbles32To16(d_nib, dst[48..64]);
    return true;
}

/// 32-lane checked slice decode preserving `dst` completely on error (`hex_decode_avx2_checked`).
pub fn simdDecodeWide32Checked(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const src_len = src.len;
    const dst_len = dst.len;
    if (src_len < 32) {
        return simdDecodeCheckedSlice(src, dst, check_case);
    }
    if (src_len <= 64) {
        const a_nib = simdDecodeNibbles32(src[0..32].*, check_case);
        const b_nib = simdDecodeNibbles32(src[(src_len - 32)..src_len].*, check_case);
        if (!nibblesAllValid32(a_nib | b_nib)) {
            return false;
        }
        packNibbles32To16(a_nib, dst[0..16]);
        packNibbles32To16(b_nib, dst[(dst_len - 16)..dst_len]);
        return true;
    }
    if (!simdCheckWide64WithCase(src, check_case)) {
        return false;
    }
    let s_pos: usize = 0;
    let d_pos: usize = 0;
    while (s_pos + 32 <= src_len) {
        const nib = simdDecodeNibbles32(src[s_pos..(s_pos + 32)].*, CheckCase.None);
        packNibbles32To16(nib, dst[d_pos..(d_pos + 16)]);
        s_pos += 32;
        d_pos += 16;
    }
    if (s_pos < src_len) {
        const nib = simdDecodeNibbles32(src[(src_len - 32)..src_len].*, CheckCase.None);
        packNibbles32To16(nib, dst[(dst_len - 16)..dst_len]);
    }
    return true;
}

/// 128-byte streaming owned decode mirroring `decode_avx512_uninit` / `hex_decode_avx512_owned`.
pub fn simdDecodeWide128Owned(src: []const u8, dst: []u8, check_case: CheckCase): SimdAppendStatus {
    const src_len = src.len;
    const dst_len = dst.len;
    if (src_len < 16) {
        const tbl = switch (check_case) {
            .None => &UNHEX,
            .Lower => &UNHEX_LOWER,
            .Upper => &UNHEX_UPPER,
        };
        let i: usize = 0;
        while (i < dst_len) {
            const hi = tbl[@as(usize, @intCast(src[i * 2]))];
            const lo = tbl[@as(usize, @intCast(src[i * 2 + 1]))];
            if ((hi | lo) == NIL) {
                return SimdAppendStatus { ok: false, fail_offset: i * 2 };
            }
            dst[i] = (hi << 4) | lo;
            i += 1;
        }
        return SimdAppendStatus { ok: true, fail_offset: 0 };
    }
    if (src_len <= 32) {
        if (simdDecodeShortChecked(src, dst, check_case)) {
            return SimdAppendStatus { ok: true, fail_offset: 0 };
        }
        return SimdAppendStatus { ok: false, fail_offset: 0 };
    }
    if (src_len <= 64) {
        if (simdDecodeBoundedChecked(src, dst, check_case)) {
            return SimdAppendStatus { ok: true, fail_offset: 0 };
        }
        return SimdAppendStatus { ok: false, fail_offset: 0 };
    }
    let s_pos: usize = 0;
    let d_pos: usize = 0;
    while (s_pos + 128 <= src_len) {
        if (!simdDecodeWide128(src[s_pos..(s_pos + 128)], dst[d_pos..(d_pos + 64)], check_case)) {
            return SimdAppendStatus { ok: false, fail_offset: s_pos };
        }
        s_pos += 128;
        d_pos += 64;
    }
    while (s_pos + 64 <= src_len) {
        if (!simdDecodeWide64(src[s_pos..(s_pos + 64)], dst[d_pos..(d_pos + 32)], check_case)) {
            return SimdAppendStatus { ok: false, fail_offset: s_pos };
        }
        s_pos += 64;
        d_pos += 32;
    }
    if (s_pos < src_len) {
        if (!simdDecodeWide64(src[(src_len - 64)..src_len], dst[(dst_len - 32)..dst_len], check_case)) {
            return SimdAppendStatus { ok: false, fail_offset: s_pos };
        }
    }
    return SimdAppendStatus { ok: true, fail_offset: 0 };
}
