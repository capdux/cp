// Type definitions for CP

export enum PbErrorKind {
    Ok = 0,
    Io = 1,
    Utf8 = 2,
    Deprecated = 3,
    UnknownWireType = 4,
    Varint = 5,
    Message = 6,
    Map = 7,
    UnexpectedEndOfBuffer = 8,
    OutputBufferTooSmall = 9
}

export class PbError {
    kind: PbErrorKind,
    wire_type: u8,
    map_tag: u8,
    detail: &[]u8,
    fn ok(): PbError;
    fn io(msg: &[]u8): PbError;
    fn utf8(): PbError;
    fn deprecated(feature: &[]u8): PbError;
    fn unknownWireType(wt: u8): PbError;
    fn varint(): PbError;
    fn message(msg: &[]u8): PbError;
    fn mapTag(tag: u8): PbError;
    fn unexpectedEndOfBuffer(): PbError;
    fn outputBufferTooSmall(): PbError;
    fn isOk(): bool;
    fn toErrorSet(): PbErrorSet;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export { PbErrorKind, PbErrorSet, PbError };
export fn makeTag(field_number: u32, wire_type: u8): u32;
export fn tagFieldNumber(tag: u32): u32;
export fn tagWireType(tag: u32): u8;
export fn zigzagEncode32(v: i32): u32;
export fn zigzagDecode32(n: u32): i32;
export fn zigzagEncode64(v: i64): u64;
export fn zigzagDecode64(n: u64): i64;
export fn sizeofVarint(v: u64): usize;
export fn sizeofLen(len: usize): usize;
export fn sizeofTag(tag: u32): usize;
export fn sizeofInt32(v: i32): usize;
export fn sizeofInt64(v: i64): usize;
export fn sizeofUint32(v: u32): usize;
export fn sizeofUint64(v: u64): usize;
export fn sizeofSint32(v: i32): usize;
export fn sizeofSint64(v: i64): usize;
export fn sizeofBool(_v: bool): usize;
export fn sizeofEnum(v: i32): usize;
export fn sizeofFixed32(): usize;
export fn sizeofFixed64(): usize;
export fn sizeofBytes(bytes: &[]u8): usize;
export fn sizeofString(s: &[]u8): usize;
export { WIRE_TYPE_VARINT, WIRE_TYPE_FIXED64, WIRE_TYPE_LENGTH_DELIMITED, WIRE_TYPE_START_GROUP, WIRE_TYPE_END_GROUP, WIRE_TYPE_FIXED32, makeTag, tagFieldNumber, tagWireType, zigzagEncode32, zigzagDecode32, zigzagEncode64, zigzagDecode64, sizeofVarint, sizeofLen, sizeofTag, sizeofInt32, sizeofInt64, sizeofUint32, sizeofUint64, sizeofSint32, sizeofSint64, sizeofBool, sizeofEnum, sizeofFixed32, sizeofFixed64, sizeofBytes, sizeofString };
export class MessageInfo {
    path: &[]u8,
    package_name: &[]u8,
    message_name: &[]u8,
    fn init(path: &[]u8): MessageInfo;
}

export class FieldHeader {
    tag: u32,
    field_number: u32,
    wire_type: u8,
    fn fromTag(tag: u32): FieldHeader;
}

export enum UnknownValueKind {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    Fixed32 = 5
}

export class UnknownField {
    field_number: u32,
    kind: UnknownValueKind,
    varint_val: u64,
    fixed64_val: u64,
    fixed32_val: u32,
    bytes_val: &[]u8,
    fn fromVarint(field_number: u32, v: u64): UnknownField;
    fn fromFixed64(field_number: u32, v: u64): UnknownField;
    fn fromFixed32(field_number: u32, v: u32): UnknownField;
    fn fromBytes(field_number: u32, data: &[]u8): UnknownField;
    fn wireType(): u8;
    fn tag(): u32;
    fn encodedSize(): usize;
}

export class UnknownFields {
    allocator: std.mem.Allocator,
    fields: std.ArrayList(UnknownField),
    fn init(allocator: std.mem.Allocator): UnknownFields;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, f: UnknownField): !void;
    fn encodedSize(): usize;
}

