// faster-hex/src/encode.cp — Hex encoding into slices, owned strings, append buffers, and prefixes.
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/encode.rs`.

import { HexError } from "./error.cp";
import {
    TABLE_LOWER,
    TABLE_UPPER,
    PAIRS_LOWER,
    PAIRS_UPPER,
} from "./tables.cp";
import { simdEncodeSlice } from "./simd.cp";

/// Result of slice-based hex encoding (`Result<&mut str, Error>`).
pub struct EncodeSliceResult {
    /// `true` if encoding succeeded.
    pub ok: bool,
    /// Borrowed written prefix of `dst` when `ok == true`.
    pub text: []u8,
    /// Codec error (`Overflow` or `OutputTooSmall`) when `ok == false`.
    pub err: HexError,

    /// Constructs a successful `EncodeSliceResult`.
    pub static fn success(written: []u8): EncodeSliceResult {
        return EncodeSliceResult {
            ok: true,
            text: written,
            err: HexError.oddLength(),
        };
    }

    /// Constructs a failed `EncodeSliceResult` with an empty slice from `dst`.
    pub static fn failure(dst: []u8, e: HexError): EncodeSliceResult {
        return EncodeSliceResult {
            ok: false,
            text: dst[0..0],
            err: e,
        };
    }

    /// Returns `true` if encoding succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if encoding failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Unwraps the written ASCII hex slice or panics on error.
    pub fn unwrap(): []u8 {
        if (!_.ok) {
            @panic("called unwrap() on failed EncodeSliceResult");
        }
        return _.text;
    }
}

/// Owned heap-allocated hexadecimal string (`alloc::string::String`).
pub struct OwnedHexString {
    /// Underlying UTF-8 ASCII hex bytes.
    pub buf: std.ArrayList(u8),
    /// Allocator owning `buf`.
    pub allocator: std.mem.Allocator,

    /// Releases the owned string memory.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Returns the encoded hex string as a read-only slice.
    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    /// Returns the byte length of the encoded hex string.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Returns `true` if the encoded string is empty.
    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    /// Clears the string while retaining its allocated capacity.
    pub fn clear(*_) {
        _.buf.items.len = 0;
    }
}

/// Scalar pair-table encoder writing 2 ASCII bytes per input byte (`hex_encode_pairs`).
pub fn hexEncodePairs(src: []const u8, dst: []u8, upper_case: bool) {
    const tbl = if (upper_case) &PAIRS_UPPER else &PAIRS_LOWER;
    let i: usize = 0;
    while (i < src.len) {
        const pair = tbl[@as(usize, @intCast(src[i]))];
        dst[i * 2] = pair[0];
        dst[i * 2 + 1] = pair[1];
        i += 1;
    }
}

/// Portable scalar fallback encoder (`hex_encode_custom_case_fallback`).
/// Uses arithmetic for inputs >= 32 bytes and pair-table lookup for shorter inputs.
pub fn hexEncodeCustomCaseFallback(src: []const u8, dst: []u8, upper_case: bool) {
    if (src.len >= 32) {
        const letter_off: u8 = if (upper_case) 'A' - 10 else 'a' - 10;
        let i: usize = 0;
        while (i < src.len) {
            const b = src[i];
            const hi = b >> 4;
            const lo = b & 0x0F;
            dst[i * 2] = hi + (if (hi < 10) @as(u8, '0') else letter_off);
            dst[i * 2 + 1] = lo + (if (lo < 10) @as(u8, '0') else letter_off);
            i += 1;
        }
    } else {
        hexEncodePairs(src, dst, upper_case);
    }
}

/// Core checked slice encoder (`encode` / `hex_encode_custom`).
///
/// Validates `src.len * 2` overflow and `dst.len >= required` before writing anything,
/// leaving `dst` completely untouched on error.
pub fn hexEncodeCustom(src: []const u8, dst: []u8, upper_case: bool): EncodeSliceResult {
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) {
        return EncodeSliceResult {
            ok: false,
            text: dst[0..0],
            err: HexError.overflow(),
        };
    }
    const req = mul_res[0];
    if (dst.len < req) {
        return EncodeSliceResult {
            ok: false,
            text: dst[0..0],
            err: HexError.outputTooSmall(req),
        };
    }
    const out = dst[0..req];
    if (src.len >= 16) {
        simdEncodeSlice(src, out, upper_case);
    } else {
        hexEncodePairs(src, out, upper_case);
    }
    return EncodeSliceResult.success(out);
}

/// Encodes all of `src` as lowercase hex into `dst` without allocation (`faster_hex::hex_encode`).
///
/// Every input byte produces two ASCII digits. `dst` must have room for at least `src.len * 2`
/// bytes; extra capacity is allowed and remains unchanged.
pub fn hexEncode(src: []const u8, dst: []u8): EncodeSliceResult {
    return hexEncodeCustom(src, dst, false);
}

/// Encodes all of `src` as uppercase hex into `dst` without allocation (`faster_hex::hex_encode_upper`).
pub fn hexEncodeUpper(src: []const u8, dst: []u8): EncodeSliceResult {
    return hexEncodeCustom(src, dst, true);
}

/// Encodes `src` as an owned lowercase hexadecimal string (`faster_hex::hex_string`).
pub fn hexString(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
    return hexStringCustomCase(allocator, src, false);
}

/// Encodes `src` as an owned uppercase hexadecimal string (`faster_hex::hex_string_upper`).
pub fn hexStringUpper(allocator: std.mem.Allocator, src: []const u8): OwnedHexString {
    return hexStringCustomCase(allocator, src, true);
}

/// Internal owned hex string builder shared by `hexString` and `hexStringUpper`.
pub fn hexStringCustomCase(
    allocator: std.mem.Allocator,
    src: []const u8,
    upper_case: bool,
): OwnedHexString {
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) {
        @panic("encoded length overflow");
    }
    const req = mul_res[0];
    let list: std.ArrayList(u8) = .empty;
    list.resize(allocator, req) catch @panic("faster-hex out of memory");
    if (src.len >= 16) {
        simdEncodeSlice(src, list.items, upper_case);
    } else {
        hexEncodePairs(src, list.items, upper_case);
    }
    return OwnedHexString {
        buf: list,
        allocator: allocator,
    };
}

/// Appends lowercase hexadecimal digits to `dst` and returns the appended suffix slice
/// (`faster_hex::hex_append`).
pub fn hexAppend(allocator: std.mem.Allocator, src: []const u8, dst: *std.ArrayList(u8)): []u8 {
    return hexAppendCustom(allocator, src, dst, false);
}

/// Appends uppercase hexadecimal digits to `dst` and returns the appended suffix slice
/// (`faster_hex::hex_append_upper`).
pub fn hexAppendUpper(allocator: std.mem.Allocator, src: []const u8, dst: *std.ArrayList(u8)): []u8 {
    return hexAppendCustom(allocator, src, dst, true);
}

/// Internal append helper preserving existing content in `dst` and returning only the new suffix.
pub fn hexAppendCustom(
    allocator: std.mem.Allocator,
    src: []const u8,
    dst: *std.ArrayList(u8),
    upper_case: bool,
): []u8 {
    const base = dst.items.len;
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) {
        @panic("encoded length overflow");
    }
    const additional = mul_res[0];
    const add_res = @addWithOverflow(base, additional);
    if (add_res[1] != 0) {
        @panic("encoded length overflow");
    }
    const new_len = add_res[0];
    dst.resize(allocator, new_len) catch @panic("faster-hex out of memory");
    let suffix = dst.items[base..new_len];
    if (src.len >= 16) {
        simdEncodeSlice(src, suffix, upper_case);
    } else {
        hexEncodePairs(src, suffix, upper_case);
    }
    return suffix;
}

/// Encodes `src` into `dst` (caller guarantees `dst.len == src.len * 2`) using the
/// prefix-encoding fast path (`encode_prefix_uninit`).
pub fn encodePrefixUninit(src: []const u8, dst: []u8, upper_case: bool) {
    if (src.len < 16) {
        hexEncodePairs(src, dst, upper_case);
    } else {
        simdEncodeSlice(src, dst, upper_case);
    }
}

/// Encodes an even-digit leading prefix into `dst` as lowercase hex (`encode_prefix`).
pub fn encodePrefix(src: []const u8, dst: []u8): EncodeSliceResult {
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) {
        return EncodeSliceResult {
            ok: false,
            text: dst[0..0],
            err: HexError.overflow(),
        };
    }
    const req = mul_res[0];
    if (dst.len < req) {
        return EncodeSliceResult {
            ok: false,
            text: dst[0..0],
            err: HexError.outputTooSmall(req),
        };
    }
    const out = dst[0..req];
    encodePrefixUninit(src, out, false);
    return EncodeSliceResult.success(out);
}

/// Encodes an odd-digit leading prefix into `dst` as lowercase hex (`encode_prefix_odd`).
///
/// The caller passes `src` containing `pairs` plus one final byte whose high nibble is emitted.
pub fn encodePrefixOdd(src: []const u8, dst: []u8): EncodeSliceResult {
    if (src.len == 0) {
        @panic("an odd prefix selects a byte");
    }
    const pairs = src[0..(src.len - 1)];
    const last_byte = src[src.len - 1];
    const pair_digits = pairs.len * 2;
    const req = pair_digits + 1;
    if (dst.len < req) {
        return EncodeSliceResult {
            ok: false,
            text: dst[0..0],
            err: HexError.outputTooSmall(req),
        };
    }
    let out = dst[0..req];
    encodePrefixUninit(pairs, out[0..pair_digits], false);
    out[pair_digits] = TABLE_LOWER[@as(usize, @intCast(last_byte >> 4))];
    return EncodeSliceResult.success(out);
}
