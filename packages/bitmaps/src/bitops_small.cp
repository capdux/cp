// Generalised BitOps implementations for primitive backing stores: bool, u8, u16, u32, u64, u128.
// 1:1 port of `bitmaps/src/types.rs` (bool + bitops_for! macro expansions).

const std = @import("std");

/// Bitwise operations for 1-bit `bool` backing store (`impl BitOps for bool`).
pub struct BitOpsBool {
    pub static fn get(bits: bool, index: usize): bool {
        * = index;
        return bits;
    }

    pub static fn set(bits: *bool, index: usize, value: bool): bool {
        * = index;
        const prev = bits.*;
        bits.* = value;
        return prev;
    }

    pub static fn len(bits: bool): usize {
        return if (bits) 1 else 0;
    }

    pub static fn firstIndex(bits: bool): usize? {
        return if (bits) 0 else null;
    }

    pub static fn firstFalseIndex(bits: bool): usize? {
        return if (!bits) 0 else null;
    }

    pub static fn lastIndex(bits: bool): usize? {
        return if (bits) 0 else null;
    }

    pub static fn lastFalseIndex(bits: bool): usize? {
        return if (!bits) 0 else null;
    }

    pub static fn nextIndex(bits: bool, index: usize): usize? {
        * = bits;
        * = index;
        return null;
    }

    pub static fn nextFalseIndex(bits: bool, index: usize): usize? {
        * = bits;
        * = index;
        return null;
    }

    pub static fn prevIndex(bits: bool, index: usize): usize? {
        * = bits;
        * = index;
        return null;
    }

    pub static fn prevFalseIndex(bits: bool, index: usize): usize? {
        * = bits;
        * = index;
        return null;
    }

    pub static fn bitAnd(bits: *bool, other_bits: bool) {
        bits.* = bits.* && other_bits;
    }

    pub static fn bitOr(bits: *bool, other_bits: bool) {
        bits.* = bits.* || other_bits;
    }

    pub static fn bitXor(bits: *bool, other_bits: bool) {
        bits.* = bits.* != other_bits;
    }

    pub static fn invert(bits: *bool) {
        bits.* = !bits.*;
    }

    pub static fn makeMask(shift: usize): bool {
        return shift > 0;
    }

    pub static fn bitSize(): usize {
        return 1;
    }

    pub static fn toHex(allocator: std.mem.Allocator, bits: bool): ![]u8 {
        if (bits) {
            return std.fmt.allocPrint(allocator, "1", .{});
        }
        return std.fmt.allocPrint(allocator, "0", .{});
    }
}

/// Bitwise operations for `u8` backing store (`bitops_for!(u8)`).
pub struct BitOpsU8 {
    pub const MAX: u8 = 0xFF;
    pub const BITS: usize = 8;

    pub static fn get(bits: u8, index: usize): bool {
        if (index >= BITS) return false;
        return (bits & std.math.shl(u8, 1, index)) != 0;
    }

    pub static fn set(bits: *u8, index: usize, value: bool): bool {
        if (index >= BITS) return false;
        const mask = std.math.shl(u8, 1, index);
        const prev = bits.* & mask;
        if (value) {
            bits.* |= mask;
        } else {
            bits.* &= ~mask;
        }
        return prev != 0;
    }

    pub static fn len(bits: u8): usize {
        return @as(usize, @popCount(bits));
    }

    pub static fn firstIndex(bits: u8): usize? {
        if (bits == 0) return null;
        return @as(usize, @ctz(bits));
    }

    pub static fn firstFalseIndex(bits: u8): usize? {
        if (bits == MAX) return null;
        return @as(usize, @ctz(~bits));
    }

    pub static fn lastIndex(bits: u8): usize? {
        if (bits == 0) return null;
        return BITS - 1 - @as(usize, @clz(bits));
    }

