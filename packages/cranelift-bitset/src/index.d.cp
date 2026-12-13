// Type definitions for CP

export class ScalarIterU8 {
    bitset: ScalarBitSetU8,
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn len(): usize;
}

export class ScalarBitSetU8 {
    bits: u8,
    fn new(): ScalarBitSetU8;
    fn fromBits(bits: u8): ScalarBitSetU8;
    fn fromRange(lo: u8, hi: u8): ScalarBitSetU8;
    fn capacity(): u8;
    fn len(): u8;
    fn isEmpty(): bool;
    fn contains(i: u8): bool;
    fn insert(_: auto, i: u8): bool;
    fn remove(_: auto, i: u8): bool;
    fn clear(_: auto);
    fn min(): u8?;
    fn max(): u8?;
    fn popMin(_: auto): u8?;
    fn popMax(_: auto): u8?;
    fn eql(other: ScalarBitSetU8): bool;
    fn iter(): ScalarIterU8;
}

export class ScalarIterU16 {
    bitset: ScalarBitSetU16,
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn len(): usize;
}

export class ScalarBitSetU16 {
    bits: u16,
    fn new(): ScalarBitSetU16;
    fn fromBits(bits: u16): ScalarBitSetU16;
    fn fromRange(lo: u8, hi: u8): ScalarBitSetU16;
    fn capacity(): u8;
    fn len(): u8;
    fn isEmpty(): bool;
    fn contains(i: u8): bool;
    fn insert(_: auto, i: u8): bool;
    fn remove(_: auto, i: u8): bool;
    fn clear(_: auto);
    fn min(): u8?;
    fn max(): u8?;
    fn popMin(_: auto): u8?;
    fn popMax(_: auto): u8?;
    fn eql(other: ScalarBitSetU16): bool;
    fn iter(): ScalarIterU16;
}

export class ScalarIterU32 {
    bitset: ScalarBitSetU32,
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn len(): usize;
}

export class ScalarBitSetU32 {
    bits: u32,
    fn new(): ScalarBitSetU32;
    fn fromBits(bits: u32): ScalarBitSetU32;
    fn fromRange(lo: u8, hi: u8): ScalarBitSetU32;
    fn capacity(): u8;
    fn len(): u8;
    fn isEmpty(): bool;
    fn contains(i: u8): bool;
    fn insert(_: auto, i: u8): bool;
    fn remove(_: auto, i: u8): bool;
    fn clear(_: auto);
    fn min(): u8?;
    fn max(): u8?;
    fn popMin(_: auto): u8?;
    fn popMax(_: auto): u8?;
    fn eql(other: ScalarBitSetU32): bool;
    fn iter(): ScalarIterU32;
}

export class ScalarIterU64 {
    bitset: ScalarBitSetU64,
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn len(): usize;
}

export class ScalarBitSetU64 {
    bits: u64,
    fn new(): ScalarBitSetU64;
    fn fromBits(bits: u64): ScalarBitSetU64;
    fn fromRange(lo: u8, hi: u8): ScalarBitSetU64;
    fn capacity(): u8;
    fn len(): u8;
    fn isEmpty(): bool;
    fn contains(i: u8): bool;
    fn insert(_: auto, i: u8): bool;
    fn remove(_: auto, i: u8): bool;
    fn clear(_: auto);
    fn min(): u8?;
    fn max(): u8?;
    fn popMin(_: auto): u8?;
    fn popMax(_: auto): u8?;
    fn eql(other: ScalarBitSetU64): bool;
    fn iter(): ScalarIterU64;
}

export class ScalarIterU128 {
    bitset: ScalarBitSetU128,
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn len(): usize;
}

