// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export class StoreRange {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): StoreRange;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(index: usize): bool;
}

export class BinarySearchResult {
    found: bool,
    index: usize,
    fn ok(index: usize): BinarySearchResult;
    fn err(index: usize): BinarySearchResult;
    fn okIndex(): usize?;
}

export class KeyValuePair {
    key: K,
    value: V,
    fn init(key: K, value: V): KeyValuePair<K, V>;
}

export class PartitionDedupResult {
    unique_len: usize,
    duplicate_len: usize,
}

export fn cmpBytes(a: &[]u8, b: &[]u8): Ordering;
export fn cmpString(a: string, b: string): Ordering;
export fn cmpU8(a: u8, b: u8): Ordering;
export fn cmpU16(a: u16, b: u16): Ordering;
export fn cmpU32(a: u32, b: u32): Ordering;
export fn cmpU64(a: u64, b: u64): Ordering;
export fn cmpU128(a: u128, b: u128): Ordering;
export fn cmpUsize(a: usize, b: usize): Ordering;
export fn cmpI8(a: i8, b: i8): Ordering;
export fn cmpI16(a: i16, b: i16): Ordering;
export fn cmpI32(a: i32, b: i32): Ordering;
export fn cmpI64(a: i64, b: i64): Ordering;
export fn cmpI128(a: i128, b: i128): Ordering;
export fn cmpIsize(a: isize, b: isize): Ordering;
export trait StoreConstEmpty {
    fn lmEmpty(): Self;
}

export trait Store {
    fn lmLen(): usize;
    fn lmIsEmpty(): bool;
    fn lmGet(index: usize): KeyValuePair<K, V>?;
    fn lmLast(): KeyValuePair<K, V>?;
    fn lmBinarySearchBy(cmp: (K) => Ordering): BinarySearchResult;
}

export trait StoreFromIterable {
    fn lmSortFromSlice(items: &[]KeyValuePair<K, V>): Self;
}

export trait StoreSlice {
    fn lmGetRange(range: StoreRange): (&[]KeyValuePair<K, V>)?;
}

export trait StoreMut {
    fn lmWithCapacity(capacity: usize): Self;
    fn lmReserve(_: auto, additional: usize);
    fn lmSetValue(_: auto, index: usize, value: V): V?;
    fn lmPush(_: auto, key: K, value: V): bool;
    fn lmInsert(_: auto, index: usize, key: K, value: V): bool;
    fn lmRemove(_: auto, index: usize): KeyValuePair<K, V>?;
    fn lmClear(_: auto);
}

export trait StoreBulkMut {
    fn lmRetain(_: auto, predicate: (K, V) => bool);
    fn lmExtend(_: auto, items: &[]KeyValuePair<K, V>);
}

export trait StoreIterable {
    fn lmIterCount(): usize;
    fn lmForEach(visitor: (K, V) => void);
}

export trait StoreIterableMut {
    fn lmMapValuesMut(_: auto, mapper: (K, V) => V);
}

export trait StoreIntoIterator {
    fn lmDrainInto(_: auto, out: []KeyValuePair<K, V>): usize;
    fn lmExtendEnd(_: auto, other: Self);
    fn lmExtendStart(_: auto, other: Self);
}

export trait StoreFromIterator {
    fn lmFromSortedPairs(items: &[]KeyValuePair<K, V>): Self;
}

export class SliceStoreIter {
    data: &[]KeyValuePair<K, V>,
    front: usize,
    back: usize,
    fn init(data: &[]KeyValuePair<K, V>): SliceStoreIter<K, V>;
    fn next(_: auto): KeyValuePair<K, V>?;
    fn nextBack(_: auto): KeyValuePair<K, V>?;
    fn remaining(): usize;
}

export class SliceStore {
    slice: &[]KeyValuePair<K, V>,
    fn empty(): SliceStore<K, V>;
    fn fromSlice(slice: &[]KeyValuePair<K, V>): SliceStore<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): KeyValuePair<K, V>?;
    fn last(): KeyValuePair<K, V>?;
    fn binarySearchBy(cmp: (K) => Ordering): BinarySearchResult;
    fn getRange(range: StoreRange): (&[]KeyValuePair<K, V>)?;
    fn iter(): SliceStoreIter<K, V>;
}

