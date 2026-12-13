// Type definitions for CP

export error MsgpackrError { UnexpectedEnd, InvalidToken, MaxDepthExceeded, MaxIncompleteBufferExceeded, InvalidUtf8, InvalidExtension, InvalidRecordId, UnsupportedType, BufferTooSmall, TrailingBytes, IntegerOverflow, InvalidTimestamp, InvalidChunk, StructureLimitExceeded, OutOfMemory }

export enum Int64Mode {
    BigInt,
    Number,
    String
}

export class Options {
    use_float32: u8,
    use_records: bool,
    more_types: bool,
    sequential: bool,
    max_incomplete_buffer_size: usize,
    structured_clone: bool,
    maps_as_objects: bool,
    variable_map_size: bool,
    copy_buffers: bool,
    bundle_strings: bool,
    use_timestamp32: bool,
    large_bigint_to_float: bool,
    large_bigint_to_string: bool,
    use_bigint_extension: bool,
    encode_undefined_as_nil: bool,
    max_shared_structures: usize,
    max_own_structures: usize,
    int64_as_type: Int64Mode,
    max_depth: usize,
    initial_buffer_size: usize,
    fn withSequential(): Options;
}

export class UnpackOptions {
    start: usize,
    end: usize?,
    lazy: bool,
}

export class Timestamp {
    seconds: i64,
    nanoseconds: u32,
    fn init(seconds: i64, nanoseconds: u32): Timestamp;
    fn fromMillis(ms: i64): Timestamp;
    fn toMillis(): i64;
    fn eql(other: Timestamp): bool;
    fn canEncode32(): bool;
    fn canEncode64(): bool;
}

export class ExtValue {
    ext_type: i8,
    data: &[]u8,
}

export class RegExpValue {
    pattern: &[]u8,
    flags: &[]u8,
}

export class ErrorValue {
    name: &[]u8,
    msg: &[]u8,
}

export enum ValueKind {
    Nil,
    Undefined,
    Bool,
    Int,
    Uint,
    Float32,
    Float64,
    BigInt,
    Str,
    Bin,
    Array,
    Map,
    Ext,
    Timestamp,
    Set,
    RegExp,
    ErrorVal,
    C1
}

export class MapEntry {
    key: Value,
    val: Value,
}

export class Value {
    kind: ValueKind,
    bool_val: bool,
    int_val: i64,
    uint_val: u64,
    float32_val: f32,
    float64_val: f64,
    bigint_val: i128,
    bytes_val: &[]u8,
    array_val: []Value,
    map_val: []MapEntry,
    ext_type: i8,
    timestamp_val: Timestamp,
    regexp_flags: &[]u8,
    err_name: &[]u8,
    fn nil(): Value;
    fn undef(): Value;
    fn c1(): Value;
    fn fromBool(v: bool): Value;
    fn fromInt(v: i64): Value;
    fn fromUint(v: u64): Value;
    fn fromFloat32(v: f32): Value;
    fn fromFloat64(v: f64): Value;
    fn fromBigInt(v: i128): Value;
    fn fromStr(s: &[]u8): Value;
    fn fromBin(b: &[]u8): Value;
    fn fromArray(items: []Value): Value;
    fn fromMap(entries: []MapEntry): Value;
    fn fromSet(items: []Value): Value;
    fn fromExt(ext_type: i8, data: &[]u8): Value;
    fn fromTimestamp(ts: Timestamp): Value;
    fn fromRegExp(pattern: &[]u8, flags: &[]u8): Value;
    fn fromErrorVal(name: &[]u8, msg: &[]u8): Value;
    fn isNil(): bool;
    fn asBool(): bool?;
    fn asInt(): i64?;
    fn asUint(): u64?;
    fn asFloat(): f64?;
    fn asStr(): (&[]u8)?;
    fn asBin(): (&[]u8)?;
    fn getField(key: &[]u8): Value?;
    fn clone(allocator: std.mem.Allocator): !Value;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn eql(other: Value): bool;
}

export fn roundFloat32(float32_num: f64): f64;
export fn canEncodeAsFloat32(v: f64, mode: u8): bool;
export class ExtensionDef {
    ext_type: i8,
    pack_fn: (&(std.mem.Allocator, Value) => []u8 ! AnyErr)?,
    unpack_fn: (&(std.mem.Allocator, &[]u8) => Value ! AnyErr)?,
}

