// Type definitions for CP

export class AllocLayout {
    size: usize,
    alignment: usize,
    valid: bool,
    fn fromSizeAlign(size: usize, alignment: usize): AllocLayout;
    fn array(n: usize, elem_size: usize, elem_align: usize): AllocLayout;
    fn invalid(): AllocLayout;
    fn paddingNeededFor(new_align: usize): usize;
    fn padToAlign(): AllocLayout;
    fn isZeroSized(): bool;
}

export enum CollectionAllocErrKind {
    None,
    CapacityOverflow,
    AllocErr
}

export class CollectionAllocErr {
    kind: CollectionAllocErrKind,
    layout: AllocLayout,
    fn ok(): CollectionAllocErr;
    fn capacityOverflow(): CollectionAllocErr;
    fn allocErr(layout: AllocLayout): CollectionAllocErr;
    fn isOk(): bool;
    fn isErr(): bool;
    fn message(): string;
}

export fn layoutArray(n: usize, elem_size: usize, elem_align: usize): AllocLayout;
export fn infallibleCheck(err: CollectionAllocErr): bool;
export fn checkedNextPowerOfTwo(n: usize): usize;
export class CheckedUsize {
    ok: bool,
    value: usize,
    fn some(v: usize): CheckedUsize;
    fn none(): CheckedUsize;
}

export fn checkedAddUsize(a: usize, b: usize): CheckedUsize;
export fn checkedMulUsize(a: usize, b: usize): CheckedUsize;
export fn debugUnreachable(): bool;
export fn debugUnreachableMsg(msg: string): bool;
export class SmallPopU64 {
    ok: bool,
    value: u64,
    fn some(v: u64): SmallPopU64;
    fn none(): SmallPopU64;
    fn unwrapOr(default_val: u64): u64;
}

export class SmallPopU8 {
    ok: bool,
    value: u8,
    fn some(v: u8): SmallPopU8;
    fn none(): SmallPopU8;
    fn unwrapOr(default_val: u8): u8;
}

export class SmallPopU32 {
    ok: bool,
    value: u32,
    fn some(v: u32): SmallPopU32;
    fn none(): SmallPopU32;
    fn unwrapOr(default_val: u32): u32;
}

export class SmallPopI64 {
    ok: bool,
    value: i64,
    fn some(v: i64): SmallPopI64;
    fn none(): SmallPopI64;
    fn unwrapOr(default_val: i64): i64;
}

export class SmallPopI32 {
    ok: bool,
    value: i32,
    fn some(v: i32): SmallPopI32;
    fn none(): SmallPopI32;
    fn unwrapOr(default_val: i32): i32;
}

export class SmallPopF64 {
    ok: bool,
    value: f64,
    fn some(v: f64): SmallPopF64;
    fn none(): SmallPopF64;
    fn unwrapOr(default_val: f64): f64;
}

export enum SmallOrdering {
    Less,
    Equal,
    Greater
}

export class SizeHint {
    lower: usize,
    has_upper: bool,
    upper: usize,
    fn exact(n: usize): SizeHint;
    fn bounded(lower: usize, upper: usize): SizeHint;
    fn unbounded(lower: usize): SizeHint;
    fn isExact(): bool;
}

export enum BoundKind {
    Included,
    Excluded,
    Unbounded
}

export class RangeBound {
    kind: BoundKind,
    value: usize,
    fn included(v: usize): RangeBound;
    fn excluded(v: usize): RangeBound;
    fn unbounded(): RangeBound;
}

export class IndexRange {
    start: usize,
    end: usize,
    valid: bool,
    fn new(start: usize, end: usize): IndexRange;
    fn full(total_len: usize): IndexRange;
    fn resolve(start_bound: RangeBound, end_bound: RangeBound, total_len: usize): IndexRange;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(idx: usize): bool;
}

export enum StorageMode {
    Inline,
    Heap
}

