// Type definitions for CP

import { writeU64, writeStr } from "cap:fmt";
import { toLowerByte, isSpace, isDigit, trim } from "cap:ascii";
export fn bytUnitMultiplier(unit: string, binary_default: bool): u64;
export fn bytU64Len(val: u64): usize;
export fn parseBytes(input: string, binary_default: bool): i64;
export fn parse(input: string): i64;
export fn formatBytes(bytes: u64, binary: bool, decimals: u32, out: []u8): usize;
export fn formatIec(bytes: u64, out: []u8): usize;
export fn formatSi(bytes: u64, out: []u8): usize;
import { writeU64, writeStr } from "cap:fmt";
export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn eqSlices(a: &[]u8, b: &[]u8): bool;
export fn cmpSlices(a: &[]u8, b: &[]u8): Ordering;
export fn fnv1aHashBytes(data: &[]u8): u64;
export fn saturatingAddUsize(a: usize, b: usize): usize;
export fn saturatingSubUsize(a: usize, b: usize): usize;
export fn saturatingSubUsizeU64(a: usize, b: u64): usize;
export fn minU64Usize(a: u64, b: usize): usize;
export fn minUsize(a: usize, b: usize): usize;
export fn maxUsize(a: usize, b: usize): usize;
export fn bytesCopySlice(dst: []u8, src: &[]u8, n: usize);
export fn fillBytes(dst: []u8, val: u8, n: usize);
export fn signExtend(val: u64, nbytes: usize): i64;
export fn decodeU16Be(src: &[]u8): u16;
export fn decodeU16Le(src: &[]u8): u16;
export fn decodeU16Ne(src: &[]u8): u16;
export fn decodeU32Be(src: &[]u8): u32;
export fn decodeU32Le(src: &[]u8): u32;
export fn decodeU32Ne(src: &[]u8): u32;
export fn decodeU64Be(src: &[]u8): u64;
export fn decodeU64Le(src: &[]u8): u64;
export fn decodeU64Ne(src: &[]u8): u64;
export fn decodeU128Be(src: &[]u8): u128;
export fn decodeU128Le(src: &[]u8): u128;
export fn decodeU128Ne(src: &[]u8): u128;
export fn encodeU16Be(dst: []u8, v: u16);
export fn encodeU16Le(dst: []u8, v: u16);
export fn encodeU16Ne(dst: []u8, v: u16);
export fn encodeU32Be(dst: []u8, v: u32);
export fn encodeU32Le(dst: []u8, v: u32);
export fn encodeU32Ne(dst: []u8, v: u32);
export fn encodeU64Be(dst: []u8, v: u64);
export fn encodeU64Le(dst: []u8, v: u64);
export fn encodeU64Ne(dst: []u8, v: u64);
export fn encodeU128Be(dst: []u8, v: u128);
export fn encodeU128Le(dst: []u8, v: u128);
export fn encodeU128Ne(dst: []u8, v: u128);
export fn f32FromBits(bits: u32): f32;
export fn f32ToBits(val: f32): u32;
export fn f64FromBits(bits: u64): f64;
export fn f64ToBits(val: f64): u64;
export class TryGetError {
    requested: usize,
    available: usize,
    fn new(requested: usize, available: usize): TryGetError;
    fn fmtDisplay(out: []u8): usize;
    fn fmtPanicAdvance(out: []u8): usize;
}

export fn fmtPanicDoesNotFit(size: usize, nbytes: usize, out: []u8): usize;
export class ReadU8Result {
    ok: bool,
    val: u8,
}

export class ReadU16Result {
    ok: bool,
    val: u16,
}

export class ReadU32Result {
    ok: bool,
    val: u32,
}

export class ReadU64Result {
    ok: bool,
    val: u64,
}

export class TryGetUnitResult {
    ok: bool,
    err: TryGetError,
    fn success(): TryGetUnitResult;
    fn failure(requested: usize, available: usize): TryGetUnitResult;
}

export class TryGetU8Result {
    ok: bool,
    val: u8,
    err: TryGetError,
    fn success(v: u8): TryGetU8Result;
    fn failure(requested: usize, available: usize): TryGetU8Result;
}

export class TryGetI8Result {
    ok: bool,
    val: i8,
    err: TryGetError,
    fn success(v: i8): TryGetI8Result;
    fn failure(requested: usize, available: usize): TryGetI8Result;
}

export class TryGetU16Result {
    ok: bool,
    val: u16,
    err: TryGetError,
    fn success(v: u16): TryGetU16Result;
    fn failure(requested: usize, available: usize): TryGetU16Result;
}

export class TryGetI16Result {
    ok: bool,
    val: i16,
    err: TryGetError,
    fn success(v: i16): TryGetI16Result;
    fn failure(requested: usize, available: usize): TryGetI16Result;
}

export class TryGetU32Result {
    ok: bool,
    val: u32,
    err: TryGetError,
    fn success(v: u32): TryGetU32Result;
    fn failure(requested: usize, available: usize): TryGetU32Result;
}

export class TryGetI32Result {
    ok: bool,
    val: i32,
    err: TryGetError,
    fn success(v: i32): TryGetI32Result;
    fn failure(requested: usize, available: usize): TryGetI32Result;
}

export class TryGetU64Result {
    ok: bool,
    val: u64,
    err: TryGetError,
    fn success(v: u64): TryGetU64Result;
    fn failure(requested: usize, available: usize): TryGetU64Result;
}

export class TryGetI64Result {
    ok: bool,
    val: i64,
    err: TryGetError,
    fn success(v: i64): TryGetI64Result;
    fn failure(requested: usize, available: usize): TryGetI64Result;
}

