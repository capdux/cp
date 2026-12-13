// Type definitions for CP

export enum Category {
    Io,
    Syntax,
    Data,
    Eof
}

export enum ErrorCode {
    Message,
    Io,
    ScratchTooSmall,
    EofWhileParsingValue,
    EofWhileParsingArray,
    EofWhileParsingMap,
    LengthOutOfRange,
    InvalidUtf8,
    UnassignedCode,
    UnexpectedCode,
    TrailingData,
    ArrayTooShort,
    ArrayTooLong,
    RecursionLimitExceeded,
    WrongEnumFormat,
    WrongStructFormat,
    IntegerOverflow,
    TypeMismatch,
    MissingField,
    DuplicateKey,
    OutOfMemory
}

export class ErrorDetail {
    code: ErrorCode,
    offset: u64,
    msg: (&[]u8)?,
    fn syntax(code: ErrorCode, offset: u64): ErrorDetail;
    fn io(): ErrorDetail;
    fn scratchTooSmall(offset: u64): ErrorDetail;
    fn eof(offset: u64): ErrorDetail;
    fn message(msg: &[]u8): ErrorDetail;
    fn fromError(err: CborError, offset: u64): ErrorDetail;
    fn byteOffset(): u64;
    fn classify(): Category;
    fn isIo(): bool;
    fn isSyntax(): bool;
    fn isData(): bool;
    fn isEof(): bool;
    fn isScratchTooSmall(): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn classifyError(err: CborError): Category;
export class VecWrite {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): VecWrite;
    fn initCapacity(alloc: std.mem.Allocator, cap: usize): !VecWrite;
    fn deinit(_: auto);
    fn writeAll(_: auto, data: &[]u8): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeU16Be(_: auto, v: u16): !void;
    fn writeU32Be(_: auto, v: u32): !void;
    fn writeU64Be(_: auto, v: u64): !void;
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
    fn toOwnedSlice(_: auto): ![]u8;
}

export class SliceWrite {
    slice: []u8,
    index: usize,
    fn init(buf: []u8): SliceWrite;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeU16Be(_: auto, v: u16): !void;
    fn writeU32Be(_: auto, v: u32): !void;
    fn writeU64Be(_: auto, v: u64): !void;
    fn written(): []u8;
    fn asSlice(): &[]u8;
    fn remaining(): usize;
    fn len(): usize;
    fn reset(_: auto);
}

export class CountingWrite {
    count: usize,
    fn init(): CountingWrite;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeU16Be(_: auto, v: u16): !void;
    fn writeU32Be(_: auto, v: u32): !void;
    fn writeU64Be(_: auto, v: u64): !void;
    fn len(): usize;
    fn reset(_: auto);
}

export fn IoWrite(comptime W: type): type;
export union EitherLifetime {
    Short: &[]u8,
    Long: &[]u8,
    fn asSlice(): &[]u8;
    fn isBorrowedFromInput(): bool;
    fn len(): usize;
}

export class SliceRead {
    slice: &[]u8,
    index: usize,
    scratch: std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator?,
    fn init(slice: &[]u8): SliceRead;
    fn initWithAlloc(slice: &[]u8, alloc: std.mem.Allocator): SliceRead;
    fn deinit(_: auto);
    fn byteOffset(): usize;
    fn remaining(): usize;
    fn isAtEnd(): bool;
    fn peek(): u8?;
    fn next(_: auto): u8?;
    fn nextByte(_: auto): !u8;
    fn discard(_: auto);
    fn readInto(_: auto, buf: []u8): !void;
    fn readU16Be(_: auto): !u16;
    fn readU32Be(_: auto): !u32;
    fn readU64Be(_: auto): !u64;
    fn readSlice(_: auto, n: usize): !EitherLifetime;
    fn readToEndScratch(_: auto, n: usize): !void;
    fn takeScratch(): EitherLifetime;
    fn clearBuffer(_: auto);
}

export class SliceReadFixed {
    slice: &[]u8,
    index: usize,
    scratch: []u8,
    scratch_len: usize,
    fn init(slice: &[]u8, scratch: []u8): SliceReadFixed;
    fn deinit(_: auto);
    fn byteOffset(): usize;
    fn remaining(): usize;
    fn isAtEnd(): bool;
    fn peek(): u8?;
    fn next(_: auto): u8?;
    fn nextByte(_: auto): !u8;
    fn discard(_: auto);
    fn readInto(_: auto, buf: []u8): !void;
    fn readU16Be(_: auto): !u16;
    fn readU32Be(_: auto): !u32;
    fn readU64Be(_: auto): !u64;
    fn readSlice(_: auto, n: usize): !EitherLifetime;
    fn readToEndScratch(_: auto, n: usize): !void;
    fn takeScratch(): EitherLifetime;
    fn clearBuffer(_: auto);
}

