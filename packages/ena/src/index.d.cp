// Type definitions for CP

export trait UndoLogs {
    fn inSnapshot(): bool;
    fn numOpenSnapshots(): usize;
    fn clear();
}

export trait Snapshots {
    fn hasChanges(snapshot: UndoSnapshot): bool;
    fn startSnapshot(): UndoSnapshot;
    fn commit(snapshot: UndoSnapshot);
}

export trait Rollback {
    fn reverseLast(): bool;
}

export class NoUndo {
    _marker: u8,
    fn inSnapshot(): bool;
    fn numOpenSnapshots(): usize;
    fn clear();
}

export class UndoSnapshot {
    undo_len: usize,
}

export enum UndoLogKind {
    NewElem = 0,
    SetElem = 1,
    Other = 2
}

export class UndoLogEntry {
    kind: UndoLogKind,
    index: usize,
    old_value: i64,
    custom_action: i64,
    fn newElem(idx: usize): UndoLogEntry;
    fn setElem(idx: usize, old_val: i64): UndoLogEntry;
    fn other(action: i64): UndoLogEntry;
}

export class VecLog {
    entries: [ENA_MAX_UNDO]UndoLogEntry,
    count: usize,
    open_snapshots: usize,
    fn new(): VecLog;
    fn inSnapshot(): bool;
    fn numOpenSnapshots(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, undo: UndoLogEntry): bool;
    fn pop(_: auto): UndoLogEntry?;
    fn get(idx: usize): UndoLogEntry?;
    fn clear(_: auto);
    fn hasChanges(snapshot: UndoSnapshot): bool;
    fn actionsSinceSnapshot(snapshot: UndoSnapshot): &[]UndoLogEntry;
    fn startSnapshot(_: auto): UndoSnapshot;
    fn isValidOpenSnapshot(snapshot: UndoSnapshot): bool;
    fn commit(_: auto, snapshot: UndoSnapshot): bool;
}

export class SnapshotVecSnapshot {
    value_count: usize,
    undo: UndoSnapshot,
}

export trait SnapshotVecDelegate {
    fn delegateTag(): string;
}

export class SnapshotVec {
    values: [ENA_MAX_ELEMS]i64,
    length: usize,
    undo_log: VecLog,
    last_custom_undone: i64,
    custom_undo_count: usize,
    fn new(): SnapshotVec;
    fn withCapacity(cap: usize): SnapshotVec;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): i64?;
    fn asSlice(): &[]i64;
    fn reserve(additional: usize);
    fn inSnapshot(): bool;
    fn numOpenSnapshots(): usize;
    fn record(_: auto, action: i64);
    fn push(_: auto, elem: i64): usize?;
    fn set(_: auto, index: usize, new_elem: i64): bool;
    fn setAll(_: auto, new_val: i64);
    fn extend(_: auto, items: &[]i64): usize;
    fn startSnapshot(_: auto): SnapshotVecSnapshot;
    fn hasChanges(snapshot: SnapshotVecSnapshot): bool;
    fn actionsSinceSnapshot(snapshot: SnapshotVecSnapshot): &[]UndoLogEntry;
    fn reverseEntry(_: auto, entry: UndoLogEntry);
    fn rollbackTo(_: auto, snapshot: SnapshotVecSnapshot): bool;
    fn commit(_: auto, snapshot: SnapshotVecSnapshot): bool;
    fn clear(_: auto);
}

export fn u64sForBits(elements: usize): usize;
export fn bitWordIndex(bit: usize): usize;
export fn bitWordMask(bit: usize): u64;
export fn trailingZerosU64(v: u64): usize;
export fn popcountU64(v: u64): usize;
export class BitVectorIter {
    data: [ENA_MAX_BITVEC_WORDS]u64,
    num_words: usize,
    word_cursor: usize,
    current: u64,
    idx: usize,
    fn next(_: auto): usize?;
}

export class BitVector {
    data: [ENA_MAX_BITVEC_WORDS]u64,
    num_words: usize,
    fn new(num_bits: usize): BitVector;
    fn contains(bit: usize): bool;
    fn insert(_: auto, bit: usize): bool;
    fn remove(_: auto, bit: usize): bool;
    fn insertAll(_: auto, other: BitVector): bool;
    fn grow(_: auto, num_bits: usize);
    fn countOnes(): usize;
    fn clear(_: auto);
    fn iter(): BitVectorIter;
}

export class BitMatrix {
    elements: usize,
    words_per_elem: usize,
    vector: [ENA_MAX_MATRIX_WORDS]u64,
    fn new(elements: usize): BitMatrix;
    fn rowStart(element: usize): usize;
    fn add(_: auto, source: usize, target: usize): bool;
    fn contains(source: usize, target: usize): bool;
    fn intersection(a: usize, b: usize, out: []usize): usize;
    fn merge(_: auto, read: usize, write: usize): bool;
    fn clear(_: auto);
}

export trait UnifyKey {
    fn index(): u32;
    fn tag(): string;
}

export trait UnifyValue {
    fn isNone(): bool;
}

export trait EqUnifyValue {
    fn eqVal(other_raw: i64): bool;
}

export class NoError {
    _dummy: u8,
}

export class UnitKey {
    id: u32,
    fn fromIndex(u: u32): UnitKey;
    fn index(): u32;
    fn tag(): string;
    fn eq(other: UnitKey): bool;
}

export class IntKey {
    id: u32,
    fn fromIndex(u: u32): IntKey;
    fn index(): u32;
    fn tag(): string;
    fn eq(other: IntKey): bool;
}

