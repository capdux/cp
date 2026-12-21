// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Pure CP 1:1 port of crates.io/byte-unit@5.2.6 (default u64-backed Bit / AdjustedBit mode)

const std = @import("std");
import { Decimal } from "./decimal.cp";
import {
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
} from "./unit.cp";
import {
    ExactUnit,
    RecoverableUnit,
} from "./byte.cp";
import { MULTIPLES_U64 } from "./byte64.cp";
import { Bit } from "./bit.cp";

/// Bit-based units supported in `u64` mode (up to `Eibit`).
pub const MULTIPLES_BITS_U64: [12]Unit = [
    Unit.Kbit, Unit.Kibit,
    Unit.Mbit, Unit.Mibit,
    Unit.Gbit, Unit.Gibit,
    Unit.Tbit, Unit.Tibit,
    Unit.Pbit, Unit.Pibit,
    Unit.Ebit, Unit.Eibit,
];

/// Result of parsing a `Bit64` from a string.
pub const Bit64ParseResult = union(enum) {
    ok: Bit64,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_) { .ok => true, .err => false };
    }
};

/// Result of parsing an `AdjustedBit64` from a string.
pub const AdjustedBit64ParseResult = union(enum) {
    ok: AdjustedBit64,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_) { .ok => true, .err => false };
    }
};

/// Result of a checked conversion to `Bit64`.
pub const Bit64BoundsResult = union(enum) {
    ok: Bit64,
    err: ExceededBoundsError,

    pub fn isOk(): bool {
        return switch (_) { .ok => true, .err => false };
    }
};

/// Compact 64-bit representation of a bit size (`0 <= value <= u64::MAX`, up to `Eb` / `Eib`).
///
/// Mirrors `byte_unit::Bit` when compiled with default features (`not(feature = "u128")`).
pub struct Bit64 {
    pub value: u64,

    // =========================================================================
    // Constant `Bit64`s (up to Exabit / Exbibit)
    // =========================================================================

    /// One bit.
    pub const BIT: Bit64 = Bit64 { value: 1 };
    /// One byte = 8 bits.
    pub const BYTE: Bit64 = Bit64 { value: 8 };

    /// 1 Kbit = 10^3 bits.
    pub const KILOBIT: Bit64 = Bit64 { value: 1_000 };
    /// 1 Mbit = 10^6 bits.
    pub const MEGABIT: Bit64 = Bit64 { value: 1_000_000 };
    /// 1 Gbit = 10^9 bits.
    pub const GIGABIT: Bit64 = Bit64 { value: 1_000_000_000 };
    /// 1 Tbit = 10^12 bits.
    pub const TERABIT: Bit64 = Bit64 { value: 1_000_000_000_000 };
    /// 1 Pbit = 10^15 bits.
    pub const PETABIT: Bit64 = Bit64 { value: 1_000_000_000_000_000 };
    /// 1 Ebit = 10^18 bits.
    pub const EXABIT: Bit64 = Bit64 { value: 1_000_000_000_000_000_000 };

    /// 1 Kibit = 2^10 bits.
    pub const KIBIBIT: Bit64 = Bit64 { value: 1024 };
    /// 1 Mibit = 2^20 bits.
    pub const MEBIBIT: Bit64 = Bit64 { value: 1048576 };
    /// 1 Gibit = 2^30 bits.
    pub const GIBIBIT: Bit64 = Bit64 { value: 1073741824 };
    /// 1 Tibit = 2^40 bits.
    pub const TEBIBIT: Bit64 = Bit64 { value: 1099511627776 };
    /// 1 Pibit = 2^50 bits.
    pub const PEBIBIT: Bit64 = Bit64 { value: 1125899906842624 };
    /// 1 Eibit = 2^60 bits.
    pub const EXBIBIT: Bit64 = Bit64 { value: 1152921504606846976 };

