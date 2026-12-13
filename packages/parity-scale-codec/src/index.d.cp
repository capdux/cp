// Type definitions for CP

export class ScaleError {
    chain_descs: [MAX_ERROR_CHAIN_DEPTH]&[]u8,
    depth: usize,
    fn fromStr(desc: &[]u8): ScaleError;
    fn description(): &[]u8;
    fn rootCause(): &[]u8;
    fn chain(desc: &[]u8): ScaleError;
    fn source(): ScaleError?;
    fn eql(other: ScaleError): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class DecodeU8Result {
    value: u8?,
    err: ScaleError?,
    fn ok(v: u8): DecodeU8Result;
    fn fail(e: ScaleError): DecodeU8Result;
    fn isOk(): bool;
}

export class DecodeU16Result {
    value: u16?,
    err: ScaleError?,
    fn ok(v: u16): DecodeU16Result;
    fn fail(e: ScaleError): DecodeU16Result;
    fn isOk(): bool;
}

export class DecodeU32Result {
    value: u32?,
    err: ScaleError?,
    fn ok(v: u32): DecodeU32Result;
    fn fail(e: ScaleError): DecodeU32Result;
    fn isOk(): bool;
}

export class DecodeU64Result {
    value: u64?,
    err: ScaleError?,
    fn ok(v: u64): DecodeU64Result;
    fn fail(e: ScaleError): DecodeU64Result;
    fn isOk(): bool;
}

export class DecodeU128Result {
    value: u128?,
    err: ScaleError?,
    fn ok(v: u128): DecodeU128Result;
    fn fail(e: ScaleError): DecodeU128Result;
    fn isOk(): bool;
}

export class DecodeUsizeResult {
    value: usize?,
    err: ScaleError?,
    fn ok(v: usize): DecodeUsizeResult;
    fn fail(e: ScaleError): DecodeUsizeResult;
    fn isOk(): bool;
}

export class DecodeBoolResult {
    value: bool?,
    err: ScaleError?,
    fn ok(v: bool): DecodeBoolResult;
    fn fail(e: ScaleError): DecodeBoolResult;
    fn isOk(): bool;
}

export class DecodeBytesResult {
    value: ([]u8)?,
    err: ScaleError?,
    fn ok(v: []u8): DecodeBytesResult;
    fn fail(e: ScaleError): DecodeBytesResult;
    fn isOk(): bool;
}

export enum TypeInfo {
    Primitive,
    Compact,
    Sequence,
    Composite,
    Variant
}

export class DecodeFinished {
    marker: u8,
    fn finished(): DecodeFinished;
}

export class SliceInput {
    data: &[]u8,
    pos: usize,
    prefix: u8?,
    bytes_read: u64,
    depth: u32,
    max_depth: u32?,
    used_mem: usize,
    mem_limit: usize?,
    fn init(bytes: &[]u8): SliceInput;
    fn initWithDepthLimit(bytes: &[]u8, limit: u32): SliceInput;
    fn initWithMemLimit(bytes: &[]u8, limit: usize): SliceInput;
    fn remainingLen(): usize;
    fn isEmpty(): bool;
    fn remainingSlice(): &[]u8;
    fn count(): u64;
    fn usedMem(): usize;
    fn setPrefix(_: auto, byte: u8);
    fn readByte(_: auto): DecodeU8Result;
    fn read(_: auto, into: []u8): ScaleError?;
    fn descendRef(_: auto): ScaleError?;
    fn ascendRef(_: auto);
    fn onBeforeAllocMem(_: auto, size: usize): ScaleError?;
}

export class CountedInput {
    inner: &mut SliceInput,
    counter: u64,
    fn new(input: &mut SliceInput): CountedInput;
    fn count(): u64;
    fn remainingLen(): usize;
    fn readByte(_: auto): DecodeU8Result;
    fn read(_: auto, into: []u8): ScaleError?;
    fn descendRef(_: auto): ScaleError?;
    fn ascendRef(_: auto);
    fn onBeforeAllocMem(_: auto, size: usize): ScaleError?;
}

export class MemTrackingInput {
    inner: &mut SliceInput,
    used_mem: usize,
    mem_limit: usize,
    fn new(input: &mut SliceInput, limit: usize): MemTrackingInput;
    fn usedMem(): usize;
    fn remainingLen(): usize;
    fn readByte(_: auto): DecodeU8Result;
    fn read(_: auto, into: []u8): ScaleError?;
    fn descendRef(_: auto): ScaleError?;
    fn ascendRef(_: auto);
    fn onBeforeAllocMem(_: auto, size: usize): ScaleError?;
}

export class VecOutput {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): VecOutput;
    fn initCapacity(allocator: std.mem.Allocator, cap: usize): !VecOutput;
    fn deinit(_: auto);
    fn write(_: auto, bytes: &[]u8): !void;
    fn pushByte(_: auto, byte: u8): !void;
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
    fn toOwnedSlice(_: auto): ![]u8;
}