export fn partitionDedupBy(buf: []KeyValuePair<K, V>, len: usize, eq_fn: (K, K) => bool): PartitionDedupResult;
export fn stableSortPairs(buf: []KeyValuePair<K, V>, len: usize, cmp_fn: (K, K) => Ordering);
export fn countSortedRun(buf: &[]KeyValuePair<K, V>, start_idx: usize, len: usize, cmp_fn: (K, K) => Ordering): usize;
export class VecStore {
    data: [VEC_STORE_CAP]KeyValuePair<K, V>,
    count: usize,
    fn init(): VecStore<K, V>;
    fn withCapacity(cap_hint: usize): VecStore<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn reserve(_: auto, additional: usize);
    fn get(index: usize): KeyValuePair<K, V>?;
    fn last(): KeyValuePair<K, V>?;
    fn setValue(_: auto, index: usize, value: V): V?;
    fn push(_: auto, key: K, value: V): bool;
    fn insert(_: auto, index: usize, key: K, value: V): bool;
    fn remove(_: auto, index: usize): KeyValuePair<K, V>?;
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
    fn binarySearchBy(cmp: (K) => Ordering): BinarySearchResult;
    fn retain(_: auto, predicate: (K, V) => bool);
    fn extendWithCmp(_: auto, items: &[]KeyValuePair<K, V>, cmp_fn: (K, K) => Ordering, eq_fn: (K, K) => bool);
    fn extendEnd(_: auto, other: VecStore<K, V>);
    fn extendStart(_: auto, other: VecStore<K, V>);
    fn getRange(range: StoreRange): (&[]KeyValuePair<K, V>)?;
    fn asSlice(): &[]KeyValuePair<K, V>;
    fn iter(): SliceStoreIter<K, V>;
}

export class SearchResult {
    found: bool,
    index: usize,
}

export class StrEntry {
    key: string,
    value: string,
}

export class StrInsertResult {
    ok: bool,
    replaced: bool,
    prev: string,
}

export class U64Entry {
    key: u64,
    value: i64,
}

export class U64InsertResult {
    ok: bool,
    replaced: bool,
    prev: i64,
}

export class LiteMapStr {
    entries: [LITEMAP_CAP]StrEntry,
    count: usize,
    fn init(): LiteMapStr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn clear(_: auto);
    fn binarySearch(key: string): SearchResult;
    fn get(key: string): string?;
    fn containsKey(key: string): bool;
    fn insert(_: auto, key: string, value: string): StrInsertResult;
    fn remove(_: auto, key: string): string?;
    fn entryAt(idx: usize): StrEntry?;
    fn first(): StrEntry?;
    fn last(): StrEntry?;
    fn tryAppend(_: auto, key: string, value: string): StrEntry?;
    fn retain(_: auto, predicate: (string, string) => bool);
}

export class LiteMapU64 {
    entries: [LITEMAP_CAP]U64Entry,
    count: usize,
    fn init(): LiteMapU64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn clear(_: auto);
    fn binarySearch(key: u64): SearchResult;
    fn get(key: u64): i64?;
    fn containsKey(key: u64): bool;
    fn insert(_: auto, key: u64, value: i64): U64InsertResult;
    fn remove(_: auto, key: u64): i64?;
    fn entryAt(idx: usize): U64Entry?;
    fn first(): U64Entry?;
    fn last(): U64Entry?;
    fn tryAppend(_: auto, key: u64, value: i64): U64Entry?;
    fn retain(_: auto, predicate: (u64, i64) => bool);
}

export class LiteMapKeysIter {
    inner: SliceStoreIter<K, V>,
    fn init(data: &[]KeyValuePair<K, V>): LiteMapKeysIter<K, V>;
    fn next(_: auto): K?;
    fn nextBack(_: auto): K?;
    fn remaining(): usize;
}

export class LiteMapValuesIter {
    inner: SliceStoreIter<K, V>,
    fn init(data: &[]KeyValuePair<K, V>): LiteMapValuesIter<K, V>;
    fn next(_: auto): V?;
    fn nextBack(_: auto): V?;
    fn remaining(): usize;
}

export class IndexedValue {
    index: usize,
    value: V,
}

export enum EntryKind {
    Occupied,
    Vacant
}

export class OccupiedEntry {
    index: usize,
    entry_key: K,
    entry_value: V,
    fn key(): K;
    fn get(): V;
    fn insert(map: &mut LiteMap<K, V>, value: V): V;
    fn remove(map: &mut LiteMap<K, V>): V;
}

export class VacantEntry {
    index: usize,
    entry_key: K,
    fn key(): K;
    fn insert(map: &mut LiteMap<K, V>, value: V): V;
}

export class Entry {
    kind: EntryKind,
    index: usize,
    entry_key: K,
    entry_value: V?,
    fn isOccupied(): bool;
    fn isVacant(): bool;
    fn asOccupied(): OccupiedEntry<K, V>?;
    fn asVacant(): VacantEntry<K, V>?;
    fn orInsert(map: &mut LiteMap<K, V>, default_val: V): V;
    fn orInsertWith(map: &mut LiteMap<K, V>, default_fn: () => V): V;
    fn andModify(map: &mut LiteMap<K, V>, f: (V) => V): Entry<K, V>;
}