export class TryGetU128Result {
    ok: bool,
    val: u128,
    err: TryGetError,
    fn success(v: u128): TryGetU128Result;
    fn failure(requested: usize, available: usize): TryGetU128Result;
}

export class TryGetI128Result {
    ok: bool,
    val: i128,
    err: TryGetError,
    fn success(v: i128): TryGetI128Result;
    fn failure(requested: usize, available: usize): TryGetI128Result;
}

export class TryGetF32Result {
    ok: bool,
    val: f32,
    err: TryGetError,
    fn success(v: f32): TryGetF32Result;
    fn failure(requested: usize, available: usize): TryGetF32Result;
}

export class TryGetF64Result {
    ok: bool,
    val: f64,
    err: TryGetError,
    fn success(v: f64): TryGetF64Result;
    fn failure(requested: usize, available: usize): TryGetF64Result;
}

export enum BoundKind {
    Unbounded,
    Included,
    Excluded
}

export class RangeBound {
    kind: BoundKind,
    value: usize,
    fn unbounded(): RangeBound;
    fn included(v: usize): RangeBound;
    fn excluded(v: usize): RangeBound;
}

export class SliceRange {
    start: RangeBound,
    end: RangeBound,
    fn range(start: usize, end: usize): SliceRange;
    fn rangeFrom(start: usize): SliceRange;
    fn rangeFull(): SliceRange;
    fn rangeInclusive(start: usize, end: usize): SliceRange;
    fn rangeTo(end: usize): SliceRange;
    fn rangeToInclusive(end: usize): SliceRange;
    fn resolve(len: usize): ResolvedRange;
}

export class ResolvedRange {
    ok: bool,
    begin: usize,
    end: usize,
}

export class IoSlice {
    data: &[]u8,
    fn new(buf: &[]u8): IoSlice;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
}

import { writeStr } from "cap:fmt";
import { SliceRange, bytesCopySlice, fillBytes } from "./error.cp";
export trait UninitIndexOps {
    fn indexRange(start: usize, end: usize): UninitSlice;
    fn indexRangeFrom(start: usize): UninitSlice;
    fn indexRangeFull(): UninitSlice;
    fn indexRangeInclusive(start: usize, end: usize): UninitSlice;
    fn indexRangeTo(end: usize): UninitSlice;
    fn indexRangeToInclusive(end: usize): UninitSlice;
    fn indexSliceRange(r: SliceRange): UninitSlice;
}

export class UninitSlice {
    raw: []u8,
    fn new(slice: []u8): UninitSlice;
    fn uninit(slice: []u8): UninitSlice;
    fn empty(): UninitSlice;
    fn writeByte(_: auto, index: usize, byte: u8): bool;
    fn copyFromSlice(_: auto, src: &[]u8): bool;
    fn copyPrefixFromSlice(_: auto, src: &[]u8): usize;
    fn fill(_: auto, val: u8);
    fn fillPrefix(_: auto, val: u8, cnt: usize): usize;
    fn asUninitSliceMut(_: auto): []u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn prefix(mid: usize): UninitSlice;
    fn suffix(mid: usize): UninitSlice;
    fn fmtDebug(out: []u8): usize;
}

import { readU16BE, readU16LE, readU32BE, readU32LE, readU64BE, readU64LE } from "cap:bin";
import { FEATURE_STD, IoSlice, ReadU8Result, ReadU16Result, ReadU32Result, ReadU64Result, TryGetUnitResult, TryGetU8Result, TryGetI8Result, TryGetU16Result, TryGetI16Result, TryGetU32Result, TryGetI32Result, TryGetU64Result, TryGetI64Result, TryGetU128Result, TryGetI128Result, TryGetF32Result, TryGetF64Result, bytesCopySlice, minUsize, signExtend, decodeU16Be, decodeU16Le, decodeU16Ne, decodeU32Be, decodeU32Le, decodeU32Ne, decodeU64Be, decodeU64Le, decodeU64Ne, decodeU128Be, decodeU128Le, decodeU128Ne, f32FromBits, f64FromBits } from "./error.cp";
export trait Buf {
    fn remaining(): usize;
    fn chunk(): &[]u8;
    fn advance(_: auto, cnt: usize);
    fn hasRemaining(): bool;
    fn copyToSlice(_: auto, dst: []u8): bool;
    fn tryCopyToSlice(_: auto, dst: []u8): TryGetUnitResult;
}