export class FixedOutput {
    buf: [64]u8,
    len: usize,
    fn init(): FixedOutput;
    fn pushByte(_: auto, byte: u8): bool;
    fn write(_: auto, bytes: &[]u8): bool;
    fn asSlice(): &[]u8;
    fn clear(_: auto);
}

export class CompactU8 {
    value: u8,
    fn from(v: u8): CompactU8;
    fn intoInner(): u8;
    fn compactLen(): usize;
    fn encodeTo(out: &mut VecOutput): !void;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn decode(input: &mut SliceInput): DecodeU8Result;
}

export class CompactU16 {
    value: u16,
    fn from(v: u16): CompactU16;
    fn intoInner(): u16;
    fn compactLen(): usize;
    fn encodeTo(out: &mut VecOutput): !void;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn decode(input: &mut SliceInput): DecodeU16Result;
}

export class CompactU32 {
    value: u32,
    fn from(v: u32): CompactU32;
    fn intoInner(): u32;
    fn compactLen(): usize;
    fn encodeTo(out: &mut VecOutput): !void;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn decode(input: &mut SliceInput): DecodeU32Result;
}

export class CompactU64 {
    value: u64,
    fn from(v: u64): CompactU64;
    fn intoInner(): u64;
    fn compactLen(): usize;
    fn encodeTo(out: &mut VecOutput): !void;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn decode(input: &mut SliceInput): DecodeU64Result;
}

export class CompactU128 {
    value: u128,
    fn from(v: u128): CompactU128;
    fn intoInner(): u128;
    fn compactLen(): usize;
    fn encodeTo(out: &mut VecOutput): !void;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn decode(input: &mut SliceInput): DecodeU128Result;
}

export fn compactLenU8(val: u8): usize;
export fn compactLenU16(val: u16): usize;
export fn compactLenU32(val: u32): usize;
export fn compactLenU64(val: u64): usize;
export fn compactLenU128(val: u128): usize;
export fn encodeCompactU8Fixed(out: &mut FixedOutput, val: u8);
export fn encodeCompactU16Fixed(out: &mut FixedOutput, val: u16);
export fn encodeCompactU32Fixed(out: &mut FixedOutput, val: u32);
export fn encodeCompactU64Fixed(out: &mut FixedOutput, val: u64);
export fn encodeCompactU128Fixed(out: &mut FixedOutput, val: u128);
export fn encodeCompactU8(out: &mut VecOutput, val: u8): !void;
export fn encodeCompactU16(out: &mut VecOutput, val: u16): !void;
export fn encodeCompactU32(out: &mut VecOutput, val: u32): !void;
export fn encodeCompactU64(out: &mut VecOutput, val: u64): !void;
export fn encodeCompactU128(out: &mut VecOutput, val: u128): !void;
export fn decodeCompactU8(input: &mut SliceInput): DecodeU8Result;
export fn decodeCompactU16(input: &mut SliceInput): DecodeU16Result;
export fn decodeCompactU32(input: &mut SliceInput): DecodeU32Result;
export fn decodeCompactU64(input: &mut SliceInput): DecodeU64Result;
export fn decodeCompactU128(input: &mut SliceInput): DecodeU128Result;
export fn compactEncodeLenTo(out: &mut VecOutput, len: usize): ScaleError?;
export fn compactDecodeLen(input: &mut SliceInput): DecodeUsizeResult;
export class DecodeI8Result {
    value: i8?,
    err: ScaleError?,
    fn ok(v: i8): DecodeI8Result;
    fn fail(e: ScaleError): DecodeI8Result;
    fn isOk(): bool;
}

