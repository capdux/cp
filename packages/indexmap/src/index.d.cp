// Type definitions for CP

import { Vec } from "cap:collections";
export enum CmpOrdering {
    Less,
    Equal,
    Greater
}

export enum BoundKind {
    Included,
    Excluded,
    Unbounded
}

export class IndexBound {
    kind: BoundKind,
    value: usize,
    fn included(v: usize): IndexBound;
    fn excluded(v: usize): IndexBound;
    fn unbounded(): IndexBound;
}

export class IndexRange {
    start: usize,
    end: usize,
    fn new(start: usize, end: usize): IndexRange;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(index: usize): bool;
}

export class RangeSpec {
    start_bound: IndexBound,
    end_bound: IndexBound,
    fn full(): RangeSpec;
    fn range(start: usize, end: usize): RangeSpec;
    fn rangeInclusive(start: usize, end: usize): RangeSpec;
    fn rangeFrom(start: usize): RangeSpec;
    fn rangeTo(end: usize): RangeSpec;
    fn rangeToInclusive(end: usize): RangeSpec;
}

export trait Equivalent {
    fn equivalent(key: K): bool;
}

export trait IndexHasher {
    fn write(_: auto, bytes: &[]u8);
    fn finish(): u64;
}

export trait BuildHasher {
    fn hashBytes(bytes: &[]u8): u64;
    fn hashU64(value: u64): u64;
}

export fn splitmix64(x: u64): u64;
export class FnvHasher {
    state: u64,
    fn new(): FnvHasher;
    fn withKey(key: u64): FnvHasher;
    fn writeU8(_: auto, byte: u8);
    fn writeU64(_: auto, value: u64);
    fn writeUsize(_: auto, value: usize);
}

export class BuildHasherDefault {
    seed: u64,
    fn new(): BuildHasherDefault;
    fn withSeed(seed: u64): BuildHasherDefault;
    fn buildHasher(): FnvHasher;
}

export class RandomState {
    k0: u64,
    k1: u64,
    fn new(): RandomState;
    fn withSeeds(k0: u64, k1: u64): RandomState;
    fn hashSlice(bytes: &[]u8): u64;
    fn hashOneU64(value: u64): u64;
}

export class HashValue {
    raw: usize,
    fn new(raw: usize): HashValue;
    fn fromU64(h: u64): HashValue;
    fn get(): u64;
    fn asUsize(): usize;
}

export class Bucket {
    hash: HashValue,
    key: K,
    value: V,
    fn new(hash: HashValue, key: K, value: V): Bucket<K, V>;
    fn keyRef(): K;
    fn valueRef(): V;
    fn valueMut(_: auto): &mut V;
    fn keyMut(_: auto): &mut K;
    fn replaceValue(_: auto, new_value: V): V;
    fn replaceKey(_: auto, new_key: K): K;
}

export class KeyValuePair {
    key: K,
    value: V,
    fn new(key: K, value: V): KeyValuePair<K, V>;
}

export class FullEntry {
    index: usize,
    key: K,
    value: V,
    fn new(index: usize, key: K, value: V): FullEntry<K, V>;
}

export class InsertFullResult {
    index: usize,
    previous: V?,
    fn new(index: usize, previous: V?): InsertFullResult<V>;
}

export class BinarySearchResult {
    found: bool,
    index: usize,
    fn ok(index: usize): BinarySearchResult;
    fn err(insert_pos: usize): BinarySearchResult;
}

export enum TryReserveErrorKind {
    Std,
    CapacityOverflow,
    AllocError
}

export class TryReserveError {
    kind: TryReserveErrorKind,
    requested_bytes: usize,
    fn capacityOverflow(): TryReserveError;
    fn allocError(bytes: usize): TryReserveError;
    fn fromStd(): TryReserveError;
    fn message(): string;
}

export enum GetDisjointMutError {
    IndexOutOfBounds,
    OverlappingIndices
}

export fn getDisjointMutErrorMessage(err: GetDisjointMutError): string;
export fn thirdOfFull(entry: FullEntry<K, V>): V;
export fn checkIndexLt(index: usize, len: usize): bool;
export fn checkIndexLe(index: usize, len: usize): bool;
export fn trySimplifyRange(spec: RangeSpec, len: usize): IndexRange?;
export fn simplifyRange(spec: RangeSpec, len: usize): IndexRange;
export fn validateDisjointIndices(indices: &[]usize, len: usize): GetDisjointMutError?;
export fn sliceEqBy(left: &[]T, right: &[]U, eq: (T, U) => bool): bool;
export fn sliceCmpBy(left: &[]T, right: &[]T, cmp: (T, T) => CmpOrdering): CmpOrdering;
export fn nextTableCapacity(min_entries: usize): usize;
export fn cmpU64(a: u64, b: u64): CmpOrdering;
export fn cmpI64(a: i64, b: i64): CmpOrdering;
export fn cmpUsize(a: usize, b: usize): CmpOrdering;
export fn cmpString(a: string, b: string): CmpOrdering;
export fn eqString(a: string, b: string): bool;
export fn eqU64(a: u64, b: u64): bool;
export fn eqI64(a: i64, b: i64): bool;
export fn eqUsize(a: usize, b: usize): bool;
import { Vec } from "cap:collections";
import { Bucket, BinarySearchResult, CmpOrdering, FullEntry, HashValue, IndexRange, InsertFullResult, MAX_ENTRIES_CAPACITY, TryReserveError, nextTableCapacity } from "./util.cp";
export class ProbeResult {
    found: bool,
    table_slot: usize,
    entry_index: usize,
}

export class Core {
    indices: []i64,
    entries: []Bucket<K, V>,
    tombstones: usize,
    fn new(): Core<K, V>;
    fn withCapacity(n: usize): Core<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn tableCapacity(): usize;
    fn asEntries(): &[]Bucket<K, V>;
    fn asEntriesMut(_: auto): []Bucket<K, V>;
    fn intoEntries(_: auto): []Bucket<K, V>;
    fn getBucket(index: usize): Bucket<K, V>?;
    fn rehashToCapacity(_: auto, new_table_cap: usize);
    fn rebuildHashTable(_: auto);
    fn ensureCapacityForAdditional(_: auto, additional: usize);
    fn reserve(_: auto, additional: usize);
    fn reserveExact(_: auto, additional: usize);
    fn tryReserve(_: auto, additional: usize): TryReserveError?;
    fn tryReserveExact(_: auto, additional: usize): TryReserveError?;
    fn shrinkTo(_: auto, min_capacity: usize);
    fn shrinkToFit(_: auto);
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
    fn probeByHash(hash: HashValue, key: K, eq: (K, K) => bool): ProbeResult;
    fn probeWithPred(hash: HashValue, pred: (K) => bool): ProbeResult;
    fn getIndexOf(hash: HashValue, key: K, eq: (K, K) => bool): usize?;
    fn findTableSlotForIndex(hash: HashValue, entry_index: usize): usize?;
    fn updateIndex(_: auto, hash: HashValue, old_index: usize, new_index: usize);
    fn pushEntry(_: auto, hash: HashValue, key: K, value: V): usize;
    fn insertFull(_: auto, hash: HashValue, key: K, value: V, eq: (K, K) => bool): InsertFullResult<V>;
    fn replaceFull(_: auto, hash: HashValue, key: K, value: V, eq: (K, K) => bool): InsertFullResult<K>;
    fn incrementIndices(_: auto, start: usize, end: usize);
    fn decrementIndices(_: auto, start: usize, end: usize);
    fn eraseIndices(_: auto, start: usize, end: usize);
    fn shiftInsertUnique(_: auto, index: usize, hash: HashValue, key: K, value: V);
    fn shiftInsert(_: auto, index: usize, hash: HashValue, key: K, value: V, eq: (K, K) => bool): V?;
    fn pop(_: auto): Bucket<K, V>?;
    fn swapRemoveFinish(_: auto, index: usize): Bucket<K, V>;
    fn swapRemoveIndex(_: auto, index: usize): Bucket<K, V>?;
    fn swapRemoveFull(_: auto, hash: HashValue, key: K, eq: (K, K) => bool): FullEntry<K, V>?;
    fn shiftRemoveFinish(_: auto, index: usize): Bucket<K, V>;
    fn shiftRemoveIndex(_: auto, index: usize): Bucket<K, V>?;
    fn shiftRemoveFull(_: auto, hash: HashValue, key: K, eq: (K, K) => bool): FullEntry<K, V>?;
    fn swapIndices(_: auto, a: usize, b: usize): bool;
    fn moveIndex(_: auto, from_idx: usize, to: usize): bool;
    fn reverse(_: auto);
    fn retainInOrder(_: auto, keep: (K, V) => bool);
    fn splitOff(_: auto, at: usize): Core<K, V>;
    fn drainRange(_: auto, range: IndexRange): []Bucket<K, V>;
    fn spliceRange(_: auto, range: IndexRange, replacement: &[]Bucket<K, V>, eq: (K, K) => bool): []Bucket<K, V>;
    fn sortBy(_: auto, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering);
    fn sortUnstableBy(_: auto, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering);
    fn siftDown(_: auto, root_in: usize, end: usize, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering);
    fn binarySearchBy(cmp: (Bucket<K, V>) => CmpOrdering): BinarySearchResult;
    fn partitionPoint(pred: (Bucket<K, V>) => bool): usize;
}

