// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Pure CP 1:1 port of crates.io/byte-unit@5.2.6 (src/bit/*)

const std = @import("std");
import { isDigit } from "cap:ascii";
import { Decimal } from "./decimal.cp";
import {
    decodeUtf8CharAt,
    trimAsciiWhitespace,
    ceilF64,
    ceilF32,
    isZeroRemainderDecimal,
    formatF64Buf,
    FormatOptions,
} from "./common.cp";
import {
    ExceededBoundsError,
    ValueParseError,
    ParseError,
} from "./errors.cp";
import {
    Unit,
    UnitType,
    readXib,
    MULTIPLES,
    MULTIPLES_BITS,
} from "./unit.cp";
import { ExactUnit, RecoverableUnit } from "./byte.cp";

/// 1 Rb = 10^27 bits (exclusive upper bound for `Bit` in `u128` mode).
pub const RONNABIT: u128 = 1_000_000_000_000_000_000_000_000_000;

/// Result of parsing a `Bit` from a string.
pub const BitParseResult = union(enum) {
    ok: Bit,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }
};

/// Result of parsing an `AdjustedBit` from a string.
pub const AdjustedBitParseResult = union(enum) {
    ok: AdjustedBit,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }
};

/// Result of a checked conversion to `Bit` that may fail with `ExceededBoundsError`.
pub const BitBoundsResult = union(enum) {
    ok: Bit,
    err: ExceededBoundsError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }
};

/// Represent a size in bits (`0 <= value < 10^27`, supporting up to `Yb` / `Yib`).
///
/// Mirrors `byte_unit::Bit` (with `u128` feature enabled).
pub struct Bit {
    pub value: u128,

    // =========================================================================
    // Constant `Bit`s (mirrors `src/bit/constants.rs`)
    // =========================================================================

    /// One bit.
    pub const BIT: Bit = Bit { value: 1 };
    /// One byte = 8 bits.
    pub const BYTE: Bit = Bit { value: 8 };

    /// 1 Kbit = 10^3 bits.
    pub const KILOBIT: Bit = Bit { value: 1_000 };
    /// 1 Mbit = 10^6 bits.
    pub const MEGABIT: Bit = Bit { value: 1_000_000 };
    /// 1 Gbit = 10^9 bits.
    pub const GIGABIT: Bit = Bit { value: 1_000_000_000 };
    /// 1 Tbit = 10^12 bits.
    pub const TERABIT: Bit = Bit { value: 1_000_000_000_000 };
    /// 1 Pbit = 10^15 bits.
    pub const PETABIT: Bit = Bit { value: 1_000_000_000_000_000 };
    /// 1 Ebit = 10^18 bits.
    pub const EXABIT: Bit = Bit { value: 1_000_000_000_000_000_000 };
    /// 1 Zbit = 10^21 bits.
    pub const ZETTABIT: Bit = Bit { value: 1_000_000_000_000_000_000_000 };
    /// 1 Ybit = 10^24 bits.
    pub const YOTTABIT: Bit = Bit { value: 1_000_000_000_000_000_000_000_000 };

    /// 1 Kibit = 2^10 bits.
    pub const KIBIBIT: Bit = Bit { value: 1024 };
    /// 1 Mibit = 2^20 bits.
    pub const MEBIBIT: Bit = Bit { value: 1048576 };
    /// 1 Gibit = 2^30 bits.
    pub const GIBIBIT: Bit = Bit { value: 1073741824 };
    /// 1 Tibit = 2^40 bits.
    pub const TEBIBIT: Bit = Bit { value: 1099511627776 };
    /// 1 Pibit = 2^50 bits.
    pub const PEBIBIT: Bit = Bit { value: 1125899906842624 };
    /// 1 Eibit = 2^60 bits.
    pub const EXBIBIT: Bit = Bit { value: 1152921504606846976 };
    /// 1 Zibit = 2^70 bits.
    pub const ZEBIBIT: Bit = Bit { value: 1180591620717411303424 };
    /// 1 Yibit = 2^80 bits.
    pub const YOBIBIT: Bit = Bit { value: 1208925819614629174706176 };