export class RecordStructure {
    id: i32,
    keys: std.ArrayList([]const u8),
    high_byte: u8,
    shared: bool,
    fn init(id: i32, shared: bool): RecordStructure;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addKey(_: auto, allocator: std.mem.Allocator, key: &[]u8): !void;
    fn clone(allocator: std.mem.Allocator): !RecordStructure;
    fn matchesEntries(entries: &[]MapEntry): bool;
    fn matchesKeySlices(key_slices: &[]&[]u8): bool;
}

export class StructureTable {
    allocator: std.mem.Allocator,
    structures: std.ArrayList(RecordStructure),
    shared_length: usize,
    max_shared: usize,
    max_own: usize,
    next_id: i32,
    fn init(allocator: std.mem.Allocator, max_shared: usize, max_own: usize): StructureTable;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn clearLocal(_: auto);
    fn count(): usize;
    fn findIndexById(id: i32): usize?;
    fn findById(_: auto, id: i32): (&RecordStructure)?;
    fn findMatchingEntries(_: auto, entries: &[]MapEntry): (&RecordStructure)?;
    fn findMatchingKeys(_: auto, keys: &[]&[]u8): (&RecordStructure)?;
    fn registerFromEntries(_: auto, entries: &[]MapEntry, is_shared: bool): !i32;
    fn registerWithId(_: auto, id: i32, keys: &[]&[]u8, is_shared: bool): !void;
    fn allStringKeys(entries: &[]MapEntry): bool;
}

export fn decodeRecordTokenId(token: u8): i32?;
export fn encodeRecordTokenId(id: i32): u8?;
export class StringBundle {
    allocator: std.mem.Allocator,
    one_byte: std.ArrayList(u8),
    multi_byte: std.ArrayList(u8),
    count: usize,
    fn init(allocator: std.mem.Allocator): StringBundle;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn isAscii(s: &[]u8): bool;
    fn add(_: auto, s: &[]u8): !bool;
}

