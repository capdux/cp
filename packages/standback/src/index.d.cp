// Type definitions for CP

export fn memchr(needle: u8, haystack: &[]u8): usize?;
export fn memrchr(needle: u8, haystack: &[]u8): usize?;
export fn memchr2(n1: u8, n2: u8, haystack: &[]u8): usize?;
export fn memrchr2(n1: u8, n2: u8, haystack: &[]u8): usize?;
export fn memchr3(n1: u8, n2: u8, n3: u8, haystack: &[]u8): usize?;
export fn memrchr3(n1: u8, n2: u8, n3: u8, haystack: &[]u8): usize?;
export fn countByte(needle: u8, haystack: &[]u8): usize;
export fn findFirstNotByte(byte: u8, haystack: &[]u8): usize?;
export fn findLastNotByte(byte: u8, haystack: &[]u8): usize?;
export fn allBytesEqual(byte: u8, haystack: &[]u8): bool;
export fn findAllByteOffsets(allocator: std.mem.Allocator, needle: u8, haystack: &[]u8): ![]usize;
import { memchr, memrchr } from "./memchr.cp";
export class SearchStep {
    kind: SearchStepKind,
    start: usize,
    end: usize,
    fn matchRange(s: usize, e: usize): SearchStep;
    fn rejectRange(s: usize, e: usize): SearchStep;
    fn done(): SearchStep;
    fn isMatch(): bool;
    fn isDone(): bool;
}

export class MatchSpan {
    start: usize,
    end: usize,
    fn len(): usize;
    fn slice(haystack: &[]u8): &[]u8;
}

export class StrSearcher {
    haystack: &[]u8,
    needle: &[]u8,
    finger: usize,
    finger_back: usize,
    empty_done: bool,
    fn init(haystack: &[]u8, needle: &[]u8): StrSearcher;
    fn nextMatch(_: auto): MatchSpan?;
    fn nextMatchBack(_: auto): MatchSpan?;
    fn nextStep(_: auto): SearchStep;
}

export fn findStr(haystack: &[]u8, needle: &[]u8): usize?;
export fn rfindStr(haystack: &[]u8, needle: &[]u8): usize?;
export fn countMatches(haystack: &[]u8, needle: &[]u8): usize;
export fn replaceAll(allocator: std.mem.Allocator, haystack: &[]u8, needle_from: &[]u8, to: &[]u8): ![]u8;
export fn splitInclusive(allocator: std.mem.Allocator, haystack: &[]u8, delim: &[]u8): ![]&[]u8;
export class SelectNthResultI64 {
    less: []i64,
    pivot: i64,
    greater: []i64,
}