    /// 1 KB = 8 * 10^3 bits.
    pub const KILOBYTE: Bit = Bit { value: 8_000 };
    /// 1 MB = 8 * 10^6 bits.
    pub const MEGABYTE: Bit = Bit { value: 8_000_000 };
    /// 1 GB = 8 * 10^9 bits.
    pub const GIGABYTE: Bit = Bit { value: 8_000_000_000 };
    /// 1 TB = 8 * 10^12 bits.
    pub const TERABYTE: Bit = Bit { value: 8_000_000_000_000 };
    /// 1 PB = 8 * 10^15 bits.
    pub const PETABYTE: Bit = Bit { value: 8_000_000_000_000_000 };
    /// 1 EB = 8 * 10^18 bits.
    pub const EXABYTE: Bit = Bit { value: 8_000_000_000_000_000_000 };
    /// 1 ZB = 8 * 10^21 bits.
    pub const ZETTABYTE: Bit = Bit { value: 8_000_000_000_000_000_000_000 };
    /// 1 YB = 8 * 10^24 bits.
    pub const YOTTABYTE: Bit = Bit { value: 8_000_000_000_000_000_000_000_000 };

    /// 1 KiB = 2^13 bits.
    pub const KIBIBYTE: Bit = Bit { value: 8192 };
    /// 1 MiB = 2^23 bits.
    pub const MEBIBYTE: Bit = Bit { value: 8388608 };
    /// 1 GiB = 2^33 bits.
    pub const GIBIBYTE: Bit = Bit { value: 8589934592 };
    /// 1 TiB = 2^43 bits.
    pub const TEBIBYTE: Bit = Bit { value: 8796093022208 };
    /// 1 PiB = 2^53 bits.
    pub const PEBIBYTE: Bit = Bit { value: 9007199254740992 };
    /// 1 EiB = 2^63 bits.
    pub const EXBIBYTE: Bit = Bit { value: 9223372036854775808 };
    /// 1 ZiB = 2^73 bits.
    pub const ZEBIBYTE: Bit = Bit { value: 9444732965739290427392 };
    /// 1 YiB = 2^83 bits.
    pub const YOBIBYTE: Bit = Bit { value: 9671406556917033397649408 };

    /// 0 bits.
    pub const MIN: Bit = Bit { value: 0 };
    /// `10^27 - 1` bits (`RONNABIT - 1`).
    pub const MAX: Bit = Bit { value: RONNABIT - 1 };

    // =========================================================================
    // Constructors from primitives (mirrors `src/bit/mod.rs`)
    // =========================================================================

    /// Creates a `Bit` from a `u128`, returning `null` if `size >= RONNABIT`.
    pub static fn fromU128(size: u128): Bit? {
        if (size < RONNABIT) return Bit { value: size };
        return null;
    }

    /// Creates a `Bit` from a `u128` without checking bounds.
    pub static fn fromU128Unchecked(size: u128): Bit {
        return Bit { value: size };
    }

    /// Creates a `Bit` from a `u64` (always succeeds).
    pub static fn fromU64(size: u64): Bit {
        return Bit { value: size as u128 };
    }

    /// Creates a `Bit` from a `u32` (always succeeds).
    pub static fn fromU32(size: u32): Bit {
        return Bit { value: size as u128 };
    }

    /// Creates a `Bit` from a `u16` (always succeeds).
    pub static fn fromU16(size: u16): Bit {
        return Bit { value: size as u128 };
    }

    /// Creates a `Bit` from a `u8` (always succeeds).
    pub static fn fromU8(size: u8): Bit {
        return Bit { value: size as u128 };
    }

    /// Creates a `Bit` from a `usize`.
    pub static fn fromUsize(size: usize): Bit {
        return Bit { value: size as u128 };
    }

