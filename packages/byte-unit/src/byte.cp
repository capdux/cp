// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Pure CP 1:1 port of crates.io/byte-unit@5.2.6 (src/byte/*)

const std = @import("std");
import { isDigit } from "cap:ascii";
import { Decimal, pow10U128 } from "./decimal.cp";
import {
    decodeUtf8CharAt,
    trimAsciiWhitespace,
    ceilF64,
    ceilF32,
    roundFractionalPartF64,
    isZeroRemainderDecimal,
    formatF64Buf,
    FormatOptions,
} from "./common.cp";
import {
    ExceededBoundsError,
    ValueParseError,
    UnitParseError,
    ParseError,
} from "./errors.cp";
import {
    Unit,
    UnitType,
    readXib,
    MULTIPLES,
    MULTIPLES_BYTES,
} from "./unit.cp";

/// 1 RB = 10^27 bytes (exclusive upper bound for `Byte` in `u128` mode).
pub const RONNABYTE: u128 = 1_000_000_000_000_000_000_000_000_000;

/// Exact integer factor + unit returned by `Byte.getExactUnit` and `Bit.getExactUnit`.
pub struct ExactUnit {
    pub value: u128,
    pub unit: Unit,

    pub fn eql(other: ExactUnit): bool {
        return _.value == other.value && _.unit == other.unit;
    }
}

/// Exact recoverable `Decimal` + unit returned by `Byte.getRecoverableUnit` and `Bit.getRecoverableUnit`.
pub struct RecoverableUnit {
    pub value: Decimal,
    pub unit: Unit,

    pub fn eql(other: RecoverableUnit): bool {
        return _.value.eql(other.value) && _.unit == other.unit;
    }
}

/// Result of parsing a `Byte` from a string.
pub const ByteParseResult = union(enum) {
    ok: Byte,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }
};

/// Result of parsing an `AdjustedByte` from a string.
pub const AdjustedByteParseResult = union(enum) {
    ok: AdjustedByte,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }
};

/// Result of a checked conversion to `Byte` that may fail with `ExceededBoundsError`.
pub const ByteBoundsResult = union(enum) {
    ok: Byte,
    err: ExceededBoundsError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }
};

/// Represent a size in bytes (`0 <= value < 10^27`, supporting up to `YB` / `YiB`).
///
/// Mirrors `byte_unit::Byte` (with `u128` feature enabled).
pub struct Byte {
    pub value: u128,

    // =========================================================================
    // Constant `Byte`s (mirrors `src/byte/constants.rs`)
    // =========================================================================

    /// One byte.
    pub const BYTE: Byte = Byte { value: 1 };

    /// 1 KB = 10^3 bytes.
    pub const KILOBYTE: Byte = Byte { value: 1_000 };
    /// 1 MB = 10^6 bytes.
    pub const MEGABYTE: Byte = Byte { value: 1_000_000 };
    /// 1 GB = 10^9 bytes.
    pub const GIGABYTE: Byte = Byte { value: 1_000_000_000 };
    /// 1 TB = 10^12 bytes.
    pub const TERABYTE: Byte = Byte { value: 1_000_000_000_000 };
    /// 1 PB = 10^15 bytes.
    pub const PETABYTE: Byte = Byte { value: 1_000_000_000_000_000 };
    /// 1 EB = 10^18 bytes.
    pub const EXABYTE: Byte = Byte { value: 1_000_000_000_000_000_000 };
    /// 1 ZB = 10^21 bytes.
    pub const ZETTABYTE: Byte = Byte { value: 1_000_000_000_000_000_000_000 };
    /// 1 YB = 10^24 bytes.
    pub const YOTTABYTE: Byte = Byte { value: 1_000_000_000_000_000_000_000_000 };

