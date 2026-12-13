// Type definitions for CP

export enum MarkerTag {
    FixPos,
    FixNeg,
    Null,
    True,
    False,
    U8,
    U16,
    U32,
    U64,
    I8,
    I16,
    I32,
    I64,
    F32,
    F64,
    FixStr,
    Str8,
    Str16,
    Str32,
    Bin8,
    Bin16,
    Bin32,
    FixArray,
    Array16,
    Array32,
    FixMap,
    Map16,
    Map32,
    FixExt1,
    FixExt2,
    FixExt4,
    FixExt8,
    FixExt16,
    Ext8,
    Ext16,
    Ext32,
    Reserved
}

export union Marker {
    FixPos: u8,
    FixNeg: i8,
    Null: void,
    True: void,
    False: void,
    U8: void,
    U16: void,
    U32: void,
    U64: void,
    I8: void,
    I16: void,
    I32: void,
    I64: void,
    F32: void,
    F64: void,
    FixStr: u8,
    Str8: void,
    Str16: void,
    Str32: void,
    Bin8: void,
    Bin16: void,
    Bin32: void,
    FixArray: u8,
    Array16: void,
    Array32: void,
    FixMap: u8,
    Map16: void,
    Map32: void,
    FixExt1: void,
    FixExt2: void,
    FixExt4: void,
    FixExt8: void,
    FixExt16: void,
    Ext8: void,
    Ext16: void,
    Ext32: void,
    Reserved: void,
    fn fromU8(n: u8): Marker;
    fn toU8(): u8;
    fn isInt(): bool;
    fn isFloat(): bool;
    fn isStr(): bool;
    fn isBin(): bool;
    fn isArray(): bool;
    fn isMap(): bool;
    fn isExt(): bool;
    fn name(): &[]u8;
    fn eql(other: Marker): bool;
}

export fn readI8(src: &[]u8, off: usize): i8?;
export fn readI16BE(src: &[]u8, off: usize): i16?;
export fn readI32BE(src: &[]u8, off: usize): i32?;
export fn readI64BE(src: &[]u8, off: usize): i64?;
export fn readF32BE(src: &[]u8, off: usize): f32?;
export fn readF64BE(src: &[]u8, off: usize): f64?;
export fn writeI8(dst: []u8, off: usize, v: i8): bool;
export fn writeI16BE(dst: []u8, off: usize, v: i16): bool;
export fn writeI32BE(dst: []u8, off: usize, v: i32): bool;
export fn writeI64BE(dst: []u8, off: usize, v: i64): bool;
export fn writeF32BE(dst: []u8, off: usize, v: f32): bool;
export fn writeF64BE(dst: []u8, off: usize, v: f64): bool;
export enum IntReprTag {
    PosInt,
    NegInt
}

export union IntRepr {
    PosInt: u64,
    NegInt: i64,
}

export enum Ordering {
    Less,
    Equal,
    Greater
}

export class Integer {
    n: IntRepr,
    fn fromU64(v: u64): Integer;
    fn fromI64(v: i64): Integer;
    fn fromU8(v: u8): Integer;
    fn fromU16(v: u16): Integer;
    fn fromU32(v: u32): Integer;
    fn fromUsize(v: usize): Integer;
    fn fromI8(v: i8): Integer;
    fn fromI16(v: i16): Integer;
    fn fromI32(v: i32): Integer;
    fn fromIsize(v: isize): Integer;
    fn isI64(): bool;
    fn isU64(): bool;
    fn isNeg(): bool;
    fn isZero(): bool;
    fn asI64(): i64?;
    fn asU64(): u64?;
    fn asI32(): i32?;
    fn asU32(): u32?;
    fn asI16(): i16?;
    fn asU16(): u16?;
    fn asI8(): i8?;
    fn asU8(): u8?;
    fn asUsize(): usize?;
    fn asF64(): f64;
    fn asF32(): f32;
    fn eql(other: Integer): bool;
    fn cmp(other: Integer): Ordering;
    fn encodedSize(): usize;
    fn hash64(): u64;
    fn formatBuf(buf: []u8): ![]u8;
}

