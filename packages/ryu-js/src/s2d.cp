// Ryū decimal string to IEEE-754 `f64` parser.
// Ported 1:1 from `ryu-js@1.0.4/src/s2d.rs`.

const std = @import("std");
import { ceilLog2Pow5, log2Pow5 } from "./common.cp";
import {
    DOUBLE_EXPONENT_BITS,
    DOUBLE_MANTISSA_BITS,
    DOUBLE_POW5_BITCOUNT,
    DOUBLE_POW5_INV_BITCOUNT,
} from "./d2s.cp";
import { DOUBLE_POW5_INV_SPLIT, DOUBLE_POW5_SPLIT } from "./d2s_full_table.cp";
import { mulShift64, multipleOfPowerOf2, multipleOfPowerOf5 } from "./d2s_intrinsics.cp";
import { ParseError } from "./parse.cp";

const DOUBLE_EXPONENT_BIAS: i32 = 1023;

/// Result of parsing a decimal byte slice into an `f64`.
pub struct ParseF64Result {
    /// `true` if parsing succeeded.
    pub ok: bool,
    /// Parsed `f64` value when `ok == true`.
    pub value: f64,
    /// Failure reason when `ok == false`.
    pub err_kind: ParseError,

    /// Construct a successful result.
    pub static fn success(v: f64): ParseF64Result {
        return ParseF64Result {
            ok: true,
            value: v,
            err_kind: ParseError.MalformedInput,
        };
    }

    /// Construct a failure result.
    pub static fn failure(e: ParseError): ParseF64Result {
        return ParseF64Result {
            ok: false,
            value: 0.0,
            err_kind: e,
        };
    }
}

fn floorLog2U64(value: u64): u32 {
    return @as(u32, 63) -% @as(u32, @intCast(@clz(value)));
}