    /// 1 KB = 8 * 10^3 bits.
    pub const KILOBYTE: Bit64 = Bit64 { value: 8_000 };
    /// 1 MB = 8 * 10^6 bits.
    pub const MEGABYTE: Bit64 = Bit64 { value: 8_000_000 };
    /// 1 GB = 8 * 10^9 bits.
    pub const GIGABYTE: Bit64 = Bit64 { value: 8_000_000_000 };
    /// 1 TB = 8 * 10^12 bits.
    pub const TERABYTE: Bit64 = Bit64 { value: 8_000_000_000_000 };
    /// 1 PB = 8 * 10^15 bits.
    pub const PETABYTE: Bit64 = Bit64 { value: 8_000_000_000_000_000 };
    /// 1 EB = 8 * 10^18 bits.
    pub const EXABYTE: Bit64 = Bit64 { value: 8_000_000_000_000_000_000 };

    /// 1 KiB = 2^13 bits.
    pub const KIBIBYTE: Bit64 = Bit64 { value: 8192 };
    /// 1 MiB = 2^23 bits.
    pub const MEBIBYTE: Bit64 = Bit64 { value: 8388608 };
    /// 1 GiB = 2^33 bits.
    pub const GIBIBYTE: Bit64 = Bit64 { value: 8589934592 };
    /// 1 TiB = 2^43 bits.
    pub const TEBIBYTE: Bit64 = Bit64 { value: 8796093022208 };
    /// 1 PiB = 2^53 bits.
    pub const PEBIBYTE: Bit64 = Bit64 { value: 9007199254740992 };
    /// 1 EiB = 2^63 bits.
    pub const EXBIBYTE: Bit64 = Bit64 { value: 9223372036854775808 };

    /// 0 bits.
    pub const MIN: Bit64 = Bit64 { value: 0 };
    /// `2^64 - 1` bits (`u64::MAX`).
    pub const MAX: Bit64 = Bit64 { value: std.math.maxInt(u64) };

    // =========================================================================
    // Constructors
    // =========================================================================

    pub static fn fromU64(size: u64): Bit64 { return Bit64 { value: size }; }
    pub static fn fromU32(size: u32): Bit64 { return Bit64 { value: size as u64 }; }
    pub static fn fromU16(size: u16): Bit64 { return Bit64 { value: size as u64 }; }
    pub static fn fromU8(size: u8): Bit64 { return Bit64 { value: size as u64 }; }
    pub static fn fromUsize(size: usize): Bit64 { return Bit64 { value: size as u64 }; }

    pub static fn fromU128(size: u128): Bit64? {
        const max_u64: u128 = std.math.maxInt(u64) as u128;
        if (size > max_u64) return null;
        return Bit64 { value: size as u64 };
    }

    pub static fn fromBit(b: Bit): Bit64? {
        return Bit64.fromU128(b.asU128());
    }

    pub static fn fromI64(size: i64): Bit64? {
        if (size < 0) return null;
        return Bit64 { value: size as u64 };
    }

    pub static fn fromI128(size: i128): Bit64? {
        if (size < 0) return null;
        return Bit64.fromU128(size as u128);
    }