export class Utf8ErrorInfo {
    valid_up_to: usize,
    error_len: usize?,
    fn validUpTo(): usize;
    fn errorLen(): usize?;
}

export fn findUtf8Error(data: &[]u8): Utf8ErrorInfo?;
export class Utf8String {
    data: []u8,
    valid_utf8: bool,
    utf8_err: Utf8ErrorInfo?,
    fn empty(): Utf8String;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): !Utf8String;
    fn fromBytes(alloc: std.mem.Allocator, raw: &[]u8): !Utf8String;
    fn fromOwnedBytes(raw: []u8): Utf8String;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Utf8String;
    fn isStr(): bool;
    fn isErr(): bool;
    fn utf8Error(): Utf8ErrorInfo?;
    fn asStr(): (&[]u8)?;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asRef(): Utf8StringRef;
    fn eql(other: Utf8String): bool;
    fn eqlStr(s: &[]u8): bool;
    fn hash64(): u64;
}

export class Utf8StringRef {
    data: &[]u8,
    valid_utf8: bool,
    utf8_err: Utf8ErrorInfo?,
    fn empty(): Utf8StringRef;
    fn fromBytes(raw: &[]u8): Utf8StringRef;
    fn fromStr(s: &[]u8): Utf8StringRef;
    fn isStr(): bool;
    fn isErr(): bool;
    fn utf8Error(): Utf8ErrorInfo?;
    fn asStr(): (&[]u8)?;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn toOwned(alloc: std.mem.Allocator): !Utf8String;
    fn eql(other: Utf8StringRef): bool;
    fn eqlStr(s: &[]u8): bool;
}

export enum ValueRefTag {
    Nil,
    Boolean,
    Integer,
    F32,
    F64,
    String,
    Binary,
    Array,
    Map,
    Ext
}

export class MapEntryRef {
    key: ValueRef,
    val: ValueRef,
    fn init(k: ValueRef, v: ValueRef): MapEntryRef;
}

export class ExtValueRef {
    type_id: i8,
    data: &[]u8,
    fn init(type_id: i8, data: &[]u8): ExtValueRef;
    fn eql(other: ExtValueRef): bool;
}