/// Parse a decimal floating-point byte slice into an IEEE-754 `f64`.
/// Mirrors Rust `ryu_js::s2d::s2d`.
pub fn s2d(buffer: []const u8): ParseF64Result {
    const buf_len = buffer.len;
    if (buf_len == 0) {
        return ParseF64Result.failure(ParseError.InputTooShort);
    }

    let m10digits: i32 = 0;
    let e10digits: i32 = 0;
    let dot_index: usize = buf_len;
    let e_index: usize = buf_len;
    let m10: u64 = 0;
    let e10: i32 = 0;
    let signed_m = false;
    let signed_e = false;

    let i: usize = 0;
    if (buffer[0] == '-') {
        signed_m = true;
        i += 1;
    }

    while (i < buf_len) {
        const c = buffer[i];
        if (c == '.') {
            if (dot_index != buf_len) {
                return ParseF64Result.failure(ParseError.MalformedInput);
            }
            dot_index = i;
            i += 1;
            continue;
        }
        if (c < '0' or c > '9') {
            break;
        }
        if (m10digits >= 17) {
            return ParseF64Result.failure(ParseError.InputTooLong);
        }
        m10 = 10 * m10 + @as(u64, c - '0');
        if (m10 != 0) {
            m10digits += 1;
        }
        i += 1;
    }

    if (i < buf_len and (buffer[i] == 'e' or buffer[i] == 'E')) {
        e_index = i;
        i += 1;
        if (i < buf_len) {
            if (buffer[i] == '-') {
                signed_e = true;
                i += 1;
            } else if (buffer[i] == '+') {
                i += 1;
            }
        }
        while (i < buf_len) {
            const c = buffer[i];
            if (c < '0' or c > '9') {
                return ParseF64Result.failure(ParseError.MalformedInput);
            }
            if (e10digits > 3) {
                return ParseF64Result.failure(ParseError.InputTooLong);
            }
            e10 = 10 * e10 + @as(i32, @intCast(c - '0'));
            if (e10 != 0) {
                e10digits += 1;
            }
            i += 1;
        }
    }

    if (i < buf_len) {
        return ParseF64Result.failure(ParseError.MalformedInput);
    }
    if (signed_e) {
        e10 = -e10;
    }
    if (dot_index < e_index) {
        e10 -= @as(i32, @intCast(e_index - dot_index - 1));
    }
    if (m10 == 0) {
        return ParseF64Result.success(if (signed_m) -0.0 else 0.0);
    }

    const sign_bit: u64 = if (signed_m) @as(u64, 1) << 63 else 0;
    if (m10digits + e10 <= -324) {
        return ParseF64Result.success(@as(f64, @bitCast(sign_bit)));
    }
    if (m10digits + e10 >= 310) {
        const inf_bits: u64 = sign_bit | (@as(u64, 0x7ff) << 52);
        return ParseF64Result.success(@as(f64, @bitCast(inf_bits)));
    }

    let e2: i32 = 0;
    let m2: u64 = 0;
    let trailing_zeros = false;

    if (e10 >= 0) {
        const e2_u = floorLog2U64(m10) +% @as(u32, @bitCast(e10)) +% @as(u32, @bitCast(log2Pow5(e10))) -% (DOUBLE_MANTISSA_BITS + 1);
        e2 = @as(i32, @bitCast(e2_u));
        const j = (e2 -% e10 -% ceilLog2Pow5(e10)) +% DOUBLE_POW5_BITCOUNT;
        std.debug.assert(j >= 0);
        std.debug.assert(e10 < 326);
        m2 = mulShift64(m10, DOUBLE_POW5_SPLIT[@as(usize, @intCast(e10))], @as(u32, @intCast(j)));
        trailing_zeros = (e2 < e10) or ((e2 - e10 < 64) and multipleOfPowerOf2(m10, @as(u32, @intCast(e2 - e10))));
    } else {
        const e2_u = floorLog2U64(m10) +% @as(u32, @bitCast(e10)) -% @as(u32, @bitCast(ceilLog2Pow5(-e10))) -% (DOUBLE_MANTISSA_BITS + 1);
        e2 = @as(i32, @bitCast(e2_u));
        const j = (e2 -% e10 +% ceilLog2Pow5(-e10) -% 1) +% DOUBLE_POW5_INV_BITCOUNT;
        std.debug.assert(-e10 < 342);
        m2 = mulShift64(m10, DOUBLE_POW5_INV_SPLIT[@as(usize, @intCast(-e10))], @as(u32, @intCast(j)));
        trailing_zeros = multipleOfPowerOf5(m10, @as(u32, @intCast(-e10)));
    }

    const raw_e2 = e2 + DOUBLE_EXPONENT_BIAS + @as(i32, @intCast(floorLog2U64(m2)));
    let ieee_e2: u32 = if (raw_e2 > 0) @as(u32, @intCast(raw_e2)) else 0;

    if (ieee_e2 > 0x7fe) {
        const inf_bits: u64 = sign_bit | (@as(u64, 0x7ff) << 52);
        return ParseF64Result.success(@as(f64, @bitCast(inf_bits)));
    }

    const base_e2: i32 = if (ieee_e2 == 0) 1 else @as(i32, @intCast(ieee_e2));
    const shift = base_e2 -% e2 -% DOUBLE_EXPONENT_BIAS -% @as(i32, @intCast(DOUBLE_MANTISSA_BITS));
    std.debug.assert(shift >= 0);

    const sh_m1: u6 = @as(u6, @intCast(shift - 1));
    const sh: u6 = @as(u6, @intCast(shift));
    trailing_zeros = trailing_zeros and ((m2 & ((@as(u64, 1) << sh_m1) - 1)) == 0);
    const last_removed_bit = (m2 >> sh_m1) & 1;
    const round_up = (last_removed_bit != 0) and (!trailing_zeros or (((m2 >> sh) & 1) != 0));

    let ieee_m2: u64 = (m2 >> sh) +% (if (round_up) @as(u64, 1) else @as(u64, 0));
    std.debug.assert(ieee_m2 <= (@as(u64, 1) << 53));
    ieee_m2 = ieee_m2 & ((@as(u64, 1) << 52) - 1);
    if (ieee_m2 == 0 and round_up) {
        ieee_e2 += 1;
    }
    const ieee: u64 = sign_bit | (@as(u64, ieee_e2) << 52) | ieee_m2;
    return ParseF64Result.success(@as(f64, @bitCast(ieee)));
}