    pub static fn lastFalseIndex(bits: u8): usize? {
        if (bits == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~bits));
    }

    pub static fn nextIndex(bits: u8, index: usize): usize? {
        if (bits == 0 || index >= BITS - 1) return null;
        const intermediate = bits & std.math.shl(u8, MAX, index + 1);
        if (intermediate == 0) return null;
        return @as(usize, @ctz(intermediate));
    }

    pub static fn nextFalseIndex(bits: u8, index: usize): usize? {
        if (bits == MAX || index >= BITS - 1) return null;
        const mask = std.math.shl(u8, 1, index + 1) - 1;
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return @as(usize, @ctz(~intermediate));
    }

    pub static fn prevIndex(bits: u8, index: usize): usize? {
        if (bits == 0 || index == 0) return null;
        const mask = if (index >= BITS) MAX else std.math.shl(u8, 1, index) - 1;
        const intermediate = bits & mask;
        if (intermediate == 0) return null;
        return BITS - 1 - @as(usize, @clz(intermediate));
    }

    pub static fn prevFalseIndex(bits: u8, index: usize): usize? {
        if (bits == MAX || index == 0) return null;
        const mask = if (index >= BITS) @as(u8, 0) else std.math.shl(u8, MAX, index);
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~intermediate));
    }

    pub static fn bitAnd(bits: *u8, other_bits: u8) {
        bits.* &= other_bits;
    }

    pub static fn bitOr(bits: *u8, other_bits: u8) {
        bits.* |= other_bits;
    }

    pub static fn bitXor(bits: *u8, other_bits: u8) {
        bits.* ^= other_bits;
    }

    pub static fn invert(bits: *u8) {
        bits.* = ~bits.*;
    }

    pub static fn makeMask(shift: usize): u8 {
        if (shift >= BITS) return MAX;
        return std.math.shl(u8, 1, shift) - 1;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }

    pub static fn toHex(allocator: std.mem.Allocator, bits: u8): ![]u8 {
        return std.fmt.allocPrint(allocator, "{x}", .{ bits });
    }
}

/// Bitwise operations for `u16` backing store (`bitops_for!(u16)`).
pub struct BitOpsU16 {
    pub const MAX: u16 = 0xFFFF;
    pub const BITS: usize = 16;

    pub static fn get(bits: u16, index: usize): bool {
        if (index >= BITS) return false;
        return (bits & std.math.shl(u16, 1, index)) != 0;
    }

    pub static fn set(bits: *u16, index: usize, value: bool): bool {
        if (index >= BITS) return false;
        const mask = std.math.shl(u16, 1, index);
        const prev = bits.* & mask;
        if (value) {
            bits.* |= mask;
        } else {
            bits.* &= ~mask;
        }
        return prev != 0;
    }

    pub static fn len(bits: u16): usize {
        return @as(usize, @popCount(bits));
    }

    pub static fn firstIndex(bits: u16): usize? {
        if (bits == 0) return null;
        return @as(usize, @ctz(bits));
    }

    pub static fn firstFalseIndex(bits: u16): usize? {
        if (bits == MAX) return null;
        return @as(usize, @ctz(~bits));
    }

    pub static fn lastIndex(bits: u16): usize? {
        if (bits == 0) return null;
        return BITS - 1 - @as(usize, @clz(bits));
    }

    pub static fn lastFalseIndex(bits: u16): usize? {
        if (bits == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~bits));
    }

    pub static fn nextIndex(bits: u16, index: usize): usize? {
        if (bits == 0 || index >= BITS - 1) return null;
        const intermediate = bits & std.math.shl(u16, MAX, index + 1);
        if (intermediate == 0) return null;
        return @as(usize, @ctz(intermediate));
    }

    pub static fn nextFalseIndex(bits: u16, index: usize): usize? {
        if (bits == MAX || index >= BITS - 1) return null;
        const mask = std.math.shl(u16, 1, index + 1) - 1;
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return @as(usize, @ctz(~intermediate));
    }

    pub static fn prevIndex(bits: u16, index: usize): usize? {
        if (bits == 0 || index == 0) return null;
        const mask = if (index >= BITS) MAX else std.math.shl(u16, 1, index) - 1;
        const intermediate = bits & mask;
        if (intermediate == 0) return null;
        return BITS - 1 - @as(usize, @clz(intermediate));
    }

    pub static fn prevFalseIndex(bits: u16, index: usize): usize? {
        if (bits == MAX || index == 0) return null;
        const mask = if (index >= BITS) @as(u16, 0) else std.math.shl(u16, MAX, index);
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~intermediate));
    }

    pub static fn bitAnd(bits: *u16, other_bits: u16) {
        bits.* &= other_bits;
    }

    pub static fn bitOr(bits: *u16, other_bits: u16) {
        bits.* |= other_bits;
    }

    pub static fn bitXor(bits: *u16, other_bits: u16) {
        bits.* ^= other_bits;
    }

    pub static fn invert(bits: *u16) {
        bits.* = ~bits.*;
    }

    pub static fn makeMask(shift: usize): u16 {
        if (shift >= BITS) return MAX;
        return std.math.shl(u16, 1, shift) - 1;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }

    pub static fn toHex(allocator: std.mem.Allocator, bits: u16): ![]u8 {
        return std.fmt.allocPrint(allocator, "{x}", .{ bits });
    }
}

/// Bitwise operations for `u32` backing store (`bitops_for!(u32)`).
pub struct BitOpsU32 {
    pub const MAX: u32 = 0xFFFF_FFFF;
    pub const BITS: usize = 32;

    pub static fn get(bits: u32, index: usize): bool {
        if (index >= BITS) return false;
        return (bits & std.math.shl(u32, 1, index)) != 0;
    }

