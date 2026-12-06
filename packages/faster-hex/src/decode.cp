// faster-hex/src/decode.cp — Checked hex decoding, validation, array decoding, and append decoding.
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/decode.rs`, `src/decode/validate.rs`, and `src/decode/append.rs`.

import { HexError } from "./error.cp";
import {
    CheckCase,
    NIL,
    UNHEX,
    UNHEX_LOWER,
    UNHEX_UPPER,
    UNHEX4,
    unhexTableForCase,
} from "./tables.cp";
import {
    simdCheckWithCase,
    simdCheckMixed,
    simdDecodeCheckedSlice,
    simdDecodeUncheckedSlice,
    simdDecodeStreamOwned,
} from "./simd.cp";

/// Threshold in decoded bytes above which owned decoders use single-pass streaming SIMD
/// (`OWNED_DECODE_THRESHOLD = 1024`).
pub const OWNED_DECODE_THRESHOLD: usize = 1024;

/// Result of slice-based hex decoding (`Result<&mut [u8], Error>`).
pub struct DecodeSliceResult {
    /// `true` if decoding succeeded.
    pub ok: bool,
    /// Borrowed written prefix of `dst` when `ok == true`.
    pub bytes: []u8,
    /// Codec error (`OddLength`, `OutputTooSmall`, or `InvalidChar`) when `ok == false`.
    pub err: HexError,

    /// Returns `true` if decoding succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if decoding failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Unwraps the decoded slice or panics on error.
    pub fn unwrap(): []u8 {
        if (!_.ok) {
            @panic("called unwrap() on failed DecodeSliceResult");
        }
        return _.bytes;
    }
}

/// Result of exact-length array decoding (`Result<[u8; N], Error>`).
pub fn DecodeArrayResult(comptime N: usize): type {
    return struct {
        /// `true` if decoding succeeded.
        pub ok: bool,
        /// Decoded fixed-size byte array when `ok == true`.
        pub bytes: [N]u8,
        /// Codec error (`OddLength`, `LengthMismatch`, or `InvalidChar`) when `ok == false`.
        pub err: HexError,

        /// Returns `true` if decoding succeeded.
        pub fn isOk(): bool {
            return _.ok;
        }

        /// Returns `true` if decoding failed.
        pub fn isErr(): bool {
            return !_.ok;
        }

        /// Unwraps the decoded array or panics on error.
        pub fn unwrap(): [N]u8 {
            if (!_.ok) {
                @panic("called unwrap() on failed DecodeArrayResult");
            }
            return _.bytes;
        }
    };
}

/// Owned heap-allocated decoded byte vector (`Result<Vec<u8>, Error>`).
pub struct DecodeVecResult {
    /// `true` if decoding succeeded.
    pub ok: bool,
    /// Owned decoded bytes when `ok == true`.
    pub data: std.ArrayList(u8),
    /// Allocator owning `data`.
    pub allocator: std.mem.Allocator,
    /// Codec error (`OddLength` or `InvalidChar`) when `ok == false`.
    pub err: HexError,

    /// Releases owned memory if `ok == true`.
    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    /// Returns `true` if decoding succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if decoding failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns a read-only slice of decoded bytes.
    pub fn asSlice(): []const u8 {
        return _.data.items;
    }
}

/// Result of `hexValidate` (`Result<(), Error>`).
pub struct ValidateResult {
    /// `true` if input is a valid even-length mixed-case hex byte sequence.
    pub ok: bool,
    /// Codec error (`OddLength` or `InvalidChar`) when `ok == false`.
    pub err: HexError,

    /// Returns `true` if validation succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if validation failed.
    pub fn isErr(): bool {
        return !_.ok;
    }
}

// ============================================================================
// Character Checking (`hex_check`, `hex_check_with_case`)
// ============================================================================

/// Scalar fallback character checker (`hex_check_fallback_with_case`).
pub fn hexCheckFallbackWithCase(src: []const u8, check_case: CheckCase): bool {
    const tbl = unhexTableForCase(check_case);
    let i: usize = 0;
    while (i < src.len) {
        if (tbl[@as(usize, @intCast(src[i]))] == NIL) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns whether every byte is an ASCII hex digit, accepting either letter case
/// (`faster_hex::hex_check`).
///
/// Accepts `'0'..'9'`, `'a'..'f'`, `'A'..'F'`, empty input, and odd lengths.
pub fn hexCheck(src: []const u8): bool {
    return hexCheckWithCase(src, CheckCase.None);
}

/// Checks ASCII hex digits against an explicit letter-case policy
/// (`faster_hex::hex_check_with_case`).
pub fn hexCheckWithCase(src: []const u8, check_case: CheckCase): bool {
    if (src.len >= 16) {
        return simdCheckWithCase(src, check_case);
    }
    return hexCheckFallbackWithCase(src, check_case);
}

// ============================================================================
// Scalar / Short / Fallback / Diagnostic Decoding Helpers
// ============================================================================

/// Scalar fallback decoder assuming `src` is already validated (`hex_decode_fallback`).
pub fn hexDecodeFallback(src: []const u8, dst: []u8) {
    let i: usize = 0;
    while (i < dst.len) {
        const a = UNHEX4[@as(usize, @intCast(src[i * 2]))];
        const b = UNHEX[@as(usize, @intCast(src[i * 2 + 1]))];
        dst[i] = a | b;
        i += 1;
    }
}

/// Unchecked decoder (clamps to `min(src.len / 2, dst.len)`) (`hex_decode_unchecked`).
pub fn hexDecodeUnchecked(src: []const u8, dst: []u8) {
    const half = src.len / 2;
    const len = if (half < dst.len) half else dst.len;
    if (len >= 8) {
        simdDecodeUncheckedSlice(src[0..(len * 2)], dst[0..len]);
    } else {
        hexDecodeFallback(src[0..(len * 2)], dst[0..len]);
    }
}

/// Short scalar decoder for `< 8` output bytes (`hex_decode_short_scalar`).
///
/// Decodes all pairs into a single `u64` accumulator and commits to `dst` only
/// after every byte passes validation, preserving `dst` completely on error.
pub fn hexDecodeShortScalar(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    const tbl = unhexTableForCase(check_case);
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < dst.len) {
        const hi = tbl[@as(usize, @intCast(src[i * 2]))];
        const lo = tbl[@as(usize, @intCast(src[i * 2 + 1]))];
        if ((hi | lo) == NIL) {
            return false;
        }
        acc = (acc << 8) | @as(u64, @intCast((hi << 4) | lo));
        i += 1;
    }
    // Commit in reverse order so the low byte lands in the final slot.
    let j: usize = dst.len;
    while (j > 0) {
        j -= 1;
        dst[j] = @as(u8, @truncate(acc));
        acc >>= 8;
    }
    return true;
}

/// Internal checked decode assuming `src.len == dst.len * 2` (`decode_checked`).
/// Leaves `dst` completely unchanged if any byte fails validation.
pub fn decodeChecked(src: []const u8, dst: []u8, check_case: CheckCase): bool {
    if (dst.len < 8) {
        return hexDecodeShortScalar(src, dst, check_case);
    }
    return simdDecodeCheckedSlice(src, dst, check_case);
}

/// Cold diagnostic scan locating the exact first invalid byte in `src` (`decode_diagnosed`).
///
/// Skips valid 64-byte SIMD blocks to maintain throughput on late errors.
pub fn decodeDiagnosed(src: []const u8, dst: []u8, check_case: CheckCase): HexError? {
    const tbl = unhexTableForCase(check_case);
    let skipped: usize = 0;
    if (src.len > 64) {
        while (skipped + 64 <= src.len) {
            if (!hexCheckWithCase(src[skipped..(skipped + 64)], check_case)) {
                break;
            }
            skipped += 64;
        }
    }
    let pos: usize = skipped;
    while (pos < src.len) {
        const b = src[pos];
        if (tbl[@as(usize, @intCast(b))] == NIL) {
            return HexError.invalidChar(pos, b);
        }
        pos += 1;
    }
    // Defensive recovery: every byte was valid, complete the decode.
    hexDecodeFallback(src, dst);
    return null;
}

/// Cold diagnostic scan for `hexValidate` (`validate::diagnose_invalid`).
pub fn diagnoseInvalid(src: []const u8): ValidateResult {
    // Check first pair immediately before wider SIMD scans.
    const first_limit = if (src.len < 2) src.len else 2;
    let i: usize = 0;
    while (i < first_limit) {
        const b = src[i];
        if (UNHEX[@as(usize, @intCast(b))] == NIL) {
            return ValidateResult {
                ok: false,
                err: HexError.invalidChar(i, b),
            };
        }
        i += 1;
    }

    // Skip valid 64-byte blocks with SIMD.
    let skipped: usize = 0;
    if (src.len > 64) {
        while (skipped + 64 <= src.len) {
            if (!simdCheckMixed(src[skipped..(skipped + 64)])) {
                break;
            }
            skipped += 64;
        }
    }

    // Four-wide scalar skip before exact byte scan.
    let start: usize = skipped;
    while (start + 4 <= src.len) {
        const mask = UNHEX[@as(usize, @intCast(src[start]))]
            | UNHEX[@as(usize, @intCast(src[start + 1]))]
            | UNHEX[@as(usize, @intCast(src[start + 2]))]
            | UNHEX[@as(usize, @intCast(src[start + 3]))];
        if (mask == NIL) {
            break;
        }
        start += 4;
    }

    let pos: usize = start;
    while (pos < src.len) {
        const b = src[pos];
        if (UNHEX[@as(usize, @intCast(b))] == NIL) {
            return ValidateResult {
                ok: false,
                err: HexError.invalidChar(pos, b),
            };
        }
        pos += 1;
    }

    return ValidateResult {
        ok: true,
        err: HexError.oddLength(),
    };
}

/// Cold diagnostic scan for `hexDecodeAppend` starting at failing block offset `start_offset`
/// (`append::diagnose_append_error`).
pub fn diagnoseAppendError(src: []const u8, dst: []u8, start_offset: usize): HexError? {
    const rest = src[start_offset..];
    const first_limit = if (rest.len < 2) rest.len else 2;
    let i: usize = 0;
    while (i < first_limit) {
        const b = rest[i];
        if (UNHEX[@as(usize, @intCast(b))] == NIL) {
            return HexError.invalidChar(start_offset + i, b);
        }
        i += 1;
    }

    let skipped: usize = 0;
    if (rest.len > 64) {
        while (skipped + 64 <= rest.len) {
            if (!hexCheck(rest[skipped..(skipped + 64)])) {
                break;
            }
            skipped += 64;
        }
    }

    let scan: usize = skipped;
    while (scan + 4 <= rest.len) {
        const mask = UNHEX[@as(usize, @intCast(rest[scan]))]
            | UNHEX[@as(usize, @intCast(rest[scan + 1]))]
            | UNHEX[@as(usize, @intCast(rest[scan + 2]))]
            | UNHEX[@as(usize, @intCast(rest[scan + 3]))];
        if (mask == NIL) {
            break;
        }
        scan += 4;
    }

    let pos: usize = scan;
    while (pos < rest.len) {
        const b = rest[pos];
        if (UNHEX[@as(usize, @intCast(b))] == NIL) {
            return HexError.invalidChar(start_offset + pos, b);
        }
        pos += 1;
    }

    // Defensive recovery: decode remaining bytes.
    hexDecodeFallback(rest, dst[(start_offset / 2)..]);
    return null;
}

// ============================================================================
// Public Decoding & Validation APIs
// ============================================================================

/// Decodes all of `src` into `dst` without allocation, accepting either letter case
/// (`faster_hex::hex_decode`).
///
/// Validation order:
/// 1. `Error::OddLength`
/// 2. `Error::OutputTooSmall { required }`
/// 3. `Error::InvalidChar { index, byte }`
///
/// Every error leaves the entire destination unchanged.
pub fn hexDecode(src: []const u8, dst: []u8): DecodeSliceResult {
    return hexDecodeWithCase(src, dst, CheckCase.None);
}

/// Decodes all of `src` into `dst` using an explicit `CheckCase` policy
/// (`faster_hex::hex_decode_with_case`).
pub fn hexDecodeWithCase(src: []const u8, dst: []u8, check_case: CheckCase): DecodeSliceResult {
    if ((src.len & 1) != 0) {
        return DecodeSliceResult {
            ok: false,
            bytes: dst[0..0],
            err: HexError.oddLength(),
        };
    }
    const req = src.len / 2;
    if (dst.len < req) {
        return DecodeSliceResult {
            ok: false,
            bytes: dst[0..0],
            err: HexError.outputTooSmall(req),
        };
    }
    let out = dst[0..req];
    if (!decodeChecked(src, out, check_case)) {
        if (e := decodeDiagnosed(src, out, check_case)) {
            return DecodeSliceResult {
                ok: false,
                bytes: dst[0..0],
                err: e,
            };
        }
    }
    return DecodeSliceResult {
        ok: true,
        bytes: out,
        err: HexError.oddLength(),
    };
}

/// Decodes exactly `N` bytes into a fixed-size array without allocation, accepting either case
/// (`faster_hex::hex_decode_array`).
///
/// Validation order: `OddLength` -> `LengthMismatch` -> `InvalidChar`.
pub fn hexDecodeArray(comptime N: usize, src: []const u8): DecodeArrayResult(N) {
    return hexDecodeArrayWithCase(N, src, CheckCase.None);
}

/// Decodes exactly `N` bytes into a fixed-size array using an explicit `CheckCase` policy
/// (`faster_hex::hex_decode_array_with_case`).
pub fn hexDecodeArrayWithCase(
    comptime N: usize,
    src: []const u8,
    check_case: CheckCase,
): DecodeArrayResult(N) {
    const Res = DecodeArrayResult(N);
    if ((src.len & 1) != 0) {
        return Res {
            ok: false,
            bytes: std.mem.zeroes([N]u8),
            err: HexError.oddLength(),
        };
    }
    const actual = src.len / 2;
    if (actual != N) {
        return Res {
            ok: false,
            bytes: std.mem.zeroes([N]u8),
            err: HexError.lengthMismatch(N, actual),
        };
    }
    let out: [N]u8 = std.mem.zeroes([N]u8);
    if (N > OWNED_DECODE_THRESHOLD) {
        const st = simdDecodeStreamOwned(src, &out, check_case);
        if (!st.ok) {
            if (e := decodeDiagnosed(src, &out, check_case)) {
                return Res {
                    ok: false,
                    bytes: std.mem.zeroes([N]u8),
                    err: e,
                };
            }
        }
    } else {
        const res = hexDecodeWithCase(src, &out, check_case);
        if (!res.ok) {
            return Res {
                ok: false,
                bytes: std.mem.zeroes([N]u8),
                err: res.err,
            };
        }
    }
    return Res {
        ok: true,
        bytes: out,
        err: HexError.oddLength(),
    };
}

/// Decodes the complete input into a new owned byte vector, accepting either case
/// (`faster_hex::hex_decode_vec`).
pub fn hexDecodeVec(allocator: std.mem.Allocator, src: []const u8): DecodeVecResult {
    return hexDecodeVecWithCase(allocator, src, CheckCase.None);
}

/// Decodes the complete input into a new owned byte vector using an explicit `CheckCase` policy
/// (`faster_hex::hex_decode_vec_with_case`).
pub fn hexDecodeVecWithCase(
    allocator: std.mem.Allocator,
    src: []const u8,
    check_case: CheckCase,
): DecodeVecResult {
    if ((src.len & 1) != 0) {
        return DecodeVecResult {
            ok: false,
            data: .empty,
            allocator: allocator,
            err: HexError.oddLength(),
        };
    }
    const req = src.len / 2;
    let list: std.ArrayList(u8) = .empty;
    list.resize(allocator, req) catch @panic("faster-hex out of memory");

    if (req > OWNED_DECODE_THRESHOLD) {
        const st = simdDecodeStreamOwned(src, list.items, check_case);
        if (!st.ok) {
            if (e := decodeDiagnosed(src, list.items, check_case)) {
                list.deinit(allocator);
                return DecodeVecResult {
                    ok: false,
                    data: .empty,
                    allocator: allocator,
                    err: e,
                };
            }
        }
    } else {
        const res = hexDecodeWithCase(src, list.items, check_case);
        if (!res.ok) {
            list.deinit(allocator);
            return DecodeVecResult {
                ok: false,
                data: .empty,
                allocator: allocator,
                err: res.err,
            };
        }
    }

    return DecodeVecResult {
        ok: true,
        data: list,
        allocator: allocator,
        err: HexError.oddLength(),
    };
}

/// Validates a complete, unprefixed sequence of ASCII hex byte pairs (`faster_hex::hex_validate`).
///
/// Checks `OddLength` first, then reports the first invalid byte as `InvalidChar`.
pub fn hexValidate(src: []const u8): ValidateResult {
    if ((src.len & 1) != 0) {
        return ValidateResult {
            ok: false,
            err: HexError.oddLength(),
        };
    }
    if (simdCheckMixed(src)) {
        return ValidateResult {
            ok: true,
            err: HexError.oddLength(),
        };
    }
    return diagnoseInvalid(src);
}

/// Appends decoded bytes to `dst` and returns just the newly appended suffix
/// (`faster_hex::hex_decode_append`).
///
/// On error, `dst.items.len` and all original elements of `dst` remain unchanged.
pub fn hexDecodeAppend(
    allocator: std.mem.Allocator,
    src: []const u8,
    dst: *std.ArrayList(u8),
): DecodeSliceResult {
    if ((src.len & 1) != 0) {
        return DecodeSliceResult {
            ok: false,
            bytes: dst.items[0..0],
            err: HexError.oddLength(),
        };
    }
    const decoded = src.len / 2;
    const start = dst.items.len;
    dst.ensureUnusedCapacity(allocator, decoded) catch @panic("faster-hex out of memory");

    // Temporarily expose spare capacity as a slice; restore `start` on any error.
    dst.items.len = start + decoded;
    let spare = dst.items[start..(start + decoded)];

    const st = simdDecodeStreamOwned(src, spare, CheckCase.None);
    if (!st.ok) {
        if (e := diagnoseAppendError(src, spare, st.fail_offset)) {
            dst.items.len = start;
            return DecodeSliceResult {
                ok: false,
                bytes: dst.items[0..0],
                err: e,
            };
        }
    }
    return DecodeSliceResult {
        ok: true,
        bytes: dst.items[start..(start + decoded)],
        err: HexError.oddLength(),
    };
}
