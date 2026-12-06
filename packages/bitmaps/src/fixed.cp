// Compact fixed-size Bitmap types with exact minimal backing stores (bool, u8..u128, [2..8]u128)
// and SIMD load helpers (`loadM128i`, `loadM256i`) mirroring `bitmaps::Bitmap<N>` and `x86_arch`.

const std = @import("std");
import { BitOpsBool, BitOpsU8, BitOpsU16, BitOpsU32, BitOpsU64, BitOpsU128 } from "./bitops_small.cp";
import { BitOpsWords, BitOpsBig2, BitOpsBig3, BitOpsBig4, BitOpsBig5, BitOpsBig6, BitOpsBig7, BitOpsBig8 } from "./bitops_big.cp";
import { M128i, M256i } from "./types.cp";

/// 1-bit bitmap backed by `bool` (`Bitmap<1>`).
pub struct Bitmap1 {
    pub data: bool = false;

    pub static fn new(): Bitmap1 { return Bitmap1 { data: false }; }
    pub static fn mask(bits: usize): Bitmap1 { return Bitmap1 { data: BitOpsBool.makeMask(bits) }; }
    pub static fn fromValue(val: bool): Bitmap1 { return Bitmap1 { data: val }; }
    pub fn intoValue(): bool { return _.data; }
    pub fn len(): usize { return BitOpsBool.len(_.data); }
    pub fn isEmpty(): bool { return !_.data; }
    pub fn isFull(): bool { return _.data; }
    pub fn get(index: usize): bool { return BitOpsBool.get(_.data, index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsBool.set(&_.data, index, value); }
    pub fn firstIndex(): usize? { return BitOpsBool.firstIndex(_.data); }
    pub fn lastIndex(): usize? { return BitOpsBool.lastIndex(_.data); }
    pub fn firstFalseIndex(): usize? { return BitOpsBool.firstFalseIndex(_.data); }
    pub fn lastFalseIndex(): usize? { return BitOpsBool.lastFalseIndex(_.data); }
    pub fn nextIndex(index: usize): usize? { return BitOpsBool.nextIndex(_.data, index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsBool.prevIndex(_.data, index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsBool.nextFalseIndex(_.data, index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsBool.prevFalseIndex(_.data, index); }
    pub fn invert(*_) { BitOpsBool.invert(&_.data); }
    pub fn bitAnd(rhs: Bitmap1): Bitmap1 { return Bitmap1 { data: _.data && rhs.data }; }
    pub fn bitOr(rhs: Bitmap1): Bitmap1 { return Bitmap1 { data: _.data || rhs.data }; }
    pub fn bitXor(rhs: Bitmap1): Bitmap1 { return Bitmap1 { data: _.data != rhs.data }; }
    pub fn bitNot(): Bitmap1 { return Bitmap1 { data: !_.data }; }
    pub fn eql(other: Bitmap1): bool { return _.data == other.data; }
}

/// 8-bit bitmap backed by `u8` (`Bitmap<8>`).
pub struct Bitmap8 {
    pub data: u8 = 0;

    pub static fn new(): Bitmap8 { return Bitmap8 { data: 0 }; }
    pub static fn mask(bits: usize): Bitmap8 { return Bitmap8 { data: BitOpsU8.makeMask(bits) }; }
    pub static fn fromValue(val: u8): Bitmap8 { return Bitmap8 { data: val }; }
    pub fn intoValue(): u8 { return _.data; }
    pub fn len(): usize { return BitOpsU8.len(_.data); }
    pub fn isEmpty(): bool { return _.data == 0; }
    pub fn isFull(): bool { return _.data == BitOpsU8.MAX; }
    pub fn get(index: usize): bool { return BitOpsU8.get(_.data, index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsU8.set(&_.data, index, value); }
    pub fn firstIndex(): usize? { return BitOpsU8.firstIndex(_.data); }
    pub fn lastIndex(): usize? { return BitOpsU8.lastIndex(_.data); }
    pub fn firstFalseIndex(): usize? { return BitOpsU8.firstFalseIndex(_.data); }
    pub fn lastFalseIndex(): usize? { return BitOpsU8.lastFalseIndex(_.data); }
    pub fn nextIndex(index: usize): usize? { return BitOpsU8.nextIndex(_.data, index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsU8.prevIndex(_.data, index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsU8.nextFalseIndex(_.data, index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsU8.prevFalseIndex(_.data, index); }
    pub fn invert(*_) { BitOpsU8.invert(&_.data); }
    pub fn bitAnd(rhs: Bitmap8): Bitmap8 { return Bitmap8 { data: _.data & rhs.data }; }
    pub fn bitOr(rhs: Bitmap8): Bitmap8 { return Bitmap8 { data: _.data | rhs.data }; }
    pub fn bitXor(rhs: Bitmap8): Bitmap8 { return Bitmap8 { data: _.data ^ rhs.data }; }
    pub fn bitNot(): Bitmap8 { return Bitmap8 { data: ~_.data }; }
    pub fn eql(other: Bitmap8): bool { return _.data == other.data; }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsU8.toHex(allocator, _.data); }
}

/// 16-bit bitmap backed by `u16` (`Bitmap<16>`).
pub struct Bitmap16 {
    pub data: u16 = 0;

    pub static fn new(): Bitmap16 { return Bitmap16 { data: 0 }; }
    pub static fn mask(bits: usize): Bitmap16 { return Bitmap16 { data: BitOpsU16.makeMask(bits) }; }
    pub static fn fromValue(val: u16): Bitmap16 { return Bitmap16 { data: val }; }
    pub fn intoValue(): u16 { return _.data; }
    pub fn len(): usize { return BitOpsU16.len(_.data); }
    pub fn isEmpty(): bool { return _.data == 0; }
    pub fn isFull(): bool { return _.data == BitOpsU16.MAX; }
    pub fn get(index: usize): bool { return BitOpsU16.get(_.data, index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsU16.set(&_.data, index, value); }
    pub fn firstIndex(): usize? { return BitOpsU16.firstIndex(_.data); }
    pub fn lastIndex(): usize? { return BitOpsU16.lastIndex(_.data); }
    pub fn firstFalseIndex(): usize? { return BitOpsU16.firstFalseIndex(_.data); }
    pub fn lastFalseIndex(): usize? { return BitOpsU16.lastFalseIndex(_.data); }
    pub fn nextIndex(index: usize): usize? { return BitOpsU16.nextIndex(_.data, index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsU16.prevIndex(_.data, index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsU16.nextFalseIndex(_.data, index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsU16.prevFalseIndex(_.data, index); }
    pub fn invert(*_) { BitOpsU16.invert(&_.data); }
    pub fn bitAnd(rhs: Bitmap16): Bitmap16 { return Bitmap16 { data: _.data & rhs.data }; }
    pub fn bitOr(rhs: Bitmap16): Bitmap16 { return Bitmap16 { data: _.data | rhs.data }; }
    pub fn bitXor(rhs: Bitmap16): Bitmap16 { return Bitmap16 { data: _.data ^ rhs.data }; }
    pub fn bitNot(): Bitmap16 { return Bitmap16 { data: ~_.data }; }
    pub fn eql(other: Bitmap16): bool { return _.data == other.data; }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsU16.toHex(allocator, _.data); }
}

/// 32-bit bitmap backed by `u32` (`Bitmap<32>`).
pub struct Bitmap32 {
    pub data: u32 = 0;

    pub static fn new(): Bitmap32 { return Bitmap32 { data: 0 }; }
    pub static fn mask(bits: usize): Bitmap32 { return Bitmap32 { data: BitOpsU32.makeMask(bits) }; }
    pub static fn fromValue(val: u32): Bitmap32 { return Bitmap32 { data: val }; }
    pub fn intoValue(): u32 { return _.data; }
    pub fn len(): usize { return BitOpsU32.len(_.data); }
    pub fn isEmpty(): bool { return _.data == 0; }
    pub fn isFull(): bool { return _.data == BitOpsU32.MAX; }
    pub fn get(index: usize): bool { return BitOpsU32.get(_.data, index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsU32.set(&_.data, index, value); }
    pub fn firstIndex(): usize? { return BitOpsU32.firstIndex(_.data); }
    pub fn lastIndex(): usize? { return BitOpsU32.lastIndex(_.data); }
    pub fn firstFalseIndex(): usize? { return BitOpsU32.firstFalseIndex(_.data); }
    pub fn lastFalseIndex(): usize? { return BitOpsU32.lastFalseIndex(_.data); }
    pub fn nextIndex(index: usize): usize? { return BitOpsU32.nextIndex(_.data, index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsU32.prevIndex(_.data, index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsU32.nextFalseIndex(_.data, index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsU32.prevFalseIndex(_.data, index); }
    pub fn invert(*_) { BitOpsU32.invert(&_.data); }
    pub fn bitAnd(rhs: Bitmap32): Bitmap32 { return Bitmap32 { data: _.data & rhs.data }; }
    pub fn bitOr(rhs: Bitmap32): Bitmap32 { return Bitmap32 { data: _.data | rhs.data }; }
    pub fn bitXor(rhs: Bitmap32): Bitmap32 { return Bitmap32 { data: _.data ^ rhs.data }; }
    pub fn bitNot(): Bitmap32 { return Bitmap32 { data: ~_.data }; }
    pub fn eql(other: Bitmap32): bool { return _.data == other.data; }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsU32.toHex(allocator, _.data); }
}

/// 64-bit bitmap backed by `u64` (`Bitmap<64>`).
pub struct Bitmap64 {
    pub data: u64 = 0;

    pub static fn new(): Bitmap64 { return Bitmap64 { data: 0 }; }
    pub static fn mask(bits: usize): Bitmap64 { return Bitmap64 { data: BitOpsU64.makeMask(bits) }; }
    pub static fn fromValue(val: u64): Bitmap64 { return Bitmap64 { data: val }; }
    pub fn intoValue(): u64 { return _.data; }
    pub fn len(): usize { return BitOpsU64.len(_.data); }
    pub fn isEmpty(): bool { return _.data == 0; }
    pub fn isFull(): bool { return _.data == BitOpsU64.MAX; }
    pub fn get(index: usize): bool { return BitOpsU64.get(_.data, index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsU64.set(&_.data, index, value); }
    pub fn firstIndex(): usize? { return BitOpsU64.firstIndex(_.data); }
    pub fn lastIndex(): usize? { return BitOpsU64.lastIndex(_.data); }
    pub fn firstFalseIndex(): usize? { return BitOpsU64.firstFalseIndex(_.data); }
    pub fn lastFalseIndex(): usize? { return BitOpsU64.lastFalseIndex(_.data); }
    pub fn nextIndex(index: usize): usize? { return BitOpsU64.nextIndex(_.data, index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsU64.prevIndex(_.data, index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsU64.nextFalseIndex(_.data, index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsU64.prevFalseIndex(_.data, index); }
    pub fn invert(*_) { BitOpsU64.invert(&_.data); }
    pub fn bitAnd(rhs: Bitmap64): Bitmap64 { return Bitmap64 { data: _.data & rhs.data }; }
    pub fn bitOr(rhs: Bitmap64): Bitmap64 { return Bitmap64 { data: _.data | rhs.data }; }
    pub fn bitXor(rhs: Bitmap64): Bitmap64 { return Bitmap64 { data: _.data ^ rhs.data }; }
    pub fn bitNot(): Bitmap64 { return Bitmap64 { data: ~_.data }; }
    pub fn eql(other: Bitmap64): bool { return _.data == other.data; }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsU64.toHex(allocator, _.data); }
}

/// 128-bit bitmap backed by `u128` (`Bitmap<128>`) with `loadM128i` / `fromM128i`.
pub struct Bitmap128 {
    pub data: u128 = 0;

    pub static fn new(): Bitmap128 { return Bitmap128 { data: 0 }; }
    pub static fn mask(bits: usize): Bitmap128 { return Bitmap128 { data: BitOpsU128.makeMask(bits) }; }
    pub static fn fromValue(val: u128): Bitmap128 { return Bitmap128 { data: val }; }
    pub static fn fromM128i(vec: M128i): Bitmap128 { return Bitmap128 { data: vec.toU128() }; }
    pub fn intoValue(): u128 { return _.data; }
    pub fn loadM128i(): M128i { return M128i.fromU128(_.data); }
    pub fn len(): usize { return BitOpsU128.len(_.data); }
    pub fn isEmpty(): bool { return _.data == 0; }
    pub fn isFull(): bool { return _.data == BitOpsU128.MAX; }
    pub fn get(index: usize): bool { return BitOpsU128.get(_.data, index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsU128.set(&_.data, index, value); }
    pub fn firstIndex(): usize? { return BitOpsU128.firstIndex(_.data); }
    pub fn lastIndex(): usize? { return BitOpsU128.lastIndex(_.data); }
    pub fn firstFalseIndex(): usize? { return BitOpsU128.firstFalseIndex(_.data); }
    pub fn lastFalseIndex(): usize? { return BitOpsU128.lastFalseIndex(_.data); }
    pub fn nextIndex(index: usize): usize? { return BitOpsU128.nextIndex(_.data, index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsU128.prevIndex(_.data, index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsU128.nextFalseIndex(_.data, index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsU128.prevFalseIndex(_.data, index); }
    pub fn invert(*_) { BitOpsU128.invert(&_.data); }
    pub fn bitAnd(rhs: Bitmap128): Bitmap128 { return Bitmap128 { data: _.data & rhs.data }; }
    pub fn bitOr(rhs: Bitmap128): Bitmap128 { return Bitmap128 { data: _.data | rhs.data }; }
    pub fn bitXor(rhs: Bitmap128): Bitmap128 { return Bitmap128 { data: _.data ^ rhs.data }; }
    pub fn bitNot(): Bitmap128 { return Bitmap128 { data: ~_.data }; }
    pub fn eql(other: Bitmap128): bool { return _.data == other.data; }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsU128.toHex(allocator, _.data); }
}

/// 256-bit bitmap backed by `[2]u128` (`Bitmap<256>`) with `loadM128i` and `loadM256i`.
pub struct Bitmap256 {
    pub data: [2]u128 = [0, 0];

    pub static fn new(): Bitmap256 { return Bitmap256 { data: [0, 0] }; }
    pub static fn mask(bits: usize): Bitmap256 { return Bitmap256 { data: BitOpsBig2.makeMask(bits) }; }
    pub static fn fromValue(val: [2]u128): Bitmap256 { return Bitmap256 { data: val }; }
    pub static fn fromM256i(vec: M256i): Bitmap256 { return Bitmap256 { data: vec.toU128x2() }; }
    pub fn intoValue(): [2]u128 { return _.data; }
    pub fn loadM128i(): [2]M128i { return [M128i.fromU128(_.data[0]), M128i.fromU128(_.data[1])]; }
    pub fn loadM256i(): M256i { return M256i.fromU128x2(_.data); }
    pub fn len(): usize { return BitOpsWords.len(_.data[0..2]); }
    pub fn isEmpty(): bool { return _.firstIndex() == null; }
    pub fn isFull(): bool { return _.firstFalseIndex() == null; }
    pub fn get(index: usize): bool { return BitOpsWords.get(_.data[0..2], index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsWords.set(_.data[0..2], index, value); }
    pub fn firstIndex(): usize? { return BitOpsWords.firstIndex(_.data[0..2]); }
    pub fn lastIndex(): usize? { return BitOpsWords.lastIndex(_.data[0..2]); }
    pub fn firstFalseIndex(): usize? { return BitOpsWords.firstFalseIndex(_.data[0..2]); }
    pub fn lastFalseIndex(): usize? { return BitOpsWords.lastFalseIndex(_.data[0..2]); }
    pub fn nextIndex(index: usize): usize? { return BitOpsWords.nextIndex(_.data[0..2], index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsWords.prevIndex(_.data[0..2], index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsWords.nextFalseIndex(_.data[0..2], index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsWords.prevFalseIndex(_.data[0..2], index); }
    pub fn invert(*_) { BitOpsWords.invert(_.data[0..2]); }
    pub fn bitAnd(rhs: Bitmap256): Bitmap256 { return Bitmap256 { data: [_.data[0] & rhs.data[0], _.data[1] & rhs.data[1]] }; }
    pub fn bitOr(rhs: Bitmap256): Bitmap256 { return Bitmap256 { data: [_.data[0] | rhs.data[0], _.data[1] | rhs.data[1]] }; }
    pub fn bitXor(rhs: Bitmap256): Bitmap256 { return Bitmap256 { data: [_.data[0] ^ rhs.data[0], _.data[1] ^ rhs.data[1]] }; }
    pub fn bitNot(): Bitmap256 { return Bitmap256 { data: [~_.data[0], ~_.data[1]] }; }
    pub fn eql(other: Bitmap256): bool { return _.data[0] == other.data[0] && _.data[1] == other.data[1]; }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsWords.toHex(allocator, _.data[0..2]); }
}

/// 384-bit bitmap backed by `[3]u128` (`Bitmap<384>`).
pub struct Bitmap384 {
    pub data: [3]u128 = [0, 0, 0];

    pub static fn new(): Bitmap384 { return Bitmap384 { data: [0, 0, 0] }; }
    pub static fn mask(bits: usize): Bitmap384 { return Bitmap384 { data: BitOpsBig3.makeMask(bits) }; }
    pub static fn fromValue(val: [3]u128): Bitmap384 { return Bitmap384 { data: val }; }
    pub fn intoValue(): [3]u128 { return _.data; }
    pub fn len(): usize { return BitOpsWords.len(_.data[0..3]); }
    pub fn isEmpty(): bool { return _.firstIndex() == null; }
    pub fn isFull(): bool { return _.firstFalseIndex() == null; }
    pub fn get(index: usize): bool { return BitOpsWords.get(_.data[0..3], index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsWords.set(_.data[0..3], index, value); }
    pub fn firstIndex(): usize? { return BitOpsWords.firstIndex(_.data[0..3]); }
    pub fn lastIndex(): usize? { return BitOpsWords.lastIndex(_.data[0..3]); }
    pub fn firstFalseIndex(): usize? { return BitOpsWords.firstFalseIndex(_.data[0..3]); }
    pub fn lastFalseIndex(): usize? { return BitOpsWords.lastFalseIndex(_.data[0..3]); }
    pub fn nextIndex(index: usize): usize? { return BitOpsWords.nextIndex(_.data[0..3], index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsWords.prevIndex(_.data[0..3], index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsWords.nextFalseIndex(_.data[0..3], index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsWords.prevFalseIndex(_.data[0..3], index); }
    pub fn invert(*_) { BitOpsWords.invert(_.data[0..3]); }
    pub fn eql(other: Bitmap384): bool {
        return _.data[0] == other.data[0] && _.data[1] == other.data[1] && _.data[2] == other.data[2];
    }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsWords.toHex(allocator, _.data[0..3]); }
}

/// 512-bit bitmap backed by `[4]u128` (`Bitmap<512>`) with `loadM128i` and `loadM256i`.
pub struct Bitmap512 {
    pub data: [4]u128 = [0, 0, 0, 0];

    pub static fn new(): Bitmap512 { return Bitmap512 { data: [0, 0, 0, 0] }; }
    pub static fn mask(bits: usize): Bitmap512 { return Bitmap512 { data: BitOpsBig4.makeMask(bits) }; }
    pub static fn fromValue(val: [4]u128): Bitmap512 { return Bitmap512 { data: val }; }
    pub fn intoValue(): [4]u128 { return _.data; }
    pub fn loadM128i(): [4]M128i {
        return [
            M128i.fromU128(_.data[0]),
            M128i.fromU128(_.data[1]),
            M128i.fromU128(_.data[2]),
            M128i.fromU128(_.data[3]),
        ];
    }
    pub fn loadM256i(): [2]M256i {
        return [
            M256i.fromU128x2([_.data[0], _.data[1]]),
            M256i.fromU128x2([_.data[2], _.data[3]]),
        ];
    }
    pub fn len(): usize { return BitOpsWords.len(_.data[0..4]); }
    pub fn isEmpty(): bool { return _.firstIndex() == null; }
    pub fn isFull(): bool { return _.firstFalseIndex() == null; }
    pub fn get(index: usize): bool { return BitOpsWords.get(_.data[0..4], index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsWords.set(_.data[0..4], index, value); }
    pub fn firstIndex(): usize? { return BitOpsWords.firstIndex(_.data[0..4]); }
    pub fn lastIndex(): usize? { return BitOpsWords.lastIndex(_.data[0..4]); }
    pub fn firstFalseIndex(): usize? { return BitOpsWords.firstFalseIndex(_.data[0..4]); }
    pub fn lastFalseIndex(): usize? { return BitOpsWords.lastFalseIndex(_.data[0..4]); }
    pub fn nextIndex(index: usize): usize? { return BitOpsWords.nextIndex(_.data[0..4], index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsWords.prevIndex(_.data[0..4], index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsWords.nextFalseIndex(_.data[0..4], index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsWords.prevFalseIndex(_.data[0..4], index); }
    pub fn invert(*_) { BitOpsWords.invert(_.data[0..4]); }
    pub fn eql(other: Bitmap512): bool {
        return _.data[0] == other.data[0]
            && _.data[1] == other.data[1]
            && _.data[2] == other.data[2]
            && _.data[3] == other.data[3];
    }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsWords.toHex(allocator, _.data[0..4]); }
}

/// 640-bit bitmap backed by `[5]u128` (`Bitmap<640>`).
pub struct Bitmap640 {
    pub data: [5]u128 = [0, 0, 0, 0, 0];

    pub static fn new(): Bitmap640 { return Bitmap640 { data: [0, 0, 0, 0, 0] }; }
    pub static fn mask(bits: usize): Bitmap640 { return Bitmap640 { data: BitOpsBig5.makeMask(bits) }; }
    pub static fn fromValue(val: [5]u128): Bitmap640 { return Bitmap640 { data: val }; }
    pub fn intoValue(): [5]u128 { return _.data; }
    pub fn len(): usize { return BitOpsWords.len(_.data[0..5]); }
    pub fn isEmpty(): bool { return _.firstIndex() == null; }
    pub fn isFull(): bool { return _.firstFalseIndex() == null; }
    pub fn get(index: usize): bool { return BitOpsWords.get(_.data[0..5], index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsWords.set(_.data[0..5], index, value); }
    pub fn firstIndex(): usize? { return BitOpsWords.firstIndex(_.data[0..5]); }
    pub fn lastIndex(): usize? { return BitOpsWords.lastIndex(_.data[0..5]); }
    pub fn firstFalseIndex(): usize? { return BitOpsWords.firstFalseIndex(_.data[0..5]); }
    pub fn lastFalseIndex(): usize? { return BitOpsWords.lastFalseIndex(_.data[0..5]); }
    pub fn nextIndex(index: usize): usize? { return BitOpsWords.nextIndex(_.data[0..5], index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsWords.prevIndex(_.data[0..5], index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsWords.nextFalseIndex(_.data[0..5], index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsWords.prevFalseIndex(_.data[0..5], index); }
    pub fn invert(*_) { BitOpsWords.invert(_.data[0..5]); }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsWords.toHex(allocator, _.data[0..5]); }
}

/// 768-bit bitmap backed by `[6]u128` (`Bitmap<768>`) with `loadM128i` and `loadM256i`.
pub struct Bitmap768 {
    pub data: [6]u128 = [0, 0, 0, 0, 0, 0];

    pub static fn new(): Bitmap768 { return Bitmap768 { data: [0, 0, 0, 0, 0, 0] }; }
    pub static fn mask(bits: usize): Bitmap768 { return Bitmap768 { data: BitOpsBig6.makeMask(bits) }; }
    pub static fn fromValue(val: [6]u128): Bitmap768 { return Bitmap768 { data: val }; }
    pub fn intoValue(): [6]u128 { return _.data; }
    pub fn loadM128i(): [6]M128i {
        return [
            M128i.fromU128(_.data[0]),
            M128i.fromU128(_.data[1]),
            M128i.fromU128(_.data[2]),
            M128i.fromU128(_.data[3]),
            M128i.fromU128(_.data[4]),
            M128i.fromU128(_.data[5]),
        ];
    }
    pub fn loadM256i(): [3]M256i {
        return [
            M256i.fromU128x2([_.data[0], _.data[1]]),
            M256i.fromU128x2([_.data[2], _.data[3]]),
            M256i.fromU128x2([_.data[4], _.data[5]]),
        ];
    }
    pub fn len(): usize { return BitOpsWords.len(_.data[0..6]); }
    pub fn isEmpty(): bool { return _.firstIndex() == null; }
    pub fn isFull(): bool { return _.firstFalseIndex() == null; }
    pub fn get(index: usize): bool { return BitOpsWords.get(_.data[0..6], index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsWords.set(_.data[0..6], index, value); }
    pub fn firstIndex(): usize? { return BitOpsWords.firstIndex(_.data[0..6]); }
    pub fn lastIndex(): usize? { return BitOpsWords.lastIndex(_.data[0..6]); }
    pub fn firstFalseIndex(): usize? { return BitOpsWords.firstFalseIndex(_.data[0..6]); }
    pub fn lastFalseIndex(): usize? { return BitOpsWords.lastFalseIndex(_.data[0..6]); }
    pub fn nextIndex(index: usize): usize? { return BitOpsWords.nextIndex(_.data[0..6], index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsWords.prevIndex(_.data[0..6], index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsWords.nextFalseIndex(_.data[0..6], index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsWords.prevFalseIndex(_.data[0..6], index); }
    pub fn invert(*_) { BitOpsWords.invert(_.data[0..6]); }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsWords.toHex(allocator, _.data[0..6]); }
}

/// 896-bit bitmap backed by `[7]u128` (`Bitmap<896>`).
pub struct Bitmap896 {
    pub data: [7]u128 = [0, 0, 0, 0, 0, 0, 0];

    pub static fn new(): Bitmap896 { return Bitmap896 { data: [0, 0, 0, 0, 0, 0, 0] }; }
    pub static fn mask(bits: usize): Bitmap896 { return Bitmap896 { data: BitOpsBig7.makeMask(bits) }; }
    pub static fn fromValue(val: [7]u128): Bitmap896 { return Bitmap896 { data: val }; }
    pub fn intoValue(): [7]u128 { return _.data; }
    pub fn len(): usize { return BitOpsWords.len(_.data[0..7]); }
    pub fn isEmpty(): bool { return _.firstIndex() == null; }
    pub fn isFull(): bool { return _.firstFalseIndex() == null; }
    pub fn get(index: usize): bool { return BitOpsWords.get(_.data[0..7], index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsWords.set(_.data[0..7], index, value); }
    pub fn firstIndex(): usize? { return BitOpsWords.firstIndex(_.data[0..7]); }
    pub fn lastIndex(): usize? { return BitOpsWords.lastIndex(_.data[0..7]); }
    pub fn firstFalseIndex(): usize? { return BitOpsWords.firstFalseIndex(_.data[0..7]); }
    pub fn lastFalseIndex(): usize? { return BitOpsWords.lastFalseIndex(_.data[0..7]); }
    pub fn nextIndex(index: usize): usize? { return BitOpsWords.nextIndex(_.data[0..7], index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsWords.prevIndex(_.data[0..7], index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsWords.nextFalseIndex(_.data[0..7], index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsWords.prevFalseIndex(_.data[0..7], index); }
    pub fn invert(*_) { BitOpsWords.invert(_.data[0..7]); }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsWords.toHex(allocator, _.data[0..7]); }
}

/// 1024-bit bitmap backed by `[8]u128` (`Bitmap<1024>`) with `loadM128i` and `loadM256i`.
pub struct Bitmap1024 {
    pub data: [8]u128 = [0, 0, 0, 0, 0, 0, 0, 0];

    pub static fn new(): Bitmap1024 { return Bitmap1024 { data: [0, 0, 0, 0, 0, 0, 0, 0] }; }
    pub static fn mask(bits: usize): Bitmap1024 { return Bitmap1024 { data: BitOpsBig8.makeMask(bits) }; }
    pub static fn fromValue(val: [8]u128): Bitmap1024 { return Bitmap1024 { data: val }; }
    pub fn intoValue(): [8]u128 { return _.data; }
    pub fn loadM128i(): [8]M128i {
        return [
            M128i.fromU128(_.data[0]),
            M128i.fromU128(_.data[1]),
            M128i.fromU128(_.data[2]),
            M128i.fromU128(_.data[3]),
            M128i.fromU128(_.data[4]),
            M128i.fromU128(_.data[5]),
            M128i.fromU128(_.data[6]),
            M128i.fromU128(_.data[7]),
        ];
    }
    pub fn loadM256i(): [4]M256i {
        return [
            M256i.fromU128x2([_.data[0], _.data[1]]),
            M256i.fromU128x2([_.data[2], _.data[3]]),
            M256i.fromU128x2([_.data[4], _.data[5]]),
            M256i.fromU128x2([_.data[6], _.data[7]]),
        ];
    }
    pub fn len(): usize { return BitOpsWords.len(_.data[0..8]); }
    pub fn isEmpty(): bool { return _.firstIndex() == null; }
    pub fn isFull(): bool { return _.firstFalseIndex() == null; }
    pub fn get(index: usize): bool { return BitOpsWords.get(_.data[0..8], index); }
    pub fn set(*_, index: usize, value: bool): bool { return BitOpsWords.set(_.data[0..8], index, value); }
    pub fn firstIndex(): usize? { return BitOpsWords.firstIndex(_.data[0..8]); }
    pub fn lastIndex(): usize? { return BitOpsWords.lastIndex(_.data[0..8]); }
    pub fn firstFalseIndex(): usize? { return BitOpsWords.firstFalseIndex(_.data[0..8]); }
    pub fn lastFalseIndex(): usize? { return BitOpsWords.lastFalseIndex(_.data[0..8]); }
    pub fn nextIndex(index: usize): usize? { return BitOpsWords.nextIndex(_.data[0..8], index); }
    pub fn prevIndex(index: usize): usize? { return BitOpsWords.prevIndex(_.data[0..8], index); }
    pub fn nextFalseIndex(index: usize): usize? { return BitOpsWords.nextFalseIndex(_.data[0..8], index); }
    pub fn prevFalseIndex(index: usize): usize? { return BitOpsWords.prevFalseIndex(_.data[0..8], index); }
    pub fn invert(*_) { BitOpsWords.invert(_.data[0..8]); }
    pub fn toHex(allocator: std.mem.Allocator): ![]u8 { return BitOpsWords.toHex(allocator, _.data[0..8]); }
}
