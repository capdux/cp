// Type definitions for CP

export error EnumMapError { OutOfBounds, InvalidKey, DuplicateKey, MissingKey, ParseError, BufferTooSmall, NotEnoughData, OutOfMemory }

export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn outOfBounds(): noreturn;
export fn isFiniteEnum(comptime K: type): bool;
export fn enumLen(comptime K: type): usize;
export fn EnumStorage(comptime K: type, comptime V: type): type;
export fn intoUsize(comptime K: type, key: K): usize;
export fn fromUsize(comptime K: type, idx: usize): K;
export fn tryFromUsize(comptime K: type, idx: usize): K?;
export fn keyName(comptime K: type, key: K): string;
export fn keyFromName(comptime K: type, name: string): K?;
export fn allKeys(comptime K: type): EnumStorage(K, K);
export class Entry {
    key: K,
    value: V,
}

export class EntryRef {
    key: K,
    value: &V,
}

export class EntryMut {
    key: K,
    value: &mut V,
}

export class InitGuard {
    array: &mut EnumStorage(K, V),
    initialized: usize,
    fn init(arr: &mut EnumStorage(K, V)): InitGuard<K, V>;
    fn storageLength(): usize;
    fn initializedCount(): usize;
    fn currentKey(): K;
    fn push(_: auto, val: V);
    fn isComplete(): bool;
}

export fn compareValues(comptime V: type, a: V, b: V): Ordering;
export fn hashValueBytes(comptime V: type, h_in: u64, val: V): u64;
export class Iter {
    slice: &[]V,
    front: usize,
    back: usize,
    fn init(slice: &[]V): Iter<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): EntryRef<K, V>?;
    fn nextBack(_: auto): EntryRef<K, V>?;
    fn peek(_: auto): EntryRef<K, V>?;
    fn peekBack(_: auto): EntryRef<K, V>?;
    fn nth(_: auto, n: usize): EntryRef<K, V>?;
    fn nthBack(_: auto, n: usize): EntryRef<K, V>?;
    fn count(_: auto): usize;
    fn reset(_: auto);
}

export class IterMut {
    slice: []V,
    front: usize,
    back: usize,
    fn init(slice: []V): IterMut<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): EntryMut<K, V>?;
    fn nextBack(_: auto): EntryMut<K, V>?;
    fn nth(_: auto, n: usize): EntryMut<K, V>?;
    fn nthBack(_: auto, n: usize): EntryMut<K, V>?;
    fn count(_: auto): usize;
    fn reset(_: auto);
}

export class IntoIter {
    array: EnumStorage(K, V),
    front: usize,
    back: usize,
    fn init(arr: EnumStorage(K, V)): IntoIter<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): Entry<K, V>?;
    fn nextBack(_: auto): Entry<K, V>?;
    fn asSlice(_: auto): &[]V;
    fn asMutSlice(_: auto): []V;
    fn nth(_: auto, n: usize): Entry<K, V>?;
    fn clear(_: auto);
}

export class Values {
    slice: &[]V,
    front: usize,
    back: usize,
    fn init(slice: &[]V): Values<V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): (&V)?;
    fn nextBack(_: auto): (&V)?;
    fn asSlice(): &[]V;
    fn nth(_: auto, n: usize): (&V)?;
}

export class ValuesMut {
    slice: []V,
    front: usize,
    back: usize,
    fn init(slice: []V): ValuesMut<V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): (&mut V)?;
    fn nextBack(_: auto): (&mut V)?;
    fn asSlice(): &[]V;
    fn asMutSlice(_: auto): []V;
    fn nth(_: auto, n: usize): (&mut V)?;
}

export class IntoValues {
    inner: IntoIter<K, V>,
    fn init(arr: EnumStorage(K, V)): IntoValues<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): V?;
    fn nextBack(_: auto): V?;
    fn asSlice(_: auto): &[]V;
    fn asMutSlice(_: auto): []V;
}