export class SliceBuf {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): SliceBuf;
    fn position(): usize;
    fn asSlice(): &[]u8;
    fn chunksVectored(dst: []IoSlice): usize;
    fn getU8(_: auto): u8;
    fn getI8(_: auto): i8;
    fn getU16(_: auto): u16;
    fn getU16Le(_: auto): u16;
    fn getU16Ne(_: auto): u16;
    fn getI16(_: auto): i16;
    fn getI16Le(_: auto): i16;
    fn getI16Ne(_: auto): i16;
    fn getU32(_: auto): u32;
    fn getU32Le(_: auto): u32;
    fn getU32Ne(_: auto): u32;
    fn getI32(_: auto): i32;
    fn getI32Le(_: auto): i32;
    fn getI32Ne(_: auto): i32;
    fn getU64(_: auto): u64;
    fn getU64Le(_: auto): u64;
    fn getU64Ne(_: auto): u64;
    fn getI64(_: auto): i64;
    fn getI64Le(_: auto): i64;
    fn getI64Ne(_: auto): i64;
    fn getU128(_: auto): u128;
    fn getU128Le(_: auto): u128;
    fn getU128Ne(_: auto): u128;
    fn getI128(_: auto): i128;
    fn getI128Le(_: auto): i128;
    fn getI128Ne(_: auto): i128;
    fn getUint(_: auto, nbytes: usize): u64;
    fn getUintLe(_: auto, nbytes: usize): u64;
    fn getUintNe(_: auto, nbytes: usize): u64;
    fn getInt(_: auto, nbytes: usize): i64;
    fn getIntLe(_: auto, nbytes: usize): i64;
    fn getIntNe(_: auto, nbytes: usize): i64;
    fn getF32(_: auto): f32;
    fn getF32Le(_: auto): f32;
    fn getF32Ne(_: auto): f32;
    fn getF64(_: auto): f64;
    fn getF64Le(_: auto): f64;
    fn getF64Ne(_: auto): f64;
    fn tryGetU8(_: auto): TryGetU8Result;
    fn tryGetI8(_: auto): TryGetI8Result;
    fn tryGetU16(_: auto): TryGetU16Result;
    fn tryGetU16Le(_: auto): TryGetU16Result;
    fn tryGetU16Ne(_: auto): TryGetU16Result;
    fn tryGetI16(_: auto): TryGetI16Result;
    fn tryGetI16Le(_: auto): TryGetI16Result;
    fn tryGetI16Ne(_: auto): TryGetI16Result;
    fn tryGetU32(_: auto): TryGetU32Result;
    fn tryGetU32Le(_: auto): TryGetU32Result;
    fn tryGetU32Ne(_: auto): TryGetU32Result;
    fn tryGetI32(_: auto): TryGetI32Result;
    fn tryGetI32Le(_: auto): TryGetI32Result;
    fn tryGetI32Ne(_: auto): TryGetI32Result;
    fn tryGetU64(_: auto): TryGetU64Result;
    fn tryGetU64Le(_: auto): TryGetU64Result;
    fn tryGetU64Ne(_: auto): TryGetU64Result;
    fn tryGetI64(_: auto): TryGetI64Result;
    fn tryGetI64Le(_: auto): TryGetI64Result;
    fn tryGetI64Ne(_: auto): TryGetI64Result;
    fn tryGetU128(_: auto): TryGetU128Result;
    fn tryGetU128Le(_: auto): TryGetU128Result;
    fn tryGetU128Ne(_: auto): TryGetU128Result;
    fn tryGetI128(_: auto): TryGetI128Result;
    fn tryGetI128Le(_: auto): TryGetI128Result;
    fn tryGetI128Ne(_: auto): TryGetI128Result;
    fn tryGetUint(_: auto, nbytes: usize): TryGetU64Result;
    fn tryGetUintLe(_: auto, nbytes: usize): TryGetU64Result;
    fn tryGetUintNe(_: auto, nbytes: usize): TryGetU64Result;
    fn tryGetInt(_: auto, nbytes: usize): TryGetI64Result;
    fn tryGetIntLe(_: auto, nbytes: usize): TryGetI64Result;
    fn tryGetIntNe(_: auto, nbytes: usize): TryGetI64Result;
    fn tryGetF32(_: auto): TryGetF32Result;
    fn tryGetF32Le(_: auto): TryGetF32Result;
    fn tryGetF32Ne(_: auto): TryGetF32Result;
    fn tryGetF64(_: auto): TryGetF64Result;
    fn tryGetF64Le(_: auto): TryGetF64Result;
    fn tryGetF64Ne(_: auto): TryGetF64Result;
}

export class BytesReader {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): BytesReader;
    fn remaining(): usize;
    fn hasRemaining(): bool;
    fn position(): usize;
    fn chunk(): &[]u8;
    fn advance(_: auto, cnt: usize): bool;
    fn getU8(_: auto): ReadU8Result;
    fn getU16Be(_: auto): ReadU16Result;
    fn getU16Le(_: auto): ReadU16Result;
    fn getU32Be(_: auto): ReadU32Result;
    fn getU32Le(_: auto): ReadU32Result;
    fn getU64Be(_: auto): ReadU64Result;
    fn getU64Le(_: auto): ReadU64Result;
    fn copyToSlice(_: auto, dst: []u8): bool;
    fn toSliceBuf(): SliceBuf;
}

import { FEATURE_STD, IoSlice, TryGetUnitResult, TryGetU8Result, TryGetI8Result, TryGetU16Result, TryGetI16Result, TryGetU32Result, TryGetI32Result, TryGetU64Result, TryGetI64Result, TryGetU128Result, TryGetI128Result, TryGetF32Result, TryGetF64Result, bytesCopySlice, minUsize, minU64Usize, saturatingSubUsizeU64, signExtend, decodeU16Be, decodeU16Le, decodeU16Ne, decodeU32Be, decodeU32Le, decodeU32Ne, decodeU64Be, decodeU64Le, decodeU64Ne, decodeU128Be, decodeU128Le, decodeU128Ne, f32FromBits, f64FromBits } from "./error.cp";
import { Buf, SliceBuf } from "./buf.cp";
export class CursorBuf {
    inner: &[]u8,
    pos: u64,
    fn new(inner: &[]u8): CursorBuf;
    fn position(): u64;
    fn setPosition(_: auto, pos: u64);
    fn getRef(): &[]u8;
    fn chunksVectored(dst: []IoSlice): usize;
    fn getU8(_: auto): u8;
    fn getU16(_: auto): u16;
    fn getU16Le(_: auto): u16;
    fn getU32(_: auto): u32;
    fn getU32Le(_: auto): u32;
    fn getU64(_: auto): u64;
    fn getU64Le(_: auto): u64;
}