    /// Creates a `Bit` from a non-negative finite `f64` (ceiling).
    pub static fn fromF64(size: f64): Bit? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF64(size);
        if (c >= (RONNABIT as f64)) return null;
        return Bit { value: c as u128 };
    }

    /// Creates a `Bit` from a non-negative finite `f32` (ceiling).
    pub static fn fromF32(size: f32): Bit? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF32(size);
        if (c >= (RONNABIT as f32)) return null;
        return Bit { value: c as u128 };
    }

    /// Creates a `Bit` from an `i128`.
    pub static fn fromI128(size: i128): Bit? {
        if (size < 0) return null;
        return Bit.fromU128(size as u128);
    }

    /// Creates a `Bit` from an `i64`.
    pub static fn fromI64(size: i64): Bit? {
        if (size < 0) return null;
        return Bit.fromU64(size as u64);
    }

    /// Creates a `Bit` from an `i32`.
    pub static fn fromI32(size: i32): Bit? {
        if (size < 0) return null;
        return Bit.fromU32(size as u32);
    }

    /// Creates a `Bit` from a `u128` and a `Unit`.
    pub static fn fromU128WithUnit(size: u128, unit: Unit): Bit? {
        const unit_bits = unit.asBitsU128();
        const mul = @mulWithOverflow(size, unit_bits);
        if (mul[1] != 0) return null;
        return Bit.fromU128(mul[0]);
    }

    /// Creates a `Bit` from a `u64` and a `Unit`.
    pub static fn fromU64WithUnit(size: u64, unit: Unit): Bit? {
        return Bit.fromU128WithUnit(size as u128, unit);
    }

    /// Creates a `Bit` from a non-negative `f64` and a `Unit`.
    pub static fn fromF64WithUnit(size: f64, unit: Unit): Bit? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        if (unit == Unit.Bit) return Bit.fromF64(size);
        const unit_f: f64 = unit.asBitsU128() as f64;
        return Bit.fromF64(size * unit_f);
    }

    /// Creates a `Bit` from a non-negative `f32` and a `Unit`.
    pub static fn fromF32WithUnit(size: f32, unit: Unit): Bit? {
        return Bit.fromF64WithUnit(size as f64, unit);
    }

    /// Creates a `Bit` from an `i128` and a `Unit`.
    pub static fn fromI128WithUnit(size: i128, unit: Unit): Bit? {
        if (size < 0) return null;
        return Bit.fromU128WithUnit(size as u128, unit);
    }

    /// Creates a `Bit` from an `i64` and a `Unit`.
    pub static fn fromI64WithUnit(size: i64, unit: Unit): Bit? {
        if (size < 0) return null;
        return Bit.fromU64WithUnit(size as u64, unit);
    }

    // =========================================================================
    // Decimal conversions (mirrors `src/bit/decimal.rs`)
    // =========================================================================

    /// Creates a `Bit` from a `Decimal` (ceiling).
    pub static fn fromDecimal(size: Decimal): Bit? {
        const c = size.toU128Ceil() ?? return null;
        return Bit.fromU128(c);
    }

    /// Creates a `Bit` from a `Decimal` and a `Unit`.
    pub static fn fromDecimalWithUnit(size: Decimal, unit: Unit): Bit? {
        if (unit == Unit.Bit) return Bit.fromDecimal(size);
        const scaled = size.checkedMulU128(unit.asBitsU128()) ?? return null;
        return Bit.fromDecimal(scaled);
    }

    /// Checked `TryFrom<u128>` returning `BitBoundsResult`.
    pub static fn tryFromU128(size: u128): BitBoundsResult {
        if (b := Bit.fromU128(size)) return BitBoundsResult { .ok = b };
        return BitBoundsResult { .err = ExceededBoundsError.init() };
    }

    // =========================================================================
    // String parsing (mirrors `src/bit/parse.rs` — always case-sensitive!)
    // =========================================================================

    /// Parses a bit size string such as `"10"`, `"10b"`, `"123Kib"`, `"10M"`, `"10MB"`, `"10MiB"`.
    ///
    /// Unlike `Byte.parseStr`, `Bit.parseStr` is always case-sensitive (`ignore_case = false`)
    /// and prefers bits (`prefer_byte = false`) when no `B`/`b` suffix is present.
    pub static fn parseStr(s: []const u8): BitParseResult {
        const trimmed = trimAsciiWhitespace(s);
        if (trimmed.len == 0) {
            return BitParseResult { .err = ParseError.fromValue(ValueParseError { .NoValue = {} }) };
        }

        let pos: usize = 0;
        const first = trimmed[pos];
        if (!isDigit(first)) {
            return BitParseResult {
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
                    return BitParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                }
                const sum_ov = @addWithOverflow(m10[0], (c - '0') as u128);
                if (sum_ov[1] != 0) {
                    return BitParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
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
                            return BitParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                        }
                        const m10 = @mulWithOverflow(mantissa, 10 as u128);
                        if (m10[1] != 0) {
                            return BitParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
                        }
                        const sum_ov = @addWithOverflow(m10[0], (fc - '0') as u128);
                        if (sum_ov[1] != 0) {
                            return BitParseResult { .err = ParseError.fromValue(ValueParseError { .NumberTooLong = {} }) };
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
                    return BitParseResult {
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

        const unit = switch (readXib(first_unit, rest_unit, false, false)) {
            .ok => |u| u,
            .err => |ue| return BitParseResult { .err = ParseError.fromUnit(ue) },
        };

        if (b := Bit.fromDecimalWithUnit(dec_val, unit)) {
            return BitParseResult { .ok = b };
        }
        return BitParseResult {
            .err = ParseError.fromValue(ValueParseError { .ExceededBounds = dec_val }),
        };
    }

    pub static fn fromStr(s: []const u8): BitParseResult {
        return Bit.parseStr(s);
    }

    // =========================================================================
    // Accessors & arithmetic
    // =========================================================================

    pub fn asU128(): u128 { return _.value; }

    pub fn asU64(): u64 {
        const max_u64: u128 = std.math.maxInt(u64) as u128;
        if (_.value > max_u64) return std.math.maxInt(u64);
        return _.value as u64;
    }

    pub fn asU64Checked(): u64? {
        const max_u64: u128 = std.math.maxInt(u64) as u128;
        if (_.value > max_u64) return null;
        return _.value as u64;
    }

    pub fn asI128(): i128 { return _.value as i128; }

    pub fn asI64Checked(): i64? {
        const max_i64: u128 = std.math.maxInt(i64) as u128;
        if (_.value > max_i64) return null;
        return _.value as i64;
    }

    pub fn asF64(): f64 { return _.value as f64; }
    pub fn asDecimal(): Decimal { return Decimal.fromU128(_.value); }

    pub fn add(rhs: Bit): Bit? {
        const sum = @addWithOverflow(_.value, rhs.value);
        if (sum[1] != 0) return null;
        return Bit.fromU128(sum[0]);
    }

    pub fn subtract(rhs: Bit): Bit? {
        if (_.value < rhs.value) return null;
        return Bit { value: _.value - rhs.value };
    }

    pub fn multiply(rhs: usize): Bit? {
        const mul = @mulWithOverflow(_.value, rhs as u128);
        if (mul[1] != 0) return null;
        return Bit.fromU128(mul[0]);
    }

    pub fn divide(rhs: usize): Bit? {
        if (rhs == 0) return null;
        return Bit { value: _.value / (rhs as u128) };
    }

    pub fn rem(rhs: Bit): Bit? {
        if (rhs.value == 0) return null;
        return Bit { value: _.value % rhs.value };
    }

    pub fn mul8(): Bit? {
        const mul = @mulWithOverflow(_.value, 8 as u128);
        if (mul[1] != 0) return null;
        return Bit.fromU128(mul[0]);
    }

    pub fn saturatingAdd(rhs: Bit): Bit { return _.add(rhs) ?? Bit.MAX; }
    pub fn saturatingSub(rhs: Bit): Bit { return _.subtract(rhs) ?? Bit.MIN; }
    pub fn cmp(other: Bit): std.math.Order { return std.math.order(_.value, other.value); }
    pub fn eql(other: Bit): bool { return _.value == other.value; }
    pub fn min(other: Bit): Bit { return if (_.value <= other.value) _.* else other; }
    pub fn max(other: Bit): Bit { return if (_.value >= other.value) _.* else other; }

    // =========================================================================
    // Unit discovery (`getExactUnit`, `getRecoverableUnit`, `AdjustedBit`)
    // =========================================================================

    /// Obtains the largest unit that divides this `Bit` value exactly with zero remainder.
    pub fn getExactUnit(allow_in_bytes: bool): ExactUnit {
        const bits_v = _.asU128();
        const table: []const Unit = if (allow_in_bytes) &MULTIPLES else &MULTIPLES_BITS;
        let i: usize = table.len;
        while (i > 0) {
            i -= 1;
            const u = table[i];
            const unit_v = u.asBitsU128();
            if (bits_v >= unit_v && (bits_v % unit_v) == 0) {
                return ExactUnit { value: bits_v / unit_v, unit: u };
            }
        }
        if (allow_in_bytes && bits_v >= 8 && (bits_v % 8) == 0) {
            return ExactUnit { value: bits_v / 8, unit: Unit.B };
        }
        return ExactUnit { value: bits_v, unit: Unit.Bit };
    }

    /// Obtains the largest unit that represents this `Bit` with at most `precision` fractional digits.
    pub fn getRecoverableUnit(allow_in_bytes: bool, precision: u8): RecoverableUnit {
        const bits_v = _.asU128();
        if (bits_v == 0) {
            return RecoverableUnit { value: Decimal.ZERO, unit: Unit.Bit };
        }
        const table: []const Unit = if (allow_in_bytes) &MULTIPLES else &MULTIPLES_BITS;
        let i: usize = table.len;
        while (i > 0) {
            i -= 1;
            const u = table[i];
            const unit_v = u.asBitsU128();
            if (bits_v >= unit_v) {
                if (q := isZeroRemainderDecimal(bits_v, unit_v, precision)) {
                    return RecoverableUnit { value: q, unit: u };
                }
            }
        }
        if (allow_in_bytes && bits_v >= 8) {
            if (q := isZeroRemainderDecimal(bits_v, 8, precision)) {
                return RecoverableUnit { value: q, unit: Unit.B };
            }
        }
        return RecoverableUnit { value: Decimal.fromU128(bits_v), unit: Unit.Bit };
    }

    /// Converts this `Bit` to an `AdjustedBit` expressed in `unit`.
    pub fn getAdjustedUnit(unit: Unit): AdjustedBit {
        const bit_v = _.asU128();
        const val: f64 = switch (unit) {
            .Bit => (bit_v as f64),
            else => (bit_v as f64) / (unit.asBitsU128() as f64),
        };
        return AdjustedBit { value: val, unit: unit };
    }

    /// Finds an appropriate bit-based `Unit` matching `unit_type` and returns an `AdjustedBit`.
    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedBit {
        const bits_v = _.asU128();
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
        while (rev_idx < MULTIPLES_BITS.len) : (rev_idx += step) {
            const u = MULTIPLES_BITS[MULTIPLES_BITS.len - 1 - rev_idx];
            if (bits_v >= u.asBitsU128()) {
                return _.getAdjustedUnit(u);
            }
        }
        return _.getAdjustedUnit(Unit.Bit);
    }

    // =========================================================================
    // Formatting & JSON serde
    // =========================================================================

    pub fn formatBuf(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d}", .{_.value}) catch "";
    }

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

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let buf: [64]u8 = undefined;
        return try allocator.dupe(u8, _.formatBuf(&buf));
    }

    pub fn toStringWithOptions(allocator: std.mem.Allocator, opts: FormatOptions): ![]u8 {
        let buf: [96]u8 = undefined;
        return try allocator.dupe(u8, _.formatWithOptions(&buf, opts));
    }

    pub fn serializeJson(allocator: std.mem.Allocator, human_readable: bool): ![]u8 {
        if (human_readable) {
            let buf: [96]u8 = undefined;
            const s = _.formatWithOptions(&buf, FormatOptions.alternateDefault());
            return try std.fmt.allocPrint(allocator, "\"{s}\"", .{s});
        }
        return try std.fmt.allocPrint(allocator, "{d}", .{_.value});
    }

    pub static fn deserializeJson(allocator: std.mem.Allocator, json_bytes: []const u8): !Bit {
        const trimmed = trimAsciiWhitespace(json_bytes);
        if (trimmed.len >= 2 && trimmed[0] == '"') {
            const parsed = try std.json.parseFromSlice([]const u8, allocator, trimmed, .{});
            defer parsed.deinit();
            return switch (Bit.parseStr(parsed.value)) {
                .ok => |b| b,
                .err => error.InvalidBit,
            };
        }
        const parsed_num = try std.json.parseFromSlice(u128, allocator, trimmed, .{});
        defer parsed_num.deinit();
        return Bit.fromU128(parsed_num.value) ?? error.ExceededBounds;
    }
}