export class Packr {
    allocator: std.mem.Allocator,
    options: Options,
    structures: StructureTable,
    extensions: std.ArrayList(ExtensionDef),
    target: std.ArrayList(u8),
    external_buf: ([]u8)?,
    position: usize,
    offset: usize,
    start: usize,
    has_external_buf: bool,
    defined_ids: std.ArrayList(i32),
    fn init(allocator: std.mem.Allocator, options: Options): Packr;
    fn initDefault(allocator: std.mem.Allocator): Packr;
    fn deinit(_: auto);
    fn addExtension(_: auto, ext: ExtensionDef): !void;
    fn useBuffer(_: auto, buf: []u8);
    fn clearExternalBuffer(_: auto);
    fn clearSharedData(_: auto);
    fn isIdDefined(id: i32): bool;
    fn markIdDefined(_: auto, id: i32): !void;
    fn ensureSpace(_: auto, extra: usize): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeBytes(_: auto, data: &[]u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeI16(_: auto, v: i16): !void;
    fn writeI32(_: auto, v: i32): !void;
    fn writeI64(_: auto, v: i64): !void;
    fn writeF32(_: auto, v: f32): !void;
    fn writeF64(_: auto, v: f64): !void;
    fn writeSignedInt(_: auto, v: i64): !void;
    fn writeUnsignedInt(_: auto, v: u64): !void;
    fn writeBigInt(_: auto, v: i128): !void;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeBin(_: auto, b: &[]u8): !void;
    fn writeArrayHeader(_: auto, len: usize): !void;
    fn writeMapHeader(_: auto, len: usize): !void;
    fn writeExt(_: auto, ext_type: i8, data: &[]u8): !void;
    fn writeTimestamp(_: auto, ts: Timestamp): !void;
    fn writeRecordDefinition(_: auto, id: i32, entries: &[]MapEntry): !void;
    fn writeMapValue(_: auto, entries: &[]MapEntry, depth: usize): !void;
    fn writeSetValue(_: auto, items: &[]Value, depth: usize): !void;
    fn writeRegExpValue(_: auto, pattern: &[]u8, flags: &[]u8): !void;
    fn writeErrorValue(_: auto, name: &[]u8, msg: &[]u8): !void;
    fn writeValue(_: auto, val: Value, depth: usize): !void;
    fn pack(_: auto, val: Value, encode_options: u32): ![]u8;
    fn encode(_: auto, val: Value): ![]u8;
    fn packMultiple(_: auto, values: &[]Value): ![]u8;
}

export fn pack(allocator: std.mem.Allocator, val: Value): ![]u8;
export fn encode(allocator: std.mem.Allocator, val: Value): ![]u8;
export class Unpackr {
    allocator: std.mem.Allocator,
    options: Options,
    structures: StructureTable,
    extensions: std.ArrayList(ExtensionDef),
    src: &[]u8,
    src_end: usize,
    position: usize,
    fn init(allocator: std.mem.Allocator, options: Options): Unpackr;
    fn initDefault(allocator: std.mem.Allocator): Unpackr;
    fn deinit(_: auto);
    fn addExtension(_: auto, ext: ExtensionDef): !void;
    fn clearSource(_: auto);
    fn clearSharedData(_: auto);
    fn readByte(_: auto): u8 ! MsgpackrError;
    fn readSlice(_: auto, len: usize): &[]u8 ! MsgpackrError;
    fn readU16(_: auto): u16 ! MsgpackrError;
    fn readU32(_: auto): u32 ! MsgpackrError;
    fn readU64(_: auto): u64 ! MsgpackrError;
    fn readStrValue(_: auto, len: usize): !Value;
    fn readBinValue(_: auto, len: usize): !Value;
    fn readArrayValue(_: auto, len: usize, depth: usize): !Value;
    fn readMapValue(_: auto, len: usize, depth: usize): !Value;
    fn readRecordInstance(_: auto, id: i32, depth: usize): !Value;
    fn decodeTimestamp(data: &[]u8): Value ! MsgpackrError;
    fn decodeBigIntExt(data: &[]u8): Value ! MsgpackrError;
    fn readExtValue(_: auto, len: usize, depth: usize): !Value;
    fn readValue(_: auto, depth: usize): !Value;
    fn unpackWithOptions(_: auto, data: &[]u8, opts: UnpackOptions): !Value;
    fn unpack(_: auto, data: &[]u8): !Value;
    fn decode(_: auto, data: &[]u8): !Value;
    fn unpackMultiple(_: auto, data: &[]u8): ![]Value;
}

export fn unpack(allocator: std.mem.Allocator, data: &[]u8): !Value;
export fn decode(allocator: std.mem.Allocator, data: &[]u8): !Value;
export fn unpackMultiple(allocator: std.mem.Allocator, data: &[]u8): ![]Value;
export class ScanFrame {
    kind: u8,
    remaining: usize,
    stage: u8,
    record_id: i32,
    bundle_end: usize,
}

export class StructureScanner {
    allocator: std.mem.Allocator,
    frames: std.ArrayList(ScanFrame),
    local_records: std.ArrayList(LocalRecordLen),
    position: usize,
    depth: usize,
    needed_length: usize,
    post_bundle_position: usize,
    bundled: bool,
    headers: usize,
    unframeable: bool,
    fn init(allocator: std.mem.Allocator): !StructureScanner;
    fn deinit(_: auto);
    fn reset(_: auto): !void;
    fn push(_: auto, kind: u8, remaining: usize, record_id: i32): !void;
    fn need(_: auto, length: usize): bool;
    fn markInvalid(_: auto, end_pos: usize): bool;
    fn lookupRecordKeyCount(unpackr: &Unpackr, id: i32): usize?;
    fn recordLocalDef(_: auto, id: i32, key_count: usize): !void;
    fn scan(_: auto, unpackr: &Unpackr, source: &[]u8, end_pos: usize): !bool;
    fn scanItem(_: auto, unpackr: &Unpackr, source: &[]u8, end_pos: usize, frame_idx: usize): !bool;
    fn scanDefinition(_: auto, source: &[]u8, end_pos: usize, frame_idx: usize): !bool;
    fn scanBundle(_: auto, source: &[]u8, end_pos: usize, frame_idx: usize): !bool;
}

export class ChunkState {
    allocator: std.mem.Allocator,
    unpackr: Unpackr,
    scanner: StructureScanner,
    max_incomplete_buffer_size: usize,
    incomplete_buffer: std.ArrayList(u8),
    incomplete_needed: usize,
    has_incomplete: bool,
    fn init(allocator: std.mem.Allocator, options: Options): !ChunkState;
    fn deinit(_: auto);
    fn hasIncomplete(): bool;
    fn resetIncomplete(_: auto);
}

export fn unpackChunk(state: &mut ChunkState, chunk: &[]u8): ![]Value;
export class PackIterator {
    packr: Packr,
    items: &[]Value,
    index: usize,
    fn init(allocator: std.mem.Allocator, items: &[]Value, options: Options): PackIterator;
    fn deinit(_: auto);
    fn next(_: auto): !([]u8)?;
}

export class UnpackIterator {
    state: ChunkState,
    chunks: &[]&[]u8,
    chunk_index: usize,
    buffered: std.ArrayList(Value),
    buf_pos: usize,
    fn init(allocator: std.mem.Allocator, chunks: &[]&[]u8, options: Options): !UnpackIterator;
    fn deinit(_: auto);
    fn next(_: auto): !Value?;
}

export fn encodeIter(allocator: std.mem.Allocator, items: &[]Value, options: Options): PackIterator;
export fn decodeIter(allocator: std.mem.Allocator, chunks: &[]&[]u8, options: Options): !UnpackIterator;
export class PackrStream {
    allocator: std.mem.Allocator,
    packr: Packr,
    output: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator, options: Options): PackrStream;
    fn deinit(_: auto);
    fn write(_: auto, val: Value): !void;
    fn bytes(): &[]u8;
    fn takeBytes(_: auto): ![]u8;
    fn reset(_: auto);
}