export class Keys {
    front: usize,
    back: usize,
    fn init(): Keys<K>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn next(_: auto): K?;
    fn nextBack(_: auto): K?;
    fn nth(_: auto, n: usize): K?;
}

export class EnumMap {
    array: EnumStorage(K, V),
    fn init(default_val: V): EnumMap<K, V>;
    fn default(): EnumMap<K, V>;
    fn fromArray(arr: EnumStorage(K, V)): EnumMap<K, V>;
    fn fromFn(cb: (K) => V): EnumMap<K, V>;
    fn tryFromFn(cb: auto): EnumMap<K, V> ! EnumMapError;
    fn fromEntries(entries: &[]Entry<K, V>, fallback: V): EnumMap<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(key: K): V;
    fn getPtr(_: auto, key: K): &V;
    fn getMut(_: auto, key: K): &mut V;
    fn set(_: auto, key: K, val: V);
    fn replace(_: auto, key: K, val: V): V;
    fn swap(_: auto, a: K, b: K);
    fn clear(_: auto, default_val: V);
    fn clearZero(_: auto);
    fn fill(_: auto, val: V);
    fn intoArray(): EnumStorage(K, V);
    fn asArray(_: auto): &EnumStorage(K, V);
    fn asMutArray(_: auto): &mut EnumStorage(K, V);
    fn asSlice(_: auto): &[]V;
    fn asMutSlice(_: auto): []V;
    fn clone(): EnumMap<K, V>;
    fn extend(_: auto, entries: &[]Entry<K, V>);
    fn map(comptime T: type, f: (K, V) => T): EnumMap<K, T>;
    fn tryMap(comptime T: type, f: auto): EnumMap<K, T> ! EnumMapError;
    fn fold(comptime Acc: type, initial: Acc, f: (Acc, K, V) => Acc): Acc;
    fn any(pred: (K, V) => bool): bool;
    fn all(pred: (K, V) => bool): bool;
    fn findKey(target: V): K?;
    fn eql(other: EnumMap<K, V>): bool;
    fn cmp(other: EnumMap<K, V>): Ordering;
    fn lt(other: EnumMap<K, V>): bool;
    fn le(other: EnumMap<K, V>): bool;
    fn gt(other: EnumMap<K, V>): bool;
    fn ge(other: EnumMap<K, V>): bool;
    fn hashCode(): u64;
    fn iter(_: auto): Iter<K, V>;
    fn iterMut(_: auto): IterMut<K, V>;
    fn intoIter(): IntoIter<K, V>;
    fn values(_: auto): Values<V>;
    fn valuesMut(_: auto): ValuesMut<V>;
    fn intoValues(): IntoValues<K, V>;
    fn keys(): Keys<K>;
}

export fn toJsonAlloc(comptime K: type, comptime V: type, alloc: std.mem.Allocator, map: EnumMap<K, V>, fmtVal: auto): []u8 ! EnumMapError;
export fn toJsonI64Alloc(comptime K: type, alloc: std.mem.Allocator, map: EnumMap<K, i64>): []u8 ! EnumMapError;
export fn fromJsonSlice(comptime K: type, comptime V: type, input: string, parseVal: auto): EnumMap<K, V> ! EnumMapError;
export fn fromJsonI64(comptime K: type, input: string): EnumMap<K, i64> ! EnumMapError;
export fn asPodBytes(comptime K: type, comptime V: type, map: &EnumMap<K, V>): &[]u8;
export fn fromPodBytes(comptime K: type, comptime V: type, bytes: &[]u8): EnumMap<K, V> ! EnumMapError;
export class ArbitrarySource {
    data: &[]u8,
    pos: usize,
    fn init(src: &[]u8): ArbitrarySource;
    fn remaining(): usize;
    fn takeBytes(_: auto, dst: []u8): !EnumMapError;
    fn arbitraryEnumMap(_: auto, comptime K: type, comptime V: type): EnumMap<K, V> ! EnumMapError;
}