export { MessageInfo, FieldHeader, UnknownValueKind, UnknownField, UnknownFields };
export class BytesReader {
    start: usize,
    end: usize,
    last_error: PbError,
    fn fromBytes(bytes: &[]u8): BytesReader;
    fn fromRange(start: usize, end: usize): BytesReader;
    fn fail(_: auto, err: PbError): PbErrorSet;
    fn nextTag(_: auto, bytes: &[]u8): !u32;
    fn nextHeader(_: auto, bytes: &[]u8): !FieldHeader;
    fn readU8(_: auto, bytes: &[]u8): !u8;
    fn readVarint32(_: auto, bytes: &[]u8): !u32;
    fn readVarint64(_: auto, bytes: &[]u8): !u64;
    fn readInt32(_: auto, bytes: &[]u8): !i32;
    fn readInt64(_: auto, bytes: &[]u8): !i64;
    fn readUint32(_: auto, bytes: &[]u8): !u32;
    fn readUint64(_: auto, bytes: &[]u8): !u64;
    fn readSint32(_: auto, bytes: &[]u8): !i32;
    fn readSint64(_: auto, bytes: &[]u8): !i64;
    fn readFixed32(_: auto, bytes: &[]u8): !u32;
    fn readFixed64(_: auto, bytes: &[]u8): !u64;
    fn readSfixed32(_: auto, bytes: &[]u8): !i32;
    fn readSfixed64(_: auto, bytes: &[]u8): !i64;
    fn readFloat(_: auto, bytes: &[]u8): !f32;
    fn readDouble(_: auto, bytes: &[]u8): !f64;
    fn readBool(_: auto, bytes: &[]u8): !bool;
    fn readEnum(_: auto, bytes: &[]u8): !i32;
    fn readBytes(_: auto, bytes: &[]u8): !&[]u8;
    fn readString(_: auto, bytes: &[]u8): !&[]u8;
    fn readSubReader(_: auto, bytes: &[]u8): !BytesReader;
    fn readMessage(_: auto, bytes: &[]u8, ctx: &mut anyopaque, read_fn: ReadMessageFn): !void;
    fn readMessageByLen(_: auto, bytes: &[]u8, msg_len: usize, ctx: &mut anyopaque, read_fn: ReadMessageFn): !void;
    fn readMapEntry(_: auto, bytes: &[]u8, key_ctx: &mut anyopaque, read_key: ReadMapFieldFn, val_ctx: &mut anyopaque, read_val: ReadMapFieldFn): !void;
    fn readPackedInt32(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]i32;
    fn readPackedInt64(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]i64;
    fn readPackedUint32(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]u32;
    fn readPackedUint64(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]u64;
    fn readPackedSint32(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]i32;
    fn readPackedSint64(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]i64;
    fn readPackedFixed32(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]u32;
    fn readPackedFixed64(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]u64;
    fn readPackedFloat(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]f32;
    fn readPackedDouble(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]f64;
    fn readPackedBool(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): ![]bool;
    fn readUnknown(_: auto, bytes: &[]u8, tag_value: u32): !void;
    fn captureUnknown(_: auto, bytes: &[]u8, tag_value: u32): !UnknownField;
    fn len(): usize;
    fn isEof(): bool;
    fn readToEnd(_: auto);
    fn remaining(bytes: &[]u8): &[]u8;
}

export class Reader {
    allocator: std.mem.Allocator,
    buf: []u8,
    inner_reader: BytesReader,
    fn fromOwnedBytes(allocator: std.mem.Allocator, owned_buf: []u8): Reader;
    fn fromSlice(allocator: std.mem.Allocator, slice: &[]u8): !Reader;
    fn deinit(_: auto);
    fn inner(_: auto): &mut BytesReader;
    fn buffer(): &[]u8;
    fn read(_: auto, ctx: &mut anyopaque, read_fn: ReadMessageFn): !void;
}

export fn deserializeFromSlice(bytes: &[]u8, ctx: &mut anyopaque, read_fn: ReadMessageFn): !void;
export { ReadMessageFn, ReadMapFieldFn, BytesReader, Reader, deserializeFromSlice };
export class WriterBackendVTable {
    write_u8: &(&mut anyopaque, u8) => !void,
    write_u32: &(&mut anyopaque, u32) => !void,
    write_i32: &(&mut anyopaque, i32) => !void,
    write_f32: &(&mut anyopaque, f32) => !void,
    write_u64: &(&mut anyopaque, u64) => !void,
    write_i64: &(&mut anyopaque, i64) => !void,
    write_f64: &(&mut anyopaque, f64) => !void,
    write_all: &(&mut anyopaque, &[]u8) => !void,
}

export class DynWriterBackend {
    ctx: &mut anyopaque,
    vtable: &WriterBackendVTable,
    fn pbWriteU8(_: auto, x: u8): !void;
    fn pbWriteU32(_: auto, x: u32): !void;
    fn pbWriteI32(_: auto, x: i32): !void;
    fn pbWriteF32(_: auto, x: f32): !void;
    fn pbWriteU64(_: auto, x: u64): !void;
    fn pbWriteI64(_: auto, x: i64): !void;
    fn pbWriteF64(_: auto, x: f64): !void;
    fn pbWriteAll(_: auto, buf: &[]u8): !void;
}