export class UnpackrStream {
    allocator: std.mem.Allocator,
    state: ChunkState,
    values: std.ArrayList(Value),
    fn init(allocator: std.mem.Allocator, options: Options): !UnpackrStream;
    fn deinit(_: auto);
    fn writeChunk(_: auto, chunk: &[]u8): !usize;
    fn flush(_: auto): !void;
    fn takeValues(_: auto): ![]Value;
    fn count(): usize;
}

export enum TypedArrayKind {
    Int8,
    Uint8,
    Uint8Clamped,
    Int16,
    Uint16,
    Int32,
    Uint32,
    Float32,
    Float64,
    BigInt64,
    BigUint64
}

export fn typedArrayTagByte(kind: TypedArrayKind): u8;
export fn typedArrayKindFromTag(tag: u8): TypedArrayKind?;
export fn typedArrayElementSize(kind: TypedArrayKind): usize;
export class TypedArrayData {
    kind: TypedArrayKind,
    raw_bytes: &[]u8,
    fn elementCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn encodeTypedArrayExt(allocator: std.mem.Allocator, kind: TypedArrayKind, raw_bytes: &[]u8): !Value;
export fn decodeTypedArrayExt(allocator: std.mem.Allocator, val: Value): !TypedArrayData;
export fn encodeFloat64Array(allocator: std.mem.Allocator, items: &[]f64): !Value;
export fn decodeFloat64Array(allocator: std.mem.Allocator, val: Value): ![]f64;
export fn encodeInt32Array(allocator: std.mem.Allocator, items: &[]i32): !Value;
export fn decodeInt32Array(allocator: std.mem.Allocator, val: Value): ![]i32;
export fn encodeBundledStrings(allocator: std.mem.Allocator, strings: &[]&[]u8): !Value;
export fn decodeBundledStrings(allocator: std.mem.Allocator, val: Value): ![]&[]u8;
export fn serializeStructures(allocator: std.mem.Allocator, table: &StructureTable): ![]u8;
export fn deserializeStructures(allocator: std.mem.Allocator, data: &[]u8, table: &mut StructureTable): !usize;
export class RefTable {
    allocator: std.mem.Allocator,
    refs: std.ArrayList(Value),
    fn init(allocator: std.mem.Allocator): RefTable;
    fn deinit(_: auto);
    fn register(_: auto, val: Value): !u32;
    fn lookup(_: auto, id: u32): (&Value)?;
    fn makeRefPointer(allocator: std.mem.Allocator, id: u32): !Value;
    fn resolveRefPointer(_: auto, val: Value): (&Value)?;
}

export fn tokenName(token: u8): &[]u8;
