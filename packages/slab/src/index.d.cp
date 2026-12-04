// Type definitions for CP

export class SlabEntryI64 {
    occupied: bool,
    val: i64,
    next_free: usize,
}

export class SlabI64 {
    entries: [128]SlabEntryI64,
    count: usize,
    next_free: usize,
    watermark: usize,
    fn new(): SlabI64;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn vacantKey(): usize?;
    fn insert(_: auto, val: i64): usize?;
    fn contains(key: usize): bool;
    fn get(key: usize): i64?;
    fn set(_: auto, key: usize, val: i64): bool;
    fn remove(_: auto, key: usize): i64?;
    fn tryRemove(_: auto, key: usize): i64?;
    fn clear(_: auto);
    fn nextOccupied(from_key: usize): usize?;
    fn recreateVacantList(_: auto);
    fn shrinkToFit(_: auto);
    fn retain(_: auto, pred: (usize, &mut i64) => bool);
    fn compact(_: auto, rekey: (&mut i64, usize, usize) => bool);
}

export enum GetDisjointMutError {
    IndexVacant,
    IndexOutOfBounds,
    OverlappingIndices
}

export trait Display {
    fn displayMessage(): string;
}

export trait IndexI64 {
    fn indexAt(key: usize): i64;
}

export trait DebugSummary {
    fn debugLen(): usize;
    fn debugCap(): usize;
}

export trait CloneSlabI64 {
    fn cloneSlab(): SlabI64;
}

export class SlabDebugInfo {
    len: usize,
    cap: usize,
}

export class SizeHint {
    lower: usize,
    upper: usize?,
}

export class Entry {
    occupied: bool,
    next_vacant: usize,
    value: T,
    fn vacant(next_idx: usize): Entry<T>;
    fn occupiedEntry(val: T): Entry<T>;
    fn isOccupied(): bool;
    fn isVacant(): bool;
}

export class DisjointPair {
    first: &mut T,
    second: &mut T,
}

export class KeyValue {
    key: usize,
    value: T,
}

export class KeyValueRef {
    key: usize,
    value: &T,
}

export class KeyValueMut {
    key: usize,
    value: &mut T,
}

export class Slab {
    entries: std.ArrayList(Entry<T>),
    len_count: usize,
    next: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator): Slab<T>;
    fn withCapacity(allocator: std.mem.Allocator, cap: usize): Slab<T>;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn reserve(_: auto, additional: usize);
    fn reserveExact(_: auto, additional: usize);
    fn recreateVacantList(_: auto);
    fn shrinkToFit(_: auto);
    fn compact(_: auto, rekey: (&mut T, usize, usize) => bool);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn iter(): Iter<T>;
    fn iterMut(_: auto): IterMut<T>;
    fn intoIter(_: auto): IntoIter<T>;
    fn get(_: auto, key: usize): (&T)?;
    fn getMut(_: auto, key: usize): (&mut T)?;
    fn get2Mut(_: auto, key1: usize, key2: usize): DisjointPair<T>?;
    fn getDisjointMut(_: auto, keys: &[]usize, out: []&mut T): GetDisjointMutError?;
    fn getUnchecked(_: auto, key: usize): &T;
    fn getUncheckedMut(_: auto, key: usize): &mut T;
    fn get2UncheckedMut(_: auto, key1: usize, key2: usize): DisjointPair<T>;
    fn keyOf(present_element: &T): usize;
    fn insertAt(_: auto, key: usize, val: T);
    fn insert(_: auto, val: T): usize;
    fn vacantKey(): usize;
    fn vacantEntry(_: auto): VacantEntry<T>;
    fn tryRemove(_: auto, key: usize): T?;
    fn remove(_: auto, key: usize): T;
    fn contains(key: usize): bool;
    fn retain(_: auto, pred: (usize, &mut T) => bool);
    fn drain(_: auto): Drain<T>;
    fn index(_: auto, key: usize): &T;
    fn indexMut(_: auto, key: usize): &mut T;
    fn cloneSlab(): Slab<T>;
    fn cloneFrom(_: auto, source: &Slab<T>);
    fn debugInfo(): SlabDebugInfo;
}

export class VacantEntry {
    slab: &mut Slab<T>,
    entry_key: usize,
    fn insert(_: auto, val: T): &mut T;
    fn key(): usize;
}

export class Iter {
    entries: &[]Entry<T>,
    front: usize,
    back: usize,
    remaining_len: usize,
    fn next(_: auto): KeyValueRef<T>?;
    fn nextBack(_: auto): KeyValueRef<T>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn cloneIter(): Iter<T>;
}

export class IterMut {
    entries: []Entry<T>,
    front: usize,
    back: usize,
    remaining_len: usize,
    fn next(_: auto): KeyValueMut<T>?;
    fn nextBack(_: auto): KeyValueMut<T>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class IntoIter {
    entries: std.ArrayList(Entry<T>),
    allocator: std.mem.Allocator,
    front: usize,
    back: usize,
    remaining_len: usize,
    fn next(_: auto): KeyValue<T>?;
    fn nextBack(_: auto): KeyValue<T>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

export class Drain {
    slab: &mut Slab<T>,
    front: usize,
    back: usize,
    remaining_len: usize,
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn finish(_: auto);
}

export class Builder {
    slab: Slab<T>,
    vacant_list_broken: bool,
    first_vacant_index: usize?,
    fn withCapacity(allocator: std.mem.Allocator, capacity: usize): Builder<T>;
    fn pair(_: auto, key: usize, value: T);
    fn build(_: auto): Slab<T>;
}

export fn slabFromPairs(allocator: std.mem.Allocator, pairs: &[]KeyValue<T>): Slab<T>;
export trait SlabMapVisitor {
    fn serializeEntry(_: auto, key: usize, value: i64): bool;
}

export fn serializeSlabI64(slab: &SlabI64, visitor: &mut V): bool;