export class BytesWriter {
    buf: []u8,
    cursor: usize,
    fn init(buf: []u8): BytesWriter;
    fn written(): &[]u8;
    fn remaining(): usize;
    fn pbWriteU8(_: auto, x: u8): !void;
    fn pbWriteU32(_: auto, x: u32): !void;
    fn pbWriteI32(_: auto, x: i32): !void;
    fn pbWriteF32(_: auto, x: f32): !void;
    fn pbWriteU64(_: auto, x: u64): !void;
    fn pbWriteI64(_: auto, x: i64): !void;
    fn pbWriteF64(_: auto, x: f64): !void;
    fn pbWriteAll(_: auto, data: &[]u8): !void;
    fn asBackend(_: auto): DynWriterBackend;
}

export class VecWriter {
    allocator: std.mem.Allocator,
    list: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator): VecWriter;
    fn initCapacity(allocator: std.mem.Allocator, cap: usize): !VecWriter;
    fn deinit(_: auto);
    fn items(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
    fn pbWriteU8(_: auto, x: u8): !void;
    fn pbWriteU32(_: auto, x: u32): !void;
    fn pbWriteI32(_: auto, x: i32): !void;
    fn pbWriteF32(_: auto, x: f32): !void;
    fn pbWriteU64(_: auto, x: u64): !void;
    fn pbWriteI64(_: auto, x: i64): !void;
    fn pbWriteF64(_: auto, x: f64): !void;
    fn pbWriteAll(_: auto, data: &[]u8): !void;
    fn asBackend(_: auto): DynWriterBackend;
}

export class Writer {
    inner: DynWriterBackend,
    fn init(backend: DynWriterBackend): Writer;
    fn writeU8(_: auto, byte: u8): !void;
    fn writeVarint(_: auto, val: u64): !void;
    fn writeTag(_: auto, tag: u32): !void;
    fn writeInt32(_: auto, v: i32): !void;
    fn writeInt64(_: auto, v: i64): !void;
    fn writeUint32(_: auto, v: u32): !void;
    fn writeUint64(_: auto, v: u64): !void;
    fn writeSint32(_: auto, v: i32): !void;
    fn writeSint64(_: auto, v: i64): !void;
    fn writeFixed64(_: auto, v: u64): !void;
    fn writeFixed32(_: auto, v: u32): !void;
    fn writeSfixed64(_: auto, v: i64): !void;
    fn writeSfixed32(_: auto, v: i32): !void;
    fn writeFloat(_: auto, v: f32): !void;
    fn writeDouble(_: auto, v: f64): !void;
    fn writeBool(_: auto, v: bool): !void;
    fn writeEnum(_: auto, v: i32): !void;
    fn writeBytes(_: auto, bytes: &[]u8): !void;
    fn writeString(_: auto, s: &[]u8): !void;
    fn writeBytesWithTag(_: auto, tag: u32, bytes: &[]u8): !void;
    fn writeStringWithTag(_: auto, tag: u32, s: &[]u8): !void;
    fn writeMessage(_: auto, ctx: &anyopaque, get_size: GetSizeFn, write_fn: WriteMessageFn): !void;
    fn writeMessageWithTag(_: auto, tag: u32, ctx: &anyopaque, get_size: GetSizeFn, write_fn: WriteMessageFn): !void;
    fn writePackedInt32WithTag(_: auto, tag: u32, vals: &[]i32): !void;
    fn writePackedInt64WithTag(_: auto, tag: u32, vals: &[]i64): !void;
    fn writePackedUint32WithTag(_: auto, tag: u32, vals: &[]u32): !void;
    fn writePackedUint64WithTag(_: auto, tag: u32, vals: &[]u64): !void;
    fn writePackedSint32WithTag(_: auto, tag: u32, vals: &[]i32): !void;
    fn writePackedSint64WithTag(_: auto, tag: u32, vals: &[]i64): !void;
    fn writePackedFixed32WithTag(_: auto, tag: u32, vals: &[]u32): !void;
    fn writePackedFixed64WithTag(_: auto, tag: u32, vals: &[]u64): !void;
    fn writePackedFloatWithTag(_: auto, tag: u32, vals: &[]f32): !void;
    fn writePackedDoubleWithTag(_: auto, tag: u32, vals: &[]f64): !void;
    fn writePackedBoolWithTag(_: auto, tag: u32, vals: &[]bool): !void;
    fn writeMap(_: auto, entry_size: usize, tag_key: u32, key_ctx: &anyopaque, write_key: WriteMessageFn, tag_val: u32, val_ctx: &anyopaque, write_val: WriteMessageFn): !void;
    fn writeUnknownField(_: auto, field: UnknownField): !void;
    fn writeUnknownFields(_: auto, unknown: &UnknownFields): !void;
}

export fn serializeIntoVec(allocator: std.mem.Allocator, ctx: &anyopaque, get_size: GetSizeFn, write_fn: WriteMessageFn): ![]u8;
export fn serializeIntoSlice(ctx: &anyopaque, get_size: GetSizeFn, write_fn: WriteMessageFn, out: []u8): !usize;
export { WriterBackendVTable, DynWriterBackend, BytesWriter, VecWriter, WriteMessageFn, GetSizeFn, Writer, serializeIntoVec, serializeIntoSlice };
