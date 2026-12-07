// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Cross-type Byte/Bit conversions, Unit introspection, and aggregate/rate utilities

const std = @import("std");
import { Decimal } from "./decimal.cp";
import { FormatOptions, formatF64Buf } from "./common.cp";
import { Unit, UnitType } from "./unit.cp";
import { Byte, AdjustedByte, RONNABYTE } from "./byte.cp";
import { Bit, AdjustedBit, RONNABIT } from "./bit.cp";
import { Byte64, AdjustedByte64 } from "./byte64.cp";
import { Bit64, AdjustedBit64 } from "./bit64.cp";

// =============================================================================
// Byte <-> Bit conversions
// =============================================================================

/// Converts a `Byte` to a `Bit` (`bytes * 8`), returning `null` if it exceeds `Bit.MAX`.
pub fn byteToBit(b: Byte): Bit? {
    const mul = @mulWithOverflow(b.asU128(), 8 as u128);
    if (mul[1] != 0) return null;
    return Bit.fromU128(mul[0]);
}

/// Converts a `Bit` to a `Byte` rounding up (`ceil(bits / 8)`).
pub fn bitToByteCeil(b: Bit): Byte {
    const bits = b.asU128();
    const bytes = (bits >> 3) + (if ((bits & 7) != 0) 1 as u128 else 0 as u128);
    return Byte.fromU128Unchecked(bytes);
}

/// Converts a `Bit` to a `Byte` rounding down (`floor(bits / 8)`).
pub fn bitToByteFloor(b: Bit): Byte {
    return Byte.fromU128Unchecked(b.asU128() >> 3);
}

/// Converts a `Bit` to a `Byte` only if `bits` is an exact multiple of 8.
pub fn bitToByteExact(b: Bit): Byte? {
    const bits = b.asU128();
    if ((bits & 7) != 0) return null;
    return Byte.fromU128Unchecked(bits >> 3);
}

/// Converts a `Byte64` to a `Bit64`, returning `null` on `u64` overflow.
pub fn byte64ToBit64(b: Byte64): Bit64? {
    const mul = @mulWithOverflow(b.asU64(), 8 as u64);
    if (mul[1] != 0) return null;
    return Bit64.fromU64(mul[0]);
}

/// Converts a `Bit64` to a `Byte64` rounding up (`ceil(bits / 8)`).
pub fn bit64ToByte64Ceil(b: Bit64): Byte64 {
    const bits = b.asU64();
    const bytes = (bits >> 3) + (if ((bits & 7) != 0) 1 as u64 else 0 as u64);
    return Byte64.fromU64(bytes);
}

/// Converts a `Bit64` to a `Byte64` rounding down (`floor(bits / 8)`).
pub fn bit64ToByte64Floor(b: Bit64): Byte64 {
    return Byte64.fromU64(b.asU64() >> 3);
}

/// Converts a `Bit64` to a `Byte64` only if `bits` is an exact multiple of 8.
pub fn bit64ToByte64Exact(b: Bit64): Byte64? {
    const bits = b.asU64();
    if ((bits & 7) != 0) return null;
    return Byte64.fromU64(bits >> 3);
}

/// Converts an `AdjustedByte` to an `AdjustedBit` preserving the same unit.
pub fn adjustedByteToBit(ab: AdjustedByte): AdjustedBit {
    return AdjustedBit.init(ab.value, ab.unit);
}

/// Converts an `AdjustedBit` to an `AdjustedByte` preserving the same unit.
pub fn adjustedBitToByte(ab: AdjustedBit): AdjustedByte {
    return AdjustedByte.init(ab.value, ab.unit);
}

// =============================================================================
// Unit introspection & cross-unit conversions
// =============================================================================

/// Returns the SI/IEC prefix string of a `Unit` (`""`, `"K"`, `"Ki"`, `"M"`, `"Mi"`, ..., `"Y"`, `"Yi"`).
pub fn unitPrefix(u: Unit): []const u8 {
    return switch (u) {
        .Bit, .B => "",
        .Kbit, .KB => "K",
        .Kibit, .KiB => "Ki",
        .Mbit, .MB => "M",
        .Mibit, .MiB => "Mi",
        .Gbit, .GB => "G",
        .Gibit, .GiB => "Gi",
        .Tbit, .TB => "T",
        .Tibit, .TiB => "Ti",
        .Pbit, .PB => "P",
        .Pibit, .PiB => "Pi",
        .Ebit, .EB => "E",
        .Eibit, .EiB => "Ei",
        .Zbit, .ZB => "Z",
        .Zibit, .ZiB => "Zi",
        .Ybit, .YB => "Y",
        .Yibit, .YiB => "Yi",
    };
}