    pub static fn fromF64(size: f64): Bit64? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF64(size);
        if (c >= 18446744073709551616.0) return null;
        return Bit64 { value: c as u64 };
    }

    pub static fn fromF32(size: f32): Bit64? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF32(size);
        if (c >= 18446744073709551616.0) return null;
        return Bit64 { value: c as u64 };
    }

    pub static fn fromU64WithUnit(size: u64, unit: Unit): Bit64? {
        const b128 = Bit.fromU64WithUnit(size, unit) ?? return null;
        return Bit64.fromBit(b128);
    }

    pub static fn fromU128WithUnit(size: u128, unit: Unit): Bit64? {
        const b128 = Bit.fromU128WithUnit(size, unit) ?? return null;
        return Bit64.fromBit(b128);
    }

    pub static fn fromF64WithUnit(size: f64, unit: Unit): Bit64? {
        const b128 = Bit.fromF64WithUnit(size, unit) ?? return null;
        return Bit64.fromBit(b128);
    }

    pub static fn fromF32WithUnit(size: f32, unit: Unit): Bit64? {
        const b128 = Bit.fromF32WithUnit(size, unit) ?? return null;
        return Bit64.fromBit(b128);
    }

    pub static fn fromI64WithUnit(size: i64, unit: Unit): Bit64? {
        if (size < 0) return null;
        return Bit64.fromU64WithUnit(size as u64, unit);
    }

    pub static fn fromDecimal(size: Decimal): Bit64? {
        const b128 = Bit.fromDecimal(size) ?? return null;
        return Bit64.fromBit(b128);
    }

    pub static fn fromDecimalWithUnit(size: Decimal, unit: Unit): Bit64? {
        const b128 = Bit.fromDecimalWithUnit(size, unit) ?? return null;
        return Bit64.fromBit(b128);
    }

    pub static fn tryFromU128(size: u128): Bit64BoundsResult {
        if (b := Bit64.fromU128(size)) return Bit64BoundsResult { .ok = b };
        return Bit64BoundsResult { .err = ExceededBoundsError.init() };
    }

    pub static fn parseStr(s: []const u8): Bit64ParseResult {
        return switch (Bit.parseStr(s)) {
            .ok => |b128| {
                if (b64 := Bit64.fromBit(b128)) {
                    return Bit64ParseResult { .ok = b64 };
                }
                return Bit64ParseResult {
                    .err = ParseError.fromValue(ValueParseError { .ExceededBounds = Decimal.fromU128(b128.asU128()) }),
                };
            },
            .err => |e| Bit64ParseResult { .err = e },
        };
    }

    pub static fn fromStr(s: []const u8): Bit64ParseResult {
        return Bit64.parseStr(s);
    }

    // =========================================================================
    // Accessors & arithmetic
    // =========================================================================

    pub fn asU64(): u64 { return _.value; }
    pub fn asU128(): u128 { return _.value as u128; }
    pub fn asF64(): f64 { return _.value as f64; }
    pub fn asBit(): Bit { return Bit.fromU64(_.value); }
    pub fn asDecimal(): Decimal { return Decimal.fromU64(_.value); }

    pub fn asI64Checked(): i64? {
        if (_.value > (std.math.maxInt(i64) as u64)) return null;
        return _.value as i64;
    }

    pub fn add(rhs: Bit64): Bit64? {
        const res = @addWithOverflow(_.value, rhs.value);
        if (res[1] != 0) return null;
        return Bit64 { value: res[0] };
    }

    pub fn subtract(rhs: Bit64): Bit64? {
        if (_.value < rhs.value) return null;
        return Bit64 { value: _.value - rhs.value };
    }

    pub fn multiply(rhs: usize): Bit64? {
        const res = @mulWithOverflow(_.value, rhs as u64);
        if (res[1] != 0) return null;
        return Bit64 { value: res[0] };
    }

    pub fn divide(rhs: usize): Bit64? {
        if (rhs == 0) return null;
        return Bit64 { value: _.value / (rhs as u64) };
    }

    pub fn rem(rhs: Bit64): Bit64? {
        if (rhs.value == 0) return null;
        return Bit64 { value: _.value % rhs.value };
    }

    pub fn saturatingAdd(rhs: Bit64): Bit64 { return _.add(rhs) ?? Bit64.MAX; }
    pub fn saturatingSub(rhs: Bit64): Bit64 { return _.subtract(rhs) ?? Bit64.MIN; }
    pub fn cmp(other: Bit64): std.math.Order { return std.math.order(_.value, other.value); }
    pub fn eql(other: Bit64): bool { return _.value == other.value; }
    pub fn min(other: Bit64): Bit64 { return if (_.value <= other.value) _.* else other; }
    pub fn max(other: Bit64): Bit64 { return if (_.value >= other.value) _.* else other; }

    // =========================================================================
    // Unit discovery & formatting
    // =========================================================================

    pub fn getExactUnit(allow_in_bytes: bool): ExactUnit {
        const bits_v: u128 = _.value as u128;
        const table: []const Unit = if (allow_in_bytes) &MULTIPLES_U64 else &MULTIPLES_BITS_U64;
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

    pub fn getRecoverableUnit(allow_in_bytes: bool, precision: u8): RecoverableUnit {
        const bits_v: u128 = _.value as u128;
        if (bits_v == 0) return RecoverableUnit { value: Decimal.ZERO, unit: Unit.Bit };
        const table: []const Unit = if (allow_in_bytes) &MULTIPLES_U64 else &MULTIPLES_BITS_U64;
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

    pub fn getAdjustedUnit(unit: Unit): AdjustedBit64 {
        const bit_v: u128 = _.value as u128;
        const val: f64 = switch (unit) {
            .Bit => (bit_v as f64),
            else => (bit_v as f64) / (unit.asBitsU128() as f64),
        };
        return AdjustedBit64 { value: val, unit: unit };
    }

    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedBit64 {
        const bits_v: u128 = _.value as u128;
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
        while (rev_idx < MULTIPLES_BITS_U64.len) : (rev_idx += step) {
            const u = MULTIPLES_BITS_U64[MULTIPLES_BITS_U64.len - 1 - rev_idx];
            if (bits_v >= u.asBitsU128()) {
                return _.getAdjustedUnit(u);
            }
        }
        return _.getAdjustedUnit(Unit.Bit);
    }

    pub fn formatBuf(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d}", .{_.value}) catch "";
    }

    pub fn formatWithOptions(buf: []u8, opts: FormatOptions): []const u8 {
        if (!opts.alternate) return _.formatBuf(buf);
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
        let buf: [32]u8 = undefined;
        return try unsafe { allocator.dupe(u8, _.formatBuf(&buf)) };
    }

    pub fn serializeJson(allocator: std.mem.Allocator, human_readable: bool): ![]u8 {
        if (human_readable) {
            let buf: [96]u8 = undefined;
            const s = _.formatWithOptions(&buf, FormatOptions.alternateDefault());
            return try std.fmt.allocPrint(allocator, "\"{s}\"", .{s});
        }
        return try std.fmt.allocPrint(allocator, "{d}", .{_.value});
    }

    pub static fn deserializeJson(allocator: std.mem.Allocator, json_bytes: []const u8): !Bit64 {
        const b128 = try Bit.deserializeJson(allocator, json_bytes);
        return Bit64.fromBit(b128) ?? error.ExceededBounds;
    }
}