export class DecodeI16Result {
    value: i16?,
    err: ScaleError?,
    fn ok(v: i16): DecodeI16Result;
    fn fail(e: ScaleError): DecodeI16Result;
    fn isOk(): bool;
}

export class DecodeI32Result {
    value: i32?,
    err: ScaleError?,
    fn ok(v: i32): DecodeI32Result;
    fn fail(e: ScaleError): DecodeI32Result;
    fn isOk(): bool;
}

export class DecodeI64Result {
    value: i64?,
    err: ScaleError?,
    fn ok(v: i64): DecodeI64Result;
    fn fail(e: ScaleError): DecodeI64Result;
    fn isOk(): bool;
}

export class DecodeI128Result {
    value: i128?,
    err: ScaleError?,
    fn ok(v: i128): DecodeI128Result;
    fn fail(e: ScaleError): DecodeI128Result;
    fn isOk(): bool;
}

export class DecodeF32Result {
    value: f32?,
    err: ScaleError?,
    fn ok(v: f32): DecodeF32Result;
    fn fail(e: ScaleError): DecodeF32Result;
    fn isOk(): bool;
}

export class DecodeF64Result {
    value: f64?,
    err: ScaleError?,
    fn ok(v: f64): DecodeF64Result;
    fn fail(e: ScaleError): DecodeF64Result;
    fn isOk(): bool;
}

export fn encodeU8(out: &mut VecOutput, v: u8): !void;
export fn encodeU16(out: &mut VecOutput, v: u16): !void;
export fn encodeU32(out: &mut VecOutput, v: u32): !void;
export fn encodeU64(out: &mut VecOutput, v: u64): !void;
export fn encodeU128(out: &mut VecOutput, v: u128): !void;
export fn encodeI8(out: &mut VecOutput, v: i8): !void;
export fn encodeI16(out: &mut VecOutput, v: i16): !void;
export fn encodeI32(out: &mut VecOutput, v: i32): !void;
export fn encodeI64(out: &mut VecOutput, v: i64): !void;
export fn encodeI128(out: &mut VecOutput, v: i128): !void;
export fn encodeF32(out: &mut VecOutput, v: f32): !void;
export fn encodeF64(out: &mut VecOutput, v: f64): !void;
export fn encodeBool(out: &mut VecOutput, v: bool): !void;
export fn decodeU8(input: &mut SliceInput): DecodeU8Result;
export fn decodeU16(input: &mut SliceInput): DecodeU16Result;
export fn decodeU32(input: &mut SliceInput): DecodeU32Result;
export fn decodeU64(input: &mut SliceInput): DecodeU64Result;
export fn decodeU128(input: &mut SliceInput): DecodeU128Result;
export fn decodeI8(input: &mut SliceInput): DecodeI8Result;
export fn decodeI16(input: &mut SliceInput): DecodeI16Result;
export fn decodeI32(input: &mut SliceInput): DecodeI32Result;
export fn decodeI64(input: &mut SliceInput): DecodeI64Result;
export fn decodeI128(input: &mut SliceInput): DecodeI128Result;
export fn decodeF32(input: &mut SliceInput): DecodeF32Result;
export fn decodeF64(input: &mut SliceInput): DecodeF64Result;
export fn decodeBool(input: &mut SliceInput): DecodeBoolResult;
export fn decodeNonZeroU8(input: &mut SliceInput): DecodeU8Result;
export fn decodeNonZeroU16(input: &mut SliceInput): DecodeU16Result;
export fn decodeNonZeroU32(input: &mut SliceInput): DecodeU32Result;
export fn decodeNonZeroU64(input: &mut SliceInput): DecodeU64Result;
export fn decodeNonZeroU128(input: &mut SliceInput): DecodeU128Result;
export fn decodeNonZeroI8(input: &mut SliceInput): DecodeI8Result;
export fn decodeNonZeroI16(input: &mut SliceInput): DecodeI16Result;
export fn decodeNonZeroI32(input: &mut SliceInput): DecodeI32Result;
export fn decodeNonZeroI64(input: &mut SliceInput): DecodeI64Result;
export fn decodeNonZeroI128(input: &mut SliceInput): DecodeI128Result;
export class OptionBool {
    value: bool?,
    fn none(): OptionBool;
    fn some(b: bool): OptionBool;
    fn eql(other: OptionBool): bool;
    fn sizeHint(): usize;
    fn encodeTo(out: &mut VecOutput): !void;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn decode(input: &mut SliceInput): DecodeOptionBoolResult;
}

