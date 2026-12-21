// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Pure CP 1:1 port of crates.io/byte-unit@5.2.6 (default u64-backed Byte / AdjustedByte mode)

const std = @import("std");
import { Decimal } from "./decimal.cp";
import {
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
} from "./unit.cp";
import {
    Byte,
    ExactUnit,
    RecoverableUnit,
} from "./byte.cp";

/// Units supported in `u64` mode (all bit/byte multiples up to `EiB`).
pub const MULTIPLES_U64: [24]Unit = [
    Unit.Kbit, Unit.Kibit, Unit.KB, Unit.KiB,
    Unit.Mbit, Unit.Mibit, Unit.MB, Unit.MiB,
    Unit.Gbit, Unit.Gibit, Unit.GB, Unit.GiB,
    Unit.Tbit, Unit.Tibit, Unit.TB, Unit.TiB,
    Unit.Pbit, Unit.Pibit, Unit.PB, Unit.PiB,
    Unit.Ebit, Unit.Eibit, Unit.EB, Unit.EiB,
];

/// Byte-based units supported in `u64` mode (up to `EiB`).
pub const MULTIPLES_BYTES_U64: [12]Unit = [
    Unit.KB, Unit.KiB,
    Unit.MB, Unit.MiB,
    Unit.GB, Unit.GiB,
    Unit.TB, Unit.TiB,
    Unit.PB, Unit.PiB,
    Unit.EB, Unit.EiB,
];

/// Result of parsing a `Byte64` from a string.
pub const Byte64ParseResult = union(enum) {
    ok: Byte64,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_) { .ok => true, .err => false };
    }
};

/// Result of parsing an `AdjustedByte64` from a string.
pub const AdjustedByte64ParseResult = union(enum) {
    ok: AdjustedByte64,
    err: ParseError,

    pub fn isOk(): bool {
        return switch (_) { .ok => true, .err => false };
    }
};

/// Result of a checked conversion to `Byte64`.
pub const Byte64BoundsResult = union(enum) {
    ok: Byte64,
    err: ExceededBoundsError,

    pub fn isOk(): bool {
        return switch (_) { .ok => true, .err => false };
    }
};

/// Compact 64-bit representation of a byte size (`0 <= value <= u64::MAX`, up to `EB` / `EiB`).
///
/// Mirrors `byte_unit::Byte` when compiled with default features (`not(feature = "u128")`).
pub struct Byte64 {
    pub value: u64,

    // =========================================================================
    // Constant `Byte64`s (up to Exabyte / Exbibyte)
    // =========================================================================

    /// One byte.
    pub const BYTE: Byte64 = Byte64 { value: 1 };

    /// 1 KB = 10^3 bytes.
    pub const KILOBYTE: Byte64 = Byte64 { value: 1_000 };
    /// 1 MB = 10^6 bytes.
    pub const MEGABYTE: Byte64 = Byte64 { value: 1_000_000 };
    /// 1 GB = 10^9 bytes.
    pub const GIGABYTE: Byte64 = Byte64 { value: 1_000_000_000 };
    /// 1 TB = 10^12 bytes.
    pub const TERABYTE: Byte64 = Byte64 { value: 1_000_000_000_000 };
    /// 1 PB = 10^15 bytes.
    pub const PETABYTE: Byte64 = Byte64 { value: 1_000_000_000_000_000 };
    /// 1 EB = 10^18 bytes.
    pub const EXABYTE: Byte64 = Byte64 { value: 1_000_000_000_000_000_000 };

    /// 1 KiB = 2^10 bytes.
    pub const KIBIBYTE: Byte64 = Byte64 { value: 1024 };
    /// 1 MiB = 2^20 bytes.
    pub const MEBIBYTE: Byte64 = Byte64 { value: 1048576 };
    /// 1 GiB = 2^30 bytes.
    pub const GIBIBYTE: Byte64 = Byte64 { value: 1073741824 };
    /// 1 TiB = 2^40 bytes.
    pub const TEBIBYTE: Byte64 = Byte64 { value: 1099511627776 };
    /// 1 PiB = 2^50 bytes.
    pub const PEBIBYTE: Byte64 = Byte64 { value: 1125899906842624 };
    /// 1 EiB = 2^60 bytes.
    pub const EXBIBYTE: Byte64 = Byte64 { value: 1152921504606846976 };