export union ValueRef {
    Nil: void,
    Boolean: bool,
    Integer: Integer,
    F32: f32,
    F64: f64,
    String: Utf8StringRef,
    Binary: &[]u8,
    Array: []ValueRef,
    Map: []MapEntryRef,
    Ext: ExtValueRef,
    fn nil(): ValueRef;
    fn fromBool(v: bool): ValueRef;
    fn fromInteger(v: Integer): ValueRef;
    fn fromU64(v: u64): ValueRef;
    fn fromI64(v: i64): ValueRef;
    fn fromF32(v: f32): ValueRef;
    fn fromF64(v: f64): ValueRef;
    fn fromStr(s: &[]u8): ValueRef;
    fn fromUtf8Ref(s: Utf8StringRef): ValueRef;
    fn fromBinary(bytes: &[]u8): ValueRef;
    fn fromArray(items: []ValueRef): ValueRef;
    fn fromMap(entries: []MapEntryRef): ValueRef;
    fn fromExt(type_id: i8, data: &[]u8): ValueRef;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isNil(): bool;
    fn isBool(): bool;
    fn isI64(): bool;
    fn isU64(): bool;
    fn isF32(): bool;
    fn isF64(): bool;
    fn isNumber(): bool;
    fn isStr(): bool;
    fn isBin(): bool;
    fn isArray(): bool;
    fn isMap(): bool;
    fn isExt(): bool;
    fn asBool(): bool?;
    fn asI64(): i64?;
    fn asU64(): u64?;
    fn asF64(): f64?;
    fn asF32(): f32?;
    fn asStr(): (&[]u8)?;
    fn asSlice(): (&[]u8)?;
    fn asArray(): (&[]ValueRef)?;
    fn asMap(): (&[]MapEntryRef)?;
    fn asExt(): ExtValueRef?;
    fn getIndex(idx: usize): ValueRef?;
    fn getKey(key: ValueRef): ValueRef?;
    fn getKeyStr(key: &[]u8): ValueRef?;
    fn typeName(): &[]u8;
    fn eql(other: ValueRef): bool;
    fn appendDisplay(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export enum ValueTag {
    Nil,
    Boolean,
    Integer,
    F32,
    F64,
    String,
    Binary,
    Array,
    Map,
    Ext
}

export class MapEntry {
    key: Value,
    val: Value,
    fn init(k: Value, v: Value): MapEntry;
}

export class ExtValue {
    type_id: i8,
    data: []u8,
    fn initOwned(type_id: i8, data: []u8): ExtValue;
    fn copyFrom(alloc: std.mem.Allocator, type_id: i8, data: &[]u8): !ExtValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ExtValue;
    fn asRef(): ExtValueRef;
    fn eql(other: ExtValue): bool;
}

export union Value {
    Nil: void,
    Boolean: bool,
    Integer: Integer,
    F32: f32,
    F64: f64,
    String: Utf8String,
    Binary: []u8,
    Array: []Value,
    Map: []MapEntry,
    Ext: ExtValue,
    fn nil(): Value;
    fn fromBool(v: bool): Value;
    fn fromInteger(v: Integer): Value;
    fn fromU64(v: u64): Value;
    fn fromI64(v: i64): Value;
    fn fromF32(v: f32): Value;
    fn fromF64(v: f64): Value;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): !Value;
    fn fromUtf8(u: Utf8String): Value;
    fn fromBinary(alloc: std.mem.Allocator, bytes: &[]u8): !Value;
    fn fromBinaryOwned(bytes: []u8): Value;
    fn fromArrayOwned(items: []Value): Value;
    fn fromMapOwned(entries: []MapEntry): Value;
    fn fromExt(alloc: std.mem.Allocator, type_id: i8, data: &[]u8): !Value;
    fn fromRef(alloc: std.mem.Allocator, vref: ValueRef): !Value;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Value;
    fn asRef(alloc: std.mem.Allocator): !ValueRef;
    fn isNil(): bool;
    fn isBool(): bool;
    fn isI64(): bool;
    fn isU64(): bool;
    fn isF32(): bool;
    fn isF64(): bool;
    fn isNumber(): bool;
    fn isStr(): bool;
    fn isBin(): bool;
    fn isArray(): bool;
    fn isMap(): bool;
    fn isExt(): bool;
    fn asBool(): bool?;
    fn asI64(): i64?;
    fn asU64(): u64?;
    fn asF64(): f64?;
    fn asF32(): f32?;
    fn asStr(): (&[]u8)?;
    fn asSlice(): (&[]u8)?;
    fn asArray(): (&[]Value)?;
    fn asMap(): (&[]MapEntry)?;
    fn asExt(): ExtValue?;
    fn getIndex(idx: usize): Value?;
    fn getKey(key: Value): Value?;
    fn getKeyStr(key: &[]u8): Value?;
    fn typeName(): &[]u8;
    fn eql(other: Value): bool;
    fn appendDisplay(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toDisplayString(alloc: std.mem.Allocator): ![]u8;
}

export class SliceReader {
    buf: &[]u8,
    pos: usize,
    fn init(data: &[]u8): SliceReader;
    fn remaining(): usize;
    fn isEof(): bool;
    fn position(): usize;
    fn rest(): &[]u8;
    fn peekByte(): u8?;
    fn readMarkerByte(_: auto): u8 ! DecodeError;
    fn readByte(_: auto): u8 ! DecodeError;
    fn readExactSlice(_: auto, n: usize): &[]u8 ! DecodeError;
    fn readU16(_: auto): u16 ! DecodeError;
    fn readU32(_: auto): u32 ! DecodeError;
    fn readU64(_: auto): u64 ! DecodeError;
    fn readI8Val(_: auto): i8 ! DecodeError;
    fn readI16(_: auto): i16 ! DecodeError;
    fn readI32(_: auto): i32 ! DecodeError;
    fn readI64(_: auto): i64 ! DecodeError;
    fn readF32(_: auto): f32 ! DecodeError;
    fn readF64(_: auto): f64 ! DecodeError;
}

export fn readValueWithMaxDepth(alloc: std.mem.Allocator, rd: &mut SliceReader, max_depth: usize): Value ! DecodeError;
export fn readValue(alloc: std.mem.Allocator, rd: &mut SliceReader): Value ! DecodeError;
export fn readValueRefWithMaxDepth(alloc: std.mem.Allocator, rd: &mut SliceReader, max_depth: usize): ValueRef ! DecodeError;
export fn readValueRef(alloc: std.mem.Allocator, rd: &mut SliceReader): ValueRef ! DecodeError;
export fn decodeValueFromSlice(alloc: std.mem.Allocator, data: &[]u8): Value ! DecodeError;
export fn decodeValueStrict(alloc: std.mem.Allocator, data: &[]u8): Value ! DecodeError;
export fn decodeValueRefFromSlice(alloc: std.mem.Allocator, data: &[]u8): ValueRef ! DecodeError;
export fn decodeValueRefStrict(alloc: std.mem.Allocator, data: &[]u8): ValueRef ! DecodeError;
export class ValueStreamDecoder {
    reader: SliceReader,
    max_depth: usize,
    fn init(data: &[]u8): ValueStreamDecoder;
    fn initWithMaxDepth(data: &[]u8, max_depth: usize): ValueStreamDecoder;
    fn hasMore(): bool;
    fn bytesConsumed(): usize;
    fn nextValue(_: auto, alloc: std.mem.Allocator): Value? ! DecodeError;
    fn nextValueRef(_: auto, alloc: std.mem.Allocator): ValueRef? ! DecodeError;
}

export class ByteWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): ByteWriter;
    fn initCapacity(alloc: std.mem.Allocator, cap: usize): ByteWriter ! EncodeError;
    fn deinit(_: auto);
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): []u8 ! EncodeError;
    fn writeByte(_: auto, b: u8): void ! EncodeError;
    fn writeAll(_: auto, bytes: &[]u8): void ! EncodeError;
    fn writeU16(_: auto, v: u16): void ! EncodeError;
    fn writeU32(_: auto, v: u32): void ! EncodeError;
    fn writeU64(_: auto, v: u64): void ! EncodeError;
    fn writeI8Val(_: auto, v: i8): void ! EncodeError;
    fn writeI16(_: auto, v: i16): void ! EncodeError;
    fn writeI32(_: auto, v: i32): void ! EncodeError;
    fn writeI64(_: auto, v: i64): void ! EncodeError;
    fn writeF32(_: auto, v: f32): void ! EncodeError;
    fn writeF64(_: auto, v: f64): void ! EncodeError;
}

