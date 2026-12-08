// Byte-slice bitfields supporting both LSB0 (`[u8]`) and MSB0 (`MSB0 [u8]`) bit numbering,
// field descriptors, indexed array fields, bitwise slice ops, and Debug formatting.
// Ported 1:1 from crates.io/bitfield@0.21.0 src/lib.rs.

import { signExtendI64, signExtendI128 } from "./scalar.cp";

const std = @import("std");

/// Bit numbering order within each byte of a slice-backed bitfield.
pub enum BitOrder {
    /// Bit 0 is the least-significant bit of byte 0 (`bitfield! { struct X([u8]); }`).
    Lsb0,
    /// Bit 0 is the most-significant bit of byte 0 (`bitfield! { struct X(MSB0 [u8]); }`).
    Msb0,
}

/// Declarative descriptor for a named field inside a bitfield struct.
/// Supports both single fields and strided indexed field arrays (`msb, lsb, stride`).
pub struct FieldSpec {
    pub name: []const u8,
    pub msb: usize,
    pub lsb: usize,
    pub stride: usize,
    pub signed: bool,

    pub static fn unsigned(name: []const u8, msb: usize, lsb: usize): FieldSpec {
        return FieldSpec { name: name, msb: msb, lsb: lsb, stride: 0, signed: false };
    }

    pub static fn signedField(name: []const u8, msb: usize, lsb: usize): FieldSpec {
        return FieldSpec { name: name, msb: msb, lsb: lsb, stride: 0, signed: true };
    }

    pub static fn flag(name: []const u8, bit_idx: usize): FieldSpec {
        return FieldSpec { name: name, msb: bit_idx, lsb: bit_idx, stride: 0, signed: false };
    }

    pub static fn array(name: []const u8, msb: usize, lsb: usize, stride: usize, is_signed: bool): FieldSpec {
        return FieldSpec { name: name, msb: msb, lsb: lsb, stride: stride, signed: is_signed };
    }

    pub fn width(): usize {
        if (_.msb < _.lsb) return 0;
        return _.msb - _.lsb + 1;
    }

    pub fn msbAt(index: usize): usize {
        return _.msb + index * _.stride;
    }

    pub fn lsbAt(index: usize): usize {
        return _.lsb + index * _.stride;
    }
}

/// Read an unsigned bit range `[lsb..=msb]` (up to 64 bits) from a byte slice.
pub fn sliceBitRangeU64(bytes: []const u8, order: BitOrder, msb: usize, lsb: usize): u64 {
    if (msb < lsb || (msb / 8) >= bytes.len) return 0;
    let acc: u64 = 0;
    if (order == BitOrder.Lsb0) {
        let i: usize = msb;
        while (true) {
            acc = (acc << 1) | @as(u64, (bytes[i / 8] >> (i % 8)) & 1);
            if (i == lsb) break;
            i -= 1;
        }
    } else {
        let i: usize = lsb;
        while (i <= msb) {
            const bit_pos: u3 = @intCast(7 - (i % 8));
            acc = (acc << 1) | @as(u64, (bytes[i / 8] >> bit_pos) & 1);
            i += 1;
        }
    }
    return acc;
}

/// Read a sign-extended bit range `[lsb..=msb]` (up to 64 bits) from a byte slice.
pub fn sliceBitRangeI64(bytes: []const u8, order: BitOrder, msb: usize, lsb: usize): i64 {
    if (msb < lsb || (msb / 8) >= bytes.len) return 0;
    const raw = sliceBitRangeU64(bytes, order, msb, lsb);
    return signExtendI64(raw, msb - lsb + 1);
}

/// Write the low bits of `val` into bit range `[lsb..=msb]` (up to 64 bits) of a mutable byte slice.
pub fn sliceSetBitRangeU64(bytes: []u8, order: BitOrder, msb: usize, lsb: usize, val: u64) {
    if (msb < lsb || (msb / 8) >= bytes.len) return;
    let cur = val;
    if (order == BitOrder.Lsb0) {
        let i: usize = lsb;
        while (i <= msb) {
            const shift: u3 = @intCast(i % 8);
            const mask: u8 = @as(u8, 1) << shift;
            bytes[i / 8] &= ~mask;
            bytes[i / 8] |= @as(u8, @intCast(cur & 1)) << shift;
            cur >>= 1;
            i += 1;
        }
    } else {
        let i: usize = msb;
        while (true) {
            const shift: u3 = @intCast(7 - (i % 8));
            const mask: u8 = @as(u8, 1) << shift;
            bytes[i / 8] &= ~mask;
            bytes[i / 8] |= @as(u8, @intCast(cur & 1)) << shift;
            cur >>= 1;
            if (i == lsb) break;
            i -= 1;
        }
    }
}