export class VecDequeBuf {
    front: &[]u8,
    back: &[]u8,
    front_pos: usize,
    back_pos: usize,
    fn fromSlices(front: &[]u8, back: &[]u8): VecDequeBuf;
    fn frontRemaining(): usize;
    fn backRemaining(): usize;
    fn chunksVectored(dst: []IoSlice): usize;
    fn getU8(_: auto): u8;
    fn getU16(_: auto): u16;
    fn getU16Le(_: auto): u16;
    fn getU32(_: auto): u32;
    fn getU32Le(_: auto): u32;
    fn getU64(_: auto): u64;
    fn getU64Le(_: auto): u64;
}

export class DerefBuf {
    inner: SliceBuf,
    fn new(inner: SliceBuf): DerefBuf;
    fn intoInner(): SliceBuf;
    fn chunksVectored(dst: []IoSlice): usize;
    fn getU8(_: auto): u8;
    fn getI8(_: auto): i8;
    fn getU16(_: auto): u16;
    fn getU16Le(_: auto): u16;
    fn getU16Ne(_: auto): u16;
    fn getI16(_: auto): i16;
    fn getI16Le(_: auto): i16;
    fn getI16Ne(_: auto): i16;
    fn getU32(_: auto): u32;
    fn getU32Le(_: auto): u32;
    fn getU32Ne(_: auto): u32;
    fn getI32(_: auto): i32;
    fn getI32Le(_: auto): i32;
    fn getI32Ne(_: auto): i32;
    fn getU64(_: auto): u64;
    fn getU64Le(_: auto): u64;
    fn getU64Ne(_: auto): u64;
    fn getI64(_: auto): i64;
    fn getI64Le(_: auto): i64;
    fn getI64Ne(_: auto): i64;
    fn getU128(_: auto): u128;
    fn getU128Le(_: auto): u128;
    fn getU128Ne(_: auto): u128;
    fn getI128(_: auto): i128;
    fn getI128Le(_: auto): i128;
    fn getI128Ne(_: auto): i128;
    fn getUint(_: auto, nbytes: usize): u64;
    fn getUintLe(_: auto, nbytes: usize): u64;
    fn getUintNe(_: auto, nbytes: usize): u64;
    fn getInt(_: auto, nbytes: usize): i64;
    fn getIntLe(_: auto, nbytes: usize): i64;
    fn getIntNe(_: auto, nbytes: usize): i64;
    fn getF32(_: auto): f32;
    fn getF32Le(_: auto): f32;
    fn getF32Ne(_: auto): f32;
    fn getF64(_: auto): f64;
    fn getF64Le(_: auto): f64;
    fn getF64Ne(_: auto): f64;
    fn tryGetU8(_: auto): TryGetU8Result;
    fn tryGetI8(_: auto): TryGetI8Result;
    fn tryGetU16(_: auto): TryGetU16Result;
    fn tryGetU16Le(_: auto): TryGetU16Result;
    fn tryGetU16Ne(_: auto): TryGetU16Result;
    fn tryGetI16(_: auto): TryGetI16Result;
    fn tryGetI16Le(_: auto): TryGetI16Result;
    fn tryGetI16Ne(_: auto): TryGetI16Result;
    fn tryGetU32(_: auto): TryGetU32Result;
    fn tryGetU32Le(_: auto): TryGetU32Result;
    fn tryGetU32Ne(_: auto): TryGetU32Result;
    fn tryGetI32(_: auto): TryGetI32Result;
    fn tryGetI32Le(_: auto): TryGetI32Result;
    fn tryGetI32Ne(_: auto): TryGetI32Result;
    fn tryGetU64(_: auto): TryGetU64Result;
    fn tryGetU64Le(_: auto): TryGetU64Result;
    fn tryGetU64Ne(_: auto): TryGetU64Result;
    fn tryGetI64(_: auto): TryGetI64Result;
    fn tryGetI64Le(_: auto): TryGetI64Result;
    fn tryGetI64Ne(_: auto): TryGetI64Result;
    fn tryGetU128(_: auto): TryGetU128Result;
    fn tryGetU128Le(_: auto): TryGetU128Result;
    fn tryGetU128Ne(_: auto): TryGetU128Result;
    fn tryGetI128(_: auto): TryGetI128Result;
    fn tryGetI128Le(_: auto): TryGetI128Result;
    fn tryGetI128Ne(_: auto): TryGetI128Result;
    fn tryGetUint(_: auto, nbytes: usize): TryGetU64Result;
    fn tryGetUintLe(_: auto, nbytes: usize): TryGetU64Result;
    fn tryGetUintNe(_: auto, nbytes: usize): TryGetU64Result;
    fn tryGetInt(_: auto, nbytes: usize): TryGetI64Result;
    fn tryGetIntLe(_: auto, nbytes: usize): TryGetI64Result;
    fn tryGetIntNe(_: auto, nbytes: usize): TryGetI64Result;
    fn tryGetF32(_: auto): TryGetF32Result;
    fn tryGetF32Le(_: auto): TryGetF32Result;
    fn tryGetF32Ne(_: auto): TryGetF32Result;
    fn tryGetF64(_: auto): TryGetF64Result;
    fn tryGetF64Le(_: auto): TryGetF64Result;
    fn tryGetF64Ne(_: auto): TryGetF64Result;
}