    pub static fn set(bits: *u32, index: usize, value: bool): bool {
        if (index >= BITS) return false;
        const mask = std.math.shl(u32, 1, index);
        const prev = bits.* & mask;
        if (value) {
            bits.* |= mask;
        } else {
            bits.* &= ~mask;
        }
        return prev != 0;
    }

    pub static fn len(bits: u32): usize {
        return @as(usize, @popCount(bits));
    }

    pub static fn firstIndex(bits: u32): usize? {
        if (bits == 0) return null;
        return @as(usize, @ctz(bits));
    }

    pub static fn firstFalseIndex(bits: u32): usize? {
        if (bits == MAX) return null;
        return @as(usize, @ctz(~bits));
    }

    pub static fn lastIndex(bits: u32): usize? {
        if (bits == 0) return null;
        return BITS - 1 - @as(usize, @clz(bits));
    }

    pub static fn lastFalseIndex(bits: u32): usize? {
        if (bits == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~bits));
    }

    pub static fn nextIndex(bits: u32, index: usize): usize? {
        if (bits == 0 || index >= BITS - 1) return null;
        const intermediate = bits & std.math.shl(u32, MAX, index + 1);
        if (intermediate == 0) return null;
        return @as(usize, @ctz(intermediate));
    }

    pub static fn nextFalseIndex(bits: u32, index: usize): usize? {
        if (bits == MAX || index >= BITS - 1) return null;
        const mask = std.math.shl(u32, 1, index + 1) - 1;
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return @as(usize, @ctz(~intermediate));
    }

    pub static fn prevIndex(bits: u32, index: usize): usize? {
        if (bits == 0 || index == 0) return null;
        const mask = if (index >= BITS) MAX else std.math.shl(u32, 1, index) - 1;
        const intermediate = bits & mask;
        if (intermediate == 0) return null;
        return BITS - 1 - @as(usize, @clz(intermediate));
    }

    pub static fn prevFalseIndex(bits: u32, index: usize): usize? {
        if (bits == MAX || index == 0) return null;
        const mask = if (index >= BITS) @as(u32, 0) else std.math.shl(u32, MAX, index);
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~intermediate));
    }

    pub static fn bitAnd(bits: *u32, other_bits: u32) {
        bits.* &= other_bits;
    }

    pub static fn bitOr(bits: *u32, other_bits: u32) {
        bits.* |= other_bits;
    }

    pub static fn bitXor(bits: *u32, other_bits: u32) {
        bits.* ^= other_bits;
    }

    pub static fn invert(bits: *u32) {
        bits.* = ~bits.*;
    }

    pub static fn makeMask(shift: usize): u32 {
        if (shift >= BITS) return MAX;
        return std.math.shl(u32, 1, shift) - 1;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }

    pub static fn toHex(allocator: std.mem.Allocator, bits: u32): ![]u8 {
        return std.fmt.allocPrint(allocator, "{x}", .{ bits });
    }
}

/// Bitwise operations for `u64` backing store (`bitops_for!(u64)`).
pub struct BitOpsU64 {
    pub const MAX: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    pub const BITS: usize = 64;

    pub static fn get(bits: u64, index: usize): bool {
        if (index >= BITS) return false;
        return (bits & std.math.shl(u64, 1, index)) != 0;
    }

    pub static fn set(bits: *u64, index: usize, value: bool): bool {
        if (index >= BITS) return false;
        const mask = std.math.shl(u64, 1, index);
        const prev = bits.* & mask;
        if (value) {
            bits.* |= mask;
        } else {
            bits.* &= ~mask;
        }
        return prev != 0;
    }

    pub static fn len(bits: u64): usize {
        return @as(usize, @popCount(bits));
    }

    pub static fn firstIndex(bits: u64): usize? {
        if (bits == 0) return null;
        return @as(usize, @ctz(bits));
    }

    pub static fn firstFalseIndex(bits: u64): usize? {
        if (bits == MAX) return null;
        return @as(usize, @ctz(~bits));
    }

    pub static fn lastIndex(bits: u64): usize? {
        if (bits == 0) return null;
        return BITS - 1 - @as(usize, @clz(bits));
    }