/// Read an unsigned bit range `[lsb..=msb]` (up to 128 bits) from a byte slice.
pub fn sliceBitRangeU128(bytes: []const u8, order: BitOrder, msb: usize, lsb: usize): u128 {
    if (msb < lsb || (msb / 8) >= bytes.len) return 0;
    let acc: u128 = 0;
    if (order == BitOrder.Lsb0) {
        let i: usize = msb;
        while (true) {
            acc = (acc << 1) | @as(u128, (bytes[i / 8] >> (i % 8)) & 1);
            if (i == lsb) break;
            i -= 1;
        }
    } else {
        let i: usize = lsb;
        while (i <= msb) {
            const bit_pos: u3 = @intCast(7 - (i % 8));
            acc = (acc << 1) | @as(u128, (bytes[i / 8] >> bit_pos) & 1);
            i += 1;
        }
    }
    return acc;
}

/// Read a sign-extended bit range `[lsb..=msb]` (up to 128 bits) from a byte slice.
pub fn sliceBitRangeI128(bytes: []const u8, order: BitOrder, msb: usize, lsb: usize): i128 {
    if (msb < lsb || (msb / 8) >= bytes.len) return 0;
    const raw = sliceBitRangeU128(bytes, order, msb, lsb);
    return signExtendI128(raw, msb - lsb + 1);
}

/// Write the low bits of `val` into bit range `[lsb..=msb]` (up to 128 bits) of a mutable byte slice.
pub fn sliceSetBitRangeU128(bytes: []u8, order: BitOrder, msb: usize, lsb: usize, val: u128) {
    if (msb < lsb || (msb / 8) >= bytes.len) return;
    let cur = val;
    if (order == BitOrder.Lsb0) {
        let i: usize = lsb;
        while (i <= msb) {
            const shift: u3 = @intCast(i % 8);
            const mask: u8 = @as(u8, 1) << shift;
            bytes[i / 8] &= ~mask;
            bytes[i / 8] |= @as(u8, @intCast(cur & 1)) << shift;
            cur >>= 1;
            i += 1;
        }
    } else {
        let i: usize = msb;
        while (true) {
            const shift: u3 = @intCast(7 - (i % 8));
            const mask: u8 = @as(u8, 1) << shift;
            bytes[i / 8] &= ~mask;
            bytes[i / 8] |= @as(u8, @intCast(cur & 1)) << shift;
            cur >>= 1;
            if (i == lsb) break;
            i -= 1;
        }
    }
}

/// Read-only view over a byte-slice bitfield (`BitField<[u8]>` or `BitField<MSB0 [u8]>`).
pub struct BitFieldSlice {
    pub bytes: []const u8,
    pub order: BitOrder,

    pub static fn lsb0(bytes: []const u8): BitFieldSlice {
        return BitFieldSlice { bytes: bytes, order: BitOrder.Lsb0 };
    }

    pub static fn msb0(bytes: []const u8): BitFieldSlice {
        return BitFieldSlice { bytes: bytes, order: BitOrder.Msb0 };
    }

    pub fn bit(idx: usize): bool {
        return sliceBitRangeU64(_.bytes, _.order, idx, idx) != 0;
    }

    pub fn bitRangeU64(msb: usize, lsb: usize): u64 {
        return sliceBitRangeU64(_.bytes, _.order, msb, lsb);
    }

    pub fn bitRangeI64(msb: usize, lsb: usize): i64 {
        return sliceBitRangeI64(_.bytes, _.order, msb, lsb);
    }

    pub fn bitRangeU128(msb: usize, lsb: usize): u128 {
        return sliceBitRangeU128(_.bytes, _.order, msb, lsb);
    }

    pub fn bitRangeI128(msb: usize, lsb: usize): i128 {
        return sliceBitRangeI128(_.bytes, _.order, msb, lsb);
    }

    pub fn getField(spec: FieldSpec): u64 {
        return sliceBitRangeU64(_.bytes, _.order, spec.msb, spec.lsb);
    }

    pub fn getFieldSigned(spec: FieldSpec): i64 {
        return sliceBitRangeI64(_.bytes, _.order, spec.msb, spec.lsb);
    }

    pub fn getFieldAt(spec: FieldSpec, index: usize): u64 {
        return sliceBitRangeU64(_.bytes, _.order, spec.msbAt(index), spec.lsbAt(index));
    }
}