import { bytesCopySlice, fillBytes, minUsize, encodeU16Be, encodeU16Le, encodeU16Ne, encodeU32Be, encodeU32Le, encodeU32Ne, encodeU64Be, encodeU64Le, encodeU64Ne, encodeU128Be, encodeU128Le, encodeU128Ne, f32ToBits, f64ToBits } from "./error.cp";
import { UninitSlice } from "./uninit_slice.cp";
import { SliceBuf } from "./buf.cp";
export trait BufMut {
    fn remainingMut(): usize;
    fn advanceMut(_: auto, cnt: usize);
    fn hasRemainingMut(): bool;
    fn chunkMut(_: auto): UninitSlice;
    fn putSlice(_: auto, src: &[]u8): bool;
    fn putBytes(_: auto, val: u8, cnt: usize): bool;
}

export class SliceBufMut {
    data: []u8,
    pos: usize,
    fn new(data: []u8): SliceBufMut;
    fn writtenLen(): usize;
    fn written(): &[]u8;
    fn putBuf(_: auto, src: &mut SliceBuf): bool;
    fn putU8(_: auto, n: u8): bool;
    fn putI8(_: auto, n: i8): bool;
    fn putU16(_: auto, n: u16): bool;
    fn putU16Le(_: auto, n: u16): bool;
    fn putU16Ne(_: auto, n: u16): bool;
    fn putI16(_: auto, n: i16): bool;
    fn putI16Le(_: auto, n: i16): bool;
    fn putI16Ne(_: auto, n: i16): bool;
    fn putU32(_: auto, n: u32): bool;
    fn putU32Le(_: auto, n: u32): bool;
    fn putU32Ne(_: auto, n: u32): bool;
    fn putI32(_: auto, n: i32): bool;
    fn putI32Le(_: auto, n: i32): bool;
    fn putI32Ne(_: auto, n: i32): bool;
    fn putU64(_: auto, n: u64): bool;
    fn putU64Le(_: auto, n: u64): bool;
    fn putU64Ne(_: auto, n: u64): bool;
    fn putI64(_: auto, n: i64): bool;
    fn putI64Le(_: auto, n: i64): bool;
    fn putI64Ne(_: auto, n: i64): bool;
    fn putU128(_: auto, n: u128): bool;
    fn putU128Le(_: auto, n: u128): bool;
    fn putU128Ne(_: auto, n: u128): bool;
    fn putI128(_: auto, n: i128): bool;
    fn putI128Le(_: auto, n: i128): bool;
    fn putI128Ne(_: auto, n: i128): bool;
    fn putUint(_: auto, n: u64, nbytes: usize): bool;
    fn putUintLe(_: auto, n: u64, nbytes: usize): bool;
    fn putUintNe(_: auto, n: u64, nbytes: usize): bool;
    fn putInt(_: auto, n: i64, nbytes: usize): bool;
    fn putIntLe(_: auto, n: i64, nbytes: usize): bool;
    fn putIntNe(_: auto, n: i64, nbytes: usize): bool;
    fn putF32(_: auto, n: f32): bool;
    fn putF32Le(_: auto, n: f32): bool;
    fn putF32Ne(_: auto, n: f32): bool;
    fn putF64(_: auto, n: f64): bool;
    fn putF64Le(_: auto, n: f64): bool;
    fn putF64Ne(_: auto, n: f64): bool;
}

export class VecBufMut {
    storage: [1024]u8,
    len_used: usize,
    fn new(): VecBufMut;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn clear(_: auto);
    fn asSlice(): &[]u8;
    fn copyTo(out: []u8): usize;
    fn putU8(_: auto, n: u8): bool;
    fn putU16(_: auto, n: u16): bool;
    fn putU16Le(_: auto, n: u16): bool;
    fn putU32(_: auto, n: u32): bool;
    fn putU32Le(_: auto, n: u32): bool;
    fn putU64(_: auto, n: u64): bool;
    fn putU64Le(_: auto, n: u64): bool;
}

export class DerefBufMut {
    inner: SliceBufMut,
    fn new(inner: SliceBufMut): DerefBufMut;
    fn intoInner(): SliceBufMut;
    fn putU8(_: auto, n: u8): bool;
    fn putI8(_: auto, n: i8): bool;
    fn putU16(_: auto, n: u16): bool;
    fn putU16Le(_: auto, n: u16): bool;
    fn putU16Ne(_: auto, n: u16): bool;
    fn putI16(_: auto, n: i16): bool;
    fn putI16Le(_: auto, n: i16): bool;
    fn putI16Ne(_: auto, n: i16): bool;
    fn putU32(_: auto, n: u32): bool;
    fn putU32Le(_: auto, n: u32): bool;
    fn putU32Ne(_: auto, n: u32): bool;
    fn putI32(_: auto, n: i32): bool;
    fn putI32Le(_: auto, n: i32): bool;
    fn putI32Ne(_: auto, n: i32): bool;
    fn putU64(_: auto, n: u64): bool;
    fn putU64Le(_: auto, n: u64): bool;
    fn putU64Ne(_: auto, n: u64): bool;
    fn putI64(_: auto, n: i64): bool;
    fn putI64Le(_: auto, n: i64): bool;
    fn putI64Ne(_: auto, n: i64): bool;
    fn putU128(_: auto, n: u128): bool;
    fn putU128Le(_: auto, n: u128): bool;
    fn putU128Ne(_: auto, n: u128): bool;
    fn putI128(_: auto, n: i128): bool;
    fn putI128Le(_: auto, n: i128): bool;
    fn putI128Ne(_: auto, n: i128): bool;
    fn putUint(_: auto, n: u64, nbytes: usize): bool;
    fn putUintLe(_: auto, n: u64, nbytes: usize): bool;
    fn putUintNe(_: auto, n: u64, nbytes: usize): bool;
    fn putInt(_: auto, n: i64, nbytes: usize): bool;
    fn putIntLe(_: auto, n: i64, nbytes: usize): bool;
    fn putIntNe(_: auto, n: i64, nbytes: usize): bool;
    fn putF32(_: auto, n: f32): bool;
    fn putF32Le(_: auto, n: f32): bool;
    fn putF32Ne(_: auto, n: f32): bool;
    fn putF64(_: auto, n: f64): bool;
    fn putF64Le(_: auto, n: f64): bool;
    fn putF64Ne(_: auto, n: f64): bool;
}