/// 64-bit `AdjustedBit64` pairing a floating-point value with a `Unit`.
pub struct AdjustedBit64 {
    pub value: f64,
    pub unit: Unit,

    pub static fn init(value: f64, unit: Unit): AdjustedBit64 {
        return AdjustedBit64 { value: value, unit: unit };
    }

    pub fn getValue(): f64 { return _.value; }
    pub fn getUnit(): Unit { return _.unit; }

    pub fn getBit(): Bit64 {
        return Bit64.fromF64WithUnit(_.value, _.unit) ?? Bit64.MAX;
    }

    pub fn getAdjustedUnit(unit: Unit): AdjustedBit64 {
        return _.getBit().getAdjustedUnit(unit);
    }

    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedBit64 {
        return _.getBit().getAppropriateUnit(unit_type);
    }

    pub static fn parseStr(s: []const u8): AdjustedBit64ParseResult {
        return switch (Bit64.parseStr(s)) {
            .ok => |b| AdjustedBit64ParseResult { .ok = b.getAppropriateUnit(UnitType.Both) },
            .err => |e| AdjustedBit64ParseResult { .err = e },
        };
    }

    pub fn cmp(other: AdjustedBit64): std.math.Order {
        return _.getBit().cmp(other.getBit());
    }

    pub fn eql(other: AdjustedBit64): bool {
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
        return try unsafe { allocator.dupe(u8, _.formatBuf(&buf)) };
    }
}