export class SmallVecHeader {
    capacity: usize,
    heap_len: usize,
    inline_cap: usize,
    fn newInline(inline_cap: usize): SmallVecHeader;
    fn newHeap(heap_cap: usize, heap_len: usize, inline_cap: usize): SmallVecHeader;
    fn spilled(): bool;
    fn mode(): StorageMode;
    fn len(): usize;
    fn effectiveCapacity(): usize;
    fn setLen(_: auto, new_len: usize);
}

export class SetLenOnDrop {
    initial_len: usize,
    local_len: usize,
    fn new(current_len: usize): SetLenOnDrop;
    fn get(): usize;
    fn incrementLen(_: auto, increment: usize);
    fn added(): usize;
}

export trait Array {
    fn arraySize(): usize;
    fn itemSize(): usize;
    fn itemAlign(): usize;
}

export trait ExtendFromSliceU64 {
    fn extend_from_slice(_: auto, other: &[]u64): bool;
}

export trait ExtendFromSliceU8 {
    fn extend_from_slice(_: auto, other: &[]u8): bool;
}

export trait ToSmallVecInfo {
    fn targetInlineCapacity(): usize;
    fn fitsInline(count: usize): bool;
}

export trait SpecFromSlice {
    fn supportsCopySpecialization(): bool;
    fn elementStride(): usize;
}

export class SmallArraySpec {
    len: usize,
    elem_size: usize,
    elem_align: usize,
    fn new(len: usize, elem_size: usize, elem_align: usize): SmallArraySpec;
    fn inlineCapacity(): usize;
    fn totalBytes(): usize;
    fn isValidLayout(): bool;
}