export class DecodeOptionBoolResult {
    value: OptionBool?,
    err: ScaleError?,
    fn ok(v: OptionBool): DecodeOptionBoolResult;
    fn fail(e: ScaleError): DecodeOptionBoolResult;
    fn isOk(): bool;
}

export fn encodeOptionTag(out: &mut VecOutput, is_some: bool): !void;
export fn decodeOptionTag(input: &mut SliceInput): DecodeBoolResult;
export fn encodeResultTag(out: &mut VecOutput, is_ok: bool): !void;
export fn decodeResultTag(input: &mut SliceInput): DecodeBoolResult;
export class ScaleDuration {
    secs: u64,
    nanos: u32,
    fn new(secs: u64, nanos: u32): ScaleDuration;
    fn eql(other: ScaleDuration): bool;
    fn encodeTo(out: &mut VecOutput): !void;
    fn decode(input: &mut SliceInput): DecodeDurationResult;
}

export class DecodeDurationResult {
    value: ScaleDuration?,
    err: ScaleError?,
    fn ok(v: ScaleDuration): DecodeDurationResult;
    fn fail(e: ScaleError): DecodeDurationResult;
    fn isOk(): bool;
}

export class ScaleRangeU64 {
    start: u64,
    end: u64,
    fn new(start: u64, end: u64): ScaleRangeU64;
    fn eql(other: ScaleRangeU64): bool;
    fn encodeTo(out: &mut VecOutput): !void;
    fn decode(input: &mut SliceInput): DecodeRangeU64Result;
}

export class DecodeRangeU64Result {
    value: ScaleRangeU64?,
    err: ScaleError?,
    fn ok(v: ScaleRangeU64): DecodeRangeU64Result;
    fn fail(e: ScaleError): DecodeRangeU64Result;
    fn isOk(): bool;
}

export fn ensureAllConsumed(input: &mut SliceInput): ScaleError?;
export fn decodeAllU32(bytes: &[]u8): DecodeU32Result;
export fn decodeAllU64(bytes: &[]u8): DecodeU64Result;
export fn encodeBytes(out: &mut VecOutput, bytes: &[]u8): ScaleError?;
export fn decodeBytes(allocator: std.mem.Allocator, input: &mut SliceInput): DecodeBytesResult;
export fn decodeFromBytes(allocator: std.mem.Allocator, bytes: &[]u8): DecodeBytesResult;
export fn encodeString(out: &mut VecOutput, s: &[]u8): ScaleError?;
export fn decodeString(allocator: std.mem.Allocator, input: &mut SliceInput): DecodeBytesResult;
export fn decodeLength(bytes: &[]u8): DecodeUsizeResult;
export class DecodeU32VecResult {
    value: ([]u32)?,
    err: ScaleError?,
    fn ok(v: []u32): DecodeU32VecResult;
    fn fail(e: ScaleError): DecodeU32VecResult;
    fn isOk(): bool;
}