export class ExtractCore {
    current: usize,
    end: usize,
    extracted_count: usize,
    start: usize,
    fn new(range: IndexRange, len: usize): ExtractCore<K, V>;
    fn remaining(): usize;
    fn extractNext(_: auto, core: &mut Core<K, V>, pred: (K, V) => bool): Bucket<K, V>?;
}

import { Bucket, HashValue, KeyValuePair } from "./util.cp";
import { Core, INDEX_TOMBSTONE } from "./inner_core.cp";
export class OccupiedEntry {
    entry_index: usize,
    table_slot: usize,
    entry_key: K,
    entry_hash: HashValue,
    fn new(entry_index: usize, table_slot: usize, entry_hash: HashValue, entry_key: K): OccupiedEntry<K, V>;
    fn index(): usize;
    fn key(core: Core<K, V>): K;
    fn get(core: Core<K, V>): V;
    fn getMut(core: &mut Core<K, V>): &mut V;
    fn insert(core: &mut Core<K, V>, value: V): V;
    fn swapRemoveEntry(core: &mut Core<K, V>): KeyValuePair<K, V>;
    fn swapRemove(core: &mut Core<K, V>): V;
    fn shiftRemoveEntry(core: &mut Core<K, V>): KeyValuePair<K, V>;
    fn shiftRemove(core: &mut Core<K, V>): V;
    fn moveIndex(_: auto, core: &mut Core<K, V>, to: usize): bool;
    fn swapIndices(_: auto, core: &mut Core<K, V>, other: usize): bool;
    fn replaceKeyInPlace(_: auto, core: &mut Core<K, V>, new_key: K): K;
}

export class VacantEntry {
    entry_hash: HashValue,
    entry_key: K,
    target_index: usize,
    fn new(entry_hash: HashValue, entry_key: K, target_index: usize): VacantEntry<K, V>;
    fn index(): usize;
    fn key(): K;
    fn intoKey(): K;
    fn insert(core: &mut Core<K, V>, value: V): usize;
    fn insertEntry(core: &mut Core<K, V>, value: V): OccupiedEntry<K, V>;
    fn shiftInsert(core: &mut Core<K, V>, target_idx: usize, value: V): usize;
}

export class IndexedEntry {
    entry_index: usize,
    fn new(entry_index: usize): IndexedEntry<K, V>;
    fn index(): usize;
    fn key(core: Core<K, V>): K;
    fn get(core: Core<K, V>): V;
    fn getMut(core: &mut Core<K, V>): &mut V;
    fn insert(core: &mut Core<K, V>, value: V): V;
    fn swapRemoveEntry(core: &mut Core<K, V>): KeyValuePair<K, V>?;
    fn swapRemove(core: &mut Core<K, V>): V?;
    fn shiftRemoveEntry(core: &mut Core<K, V>): KeyValuePair<K, V>?;
    fn shiftRemove(core: &mut Core<K, V>): V?;
    fn moveIndex(_: auto, core: &mut Core<K, V>, to: usize): bool;
    fn swapIndices(_: auto, core: &mut Core<K, V>, other: usize): bool;
    fn intoOccupied(core: Core<K, V>): OccupiedEntry<K, V>;
    fn replaceKeyInPlace(core: &mut Core<K, V>, new_key: K): K;
}

export enum EntryKind {
    Occupied,
    Vacant
}

export class Entry {
    kind: EntryKind,
    occupied: OccupiedEntry<K, V>?,
    vacant: VacantEntry<K, V>?,
    fn fromOccupied(occ: OccupiedEntry<K, V>): Entry<K, V>;
    fn fromVacant(vac: VacantEntry<K, V>): Entry<K, V>;
    fn isOccupied(): bool;
    fn isVacant(): bool;
    fn index(): usize;
    fn key(core: Core<K, V>): K?;
    fn orInsert(core: &mut Core<K, V>, default_val: V): usize;
    fn orInsertWith(core: &mut Core<K, V>, call: () => V): usize;
    fn orInsertWithKey(core: &mut Core<K, V>, call: (K) => V): usize;
    fn andModify(core: &mut Core<K, V>, f: (&mut V) => void): Entry<K, V>;
    fn insertEntry(core: &mut Core<K, V>, value: V): OccupiedEntry<K, V>?;
}

import { Vec } from "cap:collections";
import { BinarySearchResult, Bucket, CmpOrdering, GetDisjointMutError, IndexRange, KeyValuePair, RangeSpec, trySimplifyRange, validateDisjointIndices } from "./util.cp";
export class MapSliceSplit {
    left: MapSlice<K, V>,
    right: MapSlice<K, V>,
}

export class MapSliceFirstSplit {
    first: KeyValuePair<K, V>,
    rest: MapSlice<K, V>,
}

export class MapSliceLastSplit {
    last: KeyValuePair<K, V>,
    rest: MapSlice<K, V>,
}

export class MapDisjointResult {
    err: GetDisjointMutError?,
    entries: []KeyValuePair<K, V>,
    fn ok(entries: []KeyValuePair<K, V>): MapDisjointResult<K, V>;
    fn fromErr(e: GetDisjointMutError): MapDisjointResult<K, V>;
    fn isOk(): bool;
}

export class MapSlice {
    entries: &[]Bucket<K, V>,
    fn empty(backing: &[]Bucket<K, V>): MapSlice<K, V>;
    fn fromSlice(buckets: &[]Bucket<K, V>): MapSlice<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getIndex(idx: usize): KeyValuePair<K, V>?;
    fn getBucket(idx: usize): Bucket<K, V>?;
    fn getRange(spec: RangeSpec): MapSlice<K, V>?;
    fn first(): KeyValuePair<K, V>?;
    fn last(): KeyValuePair<K, V>?;
    fn splitAt(mid: usize): MapSliceSplit<K, V>;
    fn splitFirst(): MapSliceFirstSplit<K, V>?;
    fn splitLast(): MapSliceLastSplit<K, V>?;
    fn collectKeys(): []K;
    fn collectValues(): []V;
    fn toEntriesVec(): []KeyValuePair<K, V>;
    fn binarySearchKeys(target: K, cmp: (K, K) => CmpOrdering): BinarySearchResult;
    fn binarySearchBy(cmp: (K, V) => CmpOrdering): BinarySearchResult;
    fn binarySearchByKey(target: i64, extract: (K, V) => i64): BinarySearchResult;
    fn binarySearchByU64Key(target: u64, extract: (K, V) => u64): BinarySearchResult;
    fn partitionPoint(pred: (K, V) => bool): usize;
    fn getDisjointIndices(indices: &[]usize): MapDisjointResult<K, V>;
    fn eqSlice(other: MapSlice<K, V>, eq_k: (K, K) => bool, eq_v: (V, V) => bool): bool;
    fn cmpSlice(other: MapSlice<K, V>, cmp_k: (K, K) => CmpOrdering, cmp_v: (V, V) => CmpOrdering): CmpOrdering;
    fn indexUsize(idx: usize): V?;
    fn indexRange(start: usize, end: usize): MapSlice<K, V>?;
    fn indexRangeFrom(start: usize): MapSlice<K, V>?;
    fn indexRangeTo(end: usize): MapSlice<K, V>?;
    fn indexRangeFull(): MapSlice<K, V>;
    fn indexRangeInclusive(start: usize, end: usize): MapSlice<K, V>?;
    fn indexRangeToInclusive(end: usize): MapSlice<K, V>?;
}

export class MapSliceMut {
    entries: []Bucket<K, V>,
    fn fromSliceMut(buckets: []Bucket<K, V>): MapSliceMut<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asReadOnly(): MapSlice<K, V>;
    fn getValueMut(_: auto, idx: usize): (&mut V)?;
    fn setValue(_: auto, idx: usize, new_val: V): V?;
    fn getRangeMut(_: auto, spec: RangeSpec): MapSliceMut<K, V>?;
}

import { Vec } from "cap:collections";
import { Bucket, IndexRange, KeyValuePair } from "./util.cp";
import { Core, ExtractCore } from "./inner_core.cp";
import { MapSlice, MapSliceMut } from "./map_slice.cp";
export class SizeHint {
    lower: usize,
    upper: usize?,
    fn exact(n: usize): SizeHint;
    fn bounded(lower: usize, upper: usize): SizeHint;
}