    /// 1 KiB = 2^10 bytes.
    pub const KIBIBYTE: Byte = Byte { value: 1024 };
    /// 1 MiB = 2^20 bytes.
    pub const MEBIBYTE: Byte = Byte { value: 1048576 };
    /// 1 GiB = 2^30 bytes.
    pub const GIBIBYTE: Byte = Byte { value: 1073741824 };
    /// 1 TiB = 2^40 bytes.
    pub const TEBIBYTE: Byte = Byte { value: 1099511627776 };
    /// 1 PiB = 2^50 bytes.
    pub const PEBIBYTE: Byte = Byte { value: 1125899906842624 };
    /// 1 EiB = 2^60 bytes.
    pub const EXBIBYTE: Byte = Byte { value: 1152921504606846976 };
    /// 1 ZiB = 2^70 bytes.
    pub const ZEBIBYTE: Byte = Byte { value: 1180591620717411303424 };
    /// 1 YiB = 2^80 bytes.
    pub const YOBIBYTE: Byte = Byte { value: 1208925819614629174706176 };

    /// 1 Kbit = 125 bytes.
    pub const KILOBIT: Byte = Byte { value: 1_000 / 8 };
    /// 1 Mbit = 125 * 10^3 bytes.
    pub const MEGABIT: Byte = Byte { value: 1_000_000 / 8 };
    /// 1 Gbit = 125 * 10^6 bytes.
    pub const GIGABIT: Byte = Byte { value: 1_000_000_000 / 8 };
    /// 1 Tbit = 125 * 10^9 bytes.
    pub const TERABIT: Byte = Byte { value: 1_000_000_000_000 / 8 };
    /// 1 Pbit = 125 * 10^12 bytes.
    pub const PETABIT: Byte = Byte { value: 1_000_000_000_000_000 / 8 };
    /// 1 Ebit = 125 * 10^15 bytes.
    pub const EXABIT: Byte = Byte { value: 1_000_000_000_000_000_000 / 8 };
    /// 1 Zbit = 125 * 10^18 bytes.
    pub const ZETTABIT: Byte = Byte { value: 1_000_000_000_000_000_000_000 / 8 };
    /// 1 Ybit = 125 * 10^21 bytes.
    pub const YOTTABIT: Byte = Byte { value: 1_000_000_000_000_000_000_000_000 / 8 };

    /// 1 Kibit = 2^7 bytes.
    pub const KIBIBIT: Byte = Byte { value: 128 };
    /// 1 Mibit = 2^17 bytes.
    pub const MEBIBIT: Byte = Byte { value: 131072 };
    /// 1 Gibit = 2^27 bytes.
    pub const GIBIBIT: Byte = Byte { value: 134217728 };
    /// 1 Tibit = 2^37 bytes.
    pub const TEBIBIT: Byte = Byte { value: 137438953472 };
    /// 1 Pibit = 2^47 bytes.
    pub const PEBIBIT: Byte = Byte { value: 140737488355328 };
    /// 1 Eibit = 2^57 bytes.
    pub const EXBIBIT: Byte = Byte { value: 144115188075855872 };
    /// 1 Zibit = 2^67 bytes.
    pub const ZEBIBIT: Byte = Byte { value: 147573952589676412928 };
    /// 1 Yibit = 2^77 bytes.
    pub const YOBIBIT: Byte = Byte { value: 151115727451828646838272 };

    /// 0 bytes.
    pub const MIN: Byte = Byte { value: 0 };
    /// `10^27 - 1` bytes (`RONNABYTE - 1`).
    pub const MAX: Byte = Byte { value: RONNABYTE - 1 };

    // =========================================================================
    // Constructors from primitives (mirrors `src/byte/mod.rs`)
    // =========================================================================

    /// Creates a `Byte` from a `u128`, returning `null` if `size >= RONNABYTE`.
    pub static fn fromU128(size: u128): Byte? {
        if (size < RONNABYTE) return Byte { value: size };
        return null;
    }

    /// Creates a `Byte` from a `u128` without checking bounds.
    pub static fn fromU128Unchecked(size: u128): Byte {
        return Byte { value: size };
    }

    /// Creates a `Byte` from a `u64` (always succeeds).
    pub static fn fromU64(size: u64): Byte {
        return Byte { value: size as u128 };
    }

