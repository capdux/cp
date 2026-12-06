// faster-hex/src/simd.cp — Portable SIMD vector kernels for hex encoding, checking, validating, and decoding.
// Ports the vectorized algorithms from `src/encode.rs`, `src/decode/x86.rs`, `src/decode/aarch64.rs`,
// `src/decode/validate.rs`, and `src/decode/append.rs` using Zig/CP portable `@Vector` SIMD.

import {
    CheckCase,
    NIL,
    UNHEX,
    UNHEX_LOWER,
    UNHEX_UPPER,
    PAIRS_LOWER,
    PAIRS_UPPER,
} from "./tables.cp";

/// Result of a streaming SIMD decode into spare capacity (`decode_uninit` contract):
/// - `ok == true`: all bytes in `src` were valid and decoded into `dst`.
/// - `ok == false`: `fail_offset` is an even byte offset where the first failing block starts.
pub struct SimdAppendStatus {
    /// `true` if every block decoded cleanly.
    pub ok: bool,
    /// Even starting byte offset in `src` of the failing block when `ok == false`.
    pub fail_offset: usize,
}

// ============================================================================
// Portable SIMD Encoding Kernels (16-byte and 32-byte blocks)
// ============================================================================

/// Vectorized 16-lane nibble-to-ASCII conversion:
/// maps `0..9 -> '0'..'9'` and `10..15 -> 'a'..'f'` (or `'A'..'F'`).
fn nibblesToAscii16(nibbles: @Vector(16, u8), upper_case: bool): @Vector(16, u8) {
    const ten: @Vector(16, u8) = @splat(10);
    const zero: @Vector(16, u8) = @splat('0');
    const letter_off: @Vector(16, u8) = @splat(if (upper_case) @as(u8, 'A' - 10) else @as(u8, 'a' - 10));
    const is_digit = nibbles < ten;
    const base = @select(u8, is_digit, zero, letter_off);
    return nibbles + base;
}

/// Encodes a 16-byte input block into 32 ASCII hex bytes using 16-lane SIMD.
pub fn simdEncodeBlock16(src: []const u8, dst: []u8, upper_case: bool) {
    let v: @Vector(16, u8) = src[0..16].*;
    const mask: @Vector(16, u8) = @splat(0x0F);
    const shift4: @Vector(16, u3) = @splat(4);
    const hi_nib = v >> shift4;
    const lo_nib = v & mask;
    const hi_ascii = nibblesToAscii16(hi_nib, upper_case);
    const lo_ascii = nibblesToAscii16(lo_nib, upper_case);
    const hi_arr: [16]u8 = hi_ascii;
    const lo_arr: [16]u8 = lo_ascii;
    let i: usize = 0;
    while (i < 16) {
        dst[i * 2] = hi_arr[i];
        dst[i * 2 + 1] = lo_arr[i];
        i += 1;
    }
}

/// Encodes a 32-byte input block into 64 ASCII hex bytes using two 16-lane SIMD ops.
pub fn simdEncodeBlock32(src: []const u8, dst: []u8, upper_case: bool) {
    simdEncodeBlock16(src[0..16], dst[0..32], upper_case);
    simdEncodeBlock16(src[16..32], dst[32..64], upper_case);
}