export class KeyRange {
    start: u32,
    end: u32,
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(key: u32): bool;
}

export class VarValue {
    parent: u32,
    has_value: bool,
    value: i64,
    rank: u32,
    fn newVar(key: u32, has_val: bool, val: i64): VarValue;
    fn new(parent: u32, has_val: bool, val: i64, rank: u32): VarValue;
    fn redirect(_: auto, to: u32);
    fn root(_: auto, new_rank: u32, has_val: bool, new_val: i64);
}

export class UnifyVal {
    has_value: bool,
    value: i64,
    fn none(): UnifyVal;
    fn some(v: i64): UnifyVal;
    fn isNone(): bool;
    fn isSome(): bool;
    fn eq(other: UnifyVal): bool;
}

export class UnifyResult {
    ok: bool,
    left: i64,
    right: i64,
    fn isOk(): bool;
    fn isErr(): bool;
    fn success(): UnifyResult;
    fn conflict(a: i64, b: i64): UnifyResult;
}

export class KeyValuePair {
    root: u32,
    value: UnifyVal,
}

export enum MergePolicy {
    Unit = 0,
    OptionEq = 1,
    MinLattice = 2,
    MaxLattice = 3,
    BitOrLattice = 4,
    BitAndLattice = 5
}

export enum RootOrderPolicy {
    ByRank = 0,
    PreferSmallerKey = 1,
    PreferLargerKey = 2
}

export class VarUndoEntry {
    kind: UndoLogKind,
    index: usize,
    old_val: VarValue,
}

export class UnifySnapshot {
    value_count: usize,
    undo_len: usize,
}

export class MergeOutcome {
    ok: bool,
    merged: UnifyVal,
    err_left: i64,
    err_right: i64,
}

export fn mergeUnifyValues(policy: MergePolicy, a: UnifyVal, b: UnifyVal): MergeOutcome;
export class InPlaceUnificationTable {
    values: [ENA_MAX_ELEMS]VarValue,
    length: usize,
    undo_entries: [ENA_MAX_UNDO]VarUndoEntry,
    undo_len: usize,
    open_snapshots: usize,
    policy: MergePolicy,
    root_order: RootOrderPolicy,
    fn new(): InPlaceUnificationTable;
    fn withPolicy(policy: MergePolicy): InPlaceUnificationTable;
    fn newUnit(): InPlaceUnificationTable;
    fn setRootOrder(_: auto, order: RootOrderPolicy);
    fn len(): usize;
    fn isEmpty(): bool;
    fn reserve(num_new_keys: usize);
    fn inSnapshot(): bool;
    fn numOpenSnapshots(): usize;
    fn pushUndo(_: auto, entry: VarUndoEntry);
    fn newKey(_: auto): u32;
    fn newKeyValue(_: auto, v: i64): u32;
    fn newKeyWith(_: auto, val: UnifyVal): u32;
    fn snapshot(_: auto): UnifySnapshot;
    fn rollbackTo(_: auto, snap: UnifySnapshot): bool;
    fn commit(_: auto, snap: UnifySnapshot): bool;
    fn varsSinceSnapshot(snap: UnifySnapshot): KeyRange;
    fn resetUnifications(_: auto, val: UnifyVal);
    fn setVarValue(_: auto, key: u32, new_vv: VarValue);
    fn getRootKey(_: auto, vid: u32): u32;
    fn redirectRoot(_: auto, new_rank: u32, old_root_key: u32, new_root_key: u32, new_val: UnifyVal);
    fn unifyRoots(_: auto, key_a: u32, key_b: u32, new_val: UnifyVal);
    fn tryProbeValue(id: u32): UnifyVal?;
    fn find(_: auto, id: u32): u32;
    fn unioned(_: auto, a_id: u32, b_id: u32): bool;
    fn unionKeys(_: auto, a_id: u32, b_id: u32);
    fn unionValue(_: auto, id: u32, val: UnifyVal);
    fn unifyVarVar(_: auto, a_id: u32, b_id: u32): UnifyResult;
    fn unifyVarValue(_: auto, a_id: u32, b: UnifyVal): UnifyResult;
    fn probeValue(_: auto, id: u32): UnifyVal;
    fn inlinedProbeValue(_: auto, id: u32): UnifyVal;
    fn inlinedProbeKeyValue(_: auto, id: u32): KeyValuePair;
}

export class PersistentSnapshot {
    values: [ENA_MAX_ELEMS]VarValue,
    length: usize,
}

export class PersistentUnificationTable {
    inner: InPlaceUnificationTable,
    fn new(): PersistentUnificationTable;
    fn withPolicy(policy: MergePolicy): PersistentUnificationTable;
    fn len(): usize;
    fn newKey(_: auto): u32;
    fn newKeyValue(_: auto, v: i64): u32;
    fn snapshot(): PersistentSnapshot;
    fn rollbackTo(_: auto, snap: PersistentSnapshot);
    fn commit(snap: PersistentSnapshot);
    fn varsSinceSnapshot(snap: PersistentSnapshot): KeyRange;
    fn find(_: auto, id: u32): u32;
    fn unioned(_: auto, a: u32, b: u32): bool;
    fn unifyVarVar(_: auto, a: u32, b: u32): UnifyResult;
    fn unifyVarValue(_: auto, a: u32, v: UnifyVal): UnifyResult;
    fn probeValue(_: auto, id: u32): UnifyVal;
}