    /// 1 Kbit = 125 bytes.
    pub const KILOBIT: Byte64 = Byte64 { value: 1_000 / 8 };
    /// 1 Mbit = 125 * 10^3 bytes.
    pub const MEGABIT: Byte64 = Byte64 { value: 1_000_000 / 8 };
    /// 1 Gbit = 125 * 10^6 bytes.
    pub const GIGABIT: Byte64 = Byte64 { value: 1_000_000_000 / 8 };
    /// 1 Tbit = 125 * 10^9 bytes.
    pub const TERABIT: Byte64 = Byte64 { value: 1_000_000_000_000 / 8 };
    /// 1 Pbit = 125 * 10^12 bytes.
    pub const PETABIT: Byte64 = Byte64 { value: 1_000_000_000_000_000 / 8 };
    /// 1 Ebit = 125 * 10^15 bytes.
    pub const EXABIT: Byte64 = Byte64 { value: 1_000_000_000_000_000_000 / 8 };

    /// 1 Kibit = 2^7 bytes.
    pub const KIBIBIT: Byte64 = Byte64 { value: 128 };
    /// 1 Mibit = 2^17 bytes.
    pub const MEBIBIT: Byte64 = Byte64 { value: 131072 };
    /// 1 Gibit = 2^27 bytes.
    pub const GIBIBIT: Byte64 = Byte64 { value: 134217728 };
    /// 1 Tibit = 2^37 bytes.
    pub const TEBIBIT: Byte64 = Byte64 { value: 137438953472 };
    /// 1 Pibit = 2^47 bytes.
    pub const PEBIBIT: Byte64 = Byte64 { value: 140737488355328 };
    /// 1 Eibit = 2^57 bytes.
    pub const EXBIBIT: Byte64 = Byte64 { value: 144115188075855872 };

    /// 0 bytes.
    pub const MIN: Byte64 = Byte64 { value: 0 };
    /// `2^64 - 1` bytes (`u64::MAX`).
    pub const MAX: Byte64 = Byte64 { value: std.math.maxInt(u64) };

    // =========================================================================
    // Constructors
    // =========================================================================

    pub static fn fromU64(size: u64): Byte64 {
        return Byte64 { value: size };
    }

    pub static fn fromU32(size: u32): Byte64 {
        return Byte64 { value: size as u64 };
    }

    pub static fn fromU16(size: u16): Byte64 {
        return Byte64 { value: size as u64 };
    }

    pub static fn fromU8(size: u8): Byte64 {
        return Byte64 { value: size as u64 };
    }

    pub static fn fromUsize(size: usize): Byte64 {
        return Byte64 { value: size as u64 };
    }

    pub static fn fromU128(size: u128): Byte64? {
        const max_u64: u128 = std.math.maxInt(u64) as u128;
        if (size > max_u64) return null;
        return Byte64 { value: size as u64 };
    }

    pub static fn fromByte(b: Byte): Byte64? {
        return Byte64.fromU128(b.asU128());
    }

    pub static fn fromI64(size: i64): Byte64? {
        if (size < 0) return null;
        return Byte64 { value: size as u64 };
    }

    pub static fn fromI128(size: i128): Byte64? {
        if (size < 0) return null;
        return Byte64.fromU128(size as u128);
    }