    /// Creates a `Byte` from a `u32` (always succeeds).
    pub static fn fromU32(size: u32): Byte {
        return Byte { value: size as u128 };
    }

    /// Creates a `Byte` from a `u16` (always succeeds).
    pub static fn fromU16(size: u16): Byte {
        return Byte { value: size as u128 };
    }

    /// Creates a `Byte` from a `u8` (always succeeds).
    pub static fn fromU8(size: u8): Byte {
        return Byte { value: size as u128 };
    }

    /// Creates a `Byte` from a `usize` (always succeeds on 64-bit).
    pub static fn fromUsize(size: usize): Byte {
        return Byte { value: size as u128 };
    }

    /// Creates a `Byte` from a non-negative finite `f64` (rounding up via ceiling).
    pub static fn fromF64(size: f64): Byte? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF64(size);
        if (c >= (RONNABYTE as f64)) return null;
        return Byte { value: c as u128 };
    }

    /// Creates a `Byte` from a non-negative finite `f32` (rounding up via ceiling).
    pub static fn fromF32(size: f32): Byte? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF32(size);
        if (c >= (RONNABYTE as f32)) return null;
        return Byte { value: c as u128 };
    }

    /// Creates a `Byte` from an `i128`, returning `null` if negative or `>= RONNABYTE`.
    pub static fn fromI128(size: i128): Byte? {
        if (size < 0) return null;
        return Byte.fromU128(size as u128);
    }

    /// Creates a `Byte` from an `i64`, returning `null` if negative.
    pub static fn fromI64(size: i64): Byte? {
        if (size < 0) return null;
        return Byte.fromU64(size as u64);
    }

    /// Creates a `Byte` from an `i32`, returning `null` if negative.
    pub static fn fromI32(size: i32): Byte? {
        if (size < 0) return null;
        return Byte.fromU32(size as u32);
    }

    /// Creates a `Byte` from an `isize`, returning `null` if negative.
    pub static fn fromIsize(size: isize): Byte? {
        if (size < 0) return null;
        return Byte.fromUsize(size as usize);
    }

    /// Creates a `Byte` from a `u128` and a `Unit`, returning `null` on overflow.
    pub static fn fromU128WithUnit(size: u128, unit: Unit): Byte? {
        if (unit == Unit.Bit) {
            const bytes = (size >> 3) + (if ((size & 7) != 0) 1 as u128 else 0 as u128);
            return Byte.fromU128(bytes);
        }
        const unit_bytes = unit.asBytesU128();
        const mul = @mulWithOverflow(size, unit_bytes);
        if (mul[1] != 0) return null;
        return Byte.fromU128(mul[0]);
    }

    /// Creates a `Byte` from a `u64` and a `Unit`, returning `null` on overflow.
    pub static fn fromU64WithUnit(size: u64, unit: Unit): Byte? {
        return Byte.fromU128WithUnit(size as u128, unit);
    }

    /// Creates a `Byte` from a non-negative `f64` and a `Unit`.
    pub static fn fromF64WithUnit(size: f64, unit: Unit): Byte? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        if (unit == Unit.Bit) {
            return Byte.fromF64(size / 8.0);
        }
        if (unit == Unit.B) {
            return Byte.fromF64(size);
        }
        const unit_f: f64 = unit.asBytesU128() as f64;
        return Byte.fromF64(size * unit_f);
    }

    /// Creates a `Byte` from a non-negative `f32` and a `Unit`.
    pub static fn fromF32WithUnit(size: f32, unit: Unit): Byte? {
        return Byte.fromF64WithUnit(size as f64, unit);
    }

    /// Creates a `Byte` from an `i128` and a `Unit`.
    pub static fn fromI128WithUnit(size: i128, unit: Unit): Byte? {
        if (size < 0) return null;
        return Byte.fromU128WithUnit(size as u128, unit);
    }

    /// Creates a `Byte` from an `i64` and a `Unit`.
    pub static fn fromI64WithUnit(size: i64, unit: Unit): Byte? {
        if (size < 0) return null;
        return Byte.fromU64WithUnit(size as u64, unit);
    }

    // =========================================================================
    // Decimal conversions (mirrors `src/byte/decimal.rs`)
    // =========================================================================

    /// Creates a `Byte` from a `Decimal` (ceiling), returning `null` if out of bounds.
    pub static fn fromDecimal(size: Decimal): Byte? {
        const c = size.toU128Ceil() ?? return null;
        return Byte.fromU128(c);
    }

    /// Creates a `Byte` from a `Decimal` and a `Unit`, returning `null` if out of bounds.
    pub static fn fromDecimalWithUnit(size: Decimal, unit: Unit): Byte? {
        if (unit == Unit.Bit) {
            const div = size.checkedDivU128(8, 28) ?? return null;
            return Byte.fromDecimal(div);
        }
        if (unit == Unit.B) {
            return Byte.fromDecimal(size);
        }
        const unit_bytes = unit.asBytesU128();
        const scaled = size.checkedMulU128(unit_bytes) ?? return null;
        return Byte.fromDecimal(scaled);
    }

    /// Checked `TryFrom<u128>` returning `ByteBoundsResult`.
    pub static fn tryFromU128(size: u128): ByteBoundsResult {
        if (b := Byte.fromU128(size)) return ByteBoundsResult { .ok = b };
        return ByteBoundsResult { .err = ExceededBoundsError.init() };
    }

    /// Checked `TryFrom<f64>` returning `ByteBoundsResult`.
    pub static fn tryFromF64(size: f64): ByteBoundsResult {
        if (b := Byte.fromF64(size)) return ByteBoundsResult { .ok = b };
        return ByteBoundsResult { .err = ExceededBoundsError.init() };
    }

    // =========================================================================
    // String parsing (mirrors `src/byte/parse.rs`)
    // =========================================================================

    /// Parses a byte size string such as `"10"`, `"10B"`, `"10M"`, `"50.84 MB"`, `"123KiB"`, `"80b"`, `"80Mb"`.
    ///
    /// When `ignore_case` is `true`, lowercase `'b'` is treated as bytes (`B`) unless explicitly `"bit"`/`"bits"`.
    pub static fn parseStr(s: []const u8, ignore_case: bool): ByteParseResult {
        const trimmed = trimAsciiWhitespace(s);
        if (trimmed.len == 0) {
            return ByteParseResult { .err = ParseError.fromValue(ValueParseError { .NoValue = {} }) };
        }

        let pos: usize = 0;
        const first = trimmed[pos];
        if (!isDigit(first)) {
            return ByteParseResult {
                .err = ParseError.fromValue(ValueParseError { .NotNumber = decodeUtf8CharAt(trimmed, pos) }),
            };
        }

        let mantissa: u128 = (first - '0') as u128;
        let scale: u8 = 0;
        pos += 1;

        while (pos < trimmed.len) {
            const c = trimmed[pos];
            if (isDigit(c)) {
                const m10 = @mulWithOverflow(mantissa, 10 as u128);
                if (m10[1] != 0) {
                    return ByteParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                }
                const sum_ov = @addWithOverflow(m10[0], (c - '0') as u128);
                if (sum_ov[1] != 0) {
                    return ByteParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                }
                mantissa = sum_ov[0];
                pos += 1;
            } else if (c == '.') {
                pos += 1;
                let frac_digits: u8 = 0;
                while (pos < trimmed.len) {
                    const fc = trimmed[pos];
                    if (isDigit(fc)) {
                        if (scale >= 28) {
                            return ByteParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                        }
                        const m10 = @mulWithOverflow(mantissa, 10 as u128);
                        if (m10[1] != 0) {
                            return ByteParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                        }
                        const sum_ov = @addWithOverflow(m10[0], (fc - '0') as u128);
                        if (sum_ov[1] != 0) {
                            return ByteParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                        }
                        mantissa = sum_ov[0];
                        scale += 1;
                        frac_digits += 1;
                        pos += 1;
                    } else {
                        break;
                    }
                }
                if (frac_digits == 0) {
                    const bad_ch: u21 = if (pos < trimmed.len) decodeUtf8CharAt(trimmed, pos) else '.';
                    return ByteParseResult {
                        .err = ParseError.fromValue(ValueParseError { .NotNumber = bad_ch }),
                    };
                }
                while (pos < trimmed.len && trimmed[pos] == ' ') pos += 1;
                break;
            } else if (c == ' ') {
                while (pos < trimmed.len && trimmed[pos] == ' ') pos += 1;
                break;
            } else {
                break;
            }
        }

        const dec_val = Decimal { mantissa: mantissa, scale: scale };

        const first_unit: u8? = if (pos < trimmed.len) trimmed[pos] else null;
        const rest_unit: []const u8 = if (pos + 1 < trimmed.len) trimmed[(pos + 1)..] else "";

        const unit = switch (readXib(first_unit, rest_unit, ignore_case, true)) {
            .ok => |u| u,
            .err => |ue| return ByteParseResult { .err = ParseError.fromUnit(ue) },
        };

        if (b := Byte.fromDecimalWithUnit(dec_val, unit)) {
            return ByteParseResult { .ok = b };
        }
        return ByteParseResult {
            .err = ParseError.fromValue(ValueParseError { .ExceededBounds = dec_val }),
        };
    }

    /// Parses a byte size string with `FromStr` semantics (`ignore_case = false`).
    pub static fn fromStr(s: []const u8): ByteParseResult {
        return Byte.parseStr(s, false);
    }

    // =========================================================================
    // Accessors
    // =========================================================================

    /// Retrieves the byte count as `u128`.
    pub fn asU128(): u128 {
        return _.value;
    }

    /// Retrieves the byte count as `u64` (saturating at `u64::MAX` if larger).
    pub fn asU64(): u64 {
        const max_u64: u128 = std.math.maxInt(u64) as u128;
        if (_.value > max_u64) return std.math.maxInt(u64);
        return _.value as u64;
    }

    /// Retrieves the byte count as `u64`, returning `null` if `value > u64::MAX`.
    pub fn asU64Checked(): u64? {
        const max_u64: u128 = std.math.maxInt(u64) as u128;
        if (_.value > max_u64) return null;
        return _.value as u64;
    }

    /// Retrieves the byte count as `i128`.
    pub fn asI128(): i128 {
        return _.value as i128;
    }

    /// Retrieves the byte count as `i64`, returning `null` if `value > i64::MAX`.
    pub fn asI64Checked(): i64? {
        const max_i64: u128 = std.math.maxInt(i64) as u128;
        if (_.value > max_i64) return null;
        return _.value as i64;
    }

    /// Retrieves the byte count as `f64`.
    pub fn asF64(): f64 {
        return _.value as f64;
    }

    /// Retrieves the byte count as `Decimal`.
    pub fn asDecimal(): Decimal {
        return Decimal.fromU128(_.value);
    }

    // =========================================================================
    // Arithmetic & comparison
    // =========================================================================

    /// Checked addition, returning `null` if the sum exceeds `Byte.MAX`.
    pub fn add(rhs: Byte): Byte? {
        const sum = @addWithOverflow(_.value, rhs.value);
        if (sum[1] != 0) return null;
        return Byte.fromU128(sum[0]);
    }

    /// Checked subtraction, returning `null` on underflow.
    pub fn subtract(rhs: Byte): Byte? {
        if (_.value < rhs.value) return null;
        return Byte { value: _.value - rhs.value };
    }

    /// Checked multiplication by `usize`, returning `null` if the product exceeds `Byte.MAX`.
    pub fn multiply(rhs: usize): Byte? {
        const mul = @mulWithOverflow(_.value, rhs as u128);
        if (mul[1] != 0) return null;
        return Byte.fromU128(mul[0]);
    }

    /// Checked division by `usize`, returning `null` if `rhs == 0`.
    pub fn divide(rhs: usize): Byte? {
        if (rhs == 0) return null;
        return Byte { value: _.value / (rhs as u128) };
    }

    /// Remainder modulo `rhs`, returning `null` if `rhs == 0`.
    pub fn rem(rhs: Byte): Byte? {
        if (rhs.value == 0) return null;
        return Byte { value: _.value % rhs.value };
    }

    /// Divides by 8 (used for bit-unit constants).
    pub fn div8(): Byte {
        return Byte { value: _.value / 8 };
    }

    /// Saturating addition clamped to `Byte.MAX`.
    pub fn saturatingAdd(rhs: Byte): Byte {
        return _.add(rhs) ?? Byte.MAX;
    }

    /// Saturating subtraction clamped to `Byte.MIN`.
    pub fn saturatingSub(rhs: Byte): Byte {
        return _.subtract(rhs) ?? Byte.MIN;
    }

    /// Compares two `Byte` values.
    pub fn cmp(other: Byte): std.math.Order {
        return std.math.order(_.value, other.value);
    }

    /// Returns `true` if two `Byte` values are equal.
    pub fn eql(other: Byte): bool {
        return _.value == other.value;
    }

    /// Returns the smaller of two `Byte` values.
    pub fn min(other: Byte): Byte {
        return if (_.value <= other.value) _.* else other;
    }

    /// Returns the larger of two `Byte` values.
    pub fn max(other: Byte): Byte {
        return if (_.value >= other.value) _.* else other;
    }

    // =========================================================================
    // Unit discovery (`getExactUnit`, `getRecoverableUnit`, `AdjustedByte`)
    // =========================================================================

    /// Obtains the largest unit that divides this `Byte` value exactly with zero remainder.
    pub fn getExactUnit(allow_in_bits: bool): ExactUnit {
        const bytes_v = _.asU128();
        const table: []const Unit = if (allow_in_bits) &MULTIPLES else &MULTIPLES_BYTES;
        let i: usize = table.len;
        while (i > 0) {
            i -= 1;
            const u = table[i];
            const unit_v = u.asBytesU128();
            if (bytes_v >= unit_v && (bytes_v % unit_v) == 0) {
                return ExactUnit { value: bytes_v / unit_v, unit: u };
            }
        }
        return ExactUnit { value: bytes_v, unit: Unit.B };
    }

    /// Obtains the largest unit that represents this `Byte` with at most `precision` fractional
    /// digits such that multiplying back recovers the exact byte count.
    pub fn getRecoverableUnit(allow_in_bits: bool, precision: u8): RecoverableUnit {
        const bytes_v = _.asU128();
        if (bytes_v == 0) {
            return RecoverableUnit { value: Decimal.ZERO, unit: Unit.B };
        }
        const table: []const Unit = if (allow_in_bits) &MULTIPLES else &MULTIPLES_BYTES;
        let i: usize = table.len;
        while (i > 0) {
            i -= 1;
            const u = table[i];
            const unit_v = u.asBytesU128();
            if (bytes_v >= unit_v) {
                if (q := isZeroRemainderDecimal(bytes_v, unit_v, precision)) {
                    return RecoverableUnit { value: q, unit: u };
                }
            }
        }
        return RecoverableUnit { value: Decimal.fromU128(bytes_v), unit: Unit.B };
    }

    /// Converts this `Byte` to an `AdjustedByte` expressed in `unit`.
    pub fn getAdjustedUnit(unit: Unit): AdjustedByte {
        const byte_v = _.asU128();
        const val: f64 = switch (unit) {
            .Bit => ((byte_v << 3) as f64),
            .B => (byte_v as f64),
            else => (byte_v as f64) / (unit.asBytesU128() as f64),
        };
        return AdjustedByte { value: val, unit: unit };
    }

    /// Finds an appropriate `Unit` matching `unit_type` and returns an `AdjustedByte`.
    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedByte {
        const bytes_v = _.asU128();
        const start_skip: usize = switch (unit_type) {
            .Binary => 0,
            .Decimal => 1,
            .Both => 0,
        };
        const step: usize = switch (unit_type) {
            .Binary => 2,
            .Decimal => 2,
            .Both => 1,
        };

        let rev_idx: usize = start_skip;
        while (rev_idx < MULTIPLES_BYTES.len) : (rev_idx += step) {
            const u = MULTIPLES_BYTES[MULTIPLES_BYTES.len - 1 - rev_idx];
            if (bytes_v >= u.asBytesU128()) {
                return _.getAdjustedUnit(u);
            }
        }
        return _.getAdjustedUnit(Unit.B);
    }

    // =========================================================================
    // Formatting (mirrors `src/byte/built_in_traits.rs` Display)
    // =========================================================================

    /// Formats the byte count as a plain integer string (mirrors `format!("{}", byte)`).
    pub fn formatBuf(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d}", .{_.value}) catch "";
    }

    /// Formats using `FormatOptions` (mirrors Rust `{byte}`, `{byte:#}`, `{byte:#.0}`, `{byte:#.2}`).
    pub fn formatWithOptions(buf: []u8, opts: FormatOptions): []const u8 {
        if (!opts.alternate) {
            return _.formatBuf(buf);
        }
        const prec: u8 = if (p := opts.precision) (if (p > 28) 28 else (p as u8)) else 28;
        const rec = _.getRecoverableUnit(false, prec);
        let num_buf: [64]u8 = undefined;
        const num_str = rec.value.formatBuf(&num_buf);
        if (opts.space_before_unit) {
            return std.fmt.bufPrint(buf, "{s} {s}", .{ num_str, rec.unit.asStr() }) catch "";
        }
        return std.fmt.bufPrint(buf, "{s}{s}", .{ num_str, rec.unit.asStr() }) catch "";
    }

    /// Allocates and returns the default string representation (`format!("{}", byte)`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let buf: [64]u8 = undefined;
        return try allocator.dupe(u8, _.formatBuf(&buf));
    }

    /// Allocates and returns the formatted string with `FormatOptions`.
    pub fn toStringWithOptions(allocator: std.mem.Allocator, opts: FormatOptions): ![]u8 {
        let buf: [96]u8 = undefined;
        return try allocator.dupe(u8, _.formatWithOptions(&buf, opts));
    }

    // =========================================================================
    // Serde JSON helpers (mirrors `src/byte/serde_traits.rs`)
    // =========================================================================

    /// Serializes as a JSON number (or human-readable string when `human_readable` is true).
    pub fn serializeJson(allocator: std.mem.Allocator, human_readable: bool): ![]u8 {
        if (human_readable) {
            let buf: [96]u8 = undefined;
            const s = _.formatWithOptions(&buf, FormatOptions.alternateDefault());
            return try std.fmt.allocPrint(allocator, "\"{s}\"", .{s});
        }
        return try std.fmt.allocPrint(allocator, "{d}", .{_.value});
    }

    /// Deserializes a `Byte` from a JSON integer or human-readable byte string (e.g. `1024` or `"1 KiB"`).
    pub static fn deserializeJson(allocator: std.mem.Allocator, json_bytes: []const u8): !Byte {
        const trimmed = trimAsciiWhitespace(json_bytes);
        if (trimmed.len >= 2 && trimmed[0] == '"') {
            const parsed = try std.json.parseFromSlice([]const u8, allocator, trimmed, .{});
            defer parsed.deinit();
            return switch (Byte.parseStr(parsed.value, true)) {
                .ok => |b| b,
                .err => error.InvalidByte,
            };
        }
        const parsed_num = try std.json.parseFromSlice(u128, allocator, trimmed, .{});
        defer parsed_num.deinit();
        return Byte.fromU128(parsed_num.value) ?? error.ExceededBounds;
    }
}

