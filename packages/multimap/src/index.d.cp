// Type definitions for CP

export fn strEq(a: string, b: string): bool;
export fn hashStringWithSeed(s: string, seed: u64): u64;
export fn hashI64WithSeed(key: i64, seed: u64): u64;
export class MultiEntry {
    key: string,
    value: string,
}

export class MultiEntryI64 {
    key: i64,
    value: i64,
}

export class SizeHint {
    lower: usize,
    upper: usize?,
}

export class MultiMapStr {
    entries: [MULTIMAP_CAP]MultiEntry,
    count: usize,
    fn init(): MultiMapStr;
    fn totalValues(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn clear(_: auto);
    fn insert(_: auto, key: string, value: string): bool;
    fn getFirst(key: string): string?;
    fn getLast(key: string): string?;
    fn getNth(key: string, n: usize): string?;
    fn countFor(key: string): usize;
    fn containsKey(key: string): bool;
    fn uniqueKeyCount(): usize;
    fn removeKey(_: auto, key: string): usize;
    fn removePair(_: auto, key: string, value: string): bool;
    fn entryAt(idx: usize): MultiEntry?;
    fn isMultiValued(key: string): bool;
    fn insertManyFromSlice(_: auto, key: string, values: &[]string): usize;
}

export trait MultiMapHasher {
    fn hashStr(key: string): u64;
    fn hashInt(key: i64): u64;
}

export class RandomState {
    seed: u64,
    fn new(): RandomState;
    fn withSeed(seed: u64): RandomState;
}

export trait MultiMapIndexStr {
    fn indexKey(key: string): string;
}

export trait MultiMapIndexI64 {
    fn indexKeyI64(key: i64): i64;
}

export trait MultiMapEqStr {
    fn equalsMap(other: MultiMap): bool;
}

export trait MultiMapDebugInfo {
    fn debugKeyCount(): usize;
    fn debugValueCount(): usize;
}

export trait MultiMapExtendStr {
    fn extendFromPairs(_: auto, pairs: &[]MultiEntry): usize;
}

export trait MultiMapPairIter {
    fn nextPair(_: auto): MultiEntry?;
    fn iterSizeHint(): SizeHint;
    fn iterRemaining(): usize;
}

export class ValueVecStr {
    items: [MULTIMAP_VEC_CAP]string,
    len: usize,
    fn new(): ValueVecStr;
    fn fromSingle(value: string): ValueVecStr;
    fn fromSlice(slice: &[]string): ValueVecStr;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn count(): usize;
    fn first(): string?;
    fn last(): string?;
    fn get(index: usize): string?;
    fn set(_: auto, index: usize, value: string): bool;
    fn push(_: auto, value: string): bool;
    fn pop(_: auto): string?;
    fn clear(_: auto);
    fn extendFromSlice(_: auto, slice: &[]string): usize;
    fn extendFromVec(_: auto, other: ValueVecStr): usize;
    fn contains(value: string): bool;
    fn equalsVec(other: ValueVecStr): bool;
}

export class ValueVecI64 {
    items: [MULTIMAP_VEC_CAP]i64,
    len: usize,
    fn new(): ValueVecI64;
    fn fromSingle(value: i64): ValueVecI64;
    fn fromSlice(slice: &[]i64): ValueVecI64;
    fn isEmpty(): bool;
    fn count(): usize;
    fn first(): i64?;
    fn get(index: usize): i64?;
    fn set(_: auto, index: usize, value: i64): bool;
    fn push(_: auto, value: i64): bool;
    fn pop(_: auto): i64?;
    fn clear(_: auto);
    fn extendFromSlice(_: auto, slice: &[]i64): usize;
    fn extendFromVec(_: auto, other: ValueVecI64): usize;
    fn contains(value: i64): bool;
    fn equalsVec(other: ValueVecI64): bool;
}

export class KeyBucketStr {
    occupied: bool,
    key_hash: u64,
    key: string,
    values: ValueVecStr,
}

export class BucketPairStr {
    key: string,
    values: ValueVecStr,
}

export class MultiMap {
    buckets: [MULTIMAP_BUCKET_CAP]KeyBucketStr,
    key_count: usize,
    cap_hint: usize,
    hasher: RandomState,
    fn new(): MultiMap;
    fn withCapacity(cap: usize): MultiMap;
    fn withHasher(hash_builder: RandomState): MultiMap;
    fn withCapacityAndHasher(cap: usize, hash_builder: RandomState): MultiMap;
    fn findBucketIndex(key: string): usize?;
    fn insert(_: auto, k: string, v: string): bool;
    fn insertMany(_: auto, k: string, v: ValueVecStr): bool;
    fn insertManyFromSlice(_: auto, k: string, v: &[]string): bool;
    fn containsKey(k: string): bool;
    fn len(): usize;
    fn totalValues(): usize;
    fn remove(_: auto, k: string): ValueVecStr?;
    fn get(k: string): string?;
    fn setFirst(_: auto, k: string, new_val: string): bool;
    fn getVec(k: string): ValueVecStr?;
    fn setVec(_: auto, k: string, new_vec: ValueVecStr): bool;
    fn isVec(k: string): bool;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn keys(): KeysIter;
    fn iter(): Iter;
    fn iterAll(): IterAll;
    fn flatIter(): FlatIter;
    fn intoIter(): IntoIter;
    fn entry(k: string): Entry;
    fn retain(_: auto, pred: (string, string) => bool);
    fn extendFromMap(_: auto, other: MultiMap);
    fn fromPairs(pairs: &[]MultiEntry): MultiMap;
    fn fromBuckets(items: &[]BucketPairStr): MultiMap;
}

export enum EntryKind {
    Occupied,
    Vacant
}

export class OccupiedEntry {
    key: string,
    bucket_index: usize,
    fn get(map: MultiMap): string;
    fn getVec(map: MultiMap): ValueVecStr;
    fn setFirst(map: &mut MultiMap, value: string): bool;
    fn insert(map: &mut MultiMap, value: string): bool;
    fn insertVec(map: &mut MultiMap, values: ValueVecStr): usize;
    fn remove(map: &mut MultiMap): ValueVecStr;
}

export class VacantEntry {
    key: string,
    fn insert(map: &mut MultiMap, value: string): string;
    fn insertVec(map: &mut MultiMap, values: ValueVecStr): ValueVecStr;
}

export class Entry {
    kind: EntryKind,
    occupied: OccupiedEntry,
    vacant: VacantEntry,
    fn isOccupied(): bool;
    fn isVacant(): bool;
    fn key(): string;
    fn orInsert(map: &mut MultiMap, default_val: string): string;
    fn orInsertVec(map: &mut MultiMap, defaults: ValueVecStr): ValueVecStr;
}

export class KeysIter {
    map: MultiMap,
    index: usize,
    fn next(_: auto): string?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class Iter {
    map: MultiMap,
    index: usize,
    fn next(_: auto): MultiEntry?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class IterAll {
    map: MultiMap,
    index: usize,
    fn next(_: auto): BucketPairStr?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class FlatIter {
    map: MultiMap,
    bucket_idx: usize,
    value_idx: usize,
    fn next(_: auto): MultiEntry?;
    fn remainingCount(): usize;
}

export class IntoIter {
    map: MultiMap,
    index: usize,
    fn next(_: auto): BucketPairStr?;
    fn len(): usize;
}

export class KeyBucketI64 {
    occupied: bool,
    key_hash: u64,
    key: i64,
    values: ValueVecI64,
}

export class MultiMapI64 {
    buckets: [MULTIMAP_BUCKET_CAP]KeyBucketI64,
    key_count: usize,
    cap_hint: usize,
    hasher: RandomState,
    fn new(): MultiMapI64;
    fn withCapacity(cap: usize): MultiMapI64;
    fn withHasher(hash_builder: RandomState): MultiMapI64;
    fn withCapacityAndHasher(cap: usize, hash_builder: RandomState): MultiMapI64;
    fn findBucketIndex(key: i64): usize?;
    fn insert(_: auto, k: i64, v: i64): bool;
    fn insertManyFromSlice(_: auto, k: i64, v: &[]i64): bool;
    fn containsKey(k: i64): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn get(k: i64): i64?;
    fn getVec(k: i64): ValueVecI64?;
    fn isVec(k: i64): bool;
    fn remove(_: auto, k: i64): ValueVecI64?;
    fn clear(_: auto);
    fn retain(_: auto, pred: (i64, i64) => bool);
    fn equalsI64Map(other: MultiMapI64): bool;
    fn fromPairs(pairs: &[]MultiEntryI64): MultiMapI64;
}

export fn multimapCountPairs(pairs: &[]MultiEntry): usize;
export fn multimapLiteral(pairs: &[]MultiEntry): MultiMap;
export fn multimapStrLiteral(pairs: &[]MultiEntry): MultiMapStr;
export fn multimapI64Literal(pairs: &[]MultiEntryI64): MultiMapI64;
export fn mmWriteByte(buf: []u8, pos: usize, b: u8): usize;
export fn mmWriteStr(buf: []u8, pos: usize, s: string): usize;
export fn formatMultiMapDebug(map: MultiMap, buf: []u8): usize;
export enum SerdeTokenKind {
    MapStart,
    MapEnd,
    SeqStart,
    SeqEnd,
    StrVal
}

export class SerdeToken {
    kind: SerdeTokenKind,
    length: usize,
    text: string,
}

export fn serializeMultiMapTokens(map: MultiMap, out: []SerdeToken): usize;
export fn deserializeMultiMapTokens(tokens: &[]SerdeToken): MultiMap?;
export trait MultiMapSerializer {
    fn serializeBucket(_: auto, key: string, values: ValueVecStr): bool;
}

export trait MultiMapMapAccess {
    fn mapSizeHint(): usize?;
    fn nextMapEntry(_: auto): BucketPairStr?;
}

export class MultiMapVisitor {
    expected_msg: string,
    fn new(): MultiMapVisitor;
    fn expecting(): string;
}

export fn serializeMultiMap(map: MultiMap, serializer: &mut S): bool;
export fn deserializeMultiMap(access: &mut M): MultiMap;