    pub static fn lastFalseIndex(bits: u64): usize? {
        if (bits == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~bits));
    }

    pub static fn nextIndex(bits: u64, index: usize): usize? {
        if (bits == 0 || index >= BITS - 1) return null;
        const intermediate = bits & std.math.shl(u64, MAX, index + 1);
        if (intermediate == 0) return null;
        return @as(usize, @ctz(intermediate));
    }

    pub static fn nextFalseIndex(bits: u64, index: usize): usize? {
        if (bits == MAX || index >= BITS - 1) return null;
        const mask = std.math.shl(u64, 1, index + 1) - 1;
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return @as(usize, @ctz(~intermediate));
    }

    pub static fn prevIndex(bits: u64, index: usize): usize? {
        if (bits == 0 || index == 0) return null;
        const mask = if (index >= BITS) MAX else std.math.shl(u64, 1, index) - 1;
        const intermediate = bits & mask;
        if (intermediate == 0) return null;
        return BITS - 1 - @as(usize, @clz(intermediate));
    }

    pub static fn prevFalseIndex(bits: u64, index: usize): usize? {
        if (bits == MAX || index == 0) return null;
        const mask = if (index >= BITS) @as(u64, 0) else std.math.shl(u64, MAX, index);
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~intermediate));
    }

    pub static fn bitAnd(bits: *u64, other_bits: u64) {
        bits.* &= other_bits;
    }

    pub static fn bitOr(bits: *u64, other_bits: u64) {
        bits.* |= other_bits;
    }

    pub static fn bitXor(bits: *u64, other_bits: u64) {
        bits.* ^= other_bits;
    }

    pub static fn invert(bits: *u64) {
        bits.* = ~bits.*;
    }

    pub static fn makeMask(shift: usize): u64 {
        if (shift >= BITS) return MAX;
        return std.math.shl(u64, 1, shift) - 1;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }

    pub static fn toHex(allocator: std.mem.Allocator, bits: u64): ![]u8 {
        return std.fmt.allocPrint(allocator, "{x}", .{ bits });
    }
}

/// Bitwise operations for `u128` backing store (`bitops_for!(u128)`).
pub struct BitOpsU128 {
    pub const MAX: u128 = std.math.maxInt(u128);
    pub const BITS: usize = 128;

    pub static fn get(bits: u128, index: usize): bool {
        if (index >= BITS) return false;
        return (bits & std.math.shl(u128, 1, index)) != 0;
    }

    pub static fn set(bits: *u128, index: usize, value: bool): bool {
        if (index >= BITS) return false;
        const mask = std.math.shl(u128, 1, index);
        const prev = bits.* & mask;
        if (value) {
            bits.* |= mask;
        } else {
            bits.* &= ~mask;
        }
        return prev != 0;
    }

    pub static fn len(bits: u128): usize {
        return @as(usize, @popCount(bits));
    }

    pub static fn firstIndex(bits: u128): usize? {
        if (bits == 0) return null;
        return @as(usize, @ctz(bits));
    }

    pub static fn firstFalseIndex(bits: u128): usize? {
        if (bits == MAX) return null;
        return @as(usize, @ctz(~bits));
    }

    pub static fn lastIndex(bits: u128): usize? {
        if (bits == 0) return null;
        return BITS - 1 - @as(usize, @clz(bits));
    }

    pub static fn lastFalseIndex(bits: u128): usize? {
        if (bits == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~bits));
    }

    pub static fn nextIndex(bits: u128, index: usize): usize? {
        if (bits == 0 || index >= BITS - 1) return null;
        const intermediate = bits & std.math.shl(u128, MAX, index + 1);
        if (intermediate == 0) return null;
        return @as(usize, @ctz(intermediate));
    }

    pub static fn nextFalseIndex(bits: u128, index: usize): usize? {
        if (bits == MAX || index >= BITS - 1) return null;
        const mask = std.math.shl(u128, 1, index + 1) - 1;
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return @as(usize, @ctz(~intermediate));
    }

    pub static fn prevIndex(bits: u128, index: usize): usize? {
        if (bits == 0 || index == 0) return null;
        const mask = if (index >= BITS) MAX else std.math.shl(u128, 1, index) - 1;
        const intermediate = bits & mask;
        if (intermediate == 0) return null;
        return BITS - 1 - @as(usize, @clz(intermediate));
    }

    pub static fn prevFalseIndex(bits: u128, index: usize): usize? {
        if (bits == MAX || index == 0) return null;
        const mask = if (index >= BITS) @as(u128, 0) else std.math.shl(u128, MAX, index);
        const intermediate = bits | mask;
        if (intermediate == MAX) return null;
        return BITS - 1 - @as(usize, @clz(~intermediate));
    }

    pub static fn bitAnd(bits: *u128, other_bits: u128) {
        bits.* &= other_bits;
    }

    pub static fn bitOr(bits: *u128, other_bits: u128) {
        bits.* |= other_bits;
    }

    pub static fn bitXor(bits: *u128, other_bits: u128) {
        bits.* ^= other_bits;
    }

    pub static fn invert(bits: *u128) {
        bits.* = ~bits.*;
    }

    pub static fn makeMask(shift: usize): u128 {
        if (shift >= BITS) return MAX;
        return std.math.shl(u128, 1, shift) - 1;
    }

    pub static fn bitSize(): usize {
        return BITS;
    }

    pub static fn toHex(allocator: std.mem.Allocator, bits: u128): ![]u8 {
        return std.fmt.allocPrint(allocator, "{x}", .{ bits });
    }
}