/// Represent a size of bytes paired with a `Unit` and floating-point value.
///
/// Mirrors `byte_unit::AdjustedByte` (`src/byte/adjusted/*`).
pub struct AdjustedByte {
    pub value: f64,
    pub unit: Unit,

    pub static fn init(value: f64, unit: Unit): AdjustedByte {
        return AdjustedByte { value: value, unit: unit };
    }

    /// Returns the floating-point numeric value.
    pub fn getValue(): f64 {
        return _.value;
    }

    /// Returns the associated `Unit`.
    pub fn getUnit(): Unit {
        return _.unit;
    }

    /// Converts back to a `Byte` (saturating to `Byte.MAX` if rounded above range).
    pub fn getByte(): Byte {
        return Byte.fromF64WithUnit(_.value, _.unit) ?? Byte.MAX;
    }

    /// Re-expresses this `AdjustedByte` in a different `Unit`.
    pub fn getAdjustedUnit(unit: Unit): AdjustedByte {
        return _.getByte().getAdjustedUnit(unit);
    }

    /// Re-expresses this `AdjustedByte` using an appropriate unit for `unit_type`.
    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedByte {
        return _.getByte().getAppropriateUnit(unit_type);
    }

    /// Parses a string into an `AdjustedByte` using `Byte.parseStr` and `UnitType.Both`.
    pub static fn parseStr(s: []const u8, ignore_case: bool): AdjustedByteParseResult {
        return switch (Byte.parseStr(s, ignore_case)) {
            .ok => |b| AdjustedByteParseResult { .ok = b.getAppropriateUnit(UnitType.Both) },
            .err => |e| AdjustedByteParseResult { .err = e },
        };
    }