export class DecodeU64VecResult {
    value: ([]u64)?,
    err: ScaleError?,
    fn ok(v: []u64): DecodeU64VecResult;
    fn fail(e: ScaleError): DecodeU64VecResult;
    fn isOk(): bool;
}

export fn encodeU32Slice(out: &mut VecOutput, items: &[]u32): ScaleError?;
export fn decodeU32VecWithLen(allocator: std.mem.Allocator, input: &mut SliceInput, len: usize): DecodeU32VecResult;
export fn decodeU32Vec(allocator: std.mem.Allocator, input: &mut SliceInput): DecodeU32VecResult;
export fn encodeU64Slice(out: &mut VecOutput, items: &[]u64): ScaleError?;
export fn decodeU64VecWithLen(allocator: std.mem.Allocator, input: &mut SliceInput, len: usize): DecodeU64VecResult;
export fn decodeU64Vec(allocator: std.mem.Allocator, input: &mut SliceInput): DecodeU64VecResult;
export class DecodeNestedBytesResult {
    items: ([][]u8)?,
    err: ScaleError?,
    fn ok(v: [][]u8): DecodeNestedBytesResult;
    fn fail(e: ScaleError): DecodeNestedBytesResult;
    fn isOk(): bool;
}

export fn encodeNestedBytes(out: &mut VecOutput, items: &[]&[]u8): ScaleError?;
export fn decodeNestedBytes(allocator: std.mem.Allocator, input: &mut SliceInput): DecodeNestedBytesResult;
export fn freeNestedBytes(allocator: std.mem.Allocator, items: [][]u8);
export enum BitOrder {
    Lsb0,
    Msb0
}

export class ScaleBitVec {
    bit_len: usize,
    order: BitOrder,
    data: []u8,
    fn initZeros(allocator: std.mem.Allocator, bit_len: usize, order: BitOrder): !ScaleBitVec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, val: bool);
    fn encodeTo(out: &mut VecOutput): ScaleError?;
    fn decode(allocator: std.mem.Allocator, input: &mut SliceInput, order: BitOrder): DecodeBitVecResult;
}

export class DecodeBitVecResult {
    value: ScaleBitVec?,
    err: ScaleError?,
    fn ok(v: ScaleBitVec): DecodeBitVecResult;
    fn fail(e: ScaleError): DecodeBitVecResult;
    fn isOk(): bool;
}

export fn appendOrNewRaw(allocator: std.mem.Allocator, self_encoded: &[]u8, items_to_append: usize, encoded_items_payload: &[]u8): DecodeBytesResult;
export fn appendOrNewU32(allocator: std.mem.Allocator, self_encoded: &[]u8, items: &[]u32): DecodeBytesResult;
export fn appendOrNewU64(allocator: std.mem.Allocator, self_encoded: &[]u8, items: &[]u64): DecodeBytesResult;
export fn appendOrNewBytes(allocator: std.mem.Allocator, self_encoded: &[]u8, items: &[]u8): DecodeBytesResult;
export fn maxEncodedLenOption(inner_max_len: usize): usize;
export fn maxEncodedLenResult(ok_max_len: usize, err_max_len: usize): usize;
export fn maxEncodedLenArray(elem_max_len: usize, count: usize): usize;
export fn maxEncodedLenRange(bound_max_len: usize): usize;
export fn maxEncodedLenBoundedVec(elem_max_len: usize, max_count: u32): usize;
export fn memSizeOfBTree(elem_size: usize, len: u32): usize;
export class ScaleJoiner {
    out: VecOutput,
    fn init(allocator: std.mem.Allocator): ScaleJoiner;
    fn deinit(_: auto);
    fn andRaw(_: auto, encoded: &[]u8): !void;
    fn andU8(_: auto, v: u8): !void;
    fn andU32(_: auto, v: u32): !void;
    fn andU64(_: auto, v: u64): !void;
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
}