export class MutSliceRead {
    slice: []u8,
    index: usize,
    scratch_start: usize,
    scratch_end: usize,
    fn init(slice: []u8): MutSliceRead;
    fn deinit(_: auto);
    fn byteOffset(): usize;
    fn remaining(): usize;
    fn isAtEnd(): bool;
    fn peek(): u8?;
    fn next(_: auto): u8?;
    fn nextByte(_: auto): !u8;
    fn discard(_: auto);
    fn readInto(_: auto, buf: []u8): !void;
    fn readU16Be(_: auto): !u16;
    fn readU32Be(_: auto): !u32;
    fn readU64Be(_: auto): !u64;
    fn readSlice(_: auto, n: usize): !EitherLifetime;
    fn readToEndScratch(_: auto, n: usize): !void;
    fn takeScratch(): EitherLifetime;
    fn clearBuffer(_: auto);
}

export fn IoRead(comptime R: type): type;
export fn currentCborTag(): u64?;
export fn setCurrentCborTag(tag: u64?): u64?;
export fn clearCurrentCborTag();
export fn Tagged(comptime T: type): type;
export fn tagDescription(tag: u64): &[]u8;
export class MapEntry {
    key: Value,
    value: Value,
    fn deinit(alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MapEntry;
}

export class TagEntry {
    tag: u64,
    value: Value,
}

export union Value {
    Null: void,
    Bool: bool,
    Integer: i128,
    Float: f64,
    Bytes: []u8,
    Text: []u8,
    Array: []Value,
    Map: []MapEntry,
    Tag: &mut TagEntry,
    fn nullVal(): Value;
    fn fromBool(b: bool): Value;
    fn fromInt(n: i128): Value;
    fn fromFloat(f: f64): Value;
    fn fromBytes(alloc: std.mem.Allocator, data: &[]u8): !Value;
    fn fromText(alloc: std.mem.Allocator, text: &[]u8): !Value;
    fn fromArray(items: []Value): Value;
    fn fromMap(entries: []MapEntry): Value;
    fn fromTag(alloc: std.mem.Allocator, tag_num: u64, inner: Value): !Value;
    fn deinit(alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Value;
    fn isNull(): bool;
    fn asBool(): bool?;
    fn asInteger(): i128?;
    fn asI64(): i64?;
    fn asU64(): u64?;
    fn asFloat(): f64?;
    fn asBytes(): (&[]u8)?;
    fn asText(): (&[]u8)?;
    fn asArray(): (&[]Value)?;
    fn asMap(): (&[]MapEntry)?;
    fn asTag(): (&TagEntry)?;
    fn getStr(key: &[]u8): (&Value)?;
    fn getInt(key: i128): (&Value)?;
    fn getIndex(idx: usize): (&Value)?;
    fn len(): usize;
    fn discriminantRank(): u8;
    fn order(other: Value): std.math.Order;
    fn eql(other: Value): bool;
    fn sortMapKeys(_: auto);
}

export fn toValue(alloc: std.mem.Allocator, val: auto): !Value;
export fn fromValue(comptime T: type, alloc: std.mem.Allocator, val: &Value): !T;
export class SerializerConfig {
    packed_format: bool,
    legacy_enums: bool,
    minimal_floats: bool,
    self_describe_prefix: bool,
}

export fn Serializer(comptime W: type): type;
export fn toVec(alloc: std.mem.Allocator, value: auto): ![]u8;
export fn toVecPacked(alloc: std.mem.Allocator, value: auto): ![]u8;
export fn toVecSelfDescribed(alloc: std.mem.Allocator, value: auto): ![]u8;
export fn toSlice(buf: []u8, value: auto): ![]u8;
export fn toWriter(writer: auto, value: auto): !usize;
export fn encodedSize(value: auto): !usize;
export class CborHeader {
    major: u8,
    arg: u64,
    indefinite: bool,
}

export fn Deserializer(comptime R: type): type;
export fn StreamDeserializer(comptime R: type, comptime T: type): type;
export fn fromSlice(comptime T: type, alloc: std.mem.Allocator, slice: &[]u8): !T;
export fn fromMutSlice(comptime T: type, alloc: std.mem.Allocator, slice: []u8): !T;
export fn fromSliceWithScratch(comptime T: type, alloc: std.mem.Allocator, slice: &[]u8, scratch: []u8): !T;
export enum CanonicalOrder {
    Rfc7049,
    Rfc8949
}

export fn toVecCanonical(alloc: std.mem.Allocator, val: &Value, order_mode: CanonicalOrder): ![]u8;
export fn validateCbor(bytes: &[]u8, max_depth: u32): !void;
export fn isCanonical(bytes: &[]u8, mode: CanonicalOrder): bool;
export fn toDiagnosticNotation(alloc: std.mem.Allocator, val: &Value): ![]u8;
export fn formatCborBytesDiagnostic(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn toJsonString(alloc: std.mem.Allocator, val: &Value): ![]u8;