export fn standardArraySizeAt(idx: usize): usize;
export fn isStandardArraySize(size: usize): bool;
export fn nextStandardArraySize(requested: usize): usize;
export fn arraySpecU64(len: usize): SmallArraySpec;
export fn arraySpecU8(len: usize): SmallArraySpec;
export fn arraySpecU32(len: usize): SmallArraySpec;
export fn arraySpecI64(len: usize): SmallArraySpec;
export fn arraySpecI32(len: usize): SmallArraySpec;
export fn arraySpecF64(len: usize): SmallArraySpec;
export fn hashMixU8(state: u64, b: u8): u64;
export fn hashMixU64(state: u64, v: u64): u64;
export fn hashMixU32(state: u64, v: u32): u64;
import { SMALLVEC_U64_CAP, SMALLVEC_U8_CAP, SMALLVEC_HASH_OFFSET, SmallPopU64, SmallPopU8, SmallOrdering, CollectionAllocErr, AllocLayout, ExtendFromSliceU64, ExtendFromSliceU8, Array, checkedAddUsize, checkedNextPowerOfTwo, hashMixU64, hashMixU8 } from "./types.cp";
export class SmallVecU64 {
    data: [64]u64,
    used: usize,
    fn new(): SmallVecU64;
    fn newConst(): SmallVecU64;
    fn withCapacity(n: usize): SmallVecU64;
    fn fromBuf(buf: [64]u64): SmallVecU64;
    fn fromBufAndLen(buf: [64]u64, init_len: usize): SmallVecU64;
    fn fromSlice(slice: &[]u64): SmallVecU64;
    fn fromElem(elem: u64, n: usize): SmallVecU64;
    fn len(): usize;
    fn capacity(): usize;
    fn inlineSize(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn spilled(): bool;
    fn spareCapacity(): usize;
    fn setLen(_: auto, new_len: usize);
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
    fn tryGrow(_: auto, new_cap: usize): CollectionAllocErr;
    fn tryReserve(_: auto, additional: usize): CollectionAllocErr;
    fn tryReserveExact(_: auto, additional: usize): CollectionAllocErr;
    fn reserve(_: auto, additional: usize): bool;
    fn reserveExact(_: auto, additional: usize): bool;
    fn shrinkToFit(_: auto);
    fn get(idx: usize): SmallPopU64;
    fn first(): SmallPopU64;
    fn last(): SmallPopU64;
    fn set(_: auto, idx: usize, val: u64): bool;
    fn swap(_: auto, a: usize, b: usize): bool;
    fn push(_: auto, val: u64): bool;
    fn pop(_: auto): SmallPopU64;
    fn insert(_: auto, idx: usize, val: u64): bool;
    fn insertFromSlice(_: auto, idx: usize, src: &[]u64): bool;
    fn remove(_: auto, idx: usize): SmallPopU64;
    fn swapRemove(_: auto, idx: usize): SmallPopU64;
    fn extendFromSlice(_: auto, src: &[]u64): bool;
    fn append(_: auto, other: &mut SmallVecU64): bool;
    fn resize(_: auto, new_len: usize, value: u64): bool;
    fn resizeWith(_: auto, new_len: usize, f: (usize) => u64): bool;
    fn retain(_: auto, pred: (u64) => bool);
    fn dedup(_: auto);
    fn dedupBy(_: auto, same_bucket: (u64, u64) => bool);
    fn dedupByKey(_: auto, key_fn: (u64) => u64);
    fn reverse(_: auto);
    fn splitOff(_: auto, at: usize): SmallVecU64;
    fn cloneFrom(_: auto, source: SmallVecU64);
    fn copyTo(out: []u64): usize;
    fn fill(_: auto, value: u64);
    fn rotateLeft(_: auto, mid: usize);
    fn rotateRight(_: auto, k: usize);
    fn sortAsc(_: auto);
    fn binarySearch(needle: u64): SmallPopU64;
    fn contains(needle: u64): bool;
    fn indexOf(needle: u64): SmallPopU64;
    fn startsWith(prefix: &[]u64): bool;
    fn endsWith(suffix: &[]u64): bool;
    fn eqVec(other: SmallVecU64): bool;
    fn cmpVec(other: SmallVecU64): SmallOrdering;
    fn hashVec(): u64;
    fn sum(): u64;
    fn isFullForIntoInner(): bool;
}

export class SmallVecU8 {
    data: [256]u8,
    used: usize,
    fn new(): SmallVecU8;
    fn newConst(): SmallVecU8;
    fn withCapacity(n: usize): SmallVecU8;
    fn fromBuf(buf: [256]u8): SmallVecU8;
    fn fromBufAndLen(buf: [256]u8, init_len: usize): SmallVecU8;
    fn fromSlice(slice: &[]u8): SmallVecU8;
    fn fromStr(s: string): SmallVecU8;
    fn fromElem(b: u8, n: usize): SmallVecU8;
    fn len(): usize;
    fn capacity(): usize;
    fn inlineSize(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn spilled(): bool;
    fn spareCapacity(): usize;
    fn setLen(_: auto, new_len: usize);
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
    fn tryGrow(_: auto, new_cap: usize): CollectionAllocErr;
    fn tryReserve(_: auto, additional: usize): CollectionAllocErr;
    fn tryReserveExact(_: auto, additional: usize): CollectionAllocErr;
    fn shrinkToFit(_: auto);
    fn get(idx: usize): SmallPopU8;
    fn first(): SmallPopU8;
    fn last(): SmallPopU8;
    fn set(_: auto, idx: usize, b: u8): bool;
    fn swap(_: auto, a: usize, b: usize): bool;
    fn push(_: auto, b: u8): bool;
    fn pop(_: auto): SmallPopU8;
    fn insert(_: auto, idx: usize, b: u8): bool;
    fn insertFromSlice(_: auto, idx: usize, src: &[]u8): bool;
    fn remove(_: auto, idx: usize): SmallPopU8;
    fn swapRemove(_: auto, idx: usize): SmallPopU8;
    fn extendFromSlice(_: auto, src: &[]u8): bool;
    fn pushStr(_: auto, s: string): bool;
    fn append(_: auto, other: &mut SmallVecU8): bool;
    fn resize(_: auto, new_len: usize, value: u8): bool;
    fn retain(_: auto, pred: (u8) => bool);
    fn dedup(_: auto);
    fn reverse(_: auto);
    fn splitOff(_: auto, at: usize): SmallVecU8;
    fn cloneFrom(_: auto, source: SmallVecU8);
    fn copyTo(out: []u8): usize;
    fn fill(_: auto, b: u8);
    fn contains(needle: u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn eqVec(other: SmallVecU8): bool;
    fn cmpVec(other: SmallVecU8): SmallOrdering;
    fn hashVec(): u64;
}

import { SMALLVEC_U32_CAP, SMALLVEC_I64_CAP, SMALLVEC_I32_CAP, SMALLVEC_F64_CAP, SMALLVEC_HASH_OFFSET, SmallPopU32, SmallPopI64, SmallPopI32, SmallPopF64, SmallOrdering, CollectionAllocErr, AllocLayout, Array, checkedAddUsize, checkedNextPowerOfTwo, hashMixU64, hashMixU32 } from "./types.cp";
export class SmallVecU32 {
    data: [64]u32,
    used: usize,
    fn new(): SmallVecU32;
    fn newConst(): SmallVecU32;
    fn fromBuf(buf: [64]u32): SmallVecU32;
    fn fromBufAndLen(buf: [64]u32, init_len: usize): SmallVecU32;
    fn fromSlice(slice: &[]u32): SmallVecU32;
    fn fromElem(elem: u32, n: usize): SmallVecU32;
    fn len(): usize;
    fn capacity(): usize;
    fn inlineSize(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn spilled(): bool;
    fn spareCapacity(): usize;
    fn clear(_: auto);
    fn setLen(_: auto, new_len: usize);
    fn truncate(_: auto, new_len: usize);
    fn tryGrow(_: auto, new_cap: usize): CollectionAllocErr;
    fn tryReserve(_: auto, additional: usize): CollectionAllocErr;
    fn get(idx: usize): SmallPopU32;
    fn first(): SmallPopU32;
    fn last(): SmallPopU32;
    fn set(_: auto, idx: usize, val: u32): bool;
    fn swap(_: auto, a: usize, b: usize): bool;
    fn push(_: auto, val: u32): bool;
    fn pop(_: auto): SmallPopU32;
    fn insert(_: auto, idx: usize, val: u32): bool;
    fn insertFromSlice(_: auto, idx: usize, src: &[]u32): bool;
    fn remove(_: auto, idx: usize): SmallPopU32;
    fn swapRemove(_: auto, idx: usize): SmallPopU32;
    fn extendFromSlice(_: auto, src: &[]u32): bool;
    fn append(_: auto, other: &mut SmallVecU32): bool;
    fn resize(_: auto, new_len: usize, value: u32): bool;
    fn retain(_: auto, pred: (u32) => bool);
    fn dedup(_: auto);
    fn reverse(_: auto);
    fn splitOff(_: auto, at: usize): SmallVecU32;
    fn copyTo(out: []u32): usize;
    fn contains(needle: u32): bool;
    fn eqVec(other: SmallVecU32): bool;
    fn cmpVec(other: SmallVecU32): SmallOrdering;
    fn hashVec(): u64;
}

export class SmallVecI64 {
    data: [64]i64,
    used: usize,
    fn new(): SmallVecI64;
    fn fromSlice(slice: &[]i64): SmallVecI64;
    fn fromElem(elem: i64, n: usize): SmallVecI64;
    fn len(): usize;
    fn capacity(): usize;
    fn inlineSize(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn spilled(): bool;
    fn clear(_: auto);
    fn setLen(_: auto, new_len: usize);
    fn truncate(_: auto, new_len: usize);
    fn get(idx: usize): SmallPopI64;
    fn set(_: auto, idx: usize, val: i64): bool;
    fn push(_: auto, val: i64): bool;
    fn pop(_: auto): SmallPopI64;
    fn insert(_: auto, idx: usize, val: i64): bool;
    fn remove(_: auto, idx: usize): SmallPopI64;
    fn swapRemove(_: auto, idx: usize): SmallPopI64;
    fn extendFromSlice(_: auto, src: &[]i64): bool;
    fn append(_: auto, other: &mut SmallVecI64): bool;
    fn retain(_: auto, pred: (i64) => bool);
    fn dedup(_: auto);
    fn reverse(_: auto);
    fn contains(needle: i64): bool;
    fn eqVec(other: SmallVecI64): bool;
    fn cmpVec(other: SmallVecI64): SmallOrdering;
}

export class SmallVecI32 {
    data: [64]i32,
    used: usize,
    fn new(): SmallVecI32;
    fn fromSlice(slice: &[]i32): SmallVecI32;
    fn fromElem(elem: i32, n: usize): SmallVecI32;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
    fn get(idx: usize): SmallPopI32;
    fn set(_: auto, idx: usize, val: i32): bool;
    fn push(_: auto, val: i32): bool;
    fn pop(_: auto): SmallPopI32;
    fn remove(_: auto, idx: usize): SmallPopI32;
    fn swapRemove(_: auto, idx: usize): SmallPopI32;
    fn extendFromSlice(_: auto, src: &[]i32): bool;
    fn dedup(_: auto);
    fn reverse(_: auto);
    fn eqVec(other: SmallVecI32): bool;
}

export class SmallVecF64 {
    data: [64]f64,
    used: usize,
    fn new(): SmallVecF64;
    fn fromSlice(slice: &[]f64): SmallVecF64;
    fn fromElem(elem: f64, n: usize): SmallVecF64;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
    fn get(idx: usize): SmallPopF64;
    fn set(_: auto, idx: usize, val: f64): bool;
    fn push(_: auto, val: f64): bool;
    fn pop(_: auto): SmallPopF64;
    fn remove(_: auto, idx: usize): SmallPopF64;
    fn swapRemove(_: auto, idx: usize): SmallPopF64;
    fn extendFromSlice(_: auto, src: &[]f64): bool;
    fn reverse(_: auto);
    fn sum(): f64;
    fn eqVec(other: SmallVecF64): bool;
}

import { SMALLVEC_U64_CAP, SMALLVEC_U8_CAP, SMALLVEC_U32_CAP, SMALLVEC_I64_CAP, SMALLVEC_F64_CAP, SmallPopU64, SmallPopU8, SmallPopU32, SmallPopI64, SmallPopF64, SizeHint, IndexRange } from "./types.cp";
import { SmallVecU64, SmallVecU8 } from "./vec_core.cp";
import { SmallVecU32, SmallVecI64, SmallVecF64 } from "./vec_numeric.cp";
export class DrainU64 {
    drained: SmallVecU64,
    front: usize,
    back: usize,
    tail_start: usize,
    tail_len: usize,
    fn fromRange(vec: &mut SmallVecU64, range: IndexRange): DrainU64;
    fn next(_: auto): SmallPopU64;
    fn nextBack(_: auto): SmallPopU64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn collectAll(_: auto): SmallVecU64;
}

export class DrainU8 {
    drained: SmallVecU8,
    front: usize,
    back: usize,
    tail_start: usize,
    tail_len: usize,
    fn fromRange(vec: &mut SmallVecU8, range: IndexRange): DrainU8;
    fn next(_: auto): SmallPopU8;
    fn nextBack(_: auto): SmallPopU8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn collectAll(_: auto): SmallVecU8;
}

export class DrainU32 {
    drained: SmallVecU32,
    front: usize,
    back: usize,
    fn fromRange(vec: &mut SmallVecU32, range: IndexRange): DrainU32;
    fn next(_: auto): SmallPopU32;
    fn nextBack(_: auto): SmallPopU32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
}

export class DrainFilterU64 {
    idx: usize,
    del: usize,
    old_len: usize,
    fn new(old_len: usize): DrainFilterU64;
    fn nextWith(_: auto, vec: &mut SmallVecU64, pred: (u64) => bool): SmallPopU64;
    fn sizeHint(): SizeHint;
    fn keepRest(_: auto, vec: &mut SmallVecU64);
    fn finishWith(_: auto, vec: &mut SmallVecU64, pred: (u64) => bool): usize;
}

export class DrainFilterU8 {
    idx: usize,
    del: usize,
    old_len: usize,
    fn new(old_len: usize): DrainFilterU8;
    fn nextWith(_: auto, vec: &mut SmallVecU8, pred: (u8) => bool): SmallPopU8;
    fn sizeHint(): SizeHint;
    fn keepRest(_: auto, vec: &mut SmallVecU8);
    fn finishWith(_: auto, vec: &mut SmallVecU8, pred: (u8) => bool): usize;
}

export class IntoIterU64 {
    data: SmallVecU64,
    current: usize,
    end: usize,
    fn new(vec: SmallVecU64): IntoIterU64;
    fn next(_: auto): SmallPopU64;
    fn nextBack(_: auto): SmallPopU64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn collectRemaining(): SmallVecU64;
}

export class IntoIterU8 {
    data: SmallVecU8,
    current: usize,
    end: usize,
    fn new(vec: SmallVecU8): IntoIterU8;
    fn next(_: auto): SmallPopU8;
    fn nextBack(_: auto): SmallPopU8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn collectRemaining(): SmallVecU8;
}

export class IntoIterU32 {
    data: SmallVecU32,
    current: usize,
    end: usize,
    fn new(vec: SmallVecU32): IntoIterU32;
    fn next(_: auto): SmallPopU32;
    fn nextBack(_: auto): SmallPopU32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
}

export class IntoIterI64 {
    data: SmallVecI64,
    current: usize,
    end: usize,
    fn new(vec: SmallVecI64): IntoIterI64;
    fn next(_: auto): SmallPopI64;
    fn nextBack(_: auto): SmallPopI64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
}

export class IntoIterF64 {
    data: SmallVecF64,
    current: usize,
    end: usize,
    fn new(vec: SmallVecF64): IntoIterF64;
    fn next(_: auto): SmallPopF64;
    fn nextBack(_: auto): SmallPopF64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
}

export fn drainU64(vec: &mut SmallVecU64, range: IndexRange): DrainU64;
export fn drainU8(vec: &mut SmallVecU8, range: IndexRange): DrainU8;
export fn drainU32(vec: &mut SmallVecU32, range: IndexRange): DrainU32;
export fn intoIterU64(vec: SmallVecU64): IntoIterU64;
export fn intoIterU8(vec: SmallVecU8): IntoIterU8;
import { SMALLVEC_U64_CAP, SMALLVEC_U8_CAP, SMALLVEC_U32_CAP, SMALLVEC_I64_CAP, SMALLVEC_F64_CAP, SizeHint } from "./types.cp";
import { SmallVecU64, SmallVecU8 } from "./vec_core.cp";
import { SmallVecU32, SmallVecI64, SmallVecI32, SmallVecF64 } from "./vec_numeric.cp";
export fn smallvecU64Empty(): SmallVecU64;
export fn smallvecU64Repeat(elem: u64, n: usize): SmallVecU64;
export fn smallvecU64From(items: &[]u64): SmallVecU64;
export fn smallvecU64Of1(a: u64): SmallVecU64;
export fn smallvecU64Of2(a: u64, b: u64): SmallVecU64;
export fn smallvecU64Of3(a: u64, b: u64, c: u64): SmallVecU64;
export fn smallvecU64Of4(a: u64, b: u64, c: u64, d: u64): SmallVecU64;
export fn smallvecU64Of8(a: u64, b: u64, c: u64, d: u64, e: u64, f: u64, g: u64, h: u64): SmallVecU64;
export fn smallvecU8Empty(): SmallVecU8;
export fn smallvecU8Repeat(elem: u8, n: usize): SmallVecU8;
export fn smallvecU8From(items: &[]u8): SmallVecU8;
export fn smallvecU8Of4(a: u8, b: u8, c: u8, d: u8): SmallVecU8;
export fn smallvecU32Repeat(elem: u32, n: usize): SmallVecU32;
export fn smallvecU32From(items: &[]u32): SmallVecU32;
export fn smallvecI64Repeat(elem: i64, n: usize): SmallVecI64;
export fn smallvecI64From(items: &[]i64): SmallVecI64;
export fn smallvecI32Repeat(elem: i32, n: usize): SmallVecI32;
export fn smallvecF64Repeat(elem: f64, n: usize): SmallVecF64;
export fn smallvecInlineU64Repeat(elem: u64, n: usize): SmallVecU64;
export fn smallvecInlineU64(items: &[]u64): SmallVecU64;
export fn smallvecInlineU8Repeat(elem: u8, n: usize): SmallVecU8;
export fn smallvecInlineU8(items: &[]u8): SmallVecU8;
export fn smallvecInlineU32(items: &[]u32): SmallVecU32;
export fn smallvecInlineI64(items: &[]i64): SmallVecI64;
export fn smallvecInlineF64(items: &[]f64): SmallVecF64;
export class WriteResult {
    ok: bool,
    written: usize,
    fn success(n: usize): WriteResult;
    fn errFull(): WriteResult;
}

export trait SmallVecWrite {
    fn writeBytes(_: auto, buf: &[]u8): WriteResult;
    fn writeAllBytes(_: auto, buf: &[]u8): bool;
    fn flushBytes(_: auto): bool;
}

export trait SmallVecMallocSize {
    fn shallowSizeOf(): usize;
    fn inlineFootprintBytes(): usize;
}

export class DecodeU8Result {
    ok: bool,
    value: SmallVecU8,
    bytes_read: usize,
}

export class DecodeU64Result {
    ok: bool,
    value: SmallVecU64,
    bytes_read: usize,
}

export fn writeU64Le(out: []u8, pos: usize, v: u64): usize;
export fn readU64Le(buf: &[]u8, pos: usize): u64;
export fn bincodeEncodeU8(vec: SmallVecU8, out: []u8): usize;
export fn bincodeDecodeU8(buf: &[]u8): DecodeU8Result;
export fn bincodeEncodeU64(vec: SmallVecU64, out: []u8): usize;
export fn bincodeDecodeU64(buf: &[]u8): DecodeU64Result;
export class SmallVecUnstructured {
    cursor: usize,
    limit: usize,
    fn new(len: usize): SmallVecUnstructured;
    fn remaining(): usize;
    fn arbitraryU8(_: auto, entropy: &[]u8): SmallVecU8;
    fn arbitraryTakeRestU8(_: auto, entropy: &[]u8): SmallVecU8;
    fn sizeHint(): SizeHint;
}

export class SmallVecVisitor {
    expected_elem_size: usize,
    fn new(elem_size: usize): SmallVecVisitor;
    fn expecting(): string;
}

export fn serializeU64Json(vec: SmallVecU64, out: []u8): usize;
export fn deserializeU64Json(input: string): SmallVecU64;
export fn sliceToSmallVecU64(slice: &[]u64): SmallVecU64;
export fn sliceToSmallVecU8(slice: &[]u8): SmallVecU8;
export fn sliceToSmallVecU32(slice: &[]u32): SmallVecU32;
export fn sliceToSmallVecI64(slice: &[]i64): SmallVecI64;
export fn sliceToSmallVecF64(slice: &[]f64): SmallVecF64;
export fn specFromSliceU64(slice: &[]u64): SmallVecU64;
export fn specFromSliceU8(slice: &[]u8): SmallVecU8;