export class MapIter {
    entries: &[]Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: &[]Bucket<K, V>): MapIter<K, V>;
    fn asSlice(): MapSlice<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): KeyValuePair<K, V>?;
    fn nextBack(_: auto): KeyValuePair<K, V>?;
    fn nth(_: auto, n: usize): KeyValuePair<K, V>?;
    fn nthBack(_: auto, n: usize): KeyValuePair<K, V>?;
    fn last(_: auto): KeyValuePair<K, V>?;
    fn count(_: auto): usize;
    fn collectVec(_: auto): []KeyValuePair<K, V>;
}

export class MapIterMut {
    entries: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: []Bucket<K, V>): MapIterMut<K, V>;
    fn asSlice(): MapSlice<K, V>;
    fn asMutSlice(_: auto): MapSliceMut<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn nextBucket(_: auto): Bucket<K, V>?;
    fn forEachMut(_: auto, f: (K, &mut V) => void);
    fn forEachMutRev(_: auto, f: (K, &mut V) => void);
}

export class MapIterMut2 {
    entries: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: []Bucket<K, V>): MapIterMut2<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn forEachMut2(_: auto, f: (&mut K, &mut V) => void);
    fn forEachMut2Rev(_: auto, f: (&mut K, &mut V) => void);
}

export class MapIntoIter {
    entries: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: []Bucket<K, V>): MapIntoIter<K, V>;
    fn asSlice(): MapSlice<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): KeyValuePair<K, V>?;
    fn nextBack(_: auto): KeyValuePair<K, V>?;
    fn nth(_: auto, n: usize): KeyValuePair<K, V>?;
    fn nthBack(_: auto, n: usize): KeyValuePair<K, V>?;
    fn last(_: auto): KeyValuePair<K, V>?;
    fn collectVec(_: auto): []KeyValuePair<K, V>;
}

export class MapDrain {
    drained: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(drained: []Bucket<K, V>): MapDrain<K, V>;
    fn asSlice(): MapSlice<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): KeyValuePair<K, V>?;
    fn nextBack(_: auto): KeyValuePair<K, V>?;
    fn collectVec(_: auto): []KeyValuePair<K, V>;
}

export class MapKeys {
    entries: &[]Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: &[]Bucket<K, V>): MapKeys<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): K?;
    fn nextBack(_: auto): K?;
    fn nth(_: auto, n: usize): K?;
    fn nthBack(_: auto, n: usize): K?;
    fn last(_: auto): K?;
    fn collectVec(_: auto): []K;
}

export class MapIntoKeys {
    entries: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: []Bucket<K, V>): MapIntoKeys<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): K?;
    fn nextBack(_: auto): K?;
    fn collectVec(_: auto): []K;
}

export class MapValues {
    entries: &[]Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: &[]Bucket<K, V>): MapValues<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): V?;
    fn nextBack(_: auto): V?;
    fn nth(_: auto, n: usize): V?;
    fn nthBack(_: auto, n: usize): V?;
    fn last(_: auto): V?;
    fn collectVec(_: auto): []V;
}

export class MapValuesMut {
    entries: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: []Bucket<K, V>): MapValuesMut<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn forEachMut(_: auto, f: (&mut V) => void);
    fn forEachMutRev(_: auto, f: (&mut V) => void);
}

export class MapIntoValues {
    entries: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(entries: []Bucket<K, V>): MapIntoValues<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): V?;
    fn nextBack(_: auto): V?;
    fn collectVec(_: auto): []V;
}

export class MapSplice {
    removed: []Bucket<K, V>,
    front: usize,
    back: usize,
    fn new(removed: []Bucket<K, V>): MapSplice<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): KeyValuePair<K, V>?;
    fn nextBack(_: auto): KeyValuePair<K, V>?;
    fn collectVec(_: auto): []KeyValuePair<K, V>;
}

export class MapExtractIf {
    state: ExtractCore<K, V>,
    fn new(range: IndexRange, len: usize): MapExtractIf<K, V>;
    fn sizeHint(): SizeHint;
    fn next(_: auto, core: &mut Core<K, V>, pred: (K, V) => bool): KeyValuePair<K, V>?;
    fn collectVec(_: auto, core: &mut Core<K, V>, pred: (K, V) => bool): []KeyValuePair<K, V>;
}

import { Vec } from "cap:collections";
import { BinarySearchResult, Bucket, BuildHasherDefault, CmpOrdering, FullEntry, GetDisjointMutError, HashValue, IndexRange, InsertFullResult, KeyValuePair, RandomState, RangeSpec, TryReserveError, simplifyRange, trySimplifyRange, validateDisjointIndices } from "./util.cp";
import { Core } from "./inner_core.cp";
import { Entry, IndexedEntry, OccupiedEntry, VacantEntry } from "./inner_entry.cp";
import { MapDisjointResult, MapSlice, MapSliceMut } from "./map_slice.cp";
import { MapDrain, MapExtractIf, MapIntoIter, MapIntoKeys, MapIntoValues, MapIter, MapIterMut, MapIterMut2, MapKeys, MapSplice, MapValues, MapValuesMut } from "./map_iter.cp";
export class InsertBeforeResult {
    index: usize,
    previous: V?,
    fn new(index: usize, previous: V?): InsertBeforeResult<V>;
}

export class DisjointValuesResult {
    err: GetDisjointMutError?,
    values: []V?,
    fn ok(values: []V?): DisjointValuesResult<V>;
    fn fromErr(e: GetDisjointMutError): DisjointValuesResult<V>;
    fn isOk(): bool;
}

