// Type definitions for CP

export class OutOfMemory {
    requested: usize,
    fn init(requested: usize): OutOfMemory;
    fn requestedBytes(): usize;
}

export enum GetDisjointMutError {
    IndexOutOfBounds = 0,
    OverlappingIndices = 1
}

export trait EntityRef {
    fn index(): usize;
}

export trait ReservedValue {
    fn isReservedValue(): bool;
}

export fn EntityRange(comptime E: type): type;
export class SizeHint {
    lower: usize,
    upper: usize?,
    fn exact(n: usize): SizeHint;
}

export fn IterEntityRange(comptime E: type): type;
export fn iterEntityRange(comptime E: type, range: EntityRange(E)): IterEntityRange(E);
export fn EntityType(comptime display_prefix: &[]u8, comptime tag: u32): type;
export fn PackedOption(comptime T: type): type;
export fn Keys(comptime K: type): type;
export fn KeyValue(comptime K: type, comptime V: type): type;
export fn KeyValueRef(comptime K: type, comptime V: type): type;
export fn KeyValueMut(comptime K: type, comptime V: type): type;
export fn Iter(comptime K: type, comptime V: type): type;
export fn IterMut(comptime K: type, comptime V: type): type;
export fn IntoIter(comptime K: type, comptime V: type): type;
export fn BoxedSlice(comptime K: type, comptime V: type): type;
export fn BinarySearchResult(comptime K: type): type;
export fn DisjointMutResult(comptime V: type, comptime N: usize): type;
export fn PrimaryMap(comptime K: type, comptime V: type): type;
export fn SecondaryMap(comptime K: type, comptime V: type): type;
export class BitSetIter {
    words: &[]u64,
    word_idx: usize,
    cur_word: u64,
    fn init(words: &[]u64): BitSetIter;
    fn next(_: auto): usize?;
}

export class CompoundBitSet {
    words: std.ArrayListUnmanaged(u64),
    max_bit: usize?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): CompoundBitSet;
    fn withCapacity(bit_cap: usize, allocator: std.mem.Allocator): !CompoundBitSet;
    fn deinit(_: auto);
    fn clone(): !CompoundBitSet;
    fn tryEnsureCapacity(_: auto, bit_cap: usize): !void;
    fn contains(bit_idx: usize): bool;
    fn isEmpty(): bool;
    fn maxBit(): usize?;
    fn clear(_: auto);
    fn recomputeMax(_: auto, start_word: usize);
    fn insert(_: auto, bit_idx: usize): !bool;
    fn remove(_: auto, bit_idx: usize): bool;
    fn pop(_: auto): usize?;
    fn iter(): BitSetIter;
    fn eql(other: &CompoundBitSet): bool;
}

export fn SetIter(comptime K: type): type;
export fn EntitySet(comptime K: type): type;
export trait SparseMapValue {
    fn keyIndex(): usize;
}

export fn SparseMap(comptime K: type, comptime V: type): type;
export fn SparseSet(comptime T: type): type;
export fn sclassSize(sclass: SizeClass): usize;
export fn sclassForLength(count: usize): SizeClass;
export fn isSclassMinLength(count: usize): bool;
export fn ListPool(comptime T: type): type;
export fn EntityList(comptime T: type): type;
