// faster-hex/src/heapless.cp — Fixed-capacity inline hex strings (no heap allocation).
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/heapless_09.rs`.

import { HexError } from "./error.cp";
import { hexEncodeCustom } from "./encode.cp";

/// Inline fixed-capacity ASCII hex string with capacity `N` (`heapless::String<N>`).
///
/// Stores up to `N` ASCII hex bytes without heap allocation.
pub fn FixedHexString(comptime N: usize): type {
    return struct {
        /// Inline fixed-size byte storage.
        pub buf: [N]u8,
        /// Number of valid initialized bytes (`0..=N`).
        pub count: usize,

        /// Creates an empty `FixedHexString(N)`.
        pub static fn empty(): @This() {
            return @This() {
                buf: std.mem.zeroes([N]u8),
                count: 0,
            };
        }

        /// Returns the initialized ASCII hex text as a read-only slice (`as_str`).
        pub fn asStr(*_): []const u8 {
            return _.buf[0.._.count];
        }

        /// Returns the initialized byte length.
        pub fn len(): usize {
            return _.count;
        }

        /// Returns the compile-time fixed capacity `N`.
        pub fn capacity(): usize {
            return N;
        }

        /// Returns `true` if `count == 0`.
        pub fn isEmpty(): bool {
            return _.count == 0;
        }
    };
}

/// Result of fixed-capacity inline hex encoding (`Result<heapless::String<N>, Error>`).
pub fn FixedHexResult(comptime N: usize): type {
    const Str = FixedHexString(N);
    return struct {
        /// `true` if encoding succeeded.
        pub ok: bool,
        /// Inline encoded string when `ok == true`.
        pub value: Str,
        /// Codec error (`Overflow` or `OutputTooSmall`) when `ok == false`.
        pub err: HexError,

        /// Returns `true` if encoding succeeded.
        pub fn isOk(): bool {
            return _.ok;
        }

        /// Returns `true` if encoding failed.
        pub fn isErr(): bool {
            return !_.ok;
        }

        /// Unwraps the `FixedHexString(N)` or panics on error.
        pub fn unwrap(): Str {
            if (!_.ok) {
                @panic("called unwrap() on failed FixedHexResult");
            }
            return _.value;
        }
    };
}

/// Encodes `src` into a `FixedHexString(N)` using `upper_case` (`heapless_09::hex_string_custom_case`).
pub fn heaplessHexStringCustom(
    comptime N: usize,
    src: []const u8,
    upper_case: bool,
): FixedHexResult(N) {
    const Str = FixedHexString(N);
    const Res = FixedHexResult(N);
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) {
        return Res {
            ok: false,
            value: Str.empty(),
            err: HexError.overflow(),
        };
    }
    const req = mul_res[0];
    if (req > N) {
        return Res {
            ok: false,
            value: Str.empty(),
            err: HexError.outputTooSmall(req),
        };
    }
    let s = Str.empty();
    const res = hexEncodeCustom(src, s.buf[0..req], upper_case);
    if (!res.ok) {
        return Res {
            ok: false,
            value: Str.empty(),
            err: res.err,
        };
    }
    s.count = req;
    return Res {
        ok: true,
        value: s,
        err: HexError.oddLength(),
    };
}

/// Encodes `src` as a lowercase hexadecimal string with inline capacity `N`
/// (`faster_hex::heapless_09::hex_string`).
pub fn heaplessHexString(comptime N: usize, src: []const u8): FixedHexResult(N) {
    return heaplessHexStringCustom(N, src, false);
}

/// Encodes `src` as an uppercase hexadecimal string with inline capacity `N`
/// (`faster_hex::heapless_09::hex_string_upper`).
pub fn heaplessHexStringUpper(comptime N: usize, src: []const u8): FixedHexResult(N) {
    return heaplessHexStringCustom(N, src, true);
}

/// Decodes `src` into a `FixedHexString(N)`-sized inline byte buffer without allocation.
pub fn FixedByteVec(comptime N: usize): type {
    return struct {
        /// Inline fixed-size decoded byte storage.
        pub buf: [N]u8,
        /// Number of valid decoded bytes (`0..=N`).
        pub count: usize,

        /// Creates an empty `FixedByteVec(N)`.
        pub static fn empty(): @This() {
            return @This() {
                buf: std.mem.zeroes([N]u8),
                count: 0,
            };
        }

        /// Returns the decoded bytes as a read-only slice.
        pub fn asSlice(*_): []const u8 {
            return _.buf[0.._.count];
        }

        /// Returns the decoded byte count.
        pub fn len(): usize {
            return _.count;
        }

        /// Returns the compile-time fixed capacity `N`.
        pub fn capacity(): usize {
            return N;
        }

        /// Returns `true` if `count == 0`.
        pub fn isEmpty(): bool {
            return _.count == 0;
        }
    };
}

/// Encodes `src` with optional `"0x"` prefix directly into caller-provided stack buffer `dst`
/// without heap allocation (`no_std` formatting helper).
pub fn formatHexToBuf(
    src: []const u8,
    dst: []u8,
    with_prefix: bool,
    upper_case: bool,
): ([]const u8)? {
    const pfx_len: usize = if (with_prefix) 2 else 0;
    const mul_res = @mulWithOverflow(src.len, 2);
    if (mul_res[1] != 0) return null;
    const add_res = @addWithOverflow(mul_res[0], pfx_len);
    if (add_res[1] != 0) return null;
    const total = add_res[0];
    if (dst.len < total) return null;
    if (with_prefix) {
        dst[0] = '0';
        dst[1] = 'x';
    }
    const res = hexEncodeCustom(src, dst[pfx_len..total], upper_case);
    if (!res.ok) return null;
    return dst[0..total];
}

/// Encodes at most `digit_count` leading hex digits with optional `"0x"` prefix directly into
/// caller-provided stack buffer `dst` without heap allocation.
pub fn formatLeadingToBuf(
    src: []const u8,
    digit_count: usize,
    dst: []u8,
    with_prefix: bool,
    upper_case: bool,
): ([]const u8)? {
    const max_digits = src.len * 2;
    const visible = if (digit_count < max_digits) digit_count else max_digits;
    const pfx_len: usize = if (with_prefix) 2 else 0;
    const total = pfx_len + visible;
    if (dst.len < total) return null;
    if (with_prefix) {
        dst[0] = '0';
        dst[1] = 'x';
    }
    const full_bytes = visible / 2;
    if (full_bytes > 0) {
        const res = hexEncodeCustom(src[0..full_bytes], dst[pfx_len..(pfx_len + full_bytes * 2)], upper_case);
        if (!res.ok) return null;
    }
    if ((visible & 1) != 0) {
        const b = src[full_bytes];
        const hi = b >> 4;
        const letter_off: u8 = if (upper_case) 'A' - 10 else 'a' - 10;
        dst[pfx_len + full_bytes * 2] = hi + (if (hi < 10) @as(u8, '0') else letter_off);
    }
    return dst[0..total];
}