export class ScalarBitSetU128 {
    bits: u128,
    fn new(): ScalarBitSetU128;
    fn fromBits(bits: u128): ScalarBitSetU128;
    fn fromRange(lo: u8, hi: u8): ScalarBitSetU128;
    fn capacity(): u8;
    fn len(): u8;
    fn isEmpty(): bool;
    fn contains(i: u8): bool;
    fn insert(_: auto, i: u8): bool;
    fn remove(_: auto, i: u8): bool;
    fn clear(_: auto);
    fn min(): u8?;
    fn max(): u8?;
    fn popMin(_: auto): u8?;
    fn popMax(_: auto): u8?;
    fn eql(other: ScalarBitSetU128): bool;
    fn iter(): ScalarIterU128;
}

export class ScalarIterUsize {
    bitset: ScalarBitSetUsize,
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn len(): usize;
}

export class ScalarBitSetUsize {
    bits: usize,
    fn new(): ScalarBitSetUsize;
    fn fromBits(bits: usize): ScalarBitSetUsize;
    fn capacity(): u8;
    fn fromRange(lo: u8, hi: u8): ScalarBitSetUsize;
    fn len(): u8;
    fn isEmpty(): bool;
    fn contains(i: u8): bool;
    fn insert(_: auto, i: u8): bool;
    fn remove(_: auto, i: u8): bool;
    fn clear(_: auto);
    fn min(): u8?;
    fn max(): u8?;
    fn popMin(_: auto): u8?;
    fn popMax(_: auto): u8?;
    fn eql(other: ScalarBitSetUsize): bool;
    fn iter(): ScalarIterUsize;
}

export class CompoundIter {
    elems: &[]ScalarBitSetUsize,
    word: usize,
    sub: ScalarIterUsize?,
    fn next(_: auto): usize?;
}

export class CompoundScalarIter {
    elems: &[]ScalarBitSetUsize,
    idx: usize,
    nwords: usize,
    fn next(_: auto): ScalarBitSetUsize?;
}

export class CompoundBitSet {
    allocator: std.mem.Allocator,
    elems: []ScalarBitSetUsize,
    max_val: u32?,
    fn new(allocator: std.mem.Allocator): CompoundBitSet;
    fn tryWithCapacity(allocator: std.mem.Allocator, cap: usize): !CompoundBitSet;
    fn deinit(_: auto);
    fn clone(): !CompoundBitSet;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn wordAndBit(i: usize): WordAndBit;
    fn elem(word: usize, bit: u8): usize;
    fn contains(i: usize): bool;
    fn tryEnsureCapacity(_: auto, n: usize): !void;
    fn insert(_: auto, i: usize): !bool;
    fn updateMax(_: auto, word_of_old_max: usize);
    fn remove(_: auto, i: usize): bool;
    fn max(): usize?;
    fn pop(_: auto): usize?;
    fn clear(_: auto);
    fn eql(other: CompoundBitSet): bool;
    fn iter(): CompoundIter;
    fn iterScalars(): CompoundScalarIter;
}

export class CompoundIterU32 {
    elems: &[]ScalarBitSetU32,
    word: usize,
    sub: ScalarIterU32?,
    fn next(_: auto): usize?;
}

export class CompoundScalarIterU32 {
    elems: &[]ScalarBitSetU32,
    idx: usize,
    nwords: usize,
    fn next(_: auto): ScalarBitSetU32?;
}

export class CompoundBitSetU32 {
    allocator: std.mem.Allocator,
    elems: []ScalarBitSetU32,
    max_val: u32?,
    fn new(allocator: std.mem.Allocator): CompoundBitSetU32;
    fn tryWithCapacity(allocator: std.mem.Allocator, cap: usize): !CompoundBitSetU32;
    fn deinit(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn wordAndBit(i: usize): WordAndBit;
    fn elem(word: usize, bit: u8): usize;
    fn contains(i: usize): bool;
    fn tryEnsureCapacity(_: auto, n: usize): !void;
    fn insert(_: auto, i: usize): !bool;
    fn updateMax(_: auto, word_of_old_max: usize);
    fn remove(_: auto, i: usize): bool;
    fn max(): usize?;
    fn pop(_: auto): usize?;
    fn clear(_: auto);
    fn iter(): CompoundIterU32;
    fn iterScalars(): CompoundScalarIterU32;
}