export class LiteMapSlice {
    values: SliceStore<K, V>,
    fn empty(): LiteMapSlice<K, V>;
    fn fromSortedStoreUnchecked(slice: &[]KeyValuePair<K, V>): LiteMapSlice<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getIndexed(index: usize): KeyValuePair<K, V>?;
    fn first(): KeyValuePair<K, V>?;
    fn last(): KeyValuePair<K, V>?;
    fn getBy(predicate: (K) => Ordering): V?;
    fn getIndexedRange(range: StoreRange): LiteMapSlice<K, V>?;
    fn asSlice(): &[]KeyValuePair<K, V>;
    fn iter(): SliceStoreIter<K, V>;
    fn keys(): LiteMapKeysIter<K, V>;
    fn valuesIter(): LiteMapValuesIter<K, V>;
}

export class LiteMap {
    values: VecStore<K, V>,
    fn newVec(): LiteMap<K, V>;
    fn init(): LiteMap<K, V>;
    fn withCapacity(cap_hint: usize): LiteMap<K, V>;
    fn fromSortedStoreUnchecked(store: VecStore<K, V>): LiteMap<K, V>;
    fn intoTupleVec(): VecStore<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getIndexed(index: usize): KeyValuePair<K, V>?;
    fn first(): KeyValuePair<K, V>?;
    fn last(): KeyValuePair<K, V>?;
    fn clear(_: auto);
    fn reserve(_: auto, additional: usize);
    fn getBy(predicate: (K) => Ordering): V?;
    fn findIndexWith(key: K, cmp_fn: (K, K) => Ordering): BinarySearchResult;
    fn getWith(key: K, cmp_fn: (K, K) => Ordering): V?;
    fn containsKeyWith(key: K, cmp_fn: (K, K) => Ordering): bool;
    fn getIndexedRange(range: StoreRange): LiteMapSlice<K, V>?;
    fn asSliced(): LiteMapSlice<K, V>;
    fn asSlice(): &[]KeyValuePair<K, V>;
    fn tryAppendWith(_: auto, key: K, value: V, cmp_fn: (K, K) => Ordering): KeyValuePair<K, V>?;
    fn insertWith(_: auto, key: K, value: V, cmp_fn: (K, K) => Ordering): V?;
    fn insertSaveKeyWith(_: auto, key: K, value: V, cmp_fn: (K, K) => Ordering): KeyValuePair<K, V>?;
    fn tryInsertWith(_: auto, key: K, value: V, cmp_fn: (K, K) => Ordering): KeyValuePair<K, V>?;
    fn tryGetOrInsertWith(_: auto, key: K, cmp_fn: (K, K) => Ordering, value_fn: (K) => V?): IndexedValue<V>?;
    fn removeWith(_: auto, key: K, cmp_fn: (K, K) => Ordering): V?;
    fn retain(_: auto, predicate: (K, V) => bool);
    fn extendFromLitemapWith(_: auto, other: LiteMap<K, V>, cmp_fn: (K, K) => Ordering): LiteMap<K, V>?;
    fn extendWith(_: auto, items: &[]KeyValuePair<K, V>, cmp_fn: (K, K) => Ordering, eq_fn: (K, K) => bool);
    fn entryWith(key: K, cmp_fn: (K, K) => Ordering): Entry<K, V>;
    fn iter(): SliceStoreIter<K, V>;
    fn keys(): LiteMapKeysIter<K, V>;
    fn valuesIter(): LiteMapValuesIter<K, V>;
    fn fromSliceWith(items: &[]KeyValuePair<K, V>, cmp_fn: (K, K) => Ordering, eq_fn: (K, K) => bool): LiteMap<K, V>;
}