import { FEATURE_STD, IoSlice, Ordering, SliceRange, TryGetUnitResult, TryGetU8Result, TryGetI8Result, TryGetU16Result, TryGetI16Result, TryGetU32Result, TryGetI32Result, TryGetU64Result, TryGetI64Result, TryGetU128Result, TryGetI128Result, TryGetF32Result, TryGetF64Result, bytesCopySlice, eqSlices, cmpSlices, fnv1aHashBytes, minUsize, signExtend, decodeU16Be, decodeU16Le, decodeU16Ne, decodeU32Be, decodeU32Le, decodeU32Ne, decodeU64Be, decodeU64Le, decodeU64Ne, decodeU128Be, decodeU128Le, decodeU128Ne, f32FromBits, f64FromBits } from "./error.cp";
import { Buf } from "./buf.cp";
export enum BytesStorageKind {
    Static,
    Inline,
    Shared,
    Owned
}

export class BytesVtable {
    kind: BytesStorageKind,
    supports_unique_check: bool,
    supports_to_mut: bool,
    fn staticVtable(): BytesVtable;
    fn inlineVtable(): BytesVtable;
    fn sharedVtable(): BytesVtable;
    fn ownedVtable(): BytesVtable;
}

export class Bytes {
    storage_kind: BytesStorageKind,
    static_data: &[]u8,
    inline_buf: [512]u8,
    start: usize,
    end: usize,
    ref_cnt: u32,
    fn new(): Bytes;
    fn fromStatic(data: &[]u8): Bytes;
    fn fromStr(s: string): Bytes;
    fn copyFromSlice(data: &[]u8): Bytes;
    fn fromOwner(data: &[]u8): Bytes;
    fn vtable(): BytesVtable;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isUnique(): bool;
    fn asSlice(): &[]u8;
    fn byteAt(idx: usize): u8;
    fn slice(begin: usize, end: usize): Bytes;
    fn sliceRange(r: SliceRange): Bytes;
    fn splitOff(_: auto, at: usize): Bytes;
    fn splitTo(_: auto, at: usize): Bytes;
    fn truncate(_: auto, new_len: usize);
    fn clear(_: auto);
    fn cloneBytes(): Bytes;
    fn copyToBytes(_: auto, n: usize): Bytes;
    fn eqBytes(other: Bytes): bool;
    fn eqSlice(other: &[]u8): bool;
    fn cmpBytes(other: Bytes): Ordering;
    fn cmpSlice(other: &[]u8): Ordering;
    fn hashBytes(): u64;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn chunksVectored(dst: []IoSlice): usize;
    fn tryGetU8(_: auto): TryGetU8Result;
    fn tryGetI8(_: auto): TryGetI8Result;
    fn tryGetU16(_: auto): TryGetU16Result;
    fn tryGetU16Le(_: auto): TryGetU16Result;
    fn tryGetU16Ne(_: auto): TryGetU16Result;
    fn tryGetI16(_: auto): TryGetI16Result;
    fn tryGetI16Le(_: auto): TryGetI16Result;
    fn tryGetU32(_: auto): TryGetU32Result;
    fn tryGetU32Le(_: auto): TryGetU32Result;
    fn tryGetU32Ne(_: auto): TryGetU32Result;
    fn tryGetI32(_: auto): TryGetI32Result;
    fn tryGetI32Le(_: auto): TryGetI32Result;
    fn tryGetU64(_: auto): TryGetU64Result;
    fn tryGetU64Le(_: auto): TryGetU64Result;
    fn tryGetU64Ne(_: auto): TryGetU64Result;
    fn tryGetI64(_: auto): TryGetI64Result;
    fn tryGetI64Le(_: auto): TryGetI64Result;
    fn tryGetU128(_: auto): TryGetU128Result;
    fn tryGetU128Le(_: auto): TryGetU128Result;
    fn tryGetI128(_: auto): TryGetI128Result;
    fn tryGetF32(_: auto): TryGetF32Result;
    fn tryGetF32Le(_: auto): TryGetF32Result;
    fn tryGetF64(_: auto): TryGetF64Result;
    fn tryGetF64Le(_: auto): TryGetF64Result;
    fn getU8(_: auto): u8;
    fn getI8(_: auto): i8;
    fn getU16(_: auto): u16;
    fn getU16Le(_: auto): u16;
    fn getU16Ne(_: auto): u16;
    fn getI16(_: auto): i16;
    fn getI16Le(_: auto): i16;
    fn getU32(_: auto): u32;
    fn getU32Le(_: auto): u32;
    fn getU32Ne(_: auto): u32;
    fn getI32(_: auto): i32;
    fn getI32Le(_: auto): i32;
    fn getU64(_: auto): u64;
    fn getU64Le(_: auto): u64;
    fn getU64Ne(_: auto): u64;
    fn getI64(_: auto): i64;
    fn getI64Le(_: auto): i64;
    fn getU128(_: auto): u128;
    fn getU128Le(_: auto): u128;
    fn getI128(_: auto): i128;
    fn getF32(_: auto): f32;
    fn getF32Le(_: auto): f32;
    fn getF64(_: auto): f64;
    fn getF64Le(_: auto): f64;
}