export fn toKeyedVec(allocator: std.mem.Allocator, prepend_key: &[]u8, encoded_value: &[]u8): ![]u8;
export class DecodeFixed4Result {
    value: [4]u8?,
    err: ScaleError?,
    fn ok(v: [4]u8): DecodeFixed4Result;
    fn fail(e: ScaleError): DecodeFixed4Result;
    fn isOk(): bool;
}

export class DecodeFixed16Result {
    value: [16]u8?,
    err: ScaleError?,
    fn ok(v: [16]u8): DecodeFixed16Result;
    fn fail(e: ScaleError): DecodeFixed16Result;
    fn isOk(): bool;
}

export class DecodeFixed32Result {
    value: [32]u8?,
    err: ScaleError?,
    fn ok(v: [32]u8): DecodeFixed32Result;
    fn fail(e: ScaleError): DecodeFixed32Result;
    fn isOk(): bool;
}

export class DecodeFixed64Result {
    value: [64]u8?,
    err: ScaleError?,
    fn ok(v: [64]u8): DecodeFixed64Result;
    fn fail(e: ScaleError): DecodeFixed64Result;
    fn isOk(): bool;
}

export fn encodeFixed4(out: &mut VecOutput, bytes: [4]u8): !void;
export fn decodeFixed4(input: &mut SliceInput): DecodeFixed4Result;
export fn encodeFixed16(out: &mut VecOutput, bytes: [16]u8): !void;
export fn decodeFixed16(input: &mut SliceInput): DecodeFixed16Result;
export fn encodeFixed32(out: &mut VecOutput, bytes: [32]u8): !void;
export fn decodeFixed32(input: &mut SliceInput): DecodeFixed32Result;
export fn encodeFixed64(out: &mut VecOutput, bytes: [64]u8): !void;
export fn decodeFixed64(input: &mut SliceInput): DecodeFixed64Result;
export class PairU32U64 {
    first: u32,
    second: u64,
    fn new(a: u32, b: u64): PairU32U64;
    fn eql(other: PairU32U64): bool;
    fn encodeTo(out: &mut VecOutput): !void;
    fn decode(input: &mut SliceInput): DecodePairU32U64Result;
}

export class DecodePairU32U64Result {
    value: PairU32U64?,
    err: ScaleError?,
    fn ok(v: PairU32U64): DecodePairU32U64Result;
    fn fail(e: ScaleError): DecodePairU32U64Result;
    fn isOk(): bool;
}

export fn encodeVariantIndex(out: &mut VecOutput, index: u8): !void;
export fn decodeVariantIndex(input: &mut SliceInput, max_variants: u8): DecodeU8Result;
export class ScaleMapEntry {
    key: []u8,
    value: []u8,
}

export class DecodeMapEntriesResult {
    entries: ([]ScaleMapEntry)?,
    err: ScaleError?,
    fn ok(v: []ScaleMapEntry): DecodeMapEntriesResult;
    fn fail(e: ScaleError): DecodeMapEntriesResult;
    fn isOk(): bool;
}

export fn encodeMapEntries(out: &mut VecOutput, entries: &[]ScaleMapEntry): ScaleError?;
export fn decodeMapEntries(allocator: std.mem.Allocator, input: &mut SliceInput): DecodeMapEntriesResult;
export fn freeMapEntries(allocator: std.mem.Allocator, entries: []ScaleMapEntry);
export class EncodeLikeRef {
    bytes: &[]u8,
    fn fromSlice(slice: &[]u8): EncodeLikeRef;
    fn sizeHint(): usize;
    fn encodeTo(out: &mut VecOutput): !void;
}

export class IoReader {
    inner: SliceInput,
    fn fromBytes(bytes: &[]u8): IoReader;
    fn remainingLen(): usize;
    fn readByte(_: auto): DecodeU8Result;
    fn read(_: auto, into: []u8): ScaleError?;
}