    pub static fn fromF64(size: f64): Byte64? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF64(size);
        if (c >= 18446744073709551616.0) return null;
        return Byte64 { value: c as u64 };
    }

    pub static fn fromF32(size: f32): Byte64? {
        if (size < 0.0 || std.math.isNan(size) || std.math.isInf(size)) return null;
        const c = ceilF32(size);
        if (c >= 18446744073709551616.0) return null;
        return Byte64 { value: c as u64 };
    }

    pub static fn fromU64WithUnit(size: u64, unit: Unit): Byte64? {
        const b128 = Byte.fromU64WithUnit(size, unit) ?? return null;
        return Byte64.fromByte(b128);
    }

    pub static fn fromU128WithUnit(size: u128, unit: Unit): Byte64? {
        const b128 = Byte.fromU128WithUnit(size, unit) ?? return null;
        return Byte64.fromByte(b128);
    }

    pub static fn fromF64WithUnit(size: f64, unit: Unit): Byte64? {
        const b128 = Byte.fromF64WithUnit(size, unit) ?? return null;
        return Byte64.fromByte(b128);
    }

    pub static fn fromF32WithUnit(size: f32, unit: Unit): Byte64? {
        const b128 = Byte.fromF32WithUnit(size, unit) ?? return null;
        return Byte64.fromByte(b128);
    }

    pub static fn fromI64WithUnit(size: i64, unit: Unit): Byte64? {
        if (size < 0) return null;
        return Byte64.fromU64WithUnit(size as u64, unit);
    }

    pub static fn fromDecimal(size: Decimal): Byte64? {
        const b128 = Byte.fromDecimal(size) ?? return null;
        return Byte64.fromByte(b128);
    }

    pub static fn fromDecimalWithUnit(size: Decimal, unit: Unit): Byte64? {
        const b128 = Byte.fromDecimalWithUnit(size, unit) ?? return null;
        return Byte64.fromByte(b128);
    }

    pub static fn tryFromU128(size: u128): Byte64BoundsResult {
        if (b := Byte64.fromU128(size)) return Byte64BoundsResult { .ok = b };
        return Byte64BoundsResult { .err = ExceededBoundsError.init() };
    }

    /// Parses a byte size string into a 64-bit `Byte64`.
    pub static fn parseStr(s: []const u8, ignore_case: bool): Byte64ParseResult {
        return switch (Byte.parseStr(s, ignore_case)) {
            .ok => |b128| {
                if (b64 := Byte64.fromByte(b128)) {
                    return Byte64ParseResult { .ok = b64 };
                }
                return Byte64ParseResult {
                    .err = ParseError.fromValue(ValueParseError { .ExceededBounds = Decimal.fromU128(b128.asU128()) }),
                };
            },
            .err => |e| Byte64ParseResult { .err = e },
        };
    }

    pub static fn fromStr(s: []const u8): Byte64ParseResult {
        return Byte64.parseStr(s, false);
    }

    // =========================================================================
    // Accessors & conversions
    // =========================================================================

    pub fn asU64(): u64 { return _.value; }
    pub fn asU128(): u128 { return _.value as u128; }
    pub fn asF64(): f64 { return _.value as f64; }
    pub fn asByte(): Byte { return Byte.fromU64(_.value); }
    pub fn asDecimal(): Decimal { return Decimal.fromU64(_.value); }

    pub fn asI64Checked(): i64? {
        if (_.value > (std.math.maxInt(i64) as u64)) return null;
        return _.value as i64;
    }

    // =========================================================================
    // Arithmetic & comparison
    // =========================================================================

    pub fn add(rhs: Byte64): Byte64? {
        const res = @addWithOverflow(_.value, rhs.value);
        if (res[1] != 0) return null;
        return Byte64 { value: res[0] };
    }

    pub fn subtract(rhs: Byte64): Byte64? {
        if (_.value < rhs.value) return null;
        return Byte64 { value: _.value - rhs.value };
    }

    pub fn multiply(rhs: usize): Byte64? {
        const res = @mulWithOverflow(_.value, rhs as u64);
        if (res[1] != 0) return null;
        return Byte64 { value: res[0] };
    }

    pub fn divide(rhs: usize): Byte64? {
        if (rhs == 0) return null;
        return Byte64 { value: _.value / (rhs as u64) };
    }

    pub fn rem(rhs: Byte64): Byte64? {
        if (rhs.value == 0) return null;
        return Byte64 { value: _.value % rhs.value };
    }

    pub fn div8(): Byte64 {
        return Byte64 { value: _.value / 8 };
    }

    pub fn saturatingAdd(rhs: Byte64): Byte64 {
        return _.add(rhs) ?? Byte64.MAX;
    }

    pub fn saturatingSub(rhs: Byte64): Byte64 {
        return _.subtract(rhs) ?? Byte64.MIN;
    }

    pub fn cmp(other: Byte64): std.math.Order {
        return std.math.order(_.value, other.value);
    }

    pub fn eql(other: Byte64): bool {
        return _.value == other.value;
    }

    pub fn min(other: Byte64): Byte64 {
        return if (_.value <= other.value) _.* else other;
    }

    pub fn max(other: Byte64): Byte64 {
        return if (_.value >= other.value) _.* else other;
    }

    // =========================================================================
    // Unit discovery & formatting
    // =========================================================================

    pub fn getExactUnit(allow_in_bits: bool): ExactUnit {
        const bytes_v: u128 = _.value as u128;
        const table: []const Unit = if (allow_in_bits) &MULTIPLES_U64 else &MULTIPLES_BYTES_U64;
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

    pub fn getRecoverableUnit(allow_in_bits: bool, precision: u8): RecoverableUnit {
        const bytes_v: u128 = _.value as u128;
        if (bytes_v == 0) return RecoverableUnit { value: Decimal.ZERO, unit: Unit.B };
        const table: []const Unit = if (allow_in_bits) &MULTIPLES_U64 else &MULTIPLES_BYTES_U64;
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

    pub fn getAdjustedUnit(unit: Unit): AdjustedByte64 {
        const byte_v: u128 = _.value as u128;
        const val: f64 = switch (unit) {
            .Bit => ((byte_v << 3) as f64),
            .B => (byte_v as f64),
            else => (byte_v as f64) / (unit.asBytesU128() as f64),
        };
        return AdjustedByte64 { value: val, unit: unit };
    }

    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedByte64 {
        const bytes_v: u128 = _.value as u128;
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
        while (rev_idx < MULTIPLES_BYTES_U64.len) : (rev_idx += step) {
            const u = MULTIPLES_BYTES_U64[MULTIPLES_BYTES_U64.len - 1 - rev_idx];
            if (bytes_v >= u.asBytesU128()) {
                return _.getAdjustedUnit(u);
            }
        }
        return _.getAdjustedUnit(Unit.B);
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

    pub static fn deserializeJson(allocator: std.mem.Allocator, json_bytes: []const u8): !Byte64 {
        const b128 = try Byte.deserializeJson(allocator, json_bytes);
        return Byte64.fromByte(b128) ?? error.ExceededBounds;
    }
}

/// 64-bit `AdjustedByte64` pairing a floating-point value with a `Unit`.
pub struct AdjustedByte64 {
    pub value: f64,
    pub unit: Unit,

    pub static fn init(value: f64, unit: Unit): AdjustedByte64 {
        return AdjustedByte64 { value: value, unit: unit };
    }

    pub fn getValue(): f64 { return _.value; }
    pub fn getUnit(): Unit { return _.unit; }

    pub fn getByte(): Byte64 {
        return Byte64.fromF64WithUnit(_.value, _.unit) ?? Byte64.MAX;
    }

    pub fn getAdjustedUnit(unit: Unit): AdjustedByte64 {
        return _.getByte().getAdjustedUnit(unit);
    }

    pub fn getAppropriateUnit(unit_type: UnitType): AdjustedByte64 {
        return _.getByte().getAppropriateUnit(unit_type);
    }

    pub static fn parseStr(s: []const u8, ignore_case: bool): AdjustedByte64ParseResult {
        return switch (Byte64.parseStr(s, ignore_case)) {
            .ok => |b| AdjustedByte64ParseResult { .ok = b.getAppropriateUnit(UnitType.Both) },
            .err => |e| AdjustedByte64ParseResult { .err = e },
        };
    }

    pub fn cmp(other: AdjustedByte64): std.math.Order {
        return _.getByte().cmp(other.getByte());
    }

    pub fn eql(other: AdjustedByte64): bool {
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