/// Returns the tier index (`0` for base `b`/`B`, `1` for K/Ki, `2` for M/Mi, ..., `8` for Y/Yi).
pub fn unitTier(u: Unit): u8 {
    return switch (u) {
        .Bit, .B => 0,
        .Kbit, .Kibit, .KB, .KiB => 1,
        .Mbit, .Mibit, .MB, .MiB => 2,
        .Gbit, .Gibit, .GB, .GiB => 3,
        .Tbit, .Tibit, .TB, .TiB => 4,
        .Pbit, .Pibit, .PB, .PiB => 5,
        .Ebit, .Eibit, .EB, .EiB => 6,
        .Zbit, .Zibit, .ZB, .ZiB => 7,
        .Ybit, .Yibit, .YB, .YiB => 8,
    };
}

/// Maps any `Unit` to its corresponding decimal counterpart (e.g. `MiB -> MB`, `Kibit -> Kbit`).
pub fn unitToDecimalCounterpart(u: Unit): Unit {
    return switch (u) {
        .Bit => Unit.Bit,
        .B => Unit.B,
        .Kbit, .Kibit => Unit.Kbit,
        .KB, .KiB => Unit.KB,
        .Mbit, .Mibit => Unit.Mbit,
        .MB, .MiB => Unit.MB,
        .Gbit, .Gibit => Unit.Gbit,
        .GB, .GiB => Unit.GB,
        .Tbit, .Tibit => Unit.Tbit,
        .TB, .TiB => Unit.TB,
        .Pbit, .Pibit => Unit.Pbit,
        .PB, .PiB => Unit.PB,
        .Ebit, .Eibit => Unit.Ebit,
        .EB, .EiB => Unit.EB,
        .Zbit, .Zibit => Unit.Zbit,
        .ZB, .ZiB => Unit.ZB,
        .Ybit, .Yibit => Unit.Ybit,
        .YB, .YiB => Unit.YB,
    };
}

/// Maps any `Unit` to its corresponding binary IEC counterpart (e.g. `MB -> MiB`, `Kbit -> Kibit`).
pub fn unitToBinaryCounterpart(u: Unit): Unit {
    return switch (u) {
        .Bit => Unit.Bit,
        .B => Unit.B,
        .Kbit, .Kibit => Unit.Kibit,
        .KB, .KiB => Unit.KiB,
        .Mbit, .Mibit => Unit.Mibit,
        .MB, .MiB => Unit.MiB,
        .Gbit, .Gibit => Unit.Gibit,
        .GB, .GiB => Unit.GiB,
        .Tbit, .Tibit => Unit.Tibit,
        .TB, .TiB => Unit.TiB,
        .Pbit, .Pibit => Unit.Pibit,
        .PB, .PiB => Unit.PiB,
        .Ebit, .Eibit => Unit.Eibit,
        .EB, .EiB => Unit.EiB,
        .Zbit, .Zibit => Unit.Zibit,
        .ZB, .ZiB => Unit.ZiB,
        .Ybit, .Yibit => Unit.Yibit,
        .YB, .YiB => Unit.YiB,
    };
}

/// Maps a bit unit to its corresponding byte unit (e.g. `Mbit -> MB`, `Kibit -> KiB`, `Bit -> B`).
pub fn unitToByteCounterpart(u: Unit): Unit {
    return switch (u) {
        .Bit, .B => Unit.B,
        .Kbit, .KB => Unit.KB,
        .Kibit, .KiB => Unit.KiB,
        .Mbit, .MB => Unit.MB,
        .Mibit, .MiB => Unit.MiB,
        .Gbit, .GB => Unit.GB,
        .Gibit, .GiB => Unit.GiB,
        .Tbit, .TB => Unit.TB,
        .Tibit, .TiB => Unit.TiB,
        .Pbit, .PB => Unit.PB,
        .Pibit, .PiB => Unit.PiB,
        .Ebit, .EB => Unit.EB,
        .Eibit, .EiB => Unit.EiB,
        .Zbit, .ZB => Unit.ZB,
        .Zibit, .ZiB => Unit.ZiB,
        .Ybit, .YB => Unit.YB,
        .Yibit, .YiB => Unit.YiB,
    };
}

/// Maps a byte unit to its corresponding bit unit (e.g. `MB -> Mbit`, `KiB -> Kibit`, `B -> Bit`).
pub fn unitToBitCounterpart(u: Unit): Unit {
    return switch (u) {
        .Bit, .B => Unit.Bit,
        .Kbit, .KB => Unit.Kbit,
        .Kibit, .KiB => Unit.Kibit,
        .Mbit, .MB => Unit.Mbit,
        .Mibit, .MiB => Unit.Mibit,
        .Gbit, .GB => Unit.Gbit,
        .Gibit, .GiB => Unit.Gibit,
        .Tbit, .TB => Unit.Tbit,
        .Tibit, .TiB => Unit.Tibit,
        .Pbit, .PB => Unit.Pbit,
        .Pibit, .PiB => Unit.Pibit,
        .Ebit, .EB => Unit.Ebit,
        .Eibit, .EiB => Unit.Eibit,
        .Zbit, .ZB => Unit.Zbit,
        .Zibit, .ZiB => Unit.Zibit,
        .Ybit, .YB => Unit.Ybit,
        .Yibit, .YiB => Unit.Yibit,
    };
}