import { writeU16BE, writeU16LE, writeU32BE, writeU32LE, writeU64BE, writeU64LE } from "cap:bin";
import { Ordering, TryGetUnitResult, bytesCopySlice, fillBytes, eqSlices, cmpSlices, fnv1aHashBytes, minUsize, encodeU16Be, encodeU16Le, encodeU16Ne, encodeU32Be, encodeU32Le, encodeU32Ne, encodeU64Be, encodeU64Le, encodeU64Ne, encodeU128Be, encodeU128Le, encodeU128Ne, f32ToBits, f64ToBits } from "./error.cp";
import { UninitSlice } from "./uninit_slice.cp";
import { Buf } from "./buf.cp";
import { BufMut } from "./buf_mut.cp";
import { Bytes, BytesStorageKind } from "./bytes.cp";
export fn originalCapacityToRepr(cap: usize): usize;
export fn originalCapacityFromRepr(repr: usize): usize;
export class TryIntoMutResult {
    ok: bool,
    mut_buf: BytesMut,
    bytes: Bytes,
}

export class BytesMut {
    buf: [512]u8,
    used: usize,
    kind: u8,
    orig_cap_repr: usize,
    fn new(): BytesMut;
    fn withCapacity(cap: usize): BytesMut;
    fn zeroed(length: usize): BytesMut;
    fn fromSlice(src: &[]u8): BytesMut;
    fn fromStr(s: string): BytesMut;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn truncate(_: auto, new_len: usize);
    fn resize(_: auto, new_len: usize, value: u8);
    fn setLen(_: auto, new_len: usize);
    fn reserve(additional: usize): bool;
    fn tryReclaim(additional: usize): bool;
    fn byteAt(idx: usize): u8;
    fn asSlice(): &[]u8;
    fn asSliceMut(_: auto): []u8;
    fn spareCapacityMut(_: auto): []u8;
    fn freeze(): Bytes;
    fn extendFromSlice(_: auto, extend: &[]u8): bool;
    fn splitOff(_: auto, at: usize): BytesMut;
    fn split(_: auto): BytesMut;
    fn splitToBuf(_: auto, at: usize): BytesMut;
    fn unsplit(_: auto, other: BytesMut): bool;
    fn splitTo(_: auto, at: usize, out: []u8): i64;
    fn copyAll(out: []u8): usize;
    fn copyToBytes(_: auto, n: usize): Bytes;
    fn writeStr(_: auto, s: string): bool;
    fn cloneBytesMut(): BytesMut;
    fn eqBytesMut(other: BytesMut): bool;
    fn eqSlice(other: &[]u8): bool;
    fn cmpBytesMut(other: BytesMut): Ordering;
    fn cmpSlice(other: &[]u8): Ordering;
    fn hashBytesMut(): u64;
    fn putU8(_: auto, v: u8): bool;
    fn putI8(_: auto, v: i8): bool;
    fn putU16Be(_: auto, v: u16): bool;
    fn putU16(_: auto, v: u16): bool;
    fn putU16Le(_: auto, v: u16): bool;
    fn putU16Ne(_: auto, v: u16): bool;
    fn putI16(_: auto, v: i16): bool;
    fn putI16Le(_: auto, v: i16): bool;
    fn putI16Ne(_: auto, v: i16): bool;
    fn putU32Be(_: auto, v: u32): bool;
    fn putU32(_: auto, v: u32): bool;
    fn putU32Le(_: auto, v: u32): bool;
    fn putU32Ne(_: auto, v: u32): bool;
    fn putI32(_: auto, v: i32): bool;
    fn putI32Le(_: auto, v: i32): bool;
    fn putI32Ne(_: auto, v: i32): bool;
    fn putU64Be(_: auto, v: u64): bool;
    fn putU64(_: auto, v: u64): bool;
    fn putU64Le(_: auto, v: u64): bool;
    fn putU64Ne(_: auto, v: u64): bool;
    fn putI64(_: auto, v: i64): bool;
    fn putI64Le(_: auto, v: i64): bool;
    fn putI64Ne(_: auto, v: i64): bool;
    fn putU128(_: auto, v: u128): bool;
    fn putU128Le(_: auto, v: u128): bool;
    fn putU128Ne(_: auto, v: u128): bool;
    fn putI128(_: auto, v: i128): bool;
    fn putI128Le(_: auto, v: i128): bool;
    fn putI128Ne(_: auto, v: i128): bool;
    fn putUint(_: auto, n: u64, nbytes: usize): bool;
    fn putUintLe(_: auto, n: u64, nbytes: usize): bool;
    fn putInt(_: auto, n: i64, nbytes: usize): bool;
    fn putIntLe(_: auto, n: i64, nbytes: usize): bool;
    fn putF32(_: auto, v: f32): bool;
    fn putF32Le(_: auto, v: f32): bool;
    fn putF64(_: auto, v: f64): bool;
    fn putF64Le(_: auto, v: f64): bool;
}

export fn tryBytesIntoMut(b: Bytes): TryIntoMutResult;
export fn bytesIntoMut(b: Bytes): BytesMut;
import { FEATURE_STD, IoSlice, TryGetUnitResult, bytesCopySlice, fillBytes, minUsize, saturatingAddUsize, decodeU16Be, decodeU16Le, decodeU32Be, decodeU32Le, decodeU64Be, decodeU64Le, encodeU16Be, encodeU16Le, encodeU32Be, encodeU32Le, encodeU64Be, encodeU64Le } from "./error.cp";
import { UninitSlice } from "./uninit_slice.cp";
import { Buf, SliceBuf } from "./buf.cp";
import { BufMut, SliceBufMut } from "./buf_mut.cp";
import { Bytes } from "./bytes.cp";
import { BytesMut } from "./bytes_mut.cp";
export trait IoRead {
    fn read(_: auto, dst: []u8): usize;
}