/// Represent a size of bits paired with a `Unit` and floating-point value.
///
/// Mirrors `byte_unit::AdjustedBit` (`src/bit/adjusted/*`).
pub struct AdjustedBit {
    pub value: f64,
    pub unit: Unit,

    pub static fn init(value: f64, unit: Unit): AdjustedBit {
        return AdjustedBit { value: value, unit: unit };
    }

    pub fn getValue(): f64 { return _.value; }
    pub fn getUnit(): Unit { return _.unit; }

    /// Converts back to a `Bit` (saturating to `Bit.MAX` if rounded above range).
    pub fn getBit(): Bit {
        return Bit.fromF64WithUnit(_.value, _.unit) ?? Bit.MAX;
    }

    pub fn getAdjustedUnit(unit: Unit): AdjustedBit {
        return _.getBit().getAdjustedUnit(unit);
    }

    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedBit {
        return _.getBit().getAppropriateUnit(unit_type);
    }

    pub static fn parseStr(s: []const u8): AdjustedBitParseResult {
        return switch (Bit.parseStr(s)) {
            .ok => |b| AdjustedBitParseResult { .ok = b.getAppropriateUnit(UnitType.Both) },
            .err => |e| AdjustedBitParseResult { .err = e },
        };
    }

    pub fn cmp(other: AdjustedBit): std.math.Order {
        return _.getBit().cmp(other.getBit());
    }