    /// Compares two `AdjustedByte` values by their underlying byte magnitude.
    pub fn cmp(other: AdjustedByte): std.math.Order {
        return _.getByte().cmp(other.getByte());
    }

    /// Returns `true` if `value` and `unit` match exactly.
    pub fn eql(other: AdjustedByte): bool {
        return _.unit == other.unit && _.value == other.value;
    }

    /// Formats into `buf` with default precision (e.g. `"125.952 KB"`).
    pub fn formatBuf(buf: []u8): []const u8 {
        return _.formatWithOptions(buf, FormatOptions.default());
    }

    /// Formats into `buf` with `precision` decimal places (e.g. `"125.95 KB"`).
    pub fn formatPrecisionBuf(buf: []u8, precision: usize): []const u8 {
        return _.formatWithOptions(buf, FormatOptions.withPrecision(precision));
    }

    /// Formats into `buf` using `FormatOptions`.
    pub fn formatWithOptions(buf: []u8, opts: FormatOptions): []const u8 {
        let num_buf: [64]u8 = undefined;
        const num_str = formatF64Buf(&num_buf, _.value, opts.precision);
        if (opts.space_before_unit) {
            return std.fmt.bufPrint(buf, "{s} {s}", .{ num_str, _.unit.asStr() }) catch "";
        }
        return std.fmt.bufPrint(buf, "{s}{s}", .{ num_str, _.unit.asStr() }) catch "";
    }

    /// Allocates and returns the default formatted string (e.g. `"125.952 KB"`).
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let buf: [96]u8 = undefined;
        return try allocator.dupe(u8, _.formatBuf(&buf));
    }

    /// Allocates and returns the formatted string with fixed `precision` decimal places.
    pub fn toStringPrecision(allocator: std.mem.Allocator, precision: usize): ![]u8 {
        let buf: [96]u8 = undefined;
        return try allocator.dupe(u8, _.formatPrecisionBuf(&buf, precision));
    }

    /// Serializes this `AdjustedByte` as a JSON string (e.g. `"125.952 KB"`).
    pub fn serializeJson(allocator: std.mem.Allocator): ![]u8 {
        let buf: [96]u8 = undefined;
        const s = _.formatBuf(&buf);
        return try std.fmt.allocPrint(allocator, "\"{s}\"", .{s});
    }

    /// Deserializes a JSON string or number into an `AdjustedByte`.
    pub static fn deserializeJson(allocator: std.mem.Allocator, json_bytes: []const u8): !AdjustedByte {
        const b = try Byte.deserializeJson(allocator, json_bytes);
        return b.getAppropriateUnit(UnitType.Both);
    }
}