/// Returns a `Byte` representing 1 unit of `u` (or `null` for `Unit.Bit`).
pub fn unitAsByte(u: Unit): Byte? {
    if (u == Unit.Bit) return null;
    return Byte.fromU128(u.asBytesU128());
}

/// Returns a `Bit` representing 1 unit of `u`.
pub fn unitAsBit(u: Unit): Bit {
    return Bit.fromU128Unchecked(u.asBitsU128());
}

/// Converts a floating-point quantity from `from_unit` directly to `to_unit`.
pub fn convertUnitValue(value: f64, from_unit: Unit, to_unit: Unit): f64 {
    if (from_unit == to_unit) return value;
    const from_bits: f64 = from_unit.asBitsU128() as f64;
    const to_bits: f64 = to_unit.asBitsU128() as f64;
    return (value * from_bits) / to_bits;
}

/// Returns the ratio `a / b` between two units in bits.
pub fn unitRatio(a: Unit, b: Unit): f64 {
    return (a.asBitsU128() as f64) / (b.asBitsU128() as f64);
}

// =============================================================================
// Slice aggregations & transfer rate helpers
// =============================================================================

/// Sums a slice of `Byte` values with overflow checking (returns `null` if total exceeds `Byte.MAX`).
pub fn sumBytesChecked(items: []const Byte): Byte? {
    let total: u128 = 0;
    for (i of 0..items.len) {
        const res = @addWithOverflow(total, items[i].asU128());
        if (res[1] != 0 || res[0] >= RONNABYTE) return null;
        total = res[0];
    }
    return Byte.fromU128Unchecked(total);
}

/// Sums a slice of `Byte` values, saturating at `Byte.MAX`.
pub fn sumBytesSaturating(items: []const Byte): Byte {
    return sumBytesChecked(items) ?? Byte.MAX;
}

/// Sums a slice of `Bit` values with overflow checking.
pub fn sumBitsChecked(items: []const Bit): Bit? {
    let total: u128 = 0;
    for (i of 0..items.len) {
        const res = @addWithOverflow(total, items[i].asU128());
        if (res[1] != 0 || res[0] >= RONNABIT) return null;
        total = res[0];
    }
    return Bit.fromU128Unchecked(total);
}

/// Sums a slice of `Bit` values, saturating at `Bit.MAX`.
pub fn sumBitsSaturating(items: []const Bit): Bit {
    return sumBitsChecked(items) ?? Bit.MAX;
}

/// Returns the minimum `Byte` in a non-empty slice, or `null` if empty.
pub fn minBytes(items: []const Byte): Byte? {
    if (items.len == 0) return null;
    let best = items[0];
    for (i of 1..items.len) {
        if (items[i].asU128() < best.asU128()) best = items[i];
    }
    return best;
}

/// Returns the maximum `Byte` in a non-empty slice, or `null` if empty.
pub fn maxBytes(items: []const Byte): Byte? {
    if (items.len == 0) return null;
    let best = items[0];
    for (i of 1..items.len) {
        if (items[i].asU128() > best.asU128()) best = items[i];
    }
    return best;
}

/// Computes the arithmetic mean of a non-empty slice of `Byte` values, or `null` if empty.
pub fn averageBytes(items: []const Byte): Byte? {
    if (items.len == 0) return null;
    if (total := sumBytesChecked(items)) {
        return total.divide(items.len);
    }
    return null;
}

/// Computes transfer duration in seconds given a payload `size` and throughput `bytes_per_sec`.
pub fn transferDurationSeconds(size: Byte, bytes_per_sec: Byte): f64? {
    if (bytes_per_sec.asU128() == 0) return null;
    return size.asF64() / bytes_per_sec.asF64();
}

/// Formats a byte throughput (`bytes_per_sec`) into `buf` (e.g. `"12.5 MB/s"` or `"1.43 MiB/s"`).
pub fn formatByteRateBuf(buf: []u8, bytes_per_sec: Byte, unit_type: UnitType, precision: usize?): []const u8 {
    const adj = bytes_per_sec.getAppropriateUnit(unit_type);
    let num_buf: [64]u8 = undefined;
    const num_str = formatF64Buf(&num_buf, adj.value, precision);
    return std.fmt.bufPrint(buf, "{s} {s}/s", .{ num_str, adj.unit.asStr() }) catch "";
}

/// Formats a bit throughput (`bits_per_sec`) into `buf` (e.g. `"100 Mb/s"`).
pub fn formatBitRateBuf(buf: []u8, bits_per_sec: Bit, unit_type: UnitType, precision: usize?): []const u8 {
    const adj = bits_per_sec.getAppropriateUnit(unit_type);
    let num_buf: [64]u8 = undefined;
    const num_str = formatF64Buf(&num_buf, adj.value, precision);
    return std.fmt.bufPrint(buf, "{s} {s}/s", .{ num_str, adj.unit.asStr() }) catch "";
}