export class IndexMap {
    core: Core<K, V>,
    hash_builder: S,
    hash_fn: (S, K) => u64,
    eq_fn: (K, K) => bool,
    fn withHasher(hash_builder: S, hash_fn: (S, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, S>;
    fn withCapacityAndHasher(n: usize, hash_builder: S, hash_fn: (S, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, S>;
    fn hashKey(key: K): HashValue;
    fn hasher(): S;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn clear(_: auto);
    fn truncate(_: auto, keep_len: usize);
    fn reserve(_: auto, additional: usize);
    fn reserveExact(_: auto, additional: usize);
    fn tryReserve(_: auto, additional: usize): TryReserveError?;
    fn tryReserveExact(_: auto, additional: usize): TryReserveError?;
    fn shrinkToFit(_: auto);
    fn shrinkTo(_: auto, min_capacity: usize);
    fn splitOff(_: auto, at: usize): IndexMap<K, V, S>;
    fn insert(_: auto, key: K, value: V): V?;
    fn insertFull(_: auto, key: K, value: V): InsertFullResult<V>;
    fn insertSorted(_: auto, key: K, value: V, cmp_k: (K, K) => CmpOrdering): InsertFullResult<V>;
    fn insertSortedBy(_: auto, key: K, value: V, cmp_pair: (K, V, K, V) => CmpOrdering): InsertFullResult<V>;
    fn shiftInsert(_: auto, idx: usize, key: K, value: V): V?;
    fn insertBefore(_: auto, idx: usize, key: K, value: V): InsertBeforeResult<V>;
    fn entry(key: K): Entry<K, V>;
    fn getIndexEntry(idx: usize): IndexedEntry<K, V>?;
    fn firstEntry(): IndexedEntry<K, V>?;
    fn lastEntry(): IndexedEntry<K, V>?;
    fn append(_: auto, other: &mut IndexMap<K, V, S>);
    fn extendSlice(_: auto, pairs: &[]KeyValuePair<K, V>);
    fn containsKey(key: K): bool;
    fn getIndexOf(key: K): usize?;
    fn get(key: K): V?;
    fn getMut(_: auto, key: K): (&mut V)?;
    fn getKeyValue(key: K): KeyValuePair<K, V>?;
    fn getFull(key: K): FullEntry<K, V>?;
    fn getIndex(idx: usize): KeyValuePair<K, V>?;
    fn getIndexValueMut(_: auto, idx: usize): (&mut V)?;
    fn getRange(spec: RangeSpec): MapSlice<K, V>?;
    fn getRangeMut(_: auto, spec: RangeSpec): MapSliceMut<K, V>?;
    fn first(): KeyValuePair<K, V>?;
    fn firstValueMut(_: auto): (&mut V)?;
    fn last(): KeyValuePair<K, V>?;
    fn lastValueMut(_: auto): (&mut V)?;
    fn getDisjointIndices(indices: &[]usize): MapDisjointResult<K, V>;
    fn getDisjointKeys(query_keys: &[]K): DisjointValuesResult<V>;
    fn pop(_: auto): KeyValuePair<K, V>?;
    fn swapRemove(_: auto, key: K): V?;
    fn swapRemoveEntry(_: auto, key: K): KeyValuePair<K, V>?;
    fn swapRemoveFull(_: auto, key: K): FullEntry<K, V>?;
    fn swapRemoveIndex(_: auto, idx: usize): KeyValuePair<K, V>?;
    fn shiftRemove(_: auto, key: K): V?;
    fn shiftRemoveEntry(_: auto, key: K): KeyValuePair<K, V>?;
    fn shiftRemoveFull(_: auto, key: K): FullEntry<K, V>?;
    fn shiftRemoveIndex(_: auto, idx: usize): KeyValuePair<K, V>?;
    fn retain(_: auto, keep: (K, V) => bool);
    fn drain(_: auto, spec: RangeSpec): MapDrain<K, V>;
    fn extractIf(spec: RangeSpec): MapExtractIf<K, V>;
    fn splice(_: auto, spec: RangeSpec, replace_with: &[]KeyValuePair<K, V>): MapSplice<K, V>;
    fn swapIndices(_: auto, a: usize, b: usize): bool;
    fn moveIndex(_: auto, from_idx: usize, to: usize): bool;
    fn reverse(_: auto);
    fn sortBy(_: auto, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering);
    fn sortUnstableBy(_: auto, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering);
    fn sortedBy(_: auto, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering): MapIntoIter<K, V>;
    fn sortedUnstableBy(_: auto, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering): MapIntoIter<K, V>;
    fn sortKeys(_: auto, cmp_k: (K, K) => CmpOrdering);
    fn sortUnstableKeys(_: auto, cmp_k: (K, K) => CmpOrdering);
    fn sortByCachedKey(_: auto, extract: (K, V) => i64);
    fn sortByKey(_: auto, extract: (K, V) => i64);
    fn sortedByKey(_: auto, extract: (K, V) => i64): MapIntoIter<K, V>;
    fn cloneFrom(_: auto, source: IndexMap<K, V, S>);
    fn binarySearchKeys(target: K, cmp_k: (K, K) => CmpOrdering): BinarySearchResult;
    fn binarySearchBy(cmp: (K, V) => CmpOrdering): BinarySearchResult;
    fn binarySearchByKey(target: i64, extract: (K, V) => i64): BinarySearchResult;
    fn partitionPoint(pred: (K, V) => bool): usize;
    fn asSlice(): MapSlice<K, V>;
    fn asMutSlice(_: auto): MapSliceMut<K, V>;
    fn iter(): MapIter<K, V>;
    fn iterMut(_: auto): MapIterMut<K, V>;
    fn intoIter(_: auto): MapIntoIter<K, V>;
    fn keys(): MapKeys<K, V>;
    fn intoKeys(_: auto): MapIntoKeys<K, V>;
    fn values(): MapValues<K, V>;
    fn valuesMut(_: auto): MapValuesMut<K, V>;
    fn intoValues(_: auto): MapIntoValues<K, V>;
    fn eqMap(other: IndexMap<K, V, S>, eq_v: (V, V) => bool): bool;
    fn cloneMap(): IndexMap<K, V, S>;
}

export fn randomHashU64(s: RandomState, key: u64): u64;
export fn randomHashI64(s: RandomState, key: i64): u64;
export fn randomHashUsize(s: RandomState, key: usize): u64;
export fn randomHashString(s: RandomState, key: string): u64;
export fn fnvHashU64(s: BuildHasherDefault, key: u64): u64;
export fn fnvHashI64(s: BuildHasherDefault, key: i64): u64;
export fn fnvHashUsize(s: BuildHasherDefault, key: usize): u64;
export fn fnvHashString(s: BuildHasherDefault, key: string): u64;
export fn newIndexMap(hash_fn: (RandomState, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, RandomState>;
export fn indexMapWithCapacity(n: usize, hash_fn: (RandomState, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, RandomState>;
import { Vec } from "cap:collections";
import { Bucket, GetDisjointMutError, KeyValuePair, RandomState, validateDisjointIndices } from "./util.cp";
import { Core } from "./inner_core.cp";
import { IndexedEntry, OccupiedEntry } from "./inner_entry.cp";
import { MapIterMut2 } from "./map_iter.cp";
import { IndexMap } from "./map.cp";
export class MutableKeyValueSlot {
    index: usize,
    key: K,
    value: V,
    fn new(index: usize, key: K, value: V): MutableKeyValueSlot<K, V>;
}

export trait MutableKeys {
    fn getFullMut2(_: auto, key: K): MutableKeyValueSlot<K, V>?;
    fn getIndexMut2(_: auto, idx: usize): MutableKeyValueSlot<K, V>?;
    fn iterMut2(_: auto): MapIterMut2<K, V>;
    fn retain2(_: auto, keep: (&mut K, &mut V) => bool);
}

export trait MutableEntryKey {
    fn keyMutReplace(_: auto, core: &mut Core<K, V>, new_key: K): K;
}

export fn mapGetFullMut2(map: &mut IndexMap<K, V, S>, key_slice: &[]K): MutableKeyValueSlot<K, V>?;
export fn mapGetIndexMut2(map: &mut IndexMap<K, V, S>, idx: usize): MutableKeyValueSlot<K, V>?;
export fn mapIterMut2(map: &mut IndexMap<K, V, S>): MapIterMut2<K, V>;
export fn mapRetain2(map: &mut IndexMap<K, V, S>, keep: (&mut K, &mut V) => bool);
export fn mapMutateKeyAt(map: &mut IndexMap<K, V, S>, idx: usize, f: (&mut K) => void): bool;
export fn mapMutateKeyValueAt(map: &mut IndexMap<K, V, S>, idx: usize, f: (&mut K, &mut V) => void): bool;
export fn mapApplyDisjointIndicesMut(map: &mut IndexMap<K, V, S>, indices: &[]usize, f: (usize, &mut V) => void): GetDisjointMutError?;
export fn mapApplyDisjointKeysMut(map: &mut IndexMap<K, V, S>, keys: &[]K, f: (K, &mut V) => void): GetDisjointMutError?;
import { Bucket, FullEntry, HashValue, KeyValuePair, RandomState } from "./util.cp";
import { Core, INDEX_TOMBSTONE } from "./inner_core.cp";
import { IndexMap } from "./map.cp";
export trait RawEntryApiV1 {
    fn rawEntryV1(): RawEntryBuilder<K, V, S>;
    fn rawEntryMutV1(_: auto): RawEntryBuilderMut<K, V, S>;
}

export class RawEntryBuilder {
    hash_builder: S,
    hash_fn: (S, K) => u64,
    eq_fn: (K, K) => bool,
    fn fromMap(map: IndexMap<K, V, S>): RawEntryBuilder<K, V, S>;
    fn fromKey(map: IndexMap<K, V, S>, key: K): KeyValuePair<K, V>?;
    fn fromKeyHashedNocheck(map: IndexMap<K, V, S>, hash: u64, key: K): KeyValuePair<K, V>?;
    fn fromHash(map: IndexMap<K, V, S>, hash: u64, is_match: (K) => bool): KeyValuePair<K, V>?;
    fn fullFromHash(map: IndexMap<K, V, S>, hash: u64, is_match: (K) => bool): FullEntry<K, V>?;
    fn indexFromHash(map: IndexMap<K, V, S>, hash: u64, is_match: (K) => bool): usize?;
}

export class RawOccupiedEntryMut {
    entry_index: usize,
    table_slot: usize,
    hash_builder: S,
    hash_fn: (S, K) => u64,
    fn new(entry_index: usize, table_slot: usize, hash_builder: S, hash_fn: (S, K) => u64): RawOccupiedEntryMut<K, V, S>;
    fn index(): usize;
    fn key(map: IndexMap<K, V, S>): K;
    fn keyMut(map: &mut IndexMap<K, V, S>): &mut K;
    fn get(map: IndexMap<K, V, S>): V;
    fn getMut(map: &mut IndexMap<K, V, S>): &mut V;
    fn insert(map: &mut IndexMap<K, V, S>, value: V): V;
    fn insertKey(map: &mut IndexMap<K, V, S>, new_key: K): K;
    fn swapRemoveEntry(map: &mut IndexMap<K, V, S>): KeyValuePair<K, V>;
    fn swapRemove(map: &mut IndexMap<K, V, S>): V;
    fn shiftRemoveEntry(map: &mut IndexMap<K, V, S>): KeyValuePair<K, V>;
    fn shiftRemove(map: &mut IndexMap<K, V, S>): V;
    fn moveIndex(_: auto, map: &mut IndexMap<K, V, S>, to: usize): bool;
    fn swapIndices(_: auto, map: &mut IndexMap<K, V, S>, other: usize): bool;
}

export class RawVacantEntryMut {
    target_index: usize,
    hash_builder: S,
    hash_fn: (S, K) => u64,
    fn new(target_index: usize, hash_builder: S, hash_fn: (S, K) => u64): RawVacantEntryMut<K, V, S>;
    fn index(): usize;
    fn insert(map: &mut IndexMap<K, V, S>, key: K, value: V): usize;
    fn insertHashedNocheck(map: &mut IndexMap<K, V, S>, hash: u64, key: K, value: V): usize;
    fn shiftInsert(map: &mut IndexMap<K, V, S>, target_idx: usize, key: K, value: V): usize;
    fn shiftInsertHashedNocheck(map: &mut IndexMap<K, V, S>, target_idx: usize, hash: u64, key: K, value: V): usize;
}

export enum RawEntryKind {
    Occupied,
    Vacant
}

export class RawEntryMut {
    kind: RawEntryKind,
    occupied: RawOccupiedEntryMut<K, V, S>?,
    vacant: RawVacantEntryMut<K, V, S>?,
    fn fromOccupied(occ: RawOccupiedEntryMut<K, V, S>): RawEntryMut<K, V, S>;
    fn fromVacant(vac: RawVacantEntryMut<K, V, S>): RawEntryMut<K, V, S>;
    fn isOccupied(): bool;
    fn isVacant(): bool;
    fn index(): usize;
    fn orInsert(map: &mut IndexMap<K, V, S>, default_key: K, default_val: V): usize;
    fn orInsertWith(map: &mut IndexMap<K, V, S>, default_fn: () => KeyValuePair<K, V>): usize;
    fn andModify(map: &mut IndexMap<K, V, S>, f: (&mut K, &mut V) => void): RawEntryMut<K, V, S>;
}

export class RawEntryBuilderMut {
    hash_builder: S,
    hash_fn: (S, K) => u64,
    eq_fn: (K, K) => bool,
    fn fromMap(map: IndexMap<K, V, S>): RawEntryBuilderMut<K, V, S>;
    fn fromKey(map: IndexMap<K, V, S>, key: K): RawEntryMut<K, V, S>;
    fn fromKeyHashedNocheck(map: IndexMap<K, V, S>, hash: u64, key: K): RawEntryMut<K, V, S>;
    fn fromHash(map: IndexMap<K, V, S>, hash: u64, is_match: (K) => bool): RawEntryMut<K, V, S>;
}

export fn mapRawEntryV1(map: IndexMap<K, V, S>): RawEntryBuilder<K, V, S>;
export fn mapRawEntryMutV1(map: IndexMap<K, V, S>): RawEntryBuilderMut<K, V, S>;
import { Vec } from "cap:collections";
import { BinarySearchResult, Bucket, CmpOrdering, IndexRange, RangeSpec, trySimplifyRange } from "./util.cp";
export class SetSliceSplit {
    left: SetSlice<T>,
    right: SetSlice<T>,
}

export class SetSliceFirstSplit {
    first: T,
    rest: SetSlice<T>,
}

export class SetSliceLastSplit {
    last: T,
    rest: SetSlice<T>,
}

export class SetSlice {
    entries: &[]Bucket<T, u8>,
    fn empty(backing: &[]Bucket<T, u8>): SetSlice<T>;
    fn fromSlice(buckets: &[]Bucket<T, u8>): SetSlice<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getIndex(idx: usize): T?;
    fn getRange(spec: RangeSpec): SetSlice<T>?;
    fn first(): T?;
    fn last(): T?;
    fn splitAt(mid: usize): SetSliceSplit<T>;
    fn splitFirst(): SetSliceFirstSplit<T>?;
    fn splitLast(): SetSliceLastSplit<T>?;
    fn toVec(): []T;
    fn binarySearch(target: T, cmp: (T, T) => CmpOrdering): BinarySearchResult;
    fn binarySearchBy(cmp: (T) => CmpOrdering): BinarySearchResult;
    fn binarySearchByKey(target: i64, extract: (T) => i64): BinarySearchResult;
    fn partitionPoint(pred: (T) => bool): usize;
    fn eqSlice(other: SetSlice<T>, eq_t: (T, T) => bool): bool;
    fn cmpSlice(other: SetSlice<T>, cmp_t: (T, T) => CmpOrdering): CmpOrdering;
    fn indexUsize(idx: usize): T?;
    fn indexRange(start: usize, end: usize): SetSlice<T>?;
    fn indexRangeFrom(start: usize): SetSlice<T>?;
    fn indexRangeTo(end: usize): SetSlice<T>?;
    fn indexRangeFull(): SetSlice<T>;
    fn indexRangeInclusive(start: usize, end: usize): SetSlice<T>?;
    fn indexRangeToInclusive(end: usize): SetSlice<T>?;
}

import { Vec } from "cap:collections";
import { Bucket, IndexRange } from "./util.cp";
import { Core, ExtractCore } from "./inner_core.cp";
import { SizeHint } from "./map_iter.cp";
import { IndexMap } from "./map.cp";
import { SetSlice } from "./set_slice.cp";
export class SetIter {
    entries: &[]Bucket<T, u8>,
    front: usize,
    back: usize,
    fn new(entries: &[]Bucket<T, u8>): SetIter<T>;
    fn asSlice(): SetSlice<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn nth(_: auto, n: usize): T?;
    fn nthBack(_: auto, n: usize): T?;
    fn last(_: auto): T?;
    fn count(_: auto): usize;
    fn collectVec(_: auto): []T;
}

export class SetIntoIter {
    entries: []Bucket<T, u8>,
    front: usize,
    back: usize,
    fn new(entries: []Bucket<T, u8>): SetIntoIter<T>;
    fn asSlice(): SetSlice<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn collectVec(_: auto): []T;
}

export class SetDrain {
    drained: []Bucket<T, u8>,
    front: usize,
    back: usize,
    fn new(drained: []Bucket<T, u8>): SetDrain<T>;
    fn asSlice(): SetSlice<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn collectVec(_: auto): []T;
}

export class Difference {
    iter: SetIter<T>,
    other: IndexMap<T, u8, S>,
    fn new(entries: &[]Bucket<T, u8>, other: IndexMap<T, u8, S>): Difference<T, S>;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn collectVec(_: auto): []T;
}

export class Intersection {
    iter: SetIter<T>,
    other: IndexMap<T, u8, S>,
    fn new(entries: &[]Bucket<T, u8>, other: IndexMap<T, u8, S>): Intersection<T, S>;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn collectVec(_: auto): []T;
}

export class SymmetricDifference {
    left_diff: Difference<T, S2>,
    right_diff: Difference<T, S1>,
    fn new(left_entries: &[]Bucket<T, u8>, right_map: IndexMap<T, u8, S2>, right_entries: &[]Bucket<T, u8>, left_map: IndexMap<T, u8, S1>): SymmetricDifference<T, S1, S2>;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn collectVec(_: auto): []T;
}

export class Union {
    left_iter: SetIter<T>,
    right_diff: Difference<T, S>,
    fn new(left_entries: &[]Bucket<T, u8>, right_entries: &[]Bucket<T, u8>, left_map: IndexMap<T, u8, S>): Union<T, S>;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn collectVec(_: auto): []T;
}

export class SetSplice {
    removed: []Bucket<T, u8>,
    front: usize,
    back: usize,
    fn new(removed: []Bucket<T, u8>): SetSplice<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): T?;
    fn nextBack(_: auto): T?;
    fn collectVec(_: auto): []T;
}

export class SetExtractIf {
    state: ExtractCore<T, u8>,
    fn new(range: IndexRange, len: usize): SetExtractIf<T>;
    fn sizeHint(): SizeHint;
    fn next(_: auto, core: &mut Core<T, u8>, pred: (T) => bool): T?;
    fn collectVec(_: auto, core: &mut Core<T, u8>, pred: (T) => bool): []T;
}

import { Vec } from "cap:collections";
import { BinarySearchResult, Bucket, CmpOrdering, IndexRange, InsertFullResult, KeyValuePair, RandomState, RangeSpec, TryReserveError, simplifyRange } from "./util.cp";
import { IndexMap } from "./map.cp";
import { SetSlice } from "./set_slice.cp";
import { Difference, Intersection, SetDrain, SetExtractIf, SetIntoIter, SetIter, SetSplice, SymmetricDifference, Union } from "./set_iter.cp";
export class SetInsertFullResult {
    index: usize,
    inserted: bool,
    fn new(index: usize, inserted: bool): SetInsertFullResult;
}

export class SetFullEntry {
    index: usize,
    value: T,
    fn new(index: usize, value: T): SetFullEntry<T>;
}

export class IndexSet {
    map: IndexMap<T, u8, S>,
    fn withHasher(hash_builder: S, hash_fn: (S, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, S>;
    fn withCapacityAndHasher(n: usize, hash_builder: S, hash_fn: (S, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, S>;
    fn hasher(): S;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn clear(_: auto);
    fn truncate(_: auto, keep_len: usize);
    fn reserve(_: auto, additional: usize);
    fn reserveExact(_: auto, additional: usize);
    fn tryReserve(_: auto, additional: usize): TryReserveError?;
    fn tryReserveExact(_: auto, additional: usize): TryReserveError?;
    fn shrinkToFit(_: auto);
    fn shrinkTo(_: auto, min_capacity: usize);
    fn splitOff(_: auto, at: usize): IndexSet<T, S>;
    fn insert(_: auto, value: T): bool;
    fn insertFull(_: auto, value: T): SetInsertFullResult;
    fn insertSorted(_: auto, value: T, cmp: (T, T) => CmpOrdering): SetInsertFullResult;
    fn shiftInsert(_: auto, idx: usize, value: T): bool;
    fn insertBefore(_: auto, idx: usize, value: T): SetInsertFullResult;
    fn replace(_: auto, value: T): T?;
    fn replaceFull(_: auto, value: T): InsertFullResult<T>;
    fn replaceIndex(_: auto, idx: usize, value: T): T?;
    fn append(_: auto, other: &mut IndexSet<T, S>);
    fn extendSlice(_: auto, items: &[]T);
    fn contains(value: T): bool;
    fn getIndexOf(value: T): usize?;
    fn get(value: T): T?;
    fn getFull(value: T): SetFullEntry<T>?;
    fn getIndex(idx: usize): T?;
    fn getRange(spec: RangeSpec): SetSlice<T>?;
    fn first(): T?;
    fn last(): T?;
    fn pop(_: auto): T?;
    fn swapRemove(_: auto, value: T): bool;
    fn swapTake(_: auto, value: T): T?;
    fn swapRemoveFull(_: auto, value: T): SetFullEntry<T>?;
    fn swapRemoveIndex(_: auto, idx: usize): T?;
    fn shiftRemove(_: auto, value: T): bool;
    fn shiftTake(_: auto, value: T): T?;
    fn shiftRemoveFull(_: auto, value: T): SetFullEntry<T>?;
    fn shiftRemoveIndex(_: auto, idx: usize): T?;
    fn retain(_: auto, keep: (T) => bool);
    fn drain(_: auto, spec: RangeSpec): SetDrain<T>;
    fn extractIf(spec: RangeSpec): SetExtractIf<T>;
    fn splice(_: auto, spec: RangeSpec, replace_with: &[]T): SetSplice<T>;
    fn difference(other: IndexSet<T, S>): Difference<T, S>;
    fn symmetricDifference(other: IndexSet<T, S>): SymmetricDifference<T, S, S>;
    fn intersection(other: IndexSet<T, S>): Intersection<T, S>;
    fn unionWith(other: IndexSet<T, S>): Union<T, S>;
    fn isDisjoint(other: IndexSet<T, S>): bool;
    fn isSubset(other: IndexSet<T, S>): bool;
    fn isSuperset(other: IndexSet<T, S>): bool;
    fn bitOr(other: IndexSet<T, S>): IndexSet<T, S>;
    fn bitAnd(other: IndexSet<T, S>): IndexSet<T, S>;
    fn bitXor(other: IndexSet<T, S>): IndexSet<T, S>;
    fn subSet(other: IndexSet<T, S>): IndexSet<T, S>;
    fn swapIndices(_: auto, a: usize, b: usize): bool;
    fn moveIndex(_: auto, from_idx: usize, to: usize): bool;
    fn reverse(_: auto);
    fn sortBy(_: auto, cmp: (Bucket<T, u8>, Bucket<T, u8>) => CmpOrdering);
    fn sortUnstableBy(_: auto, cmp: (Bucket<T, u8>, Bucket<T, u8>) => CmpOrdering);
    fn sort(_: auto, cmp: (T, T) => CmpOrdering);
    fn sortUnstable(_: auto, cmp: (T, T) => CmpOrdering);
    fn sortByCachedKey(_: auto, extract: (T) => i64);
    fn sortByKey(_: auto, extract: (T) => i64);
    fn sortedBy(_: auto, cmp: (Bucket<T, u8>, Bucket<T, u8>) => CmpOrdering): SetIntoIter<T>;
    fn sortedUnstableBy(_: auto, cmp: (Bucket<T, u8>, Bucket<T, u8>) => CmpOrdering): SetIntoIter<T>;
    fn cloneFrom(_: auto, source: IndexSet<T, S>);
    fn binarySearch(target: T, cmp: (T, T) => CmpOrdering): BinarySearchResult;
    fn binarySearchBy(cmp: (T) => CmpOrdering): BinarySearchResult;
    fn binarySearchByKey(target: i64, extract: (T) => i64): BinarySearchResult;
    fn partitionPoint(pred: (T) => bool): usize;
    fn asSlice(): SetSlice<T>;
    fn iter(): SetIter<T>;
    fn intoIter(_: auto): SetIntoIter<T>;
    fn eqSet(other: IndexSet<T, S>): bool;
    fn cloneSet(): IndexSet<T, S>;
}

export fn newIndexSet(hash_fn: (RandomState, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, RandomState>;
export fn indexSetWithCapacity(n: usize, hash_fn: (RandomState, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, RandomState>;
import { RandomState } from "./util.cp";
import { IndexSet, SetFullEntry } from "./set.cp";
export trait MutableValues {
    fn getFullMut2(_: auto, value: T): SetFullEntry<T>?;
    fn getIndexMut2(_: auto, idx: usize): T?;
    fn retain2(_: auto, keep: (&mut T) => bool);
}

export fn setGetIndexMut2(set: &mut IndexSet<T, S>, idx: usize): (&mut T)?;
export fn setRetain2(set: &mut IndexSet<T, S>, keep: (&mut T) => bool);
export fn setMutateValueAt(set: &mut IndexSet<T, S>, idx: usize, f: (&mut T) => void): bool;
import { Vec } from "cap:collections";
import { Bucket, BuildHasherDefault, KeyValuePair, RandomState, eqI64, eqString, eqU64 } from "./util.cp";
import { IndexMap, randomHashI64, randomHashString, randomHashU64 } from "./map.cp";
import { IndexSet } from "./set.cp";
export enum SerdeErrorKind {
    UnexpectedEof,
    InvalidSyntax,
    LengthOverflow,
    InvalidString
}

export class SerdeError {
    kind: SerdeErrorKind,
    offset: usize,
    fn new(kind: SerdeErrorKind, offset: usize): SerdeError;
}

export class SerdeResult {
    value: T?,
    err: SerdeError?,
    fn ok(v: T): SerdeResult<T>;
    fn fromErr(e: SerdeError): SerdeResult<T>;
    fn isOk(): bool;
}

export enum SerdeEventKind {
    MapStart,
    MapEnd,
    SeqStart,
    SeqEnd,
    TupleStart,
    TupleEnd,
    U64Val,
    I64Val,
    StrVal
}

export class SerdeEvent {
    kind: SerdeEventKind,
    u64_val: u64,
    i64_val: i64,
    str_val: string,
    fn mapStart(count: usize): SerdeEvent;
    fn mapEnd(): SerdeEvent;
    fn seqStart(count: usize): SerdeEvent;
    fn seqEnd(): SerdeEvent;
    fn tupleStart(arity: usize): SerdeEvent;
    fn tupleEnd(): SerdeEvent;
    fn fromU64(v: u64): SerdeEvent;
    fn fromI64(v: i64): SerdeEvent;
    fn fromStr(s: string): SerdeEvent;
}

export fn serdeSerializeMapU64(map: IndexMap<u64, i64, S>): []SerdeEvent;
export fn serdeSerializeMapStr(map: IndexMap<string, i64, S>): []SerdeEvent;
export fn serdeSeqSerializeMapU64(map: IndexMap<u64, i64, S>): []SerdeEvent;
export fn serdeDeserializeMapU64(events: &[]SerdeEvent): SerdeResult<IndexMap<u64, i64, RandomState>>;
export fn serdeSeqDeserializeMapU64(events: &[]SerdeEvent): SerdeResult<IndexMap<u64, i64, RandomState>>;
export fn serdeSerializeSetU64(set: IndexSet<u64, S>): []SerdeEvent;
export fn serdeDeserializeSetU64(events: &[]SerdeEvent): SerdeResult<IndexSet<u64, RandomState>>;
export fn borshWriteU32(out: &mut []u8, v: u32);
export fn borshWriteU64(out: &mut []u8, v: u64);
export fn borshReadU32(data: &[]u8, pos: &mut usize): u32?;
export fn borshReadU64(data: &[]u8, pos: &mut usize): u64?;
export fn borshSerializeMapU64(map: IndexMap<u64, i64, S>): []u8;
export fn borshDeserializeMapU64(data: &[]u8): SerdeResult<IndexMap<u64, i64, RandomState>>;
export fn borshSerializeSetU64(set: IndexSet<u64, S>): []u8;
export fn borshDeserializeSetU64(data: &[]u8): SerdeResult<IndexSet<u64, RandomState>>;
export fn svalStreamMapU64(map: IndexMap<u64, i64, S>, emit: (SerdeEvent) => void);
export fn svalStreamSetU64(set: IndexSet<u64, S>, emit: (SerdeEvent) => void);
export class Unstructured {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): Unstructured;
    fn remaining(): usize;
    fn nextU8(_: auto): u8?;
    fn nextU64(_: auto): u64?;
}

export fn arbitraryIndexMapU64(u: &mut Unstructured): IndexMap<u64, i64, RandomState>;
export fn arbitraryIndexSetU64(u: &mut Unstructured): IndexSet<u64, RandomState>;
import { Vec } from "cap:collections";
import { Bucket, CmpOrdering, IndexRange, KeyValuePair, RangeSpec, simplifyRange } from "./util.cp";
import { IndexMap } from "./map.cp";
import { IndexSet } from "./set.cp";
export class ParSplitRanges {
    left: IndexRange,
    right: IndexRange,
}

export fn splitParRange(r: IndexRange, mid_offset: usize): ParSplitRanges;
export class MapParIter {
    entries: &[]Bucket<K, V>,
    fn new(entries: &[]Bucket<K, V>): MapParIter<K, V>;
    fn len(): usize;
    fn optLen(): usize?;
    fn forEach(f: (K, V) => void);
    fn countMatching(pred: (K, V) => bool): usize;
    fn collectVec(): []KeyValuePair<K, V>;
}

export class MapParIterMut {
    entries: []Bucket<K, V>,
    fn new(entries: []Bucket<K, V>): MapParIterMut<K, V>;
    fn len(): usize;
    fn optLen(): usize?;
    fn forEachMut(_: auto, f: (K, &mut V) => void);
}

export class MapIntoParIter {
    entries: []Bucket<K, V>,
    fn new(entries: []Bucket<K, V>): MapIntoParIter<K, V>;
    fn len(): usize;
    fn optLen(): usize?;
    fn forEach(f: (K, V) => void);
}

export class MapParDrain {
    drained: []Bucket<K, V>,
    fn new(drained: []Bucket<K, V>): MapParDrain<K, V>;
    fn len(): usize;
    fn optLen(): usize?;
    fn collectVec(): []KeyValuePair<K, V>;
}

export class MapParKeys {
    entries: &[]Bucket<K, V>,
    fn new(entries: &[]Bucket<K, V>): MapParKeys<K, V>;
    fn len(): usize;
    fn optLen(): usize?;
    fn collectVec(): []K;
}

export class MapParValues {
    entries: &[]Bucket<K, V>,
    fn new(entries: &[]Bucket<K, V>): MapParValues<K, V>;
    fn len(): usize;
    fn optLen(): usize?;
    fn collectVec(): []V;
}

export class MapParValuesMut {
    entries: []Bucket<K, V>,
    fn new(entries: []Bucket<K, V>): MapParValuesMut<K, V>;
    fn len(): usize;
    fn optLen(): usize?;
    fn forEachMut(_: auto, f: (&mut V) => void);
}

export class SetParIter {
    entries: &[]Bucket<T, u8>,
    fn new(entries: &[]Bucket<T, u8>): SetParIter<T>;
    fn len(): usize;
    fn optLen(): usize?;
    fn forEach(f: (T) => void);
    fn collectVec(): []T;
}

export class SetIntoParIter {
    entries: []Bucket<T, u8>,
    fn new(entries: []Bucket<T, u8>): SetIntoParIter<T>;
    fn len(): usize;
    fn optLen(): usize?;
}

export class SetParDrain {
    drained: []Bucket<T, u8>,
    fn new(drained: []Bucket<T, u8>): SetParDrain<T>;
    fn len(): usize;
    fn optLen(): usize?;
}

export class ParDifference {
    left: IndexSet<T, S1>,
    right: IndexSet<T, S2>,
    fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParDifference<T, S1, S2>;
    fn collectVec(): []T;
}

export class ParIntersection {
    left: IndexSet<T, S1>,
    right: IndexSet<T, S2>,
    fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParIntersection<T, S1, S2>;
    fn collectVec(): []T;
}

export class ParSymmetricDifference {
    left: IndexSet<T, S1>,
    right: IndexSet<T, S2>,
    fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParSymmetricDifference<T, S1, S2>;
    fn collectVec(): []T;
}

export class ParUnion {
    left: IndexSet<T, S1>,
    right: IndexSet<T, S2>,
    fn new(left: IndexSet<T, S1>, right: IndexSet<T, S2>): ParUnion<T, S1, S2>;
    fn collectVec(): []T;
}

export fn mapParIter(map: IndexMap<K, V, S>): MapParIter<K, V>;
export fn mapParIterMut(map: &mut IndexMap<K, V, S>): MapParIterMut<K, V>;
export fn mapParKeys(map: IndexMap<K, V, S>): MapParKeys<K, V>;
export fn mapParValues(map: IndexMap<K, V, S>): MapParValues<K, V>;
export fn mapParValuesMut(map: &mut IndexMap<K, V, S>): MapParValuesMut<K, V>;
export fn mapParDrain(map: &mut IndexMap<K, V, S>, spec: RangeSpec): MapParDrain<K, V>;
export fn mapParSortBy(map: &mut IndexMap<K, V, S>, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering);
export fn mapParSortUnstableBy(map: &mut IndexMap<K, V, S>, cmp: (Bucket<K, V>, Bucket<K, V>) => CmpOrdering);
export fn mapParEq(a: IndexMap<K, V, S>, b: IndexMap<K, V, S>, eq_v: (V, V) => bool): bool;
export fn setParIter(set: IndexSet<T, S>): SetParIter<T>;
export fn setParDrain(set: &mut IndexSet<T, S>, spec: RangeSpec): SetParDrain<T>;
export fn setParSortBy(set: &mut IndexSet<T, S>, cmp: (Bucket<T, u8>, Bucket<T, u8>) => CmpOrdering);
export fn setParSortUnstableBy(set: &mut IndexSet<T, S>, cmp: (Bucket<T, u8>, Bucket<T, u8>) => CmpOrdering);
export fn setParEq(a: IndexSet<T, S>, b: IndexSet<T, S>): bool;
import { Vec } from "cap:collections";
import { Bucket, BuildHasherDefault, KeyValuePair, RandomState, RangeSpec, eqI64, eqString, eqU64, eqUsize } from "./util.cp";
import { IndexMap, fnvHashI64, fnvHashString, fnvHashU64, fnvHashUsize, randomHashI64, randomHashString, randomHashU64, randomHashUsize } from "./map.cp";
import { MapSlice } from "./map_slice.cp";
import { MapIter, SizeHint } from "./map_iter.cp";
import { IndexSet } from "./set.cp";
import { SetSlice } from "./set_slice.cp";
import { SetIter } from "./set_iter.cp";
import { MapParIter, SetParIter } from "./rayon_ext.cp";
export fn indexmapWithDefaultEmpty(hash_fn: (BuildHasherDefault, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, BuildHasherDefault>;
export fn indexmapWithDefault(pairs: &[]KeyValuePair<K, V>, hash_fn: (BuildHasherDefault, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, BuildHasherDefault>;
export fn indexmapWithDefaultU64(pairs: &[]KeyValuePair<u64, i64>): IndexMap<u64, i64, BuildHasherDefault>;
export fn indexmapWithDefaultStr(pairs: &[]KeyValuePair<string, i64>): IndexMap<string, i64, BuildHasherDefault>;
export fn indexmapEmpty(hash_fn: (RandomState, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, RandomState>;
export fn indexmapFromPairs(pairs: &[]KeyValuePair<K, V>, hash_fn: (RandomState, K) => u64, eq_fn: (K, K) => bool): IndexMap<K, V, RandomState>;
export fn indexmapU64(pairs: &[]KeyValuePair<u64, i64>): IndexMap<u64, i64, RandomState>;
export fn indexmapStr(pairs: &[]KeyValuePair<string, i64>): IndexMap<string, i64, RandomState>;
export fn indexmapI64(pairs: &[]KeyValuePair<i64, i64>): IndexMap<i64, i64, RandomState>;
export fn indexsetWithDefaultEmpty(hash_fn: (BuildHasherDefault, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, BuildHasherDefault>;
export fn indexsetWithDefault(values: &[]T, hash_fn: (BuildHasherDefault, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, BuildHasherDefault>;
export fn indexsetWithDefaultU64(values: &[]u64): IndexSet<u64, BuildHasherDefault>;
export fn indexsetWithDefaultStr(values: &[]string): IndexSet<string, BuildHasherDefault>;
export fn indexsetEmpty(hash_fn: (RandomState, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, RandomState>;
export fn indexsetFromSlice(values: &[]T, hash_fn: (RandomState, T) => u64, eq_fn: (T, T) => bool): IndexSet<T, RandomState>;
export fn indexsetU64(values: &[]u64): IndexSet<u64, RandomState>;
export fn indexsetStr(values: &[]string): IndexSet<string, RandomState>;
export fn indexsetUsize(values: &[]usize): IndexSet<usize, RandomState>;
export fn iterNextMapped(it: &mut MapIter<K, V>, map_elt: (KeyValuePair<K, V>) => R): R?;
export fn iterSizeHint(it: MapIter<K, V>): SizeHint;
export fn iterCount(it: &mut MapIter<K, V>): usize;
export fn iterNthMapped(it: &mut MapIter<K, V>, n: usize, map_elt: (KeyValuePair<K, V>) => R): R?;
export fn iterLastMapped(it: &mut MapIter<K, V>, map_elt: (KeyValuePair<K, V>) => R): R?;
export fn iterNextBackMapped(it: &mut MapIter<K, V>, map_elt: (KeyValuePair<K, V>) => R): R?;
export fn iterNthBackMapped(it: &mut MapIter<K, V>, n: usize, map_elt: (KeyValuePair<K, V>) => R): R?;
export fn parIterOptLen(pit: MapParIter<K, V>): usize?;
export fn parIterDriveUnindexed(pit: MapParIter<K, V>, consume: (K, V) => void);
export fn parIterLen(pit: MapParIter<K, V>): usize;
export fn parIterDriveIndexed(pit: MapParIter<K, V>, consume: (usize, K, V) => void);
export fn setParIterDriveIndexed(pit: SetParIter<T>, consume: (usize, T) => void);
export fn mapSliceIndex(slice: MapSlice<K, V>, spec: RangeSpec): MapSlice<K, V>?;
export fn setSliceIndex(slice: SetSlice<T>, spec: RangeSpec): SetSlice<T>?;
export fn moveIndexOobCheck(map: &mut IndexMap<K, V, S>, from_idx: usize, to: usize): bool;
import { strEq } from "cap:ascii";
import { fnv1a64 } from "../../@sindresorhus/fnv1a/src/index.cp";
export fn imHashU64(key: u64): usize;
export fn imHashStr(key: string): usize;
export class IndexMapEntry {
    key: u64,
    val: i64,
}

export class InsertResult {
    ok: bool,
    replaced: bool,
    old_val: i64,
    index: usize,
}

export class GetValResult {
    found: bool,
    val: i64,
}

export class GetEntryResult {
    found: bool,
    key: u64,
    val: i64,
}

export class IndexMapStrEntry {
    key_buf: [64]u8,
    key_len: usize,
    val: i64,
    fn keyStr(): &[]u8;
}

export class GetStrEntryResult {
    found: bool,
    key_buf: [64]u8,
    key_len: usize,
    val: i64,
    fn keyStr(): &[]u8;
}

export class IndexMapU64 {
    entries: [64]IndexMapEntry,
    buckets: [128]i32,
    used: usize,
    fn new(): IndexMapU64;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn getIndexOf(key: u64): i64;
    fn containsKey(key: u64): bool;
    fn get(key: u64): GetValResult;
    fn getIndex(idx: usize): GetEntryResult;
    fn first(): GetEntryResult;
    fn last(): GetEntryResult;
    fn insert(_: auto, key: u64, val: i64): InsertResult;
    fn swapRemove(_: auto, key: u64): GetValResult;
    fn shiftRemove(_: auto, key: u64): GetValResult;
    fn pop(_: auto): GetEntryResult;
}

export class IndexMapStr {
    entries: [32]IndexMapStrEntry,
    buckets: [64]i32,
    used: usize,
    fn new(): IndexMapStr;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn getIndexOf(key: string): i64;
    fn containsKey(key: string): bool;
    fn get(key: string): GetValResult;
    fn getIndex(idx: usize): GetStrEntryResult;
    fn first(): GetStrEntryResult;
    fn last(): GetStrEntryResult;
    fn insert(_: auto, key: string, val: i64): InsertResult;
    fn swapRemove(_: auto, key: string): GetValResult;
    fn shiftRemove(_: auto, key: string): GetValResult;
    fn pop(_: auto): GetStrEntryResult;
}

import { Vec } from "cap:collections";
import { Bucket, BuildHasherDefault, CmpOrdering, GetDisjointMutError, KeyValuePair, RandomState, RangeSpec, cmpI64, cmpString, cmpU64, eqI64, eqString, eqU64 } from "./util.cp";
import { IndexMap, fnvHashU64, indexMapWithCapacity, newIndexMap, randomHashString, randomHashU64 } from "./map.cp";
import { mapApplyDisjointIndicesMut, mapMutateKeyAt, mapRetain2 } from "./map_mutable.cp";
import { mapRawEntryMutV1, mapRawEntryV1 } from "./map_raw_entry.cp";
import { Unstructured, arbitraryIndexMapU64, borshDeserializeMapU64, borshSerializeMapU64, serdeDeserializeMapU64, serdeSeqDeserializeMapU64, serdeSeqSerializeMapU64, serdeSerializeMapU64 } from "./serde_ext.cp";
import { mapParEq, mapParIter, mapParKeys, mapParSortBy, mapParValues } from "./rayon_ext.cp";
import { indexmapEmpty, indexmapStr, indexmapU64, indexmapWithDefaultU64, moveIndexOobCheck } from "./macros.cp";
export class MapTestReport {
    total: usize,
    passed: usize,
    failed: usize,
    fn new(): MapTestReport;
    fn record(_: auto, ok: bool);
    fn allPassed(): bool;
}

export fn cmpBucketKeyU64(a: Bucket<u64, i64>, b: Bucket<u64, i64>): CmpOrdering;
export fn cmpBucketValI64(a: Bucket<u64, i64>, b: Bucket<u64, i64>): CmpOrdering;
export fn keepEvenKeyU64(k: u64, v: i64): bool;
export fn keepPositiveVal(k: u64, v: i64): bool;
export fn addTenToVal(v: &mut i64);
export fn doubleValWithKey(k: u64, v: &mut i64);
export fn predKeyIs20(k: u64): bool;
export fn extractValI64(k: u64, v: i64): i64;
export fn predKeyLessThan30(k: u64, v: i64): bool;
export fn retainEvenMut2(k: &mut u64, v: &mut i64): bool;
export fn addIdxToVal(idx: usize, v: &mut i64);
export fn testMapBasicInsertOrder(): bool;
export fn testMapGrowthAndCapacity(): bool;
export fn testMapSwapRemoveAndPop(): bool;
export fn testMapShiftOpsAndInsertSorted(): bool;
export fn testMapReorderAndMoveIndexOob(): bool;
export fn testMapSortingAndBinarySearch(): bool;
export fn testMapEntryApi(): bool;
export fn testMapRetainDrainSpliceSplitOff(): bool;
export fn testMapDisjointMutableAndRawEntry(): bool;
export fn testMapSerdeBorshRayonAndMacros(): bool;
export fn runMapParityTests(): MapTestReport;
import { Vec } from "cap:collections";
import { Bucket, CmpOrdering, RandomState, RangeSpec, cmpU64, eqString, eqU64 } from "./util.cp";
import { randomHashString, randomHashU64 } from "./map.cp";
import { IndexSet, indexSetWithCapacity, newIndexSet } from "./set.cp";
import { setMutateValueAt, setRetain2 } from "./set_mutable.cp";
import { Unstructured, arbitraryIndexSetU64, borshDeserializeSetU64, borshSerializeSetU64, serdeDeserializeSetU64, serdeSerializeSetU64 } from "./serde_ext.cp";
import { ParDifference, ParIntersection, ParSymmetricDifference, ParUnion, setParEq, setParIter, setParSortBy } from "./rayon_ext.cp";
import { indexsetStr, indexsetU64, indexsetWithDefaultU64 } from "./macros.cp";
export class SetTestReport {
    total: usize,
    passed: usize,
    failed: usize,
    fn new(): SetTestReport;
    fn record(_: auto, ok: bool);
    fn allPassed(): bool;
}

export fn cmpSetBucketU64(a: Bucket<u64, u8>, b: Bucket<u64, u8>): CmpOrdering;
export fn keepOddU64(v: u64): bool;
export fn keepLessThan50(v: u64): bool;
export fn predLessThan30(v: u64): bool;
export fn extractU64AsI64(v: u64): i64;
export fn keepMultipleOf10Mut(v: &mut u64): bool;
export fn testSetBasicOrder(): bool;
export fn testSetRemovalsAndReplace(): bool;
export fn testSetAlgebraAndPredicates(): bool;
export fn testSetSortBinarySearchAndSlice(): bool;
export fn testSetRetainDrainSpliceAndMutable(): bool;
export fn testSetSerdeBorshRayonAndMacros(): bool;
export fn runSetParityTests(): SetTestReport;
