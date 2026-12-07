// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Pure CP 1:1 port of crates.io/byte-unit@5.2.6 (src/common.rs)

const std = @import("std");
import { Decimal, pow10U128 } from "./decimal.cp";

/// Decodes a UTF-8 scalar value from `bytes` starting at `pos`, returning `'?'` on invalid UTF-8.
pub fn decodeUtf8CharAt(bytes: []const u8, pos: usize): u21 {
    if (pos >= bytes.len) return 0;
    const b0 = bytes[pos];
    if (b0 < 0x80) return b0 as u21;
    const seq_len = std.unicode.utf8ByteSequenceLength(b0) catch return '?';
    if (pos + seq_len > bytes.len) return '?';
    return std.unicode.utf8Decode(bytes[pos .. pos + seq_len]) catch '?';
}

/// Trims leading and trailing ASCII whitespace matching Rust `str::trim` for byte-unit inputs.
pub fn trimAsciiWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end) {
        const c = s[start];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C) {
            start += 1;
        } else {
            break;
        }
    }
    while (end > start) {
        const c = s[end - 1];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C) {
            end -= 1;
        } else {
            break;
        }
    }
    return s[start..end];
}

/// Ceiling of a non-negative `f64` value.
pub fn ceilF64(v: f64): f64 {
    return @ceil(v);
}

/// Ceiling of a non-negative `f32` value.
pub fn ceilF32(v: f32): f32 {
    return @ceil(v);
}

/// Rounds the fractional part of `value` to `precision` decimal places (clamped to 16).
pub fn roundFractionalPartF64(value: f64, precision: usize): f64 {
    let p = precision;
    if (p > 16) {
        p = 16;
    } else if (p == 0) {
        return @round(value);
    }
    const scale = std.math.pow(f64, 10.0, p as f64);
    return @round(value * scale) / scale;
}

/// Checks if `a / b` rounded to `precision` decimal places multiplies back to `a` with zero remainder.
///
/// Mirrors `crate::common::is_zero_remainder_decimal`.
pub fn isZeroRemainderDecimal(a: u128, b: u128, precision: u8): Decimal? {
    if (b == 0) return null;
    const p: u8 = if (precision > 28) 28 else precision;
    const dec_a = Decimal.fromU128(a);
    const quotient = dec_a.checkedDivU128(b, p) ?? return null;
    const rounded = quotient.roundDp(p).normalize();
    const reconstructed = rounded.checkedMulU128(b) ?? return null;
    if (reconstructed.scale == 0 && reconstructed.mantissa == a) {
        return rounded;
    }
    return null;
}

/// Formats a non-negative `f64` value without unnecessary trailing fractional zeros
/// (e.g., `125.952`, `1.5`, `10`, `0`), or with exact `precision` decimal places when provided.
pub fn formatF64Buf(buf: []u8, value: f64, precision: usize?): []const u8 {
    if (p := precision) {
        const rounded = roundFractionalPartF64(value, p);
        if (p == 0) {
            return std.fmt.bufPrint(buf, "{d:.0}", .{rounded}) catch "";
        }
        return formatF64Fixed(buf, rounded, p);
    }

    // Default precision: clean representation without trailing zeros (like Rust Display for f64)
    let tmp: [64]u8 = undefined;
    const raw = std.fmt.bufPrint(&tmp, "{d:.10}", .{value}) catch return "";
    let end: usize = raw.len;
    if (std.mem.indexOfScalar(u8, raw, '.') != null) {
        while (end > 0 && raw[end - 1] == '0') {
            end -= 1;
        }
        if (end > 0 && raw[end - 1] == '.') {
            end -= 1;
        }
    }
    if (end > buf.len) return "";
    @memcpy(buf[0..end], raw[0..end]);
    return buf[0..end];
}

fn formatF64Fixed(buf: []u8, value: f64, precision: usize): []const u8 {
    const p: usize = if (precision > 16) 16 else precision;
    const scale_u128 = pow10U128(p as u8) ?? return "";
    const scale_f: f64 = scale_u128 as f64;
    const scaled: u128 = @round(value * scale_f) as u128;
    const whole = scaled / scale_u128;
    const frac = scaled % scale_u128;

    let frac_buf: [20]u8 = undefined;
    let idx: usize = p;
    let rem = frac;
    while (idx > 0) {
        idx -= 1;
        frac_buf[idx] = ('0' as u8) + ((rem % 10) as u8);
        rem /= 10;
    }
    return std.fmt.bufPrint(buf, "{d}.{s}", .{ whole, frac_buf[0..p] }) catch "";
}

/// Formatting options mirroring Rust `fmt::Formatter` flags (`#`, `.precision`, width).
pub struct FormatOptions {
    /// Alternate form (`#` in Rust `{:#}`): selects automatic unit / short suffix.
    pub alternate: bool,
    /// Optional decimal precision (`.2` in Rust `{:.2}`).
    pub precision: usize?,
    /// Whether to include a space between the numeric value and the unit (default `true`).
    pub space_before_unit: bool,

    pub static fn default(): FormatOptions {
        return FormatOptions {
            alternate: false,
            precision: null,
            space_before_unit: true,
        };
    }

    pub static fn withPrecision(precision: usize): FormatOptions {
        return FormatOptions {
            alternate: false,
            precision: precision,
            space_before_unit: true,
        };
    }

    pub static fn alternateDefault(): FormatOptions {
        return FormatOptions {
            alternate: true,
            precision: null,
            space_before_unit: true,
        };
    }

    pub static fn alternateWithPrecision(precision: usize): FormatOptions {
        return FormatOptions {
            alternate: true,
            precision: precision,
            space_before_unit: true,
        };
    }
}