/// Mutable view over a byte-slice bitfield (`BitField<&mut [u8]>` or `BitField<MSB0 &mut [u8]>`).
pub struct BitFieldSliceMut {
    pub bytes: []u8,
    pub order: BitOrder,

    pub static fn lsb0(bytes: []u8): BitFieldSliceMut {
        return BitFieldSliceMut { bytes: bytes, order: BitOrder.Lsb0 };
    }

    pub static fn msb0(bytes: []u8): BitFieldSliceMut {
        return BitFieldSliceMut { bytes: bytes, order: BitOrder.Msb0 };
    }

    pub fn asConst(): BitFieldSlice {
        return BitFieldSlice { bytes: _.bytes, order: _.order };
    }

    pub fn bit(idx: usize): bool {
        return sliceBitRangeU64(_.bytes, _.order, idx, idx) != 0;
    }

    pub fn setBit(*_, idx: usize, val: bool) {
        sliceSetBitRangeU64(_.bytes, _.order, idx, idx, if (val) 1 else 0);
    }

    pub fn bitRangeU64(msb: usize, lsb: usize): u64 {
        return sliceBitRangeU64(_.bytes, _.order, msb, lsb);
    }

    pub fn bitRangeI64(msb: usize, lsb: usize): i64 {
        return sliceBitRangeI64(_.bytes, _.order, msb, lsb);
    }

    pub fn setBitRangeU64(*_, msb: usize, lsb: usize, val: u64) {
        sliceSetBitRangeU64(_.bytes, _.order, msb, lsb, val);
    }

    pub fn setBitRangeU128(*_, msb: usize, lsb: usize, val: u128) {
        sliceSetBitRangeU128(_.bytes, _.order, msb, lsb, val);
    }

    pub fn setField(*_, spec: FieldSpec, val: u64) {
        sliceSetBitRangeU64(_.bytes, _.order, spec.msb, spec.lsb, val);
    }

    pub fn setFieldAt(*_, spec: FieldSpec, index: usize, val: u64) {
        sliceSetBitRangeU64(_.bytes, _.order, spec.msbAt(index), spec.lsbAt(index), val);
    }

    /// In-place bitwise AND (`BitAndAssign`) with another byte slice.
    pub fn bitAndAssign(*_, rhs: []const u8) {
        const n = if (_.bytes.len < rhs.len) _.bytes.len else rhs.len;
        let i: usize = 0;
        while (i < n) {
            _.bytes[i] &= rhs[i];
            i += 1;
        }
    }

    /// In-place bitwise OR (`BitOrAssign`) with another byte slice.
    pub fn bitOrAssign(*_, rhs: []const u8) {
        const n = if (_.bytes.len < rhs.len) _.bytes.len else rhs.len;
        let i: usize = 0;
        while (i < n) {
            _.bytes[i] |= rhs[i];
            i += 1;
        }
    }

    /// In-place bitwise XOR (`BitXorAssign`) with another byte slice.
    pub fn bitXorAssign(*_, rhs: []const u8) {
        const n = if (_.bytes.len < rhs.len) _.bytes.len else rhs.len;
        let i: usize = 0;
        while (i < n) {
            _.bytes[i] ^= rhs[i];
            i += 1;
        }
    }
}

/// Format a bitfield struct and its declared `FieldSpec`s into a Rust-style `Debug` string
/// (e.g. `Flags { a: 3, b: -1 }`), mirroring `bitfield_debug!`.
pub fn formatBitfieldDebug(
    alloc: std.mem.Allocator,
    struct_name: []const u8,
    view: BitFieldSlice,
    fields: []const FieldSpec,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, struct_name);
    try out.appendSlice(alloc, " { ");
    let num_buf: [64]u8 = undefined;
    let i: usize = 0;
    while (i < fields.len) {
        if (i > 0) try out.appendSlice(alloc, ", ");
        const spec = fields[i];
        try out.appendSlice(alloc, spec.name);
        try out.appendSlice(alloc, ": ");
        if (spec.signed) {
            const sv = view.getFieldSigned(spec);
            const s = try std.fmt.bufPrint(num_buf[0..], "{d}", .{sv});
            try out.appendSlice(alloc, s);
        } else {
            const uv = view.getField(spec);
            const s = try std.fmt.bufPrint(num_buf[0..], "{d}", .{uv});
            try out.appendSlice(alloc, s);
        }
        i += 1;
    }
    try out.appendSlice(alloc, " }");
    return out.toOwnedSlice(alloc);
}