export class SliceWriter {
    dst: []u8,
    pos: usize,
    fn init(dst: []u8): SliceWriter;
    fn written(): &[]u8;
    fn remaining(): usize;
    fn writeByte(_: auto, b: u8): void ! EncodeError;
    fn writeAll(_: auto, bytes: &[]u8): void ! EncodeError;
}

export fn writeInteger(wr: &mut ByteWriter, v: Integer): void ! EncodeError;
export fn writeStrBytes(wr: &mut ByteWriter, bytes: &[]u8): void ! EncodeError;
export fn writeBinBytes(wr: &mut ByteWriter, bytes: &[]u8): void ! EncodeError;
export fn writeArrayLen(wr: &mut ByteWriter, count: usize): void ! EncodeError;
export fn writeMapLen(wr: &mut ByteWriter, count: usize): void ! EncodeError;
export fn writeExtBytes(wr: &mut ByteWriter, type_id: i8, data: &[]u8): void ! EncodeError;
export fn writeValue(wr: &mut ByteWriter, val: Value): void ! EncodeError;
export fn writeValueRef(wr: &mut ByteWriter, val: ValueRef): void ! EncodeError;
export fn encodedSizeValue(val: Value): usize;
export fn encodedSizeValueRef(val: ValueRef): usize;
export fn encodeValueToVec(alloc: std.mem.Allocator, val: Value): []u8 ! EncodeError;
export fn encodeValueRefToVec(alloc: std.mem.Allocator, val: ValueRef): []u8 ! EncodeError;
export fn encodeValueToSlice(alloc: std.mem.Allocator, val: Value, dst: []u8): &[]u8 ! EncodeError;
export fn encodeValueRefToSlice(alloc: std.mem.Allocator, val: ValueRef, dst: []u8): &[]u8 ! EncodeError;
export class Timestamp {
    seconds: i64,
    nanos: u32,
    fn init(seconds: i64, nanos: u32): Timestamp ! ExtError;
    fn eql(other: Timestamp): bool;
    fn toValue(alloc: std.mem.Allocator): Value ! ExtError;
    fn fromValue(val: Value): Timestamp ! ExtError;
    fn fromValueRef(val: ValueRef): Timestamp ! ExtError;
    fn fromExtBytes(data: &[]u8): Timestamp ! ExtError;
}