export fn isSortedI64(slice: &[]i64): bool;
export fn isSortedU64(slice: &[]u64): bool;
export fn partitionPointI64(slice: &[]i64, target: i64): usize;
export fn upperBoundI64(slice: &[]i64, target: i64): usize;
export fn binarySearchI64(slice: &[]i64, target: i64): usize?;
export fn insertionSortI64(slice: []i64);
export fn siftDownI64(slice: []i64, start: usize, end: usize);
export fn heapsortI64(slice: []i64);
export fn swapI64(slice: []i64, a: usize, b: usize);
export fn partitionI64(slice: []i64, lo: usize, hi: usize): usize;
export fn selectNthUnstableI64(slice: []i64, index: usize): SelectNthResultI64;
export fn sortUnstableI64(slice: []i64);
export fn introsortI64(slice: []i64, lo: usize, hi: usize, depth: usize);
export fn dedupInPlaceI64(slice: []i64): []i64;
export fn divEuclidI64(lhs: i64, rhs: i64): i64;
export fn remEuclidI64(lhs: i64, rhs: i64): i64;
export fn divEuclidI32(lhs: i32, rhs: i32): i32;
export fn remEuclidI32(lhs: i32, rhs: i32): i32;
export fn unsignedAbsI64(val: i64): u64;
export fn unsignedAbsI32(val: i32): u32;
export fn saturatingNegI64(val: i64): i64;
export fn saturatingAbsI64(val: i64): i64;
export fn clampI64(val: i64, min_v: i64, max_v: i64): i64;
export fn clampU64(val: u64, min_v: u64, max_v: u64): u64;
export fn absDiffU64(a: u64, b: u64): u64;
export fn absDiffI64(a: i64, b: i64): u64;
export fn checkedIlog2U64(val: u64): u32?;
export fn checkedIlog10U64(val: u64): u32?;
export fn divCeilU64(lhs: u64, rhs: u64): u64;
export fn nextMultipleOfU64(lhs: u64, rhs: u64): u64;
export fn isMultipleOfU64(lhs: u64, rhs: u64): bool;
export fn midpointU64(a: u64, b: u64): u64;
export fn isPowerOfTwoU64(val: u64): bool;
export fn checkedNextPowerOfTwoU64(val: u64): u64?;
export fn leadingOnesU64(val: u64): u32;
export fn trailingOnesU64(val: u64): u32;
export fn clampF64(val: f64, min_v: f64, max_v: f64): f64;
export fn clampF32(val: f32, min_v: f32, max_v: f32): f32;
export fn totalCmpF64(a: f64, b: f64): FloatOrdering;
export fn totalCmpF32(a: f32, b: f32): FloatOrdering;
export fn remEuclidF64(lhs: f64, rhs: f64): f64;
export fn divEuclidF64(lhs: f64, rhs: f64): f64;
export fn copysignF64(mag: f64, sign: f64): f64;
export fn isSubnormalF64(val: f64): bool;
export fn nextUpF64(val: f64): f64;
export fn nextDownF64(val: f64): f64;
export fn toDegreesF64(rad: f64): f64;
export fn toRadiansF64(deg: f64): f64;
export fn lerpF64(a: f64, b: f64, t: f64): f64;
export class Duration {
    secs: u64,
    nanos: u32,
    fn zero(): Duration;
    fn max(): Duration;
    fn new(secs: u64, nanos: u32): Duration;
    fn fromSecs(secs: u64): Duration;
    fn fromMillis(millis: u64): Duration;
    fn fromMicros(micros: u64): Duration;
    fn fromNanos(nanos: u64): Duration;
    fn tryFromSecsF64(secs: f64): !Duration;
    fn isZero(): bool;
    fn asSecs(): u64;
    fn subsecMillis(): u32;
    fn subsecMicros(): u32;
    fn subsecNanos(): u32;
    fn asMillis(): u128;
    fn asMicros(): u128;
    fn asNanos(): u128;
    fn asSecsF64(): f64;
    fn checkedAdd(rhs: Duration): Duration?;
    fn saturatingAdd(rhs: Duration): Duration;
    fn checkedSub(rhs: Duration): Duration?;
    fn saturatingSub(rhs: Duration): Duration;
    fn saturatingMul(rhs: u32): Duration;
    fn divDurationF64(rhs: Duration): f64;
    fn absDiff(other: Duration): Duration;
    fn eql(other: Duration): bool;
}

export fn fillBytes(slice: []u8, value: u8);
export fn fillI64(slice: []i64, value: i64);
export fn stripPrefixBytes(slice: &[]u8, prefix: &[]u8): (&[]u8)?;
export fn stripSuffixBytes(slice: &[]u8, suffix: &[]u8): (&[]u8)?;
export fn reverseBytes(slice: []u8);
export fn rotateLeftBytes(slice: []u8, mid: usize);
export fn rotateRightBytes(slice: []u8, k: usize);
export fn copyWithinBytes(slice: []u8, src_start: usize, src_end: usize, dest: usize): bool;
export fn swapWithSliceBytes(a: []u8, b: []u8): bool;
export class ZipPairI64 {
    first: i64,
    second: i64,
}

export fn zipSlicesI64(allocator: std.mem.Allocator, a: &[]i64, b: &[]i64): ![]ZipPairI64;
export class ChunksExactBytes {
    data: &[]u8,
    chunk_size: usize,
    pos: usize,
    fn init(data: &[]u8, chunk_size: usize): ChunksExactBytes;
    fn next(_: auto): (&[]u8)?;
    fn remainder(): &[]u8;
}

export class WindowsBytes {
    data: &[]u8,
    window_size: usize,
    pos: usize,
    fn init(data: &[]u8, window_size: usize): WindowsBytes;
    fn next(_: auto): (&[]u8)?;
}

export class SplitPairBytes {
    left: &[]u8,
    right: &[]u8,
}