export fn constCmpBytes(a: &[]u8, b: &[]u8): Ordering;
export fn constLen(slice: &[]KeyValuePair<K, V>): usize;
export fn constIsEmpty(slice: &[]KeyValuePair<K, V>): bool;
export fn constGetIndexed(slice: &[]KeyValuePair<K, V>, index: usize): KeyValuePair<K, V>?;
export fn constGetWithIndexStr(slice: &[]KeyValuePair<string, V>, key: string): IndexedValue<V>?;
export fn constGetWithIndexBytes(slice: &[]KeyValuePair<[]const u8, V>, key: &[]u8): IndexedValue<V>?;
export fn constGetWithIndexU8(slice: &[]KeyValuePair<u8, V>, key: u8): IndexedValue<V>?;
export fn constGetWithIndexU16(slice: &[]KeyValuePair<u16, V>, key: u16): IndexedValue<V>?;
export fn constGetWithIndexU32(slice: &[]KeyValuePair<u32, V>, key: u32): IndexedValue<V>?;
export fn constGetWithIndexU64(slice: &[]KeyValuePair<u64, V>, key: u64): IndexedValue<V>?;
export fn constGetWithIndexU128(slice: &[]KeyValuePair<u128, V>, key: u128): IndexedValue<V>?;
export fn constGetWithIndexUsize(slice: &[]KeyValuePair<usize, V>, key: usize): IndexedValue<V>?;
export fn constGetWithIndexI8(slice: &[]KeyValuePair<i8, V>, key: i8): IndexedValue<V>?;
export fn constGetWithIndexI16(slice: &[]KeyValuePair<i16, V>, key: i16): IndexedValue<V>?;
export fn constGetWithIndexI32(slice: &[]KeyValuePair<i32, V>, key: i32): IndexedValue<V>?;
export fn constGetWithIndexI64(slice: &[]KeyValuePair<i64, V>, key: i64): IndexedValue<V>?;
export fn constGetWithIndexI128(slice: &[]KeyValuePair<i128, V>, key: i128): IndexedValue<V>?;
export fn constGetWithIndexIsize(slice: &[]KeyValuePair<isize, V>, key: isize): IndexedValue<V>?;
export trait Default {
    fn default(): Self;
}

export trait IndexKey {
    fn indexKey(key: K): V?;
}

export trait ExtendPairs {
    fn extendPairs(_: auto, items: &[]KeyValuePair<K, V>);
}

export enum SerdeKeyKind {
    Str,
    UnitVariant,
    NewtypeStruct,
    Bool,
    I8,
    I16,
    I32,
    I64,
    I128,
    U8,
    U16,
    U32,
    U64,
    U128,
    F32,
    F64,
    Char,
    Bytes,
    Unit,
    UnitStruct,
    NewtypeVariant,
    None,
    Some,
    Seq,
    Tuple,
    TupleStruct,
    TupleVariant,
    Map,
    Struct,
    StructVariant,
    DisplayStr
}

export class MapKeySerializerDryRun {
    strict: bool,
    fn init(): MapKeySerializerDryRun;
    fn serializeStr(): bool;
    fn serializeUnitVariant(): bool;
    fn serializeBool(): bool;
    fn serializeI8(): bool;
    fn serializeI16(): bool;
    fn serializeI32(): bool;
    fn serializeI64(): bool;
    fn serializeI128(): bool;
    fn serializeU8(): bool;
    fn serializeU16(): bool;
    fn serializeU32(): bool;
    fn serializeU64(): bool;
    fn serializeU128(): bool;
    fn serializeF32(): bool;
    fn serializeF64(): bool;
    fn serializeChar(): bool;
    fn serializeBytes(): bool;
    fn serializeUnit(): bool;
    fn serializeUnitStruct(): bool;
    fn serializeNewtypeVariant(): bool;
    fn serializeNone(): bool;
    fn serializeSome(): bool;
    fn serializeSeq(): bool;
    fn serializeTuple(): bool;
    fn serializeTupleStruct(): bool;
    fn serializeTupleVariant(): bool;
    fn serializeMap(): bool;
    fn serializeStruct(): bool;
    fn serializeStructVariant(): bool;
    fn collectStr(): bool;
}

export fn isNumOrString(kind: SerdeKeyKind): bool;
export enum SerdeFormat {
    HumanReadable,
    BinaryCompact
}

export enum SerdeError {
    BufferTooSmall,
    InvalidSyntax,
    UnexpectedEof,
    InvalidKey,
    InvalidValue,
    CapacityExceeded
}

export fn serializeLiteMapStr(map: LiteMapStr, format: SerdeFormat, key_kind: SerdeKeyKind, out: []u8): usize?;
export fn serializeLiteMapU32Str(map: LiteMapU32Str, out: []u8): usize?;
export class LiteMapVisitorU32U64 {
    expected_desc: string,
    fn init(): LiteMapVisitorU32U64;
    fn expecting(): string;
    fn visitEntries(entries: &[]KeyValuePair<u32, u64>): LiteMapU32U64;
}

export class CrateEnv {
    crates: [16]string,
    count: usize,
    fn init(): CrateEnv;
    fn insert(_: auto, crate_name: string);
    fn contains(crate_name: string): bool;
}

export trait Bake {
    fn bake(env: &mut CrateEnv, out: []u8): usize?;
}

export class CheckReport {
    passed: bool,
    checks_run: usize,
    failed_code: u32,
}

export fn checkEquivalence(a: VecStoreU32U64, b: VecStoreU32U64): CheckReport;
export fn populateLitemap(map: &mut LiteMapU32U64): bool;
export fn checkStoreFull(): CheckReport;