export trait IoBufRead {
    fn fillBuf(): &[]u8;
    fn consume(_: auto, amt: usize);
}

export trait IoWrite {
    fn write(_: auto, src: &[]u8): usize;
    fn flush(_: auto): bool;
}

export class ChainBuf {
    a: SliceBuf,
    b: SliceBuf,
    fn new(a: SliceBuf, b: SliceBuf): ChainBuf;
    fn firstRef(): SliceBuf;
    fn lastRef(): SliceBuf;
    fn chunksVectored(dst: []IoSlice): usize;
    fn copyToBytes(_: auto, len: usize): Bytes;
    fn getU8(_: auto): u8;
    fn getU16(_: auto): u16;
    fn getU16Le(_: auto): u16;
    fn getU32(_: auto): u32;
    fn getU32Le(_: auto): u32;
    fn getU64(_: auto): u64;
    fn getU64Le(_: auto): u64;
}

export class ChainBufMut {
    a: SliceBufMut,
    b: SliceBufMut,
    fn new(a: SliceBufMut, b: SliceBufMut): ChainBufMut;
    fn putU8(_: auto, v: u8): bool;
    fn putU16(_: auto, v: u16): bool;
    fn putU16Le(_: auto, v: u16): bool;
    fn putU32(_: auto, v: u32): bool;
    fn putU32Le(_: auto, v: u32): bool;
    fn putU64(_: auto, v: u64): bool;
    fn putU64Le(_: auto, v: u64): bool;
}

export class TakeBuf {
    inner: SliceBuf,
    lim: usize,
    fn new(inner: SliceBuf, max_len: usize): TakeBuf;
    fn intoInner(): SliceBuf;
    fn getRef(): SliceBuf;
    fn limit(): usize;
    fn setLimit(_: auto, lim: usize);
    fn chunksVectored(dst: []IoSlice): usize;
    fn copyToBytes(_: auto, len: usize): Bytes;
    fn getU8(_: auto): u8;
    fn getU16(_: auto): u16;
    fn getU32(_: auto): u32;
    fn getU64(_: auto): u64;
}

export class LimitBufMut {
    inner: SliceBufMut,
    lim: usize,
    fn new(inner: SliceBufMut, max_len: usize): LimitBufMut;
    fn intoInner(): SliceBufMut;
    fn limit(): usize;
    fn setLimit(_: auto, lim: usize);
    fn putU8(_: auto, v: u8): bool;
    fn putU16(_: auto, v: u16): bool;
    fn putU32(_: auto, v: u32): bool;
    fn putU64(_: auto, v: u64): bool;
}

export class IterByteResult {
    has_val: bool,
    val: u8,
}

export class IntoIter {
    inner: SliceBuf,
    fn new(inner: SliceBuf): IntoIter;
    fn intoInner(): SliceBuf;
    fn getRef(): SliceBuf;
    fn next(_: auto): IterByteResult;
    fn len(): usize;
    fn isEmpty(): bool;
    fn collectInto(_: auto, dst: []u8): usize;
}

export class Reader {
    buf: SliceBuf,
    fn new(buf: SliceBuf): Reader;
    fn getRef(): SliceBuf;
    fn intoInner(): SliceBuf;
}

export class Writer {
    buf: SliceBufMut,
    fn new(buf: SliceBufMut): Writer;
    fn intoInner(): SliceBufMut;
}

import { writeStr } from "cap:fmt";
import { FEATURE_SERDE, bytesCopySlice, minUsize } from "./error.cp";
import { Bytes } from "./bytes.cp";
import { BytesMut, BYTES_MUT_CAP } from "./bytes_mut.cp";
export trait DebugFmt {
    fn fmtDebug(out: []u8): usize;
}

export trait LowerHexFmt {
    fn fmtLowerHex(out: []u8): usize;
}

export trait UpperHexFmt {
    fn fmtUpperHex(out: []u8): usize;
}

export fn fmtDebugSlice(data: &[]u8, out: []u8): usize;
export fn fmtLowerHexSlice(data: &[]u8, out: []u8): usize;
export fn fmtUpperHexSlice(data: &[]u8, out: []u8): usize;
export class BytesRef {
    data: &[]u8,
    fn new(data: &[]u8): BytesRef;
}

export trait SerdeSerializeBytes {
    fn serializeBytes(out: []u8): usize;
}

export class BytesVisitor {
    max_hint: usize,
    fn new(): BytesVisitor;
    fn expecting(out: []u8): usize;
    fn visitBytes(v: &[]u8): Bytes;
    fn visitByteBuf(v: &[]u8): Bytes;
    fn visitStr(v: string): Bytes;
    fn visitString(v: string): Bytes;
    fn visitSeq(seq: &[]u8): Bytes;
}

export class BytesMutVisitor {
    max_hint: usize,
    fn new(): BytesMutVisitor;
    fn expecting(out: []u8): usize;
    fn visitBytes(v: &[]u8): BytesMut;
    fn visitByteBuf(v: &[]u8): BytesMut;
    fn visitStr(v: string): BytesMut;
    fn visitString(v: string): BytesMut;
    fn visitSeq(seq: &[]u8): BytesMut;
}