export class ArrayBuilder {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(Value),
    fn init(alloc: std.mem.Allocator): ArrayBuilder;
    fn deinit(_: auto);
    fn len(): usize;
    fn push(_: auto, val: Value): void ! ExtError;
    fn pushNil(_: auto): void ! ExtError;
    fn pushBool(_: auto, v: bool): void ! ExtError;
    fn pushU64(_: auto, v: u64): void ! ExtError;
    fn pushI64(_: auto, v: i64): void ! ExtError;
    fn pushF64(_: auto, v: f64): void ! ExtError;
    fn pushStr(_: auto, s: &[]u8): void ! ExtError;
    fn pushBinary(_: auto, bytes: &[]u8): void ! ExtError;
    fn finish(_: auto): Value ! ExtError;
}

export class MapBuilder {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(MapEntry),
    fn init(alloc: std.mem.Allocator): MapBuilder;
    fn deinit(_: auto);
    fn len(): usize;
    fn put(_: auto, key: Value, val: Value): void ! ExtError;
    fn putStrVal(_: auto, key: &[]u8, val: Value): void ! ExtError;
    fn putStrBool(_: auto, key: &[]u8, v: bool): void ! ExtError;
    fn putStrU64(_: auto, key: &[]u8, v: u64): void ! ExtError;
    fn putStrI64(_: auto, key: &[]u8, v: i64): void ! ExtError;
    fn putStrF64(_: auto, key: &[]u8, v: f64): void ! ExtError;
    fn putStrStr(_: auto, key: &[]u8, s: &[]u8): void ! ExtError;
    fn putStrBin(_: auto, key: &[]u8, bytes: &[]u8): void ! ExtError;
    fn finish(_: auto): Value ! ExtError;
}

export fn toValue(alloc: std.mem.Allocator, value: auto): Value ! ExtError;
export fn fromValue(comptime T: type, val: Value): T ! ExtError;
export class MapFieldReader {
    root: Value,
    fn init(val: Value): MapFieldReader ! ExtError;
    fn getRequired(key: &[]u8): Value ! ExtError;
    fn getBool(key: &[]u8): bool ! ExtError;
    fn getI64(key: &[]u8): i64 ! ExtError;
    fn getU64(key: &[]u8): u64 ! ExtError;
    fn getI32(key: &[]u8): i32 ! ExtError;
    fn getF64(key: &[]u8): f64 ! ExtError;
    fn getStr(key: &[]u8): &[]u8 ! ExtError;
    fn getOptU64(key: &[]u8): u64? ! ExtError;
}