/// Encodes `src` into `dst` (caller guarantees `dst.len == src.len * 2`) using SIMD for
/// blocks >= 16 bytes and pair-table lookup for short tails.
pub fn simdEncodeSlice(src: []const u8, dst: []u8, upper_case: bool) {
    const len = src.len;
    if (len < 16) {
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

    let pos: usize = 0;
    while (pos + 32 <= len) {
        simdEncodeBlock32(src[pos..(pos + 32)], dst[(pos * 2)..(pos * 2 + 64)], upper_case);
        pos += 32;
    }
    while (pos + 16 <= len) {
        simdEncodeBlock16(src[pos..(pos + 16)], dst[(pos * 2)..(pos * 2 + 32)], upper_case);
        pos += 16;
    }
    if (pos < len) {
        // Overlapping trailing 16-byte SIMD block (exact match to AVX2/SSE4.1/NEON tail strategy)
        const tail_start = len - 16;
        simdEncodeBlock16(src[tail_start..len], dst[(tail_start * 2)..(len * 2)], upper_case);
    }
}

// ============================================================================
// Portable SIMD Hex Character Validation Kernels (16 / 32 / 64 bytes)
// ============================================================================

/// Returns `true` if all 16 bytes in `v` are valid ASCII hex digits under `check_case`.
fn simdValidVec16(v: @Vector(16, u8), check_case: CheckCase): bool {
    const zero: @Vector(16, u8) = @splat('0');
    const nine: @Vector(16, u8) = @splat(9);
    const five: @Vector(16, u8) = @splat(5);
    const is_digit = (v -% zero) <= nine;

    if (check_case == CheckCase.None) {
        const lower_bit: @Vector(16, u8) = @splat(0x20);
        const a_vec: @Vector(16, u8) = @splat('a');
        const folded = v | lower_bit;
        const is_letter = (folded -% a_vec) <= five;
        const ok_vec = is_digit | is_letter;
        return @reduce(.And, ok_vec);
    }
    if (check_case == CheckCase.Lower) {
        const a_vec: @Vector(16, u8) = @splat('a');
        const is_letter = (v -% a_vec) <= five;
        const ok_vec = is_digit | is_letter;
        return @reduce(.And, ok_vec);
    }
    const upper_a: @Vector(16, u8) = @splat('A');
    const is_letter = (v -% upper_a) <= five;
    const ok_vec = is_digit | is_letter;
    return @reduce(.And, ok_vec);
}

/// Returns `true` if all 32 bytes in `v` are valid ASCII hex digits under `check_case`.
fn simdValidVec32(v: @Vector(32, u8), check_case: CheckCase): bool {
    const zero: @Vector(32, u8) = @splat('0');
    const nine: @Vector(32, u8) = @splat(9);
    const five: @Vector(32, u8) = @splat(5);
    const is_digit = (v -% zero) <= nine;

    if (check_case == CheckCase.None) {
        const lower_bit: @Vector(32, u8) = @splat(0x20);
        const a_vec: @Vector(32, u8) = @splat('a');
        const folded = v | lower_bit;
        const is_letter = (folded -% a_vec) <= five;
        const ok_vec = is_digit | is_letter;
        return @reduce(.And, ok_vec);
    }
    if (check_case == CheckCase.Lower) {
        const a_vec: @Vector(32, u8) = @splat('a');
        const is_letter = (v -% a_vec) <= five;
        const ok_vec = is_digit | is_letter;
        return @reduce(.And, ok_vec);
    }
    const upper_a: @Vector(32, u8) = @splat('A');
    const is_letter = (v -% upper_a) <= five;
    const ok_vec = is_digit | is_letter;
    return @reduce(.And, ok_vec);
}

/// Checks whether every byte in `src` is a valid ASCII hex digit under `check_case`
/// using 32-byte and 16-byte SIMD vectors with overlapping tail windows.
pub fn simdCheckWithCase(src: []const u8, check_case: CheckCase): bool {
    const len = src.len;
    if (len < 16) {
        const tbl = switch (check_case) {
            .None => &UNHEX,
            .Lower => &UNHEX_LOWER,
            .Upper => &UNHEX_UPPER,
        };
        let i: usize = 0;
        while (i < len) {
            if (tbl[@as(usize, @intCast(src[i]))] == NIL) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    if (len < 32) {
        const a: @Vector(16, u8) = src[0..16].*;
        const b: @Vector(16, u8) = src[(len - 16)..len].*;
        return simdValidVec16(a, check_case) && simdValidVec16(b, check_case);
    }

    if (len <= 64) {
        // Two overlapping 32-byte vectors cover 32..=64 bytes (SHA-1/SHA-256) without a loop.
        const a: @Vector(32, u8) = src[0..32].*;
        const b: @Vector(32, u8) = src[(len - 32)..len].*;
        return simdValidVec32(a, check_case) && simdValidVec32(b, check_case);
    }

    let pos: usize = 0;
    while (pos + 32 <= len) {
        const blk: @Vector(32, u8) = src[pos..(pos + 32)].*;
        if (!simdValidVec32(blk, check_case)) {
            return false;
        }
        pos += 32;
    }
    if (pos < len) {
        const tail: @Vector(32, u8) = src[(len - 32)..len].*;
        return simdValidVec32(tail, check_case);
    }
    return true;
}

/// Dedicated mixed-case SIMD validator mirroring `decode/validate.rs::check_mixed`.
pub fn simdCheckMixed(src: []const u8): bool {
    return simdCheckWithCase(src, CheckCase.None);
}

// ============================================================================
// Portable SIMD Hex Decoding Kernels (16-byte / 32-byte / 64-byte blocks)
// ============================================================================

/// Decodes 16 ASCII hex bytes into 16 nibble values (`0..15`), setting invalid lanes to `0xFF`.
fn simdDecodeNibbles16(v: @Vector(16, u8), check_case: CheckCase): @Vector(16, u8) {
    const zero: @Vector(16, u8) = @splat('0');
    const nine: @Vector(16, u8) = @splat(9);
    const five: @Vector(16, u8) = @splat(5);
    const ten: @Vector(16, u8) = @splat(10);
    const invalid: @Vector(16, u8) = @splat(0xFF);

    const digit_val = v -% zero;
    const is_digit = digit_val <= nine;

    if (check_case == CheckCase.None) {
        const lower_bit: @Vector(16, u8) = @splat(0x20);
        const a_vec: @Vector(16, u8) = @splat('a');
        const folded = v | lower_bit;
        const letter_off = folded -% a_vec;
        const is_letter = letter_off <= five;
        const letter_val = letter_off +% ten;
        const with_letters = @select(u8, is_letter, letter_val, invalid);
        return @select(u8, is_digit, digit_val, with_letters);
    }
    if (check_case == CheckCase.Lower) {
        const a_vec: @Vector(16, u8) = @splat('a');
        const letter_off = v -% a_vec;
        const is_letter = letter_off <= five;
        const letter_val = letter_off +% ten;
        const with_letters = @select(u8, is_letter, letter_val, invalid);
        return @select(u8, is_digit, digit_val, with_letters);
    }
    const upper_a: @Vector(16, u8) = @splat('A');
    const letter_off = v -% upper_a;
    const is_letter = letter_off <= five;
    const letter_val = letter_off +% ten;
    const with_letters = @select(u8, is_letter, letter_val, invalid);
    return @select(u8, is_digit, digit_val, with_letters);
}

/// Returns `true` if every lane in `nibbles` is `<= 15` (no `0xFF` sentinel present).
fn nibblesAllValid16(nibbles: @Vector(16, u8)): bool {
    const max_nib: @Vector(16, u8) = @splat(15);
    return @reduce(.And, nibbles <= max_nib);
}

/// Packs 16 validated nibbles into 8 output bytes.
fn packNibbles16To8(nibbles: @Vector(16, u8), dst: []u8) {
    const arr: [16]u8 = nibbles;
    let i: usize = 0;
    while (i < 8) {
        dst[i] = (arr[i * 2] << 4) | arr[i * 2 + 1];
        i += 1;
    }
}

/// Validates and decodes 16..=32 ASCII hex bytes into 8..=16 destination bytes without
/// modifying `dst` if any byte in `src` is invalid.
pub fn simdDecodeShortChecked(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const src_len = src.len;
    const dst_len = dst.len;
    const a_in: @Vector(16, u8) = src[0..16].*;
    const a_nib = simdDecodeNibbles16(a_in, check_case);
    if (src_len == 16) {
        if (!nibblesAllValid16(a_nib)) {
            return false;
        }
        packNibbles16To8(a_nib, dst[0..8]);
        return true;
    }
    const b_in: @Vector(16, u8) = src[(src_len - 16)..src_len].*;
    const b_nib = simdDecodeNibbles16(b_in, check_case);
    if (!nibblesAllValid16(a_nib | b_nib)) {
        return false;
    }
    packNibbles16To8(a_nib, dst[0..8]);
    packNibbles16To8(b_nib, dst[(dst_len - 8)..dst_len]);
    return true;
}

/// Validates and decodes 34..=64 ASCII hex bytes (17..=32 decoded bytes, e.g. SHA-256)
/// atomically without modifying `dst` on error.
pub fn simdDecodeBoundedChecked(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const src_len = src.len;
    const dst_len = dst.len;
    const a_nib = simdDecodeNibbles16(src[0..16].*, check_case);
    const b_nib = simdDecodeNibbles16(src[16..32].*, check_case);
    const c_nib = simdDecodeNibbles16(src[(src_len - 32)..(src_len - 16)].*, check_case);
    const d_nib = simdDecodeNibbles16(src[(src_len - 16)..src_len].*, check_case);
    const combined = (a_nib | b_nib) | (c_nib | d_nib);
    if (!nibblesAllValid16(combined)) {
        return false;
    }
    packNibbles16To8(a_nib, dst[0..8]);
    packNibbles16To8(b_nib, dst[8..16]);
    packNibbles16To8(c_nib, dst[(dst_len - 16)..(dst_len - 8)]);
    packNibbles16To8(d_nib, dst[(dst_len - 8)..dst_len]);
    return true;
}

/// Decodes a 64-byte ASCII hex block into 32 bytes; returns `false` if any byte is invalid
/// without modifying `dst`.
pub fn simdDecodeBlock64(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const a_nib = simdDecodeNibbles16(src[0..16].*, check_case);
    const b_nib = simdDecodeNibbles16(src[16..32].*, check_case);
    const c_nib = simdDecodeNibbles16(src[32..48].*, check_case);
    const d_nib = simdDecodeNibbles16(src[48..64].*, check_case);
    const combined = (a_nib | b_nib) | (c_nib | d_nib);
    if (!nibblesAllValid16(combined)) {
        return false;
    }
    packNibbles16To8(a_nib, dst[0..8]);
    packNibbles16To8(b_nib, dst[8..16]);
    packNibbles16To8(c_nib, dst[16..24]);
    packNibbles16To8(d_nib, dst[24..32]);
    return true;
}

/// Checked slice decode preserving `dst` completely on any invalid byte (`decode_checked`).
/// Caller guarantees `src.len == dst.len * 2` and `dst.len >= 8`.
pub fn simdDecodeCheckedSlice(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const dst_len = dst.len;
    if (dst_len <= 16) {
        return simdDecodeShortChecked(src, dst, check_case);
    }
    if (dst_len <= 32) {
        return simdDecodeBoundedChecked(src, dst, check_case);
    }
    // For larger caller-owned slices, validate completely before writing to preserve `dst` on error.
    if (!simdCheckWithCase(src, check_case)) {
        return false;
    }
    simdDecodeUncheckedSlice(src, dst);
    return true;
}

/// Unchecked SIMD decode assuming `src` is already validated and `src.len == dst.len * 2`.
pub fn simdDecodeUncheckedSlice(src: []const u8, dst: []u8) {
    const src_len = src.len;
    const dst_len = dst.len;
    if (dst_len < 8) {
        let i: usize = 0;
        while (i < dst_len) {
            const hi = UNHEX[@as(usize, @intCast(src[i * 2]))];
            const lo = UNHEX[@as(usize, @intCast(src[i * 2 + 1]))];
            dst[i] = (hi << 4) | lo;
            i += 1;
        }
        return;
    }
    let s_pos: usize = 0;
    let d_pos: usize = 0;
    while (s_pos + 16 <= src_len) {
        const nib = simdDecodeNibbles16(src[s_pos..(s_pos + 16)].*, CheckCase.None);
        packNibbles16To8(nib, dst[d_pos..(d_pos + 8)]);
        s_pos += 16;
        d_pos += 8;
    }
    if (s_pos < src_len) {
        const nib = simdDecodeNibbles16(src[(src_len - 16)..src_len].*, CheckCase.None);
        packNibbles16To8(nib, dst[(dst_len - 8)..dst_len]);
    }
}

/// Streaming single-pass SIMD decode for owned/spare buffers (`decode_owned_large` / `decode_uninit`).
/// Commits each valid 64-byte block immediately and returns the even offset of the first
/// failing block on error so cold diagnostics skip all already-validated blocks.
pub fn simdDecodeStreamOwned(src: []const u8, dst: []u8, check_case: CheckCase): SimdAppendStatus {
    const src_len = src.len;
    const dst_len = dst.len;
    if (dst_len < 8) {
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

    if (dst_len <= 16) {
        if (simdDecodeShortChecked(src, dst, check_case)) {
            return SimdAppendStatus { ok: true, fail_offset: 0 };
        }
        return SimdAppendStatus { ok: false, fail_offset: 0 };
    }

    if (dst_len <= 32) {
        if (simdDecodeBoundedChecked(src, dst, check_case)) {
            return SimdAppendStatus { ok: true, fail_offset: 0 };
        }
        return SimdAppendStatus { ok: false, fail_offset: 0 };
    }

    let s_pos: usize = 0;
    let d_pos: usize = 0;
    while (s_pos + 64 <= src_len) {
        if (!simdDecodeBlock64(src[s_pos..(s_pos + 64)], dst[d_pos..(d_pos + 32)], check_case)) {
            return SimdAppendStatus { ok: false, fail_offset: s_pos };
        }
        s_pos += 64;
        d_pos += 32;
    }
    if (s_pos < src_len) {
        if (!simdDecodeBlock64(src[(src_len - 64)..src_len], dst[(dst_len - 32)..dst_len], check_case)) {
            return SimdAppendStatus { ok: false, fail_offset: s_pos };
        }
    }
    return SimdAppendStatus { ok: true, fail_offset: 0 };
}