export fn splitAtCheckedBytes(slice: &[]u8, mid: usize): SplitPairBytes?;
import { findStr, rfindStr } from "./pattern.cp";
export class SplitOnceResult {
    before: &[]u8,
    after: &[]u8,
}

export fn stripPrefixStr(s: &[]u8, prefix: &[]u8): (&[]u8)?;
export fn stripSuffixStr(s: &[]u8, suffix: &[]u8): (&[]u8)?;
export fn splitOnceStr(s: &[]u8, delim: &[]u8): SplitOnceResult?;
export fn rsplitOnceStr(s: &[]u8, delim: &[]u8): SplitOnceResult?;
export fn isCharBoundary(s: &[]u8, index: usize): bool;
export fn floorCharBoundary(s: &[]u8, index: usize): usize;
export fn ceilCharBoundary(s: &[]u8, index: usize): usize;
export fn isAsciiWhitespace(b: u8): bool;
export fn splitAsciiWhitespace(allocator: std.mem.Allocator, s: &[]u8): ![]&[]u8;
export fn charToDigit(ch: u8, radix: u32): u32?;
export fn escapeDebugStr(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn trimStartChars(s: &[]u8, chars: &[]u8): &[]u8;
export fn trimEndChars(s: &[]u8, chars: &[]u8): &[]u8;
export fn makeAsciiLowercase(s: []u8);
export fn makeAsciiUppercase(s: []u8);
export class NonZeroUsize {
    value: usize,
    fn new(val: usize): NonZeroUsize?;
    fn get(): usize;
    fn isPowerOfTwo(): bool;
}

export fn availableParallelism(): NonZeroUsize;
export fn ControlFlow(comptime B: type, comptime C: type): type;
export fn optionXorI64(a: i64?, b: i64?): i64?;
export fn optionContainsI64(opt: i64?, target: i64): bool;
export class OptionPairI64 {
    first: i64,
    second: i64,
}

export fn optionZipI64(a: i64?, b: i64?): OptionPairI64?;
export fn boolThenSomeI64(cond: bool, val: i64): i64?;
export fn memTakeUsize(dest: &mut usize): usize;
export fn memReplaceUsize(dest: &mut usize, src: usize): usize;
export fn memSwapUsize(a: &mut usize, b: &mut usize);
export class RangeInclusiveI64 {
    start: i64,
    end: i64,
    fn init(start: i64, end: i64): RangeInclusiveI64;
    fn isEmpty(): bool;
    fn contains(val: i64): bool;
    fn len(): u64;
}

export class RustVersion {
    major: u16,
    minor: u16,
    patch: u16,
    fn init(major: u16, minor: u16, patch: u16): RustVersion;
    fn compare(other: RustVersion): i8;
    fn atLeast(min: RustVersion): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class BackportEntry {
    item_path: &[]u8,
    stabilized_minor: u16,
    kind: BackportKind,
    module: &[]u8,
    description: &[]u8,
}

export fn needsBackport(rustc_ver: RustVersion, item_path: &[]u8): bool;
export fn countRequiredBackports(rustc_ver: RustVersion): usize;
export fn formatBackportSummary(allocator: std.mem.Allocator, rustc_ver: RustVersion): ![]u8;
export enum BoundI64 {
    included,
    excluded,
    unbounded
}

export enum BoundUsize {
    included,
    excluded,
    unbounded
}

export class RangeI64 {
    start: BoundI64,
    end: BoundI64,
    fn full(): RangeI64;
    fn from(start: i64): RangeI64;
    fn to(end: i64): RangeI64;
    fn toInclusive(end: i64): RangeI64;
    fn halfOpen(start: i64, end: i64): RangeI64;
    fn inclusive(start: i64, end: i64): RangeI64;
    fn contains(value: i64): bool;
    fn isEmpty(): bool;
    fn clamp(value: i64): i64;
    fn overlaps(other: RangeI64): bool;
}

export class ResolvedRange {
    start: usize,
    end: usize,
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn resolveRangeBounds(start_b: BoundUsize, end_b: BoundUsize, len: usize): ResolvedRange?;
export fn u16ToBeBytes(v: u16): [2]u8;
export fn u16FromBeBytes(b: [2]u8): u16;
export fn u16ToLeBytes(v: u16): [2]u8;
export fn u16FromLeBytes(b: [2]u8): u16;
export fn u32ToBeBytes(v: u32): [4]u8;
export fn u32FromBeBytes(b: [4]u8): u32;
export fn u32ToLeBytes(v: u32): [4]u8;
export fn u32FromLeBytes(b: [4]u8): u32;
export fn u64ToBeBytes(v: u64): [8]u8;
export fn u64FromBeBytes(b: [8]u8): u64;
export fn u64ToLeBytes(v: u64): [8]u8;
export fn u64FromLeBytes(b: [8]u8): u64;
export fn i64ToBeBytes(v: i64): [8]u8;
export fn i64FromBeBytes(b: [8]u8): i64;
export fn f32ToBeBytes(v: f32): [4]u8;
export fn f32FromBeBytes(b: [4]u8): f32;
export fn f64ToBeBytes(v: f64): [8]u8;
export fn f64FromBeBytes(b: [8]u8): f64;
export class ByteChunksExact {
    data: &[]u8,
    chunk_size: usize,
    pos: usize,
    fn init(data: &[]u8, chunk_size: usize): ByteChunksExact;
    fn next(_: auto): (&[]u8)?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn byteChunksExactRemainder(data: &[]u8, chunk_size: usize): &[]u8;
export class ByteRChunksExact {
    data: &[]u8,
    chunk_size: usize,
    end: usize,
    fn init(data: &[]u8, chunk_size: usize): ByteRChunksExact;
    fn next(_: auto): (&[]u8)?;
    fn len(): usize;
}

export fn byteRChunksExactRemainder(data: &[]u8, chunk_size: usize): &[]u8;
export class ByteWindows {
    data: &[]u8,
    size: usize,
    pos: usize,
    fn init(data: &[]u8, size: usize): ByteWindows;
    fn next(_: auto): (&[]u8)?;
    fn remaining(): usize;
}

export class I64Windows {
    data: &[]i64,
    size: usize,
    pos: usize,
    fn init(data: &[]i64, size: usize): I64Windows;
    fn next(_: auto): (&[]i64)?;
    fn remaining(): usize;
}

export class ByteSplitN {
    data: &[]u8,
    delim: u8,
    remaining_parts: usize,
    pos: usize,
    finished: bool,
    fn init(data: &[]u8, delim: u8, n: usize): ByteSplitN;
    fn next(_: auto): (&[]u8)?;
}

export class SplitFirstByte {
    first: u8,
    rest: &[]u8,
}

export class SplitLastByte {
    last: u8,
    init_slice: &[]u8,
}

export fn splitFirstByte(data: &[]u8): SplitFirstByte?;
export fn splitLastByte(data: &[]u8): SplitLastByte?;
export fn chunkFillBytes(dst: []u8, value: u8);
export fn chunkFillI64(dst: []i64, value: i64);
export fn fillI64With(dst: []i64, f: &(usize) => i64);
export fn swapWithSliceBytes(a: []u8, b: []u8): bool;
export fn swapWithSliceI64(a: []i64, b: []i64): bool;
export fn copyWithinBytes(buf: []u8, src_start: usize, src_end: usize, dest: usize): bool;
export fn rotateLeftI64(buf: []i64, mid: usize): bool;
export fn rotateRightI64(buf: []i64, k: usize): bool;
export fn reverseI64(buf: []i64);
export fn sliceStripPrefix(data: &[]u8, prefix: &[]u8): (&[]u8)?;
export fn sliceStripSuffix(data: &[]u8, suffix: &[]u8): (&[]u8)?;
export class ByteSlicePair {
    left: &[]u8,
    right: &[]u8,
}

export fn splitAtCheckedBytes(data: &[]u8, mid: usize): ByteSlicePair?;
export class ArrayIntoIterI64 {
    buf: [32]i64,
    alive_start: usize,
    alive_end: usize,
    fn init(src: &[]i64): ArrayIntoIterI64;
    fn next(_: auto): i64?;
    fn nextBack(_: auto): i64?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]i64;
    fn clone(): ArrayIntoIterI64;
}

export class ArrayIntoIterU8 {
    buf: [64]u8,
    alive_start: usize,
    alive_end: usize,
    fn init(src: &[]u8): ArrayIntoIterU8;
    fn next(_: auto): u8?;
    fn nextBack(_: auto): u8?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
}

export fn array4MapI64(arr: [4]i64, f: &(i64) => i64): [4]i64;
export fn array8MapI64(arr: [8]i64, f: &(i64) => i64): [8]i64;
export fn array8FromFn(f: &(usize) => i64): [8]i64;
export fn array16FromFnU8(f: &(usize) => u8): [16]u8;
export fn array8TryMapI64(arr: [8]i64, f: &(i64) => i64?): [8]i64?;
export class I64Pair {
    first: i64,
    second: i64,
}

export fn array4ZipI64(a: [4]i64, b: [4]i64): [4]I64Pair;
export class PeekableBytes {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): PeekableBytes;
    fn peek(): u8?;
    fn next(_: auto): u8?;
    fn nextIf(_: auto, pred: &(u8) => bool): u8?;
    fn nextIfEq(_: auto, expected: u8): u8?;
    fn remaining(): &[]u8;
    fn isEmpty(): bool;
}

export class PeekableI64 {
    data: &[]i64,
    pos: usize,
    fn init(data: &[]i64): PeekableI64;
    fn peek(): i64?;
    fn next(_: auto): i64?;
    fn nextIf(_: auto, pred: &(i64) => bool): i64?;
    fn nextIfEq(_: auto, expected: i64): i64?;
    fn remaining(): &[]i64;
}

export fn sliceToArray4U8(src: &[]u8): [4]u8?;
export fn sliceToArray8U8(src: &[]u8): [8]u8?;
export fn sliceToArray16U8(src: &[]u8): [16]u8?;
export fn sliceToArray32U8(src: &[]u8): [32]u8?;
export fn u32LeadingOnes(v: u32): u32;
export fn u32TrailingOnes(v: u32): u32;
export fn u64LeadingOnes(v: u64): u32;
export fn u64TrailingOnes(v: u64): u32;
export fn u32IsPowerOfTwo(v: u32): bool;
export fn u64IsPowerOfTwo(v: u64): bool;
export fn u32CheckedNextPowerOfTwo(v: u32): u32?;
export fn u64CheckedNextPowerOfTwo(v: u64): u64?;
export fn u32CheckedIlog2(v: u32): u32?;
export fn u64CheckedIlog2(v: u64): u32?;
export fn u64CheckedIlog10(v: u64): u32?;
export fn u64CheckedIlog(v: u64, base: u64): u32?;
export fn u64DivCeil(lhs: u64, rhs: u64): u64?;
export fn usizeDivCeil(lhs: usize, rhs: usize): usize?;
export fn u64IsMultipleOf(lhs: u64, rhs: u64): bool;
export fn u64CheckedNextMultipleOf(lhs: u64, rhs: u64): u64?;
export fn u64Midpoint(a: u64, b: u64): u64;
export fn i64Midpoint(a: i64, b: i64): i64;
export class CarryU64 {
    value: u64,
    carry: bool,
}

export fn u64CarryingAdd(lhs: u64, rhs: u64, carry: bool): CarryU64;
export fn u64BorrowingSub(lhs: u64, rhs: u64, borrow: bool): CarryU64;
export class WideU64 {
    low: u64,
    high: u64,
}

export fn u64WideningMul(lhs: u64, rhs: u64): WideU64;
export fn u64CarryingMul(lhs: u64, rhs: u64, carry: u64): WideU64;
export fn u32ReverseBits(v: u32): u32;
export fn u64ReverseBits(v: u64): u64;
export fn u32SwapBytes(v: u32): u32;
export fn u64SwapBytes(v: u64): u64;
export fn u32RotateLeft(v: u32, n: u32): u32;
export fn u32RotateRight(v: u32, n: u32): u32;
export fn u64RotateLeft(v: u64, n: u32): u64;
export fn u64RotateRight(v: u64, n: u32): u64;
export fn u64Isqrt(v: u64): u64;
export fn u32Isqrt(v: u32): u32;
export fn u64AbsDiff(a: u64, b: u64): u64;
export fn i64AbsDiff(a: i64, b: i64): u64;
export fn charFromU32(code: u32): u21?;
export fn charIsAscii(c: u21): bool;
export fn isAsciiAlphabetic(b: u8): bool;
export fn isAsciiUppercase(b: u8): bool;
export fn isAsciiLowercase(b: u8): bool;
export fn isAsciiDigit(b: u8): bool;
export fn isAsciiAlphanumeric(b: u8): bool;
export fn isAsciiHexdigit(b: u8): bool;
export fn isAsciiOctdigit(b: u8): bool;
export fn isAsciiWhitespace(b: u8): bool;
export fn isAsciiControl(b: u8): bool;
export fn isAsciiGraphic(b: u8): bool;
export fn isAsciiPunctuation(b: u8): bool;
export fn toAsciiUppercase(b: u8): u8;
export fn toAsciiLowercase(b: u8): u8;
export fn charLenUtf8(c: u21): usize;
export fn charLenUtf16(c: u21): usize;
export class Utf8Encoded {
    bytes: [4]u8,
    len: usize,
    fn asSlice(): &[]u8;
}

export fn charEncodeUtf8(c: u21): Utf8Encoded;
export class Utf16Encoded {
    units: [2]u16,
    len: usize,
}

export fn charEncodeUtf16(c: u21): Utf16Encoded;
export fn charToDigit(c: u21, radix: u32): u32?;
export fn charFromDigit(num: u32, radix: u32): u21?;
export fn charIsDigit(c: u21, radix: u32): bool;
export fn charEscapeDebug(allocator: std.mem.Allocator, c: u21): ![]u8;
export fn charEscapeUnicode(allocator: std.mem.Allocator, c: u21): ![]u8;
export fn appendUnicodeEscape(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), c: u21): !void;
export class Utf8Chars {
    bytes: &[]u8,
    pos: usize,
    fn init(bytes: &[]u8): Utf8Chars;
    fn next(_: auto): u21?;
    fn countChars(bytes: &[]u8): usize;
}

export enum FmtAlign {
    left,
    right,
    center
}

export class FmtSpec {
    width: usize,
    fill: u8,
    align_mode: FmtAlign,
    alternate: bool,
    sign_plus: bool,
    fn defaultSpec(): FmtSpec;
    fn zeroPad(width: usize): FmtSpec;
}

export class FmtBuf {
    buf: std.ArrayList(u8),
    fn init(): FmtBuf;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
    fn writeByte(_: auto, allocator: std.mem.Allocator, b: u8): !void;
    fn writeStr(_: auto, allocator: std.mem.Allocator, s: &[]u8): !void;
    fn writeRepeat(_: auto, allocator: std.mem.Allocator, b: u8, count: usize): !void;
    fn writePadded(_: auto, allocator: std.mem.Allocator, s: &[]u8, spec: FmtSpec): !void;
    fn writeU64Radix(_: auto, allocator: std.mem.Allocator, value: u64, radix: u8, uppercase: bool): !void;
    fn writeI64Decimal(_: auto, allocator: std.mem.Allocator, value: i64, sign_plus: bool): !void;
    fn writeHexLower(_: auto, allocator: std.mem.Allocator, value: u64, alternate: bool): !void;
    fn writeHexUpper(_: auto, allocator: std.mem.Allocator, value: u64, alternate: bool): !void;
    fn writeBinary(_: auto, allocator: std.mem.Allocator, value: u64, alternate: bool): !void;
    fn writeOctal(_: auto, allocator: std.mem.Allocator, value: u64, alternate: bool): !void;
    fn writeBool(_: auto, allocator: std.mem.Allocator, v: bool): !void;
    fn writeQuotedString(_: auto, allocator: std.mem.Allocator, s: &[]u8): !void;
    fn toOwnedSlice(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class DebugListFmt {
    out: FmtBuf,
    count: usize,
    fn init(allocator: std.mem.Allocator): !DebugListFmt;
    fn entryI64(_: auto, allocator: std.mem.Allocator, v: i64): !void;
    fn entryStr(_: auto, allocator: std.mem.Allocator, s: &[]u8): !void;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DebugStructFmt {
    out: FmtBuf,
    count: usize,
    fn init(allocator: std.mem.Allocator, name: &[]u8): !DebugStructFmt;
    fn fieldI64(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: i64): !void;
    fn fieldStr(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn fieldBool(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: bool): !void;
    fn finish(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn formatBytesIec(allocator: std.mem.Allocator, bytes: u64): ![]u8;
export class EnumeratedI64 {
    index: usize,
    value: i64,
}

export class StepByI64 {
    data: &[]i64,
    step: usize,
    pos: usize,
    fn init(data: &[]i64, step: usize): StepByI64;
    fn next(_: auto): i64?;
    fn remaining(): usize;
}

export class ChainI64 {
    first: &[]i64,
    second: &[]i64,
    idx: usize,
    fn init(first: &[]i64, second: &[]i64): ChainI64;
    fn next(_: auto): i64?;
    fn totalLen(): usize;
}

export class ZipI64 {
    left: &[]i64,
    right: &[]i64,
    pos: usize,
    fn init(left: &[]i64, right: &[]i64): ZipI64;
    fn next(_: auto): ZipItemI64?;
    fn len(): usize;
}

export class ZipItemI64 {
    left: i64,
    right: i64,
}

export class EnumerateI64 {
    data: &[]i64,
    pos: usize,
    fn init(data: &[]i64): EnumerateI64;
    fn next(_: auto): EnumeratedI64?;
}

export class TakeI64 {
    data: &[]i64,
    limit: usize,
    pos: usize,
    fn init(data: &[]i64, limit: usize): TakeI64;
    fn next(_: auto): i64?;
}

export class SkipI64 {
    data: &[]i64,
    pos: usize,
    fn init(data: &[]i64, skip_count: usize): SkipI64;
    fn next(_: auto): i64?;
}

export fn partitionPointByI64(data: &[]i64, pred: &(i64) => bool): usize;
export fn iterIsSortedI64(data: &[]i64): bool;
export fn isSortedByI64(data: &[]i64, cmp: &(i64, i64) => bool): bool;
export fn iterDedupLenI64(data: []i64): usize;
export fn retainInPlaceI64(data: []i64, pred: &(i64) => bool): usize;
export fn foldI64(data: &[]i64, initial: i64, f: &(i64, i64) => i64): i64;
export fn allI64(data: &[]i64, pred: &(i64) => bool): bool;
export fn anyI64(data: &[]i64, pred: &(i64) => bool): bool;
export fn positionI64(data: &[]i64, pred: &(i64) => bool): usize?;
export fn rpositionI64(data: &[]i64, pred: &(i64) => bool): usize?;
export fn minI64(data: &[]i64): i64?;
export fn maxI64(data: &[]i64): i64?;
export fn sumI64(data: &[]i64): i64;
export fn intersperseI64(allocator: std.mem.Allocator, data: &[]i64, sep: i64): ![]i64;
export fn lexCmpI64(a: &[]i64, b: &[]i64): i8;
export class PathSplit {
    parent: &[]u8,
    file_name: &[]u8,
}

export fn isPathSep(b: u8): bool;
export fn trimTrailingSeps(path: &[]u8): &[]u8;
export fn splitPath(path: &[]u8): PathSplit;
export fn pathExtension(path: &[]u8): (&[]u8)?;
export fn pathFileStem(path: &[]u8): (&[]u8)?;
export fn pathFilePrefix(path: &[]u8): (&[]u8)?;
export fn pathIsAbsolute(path: &[]u8): bool;
export fn pathIsRelative(path: &[]u8): bool;
export fn pathJoin(allocator: std.mem.Allocator, base: &[]u8, child: &[]u8): ![]u8;
export fn pathWithExtension(allocator: std.mem.Allocator, path: &[]u8, ext: &[]u8): ![]u8;
export class PathComponents {
    path: &[]u8,
    pos: usize,
    emitted_root: bool,
    fn init(path: &[]u8): PathComponents;
    fn next(_: auto): (&[]u8)?;
}

export class StrSplitOnce {
    before: &[]u8,
    after: &[]u8,
}

export fn strSplitOnceByte(s: &[]u8, sep: u8): StrSplitOnce?;
export fn strRSplitOnceByte(s: &[]u8, sep: u8): StrSplitOnce?;
export fn strTrimByte(s: &[]u8, ch: u8): &[]u8;
export fn strEqIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;
export fn tryReserveCapacity(current_len: usize, additional: usize, elem_size: usize): usize?;
export class MinMaxI64 {
    min_val: i64,
    max_val: i64,
}

export fn minmaxI64(a: i64, b: i64): MinMaxI64;
export fn cmpClampI64(v: i64, lo: i64, hi: i64): i64;
export fn cmpClampF64(v: f64, lo: f64, hi: f64): f64;