    pub fn eql(other: AdjustedBit): bool {
        return _.unit == other.unit && _.value == other.value;
    }

    pub fn formatBuf(buf: []u8): []const u8 {
        return _.formatWithOptions(buf, FormatOptions.default());
    }

    pub fn formatPrecisionBuf(buf: []u8, precision: usize): []const u8 {
        return _.formatWithOptions(buf, FormatOptions.withPrecision(precision));
    }

    pub fn formatWithOptions(buf: []u8, opts: FormatOptions): []const u8 {
        let num_buf: [64]u8 = undefined;
        const num_str = formatF64Buf(&num_buf, _.value, opts.precision);
        if (opts.space_before_unit) {
            return std.fmt.bufPrint(buf, "{s} {s}", .{ num_str, _.unit.asStr() }) catch "";
        }
        return std.fmt.bufPrint(buf, "{s}{s}", .{ num_str, _.unit.asStr() }) catch "";
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let buf: [96]u8 = undefined;
        return try allocator.dupe(u8, _.formatBuf(&buf));
    }

    pub fn toStringPrecision(allocator: std.mem.Allocator, precision: usize): ![]u8 {
        let buf: [96]u8 = undefined;
        return try allocator.dupe(u8, _.formatPrecisionBuf(&buf, precision));
    }

    pub fn serializeJson(allocator: std.mem.Allocator): ![]u8 {
        let buf: [96]u8 = undefined;
        const s = _.formatBuf(&buf);
        return try std.fmt.allocPrint(allocator, "\"{s}\"", .{s});
    }

    pub static fn deserializeJson(allocator: std.mem.Allocator, json_bytes: []const u8): !AdjustedBit {
        const b = try Bit.deserializeJson(allocator, json_bytes);
        return b.getAppropriateUnit(UnitType.Both);
    }
}
