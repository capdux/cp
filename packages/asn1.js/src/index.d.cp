// Type definitions for CP

export error Asn1Error { UnexpectedEof, InvalidTag, InvalidLength, IndefiniteLengthPrimitive, LengthOverflow, TagMismatch, InvalidBoolean, InvalidInteger, InvalidBitString, InvalidOid, InvalidString, InvalidTime, PemSectionNotFound, InvalidBase64, SchemaMismatch, MissingRequiredField, OutOfMemory }

export enum TagClass {
    Universal = 0,
    Application = 1,
    Context = 2,
    Private = 3
}

export fn tagClassToName(cls: TagClass): &[]u8;
export fn tagClassFromName(name: &[]u8): TagClass?;
export fn tagClassFromBits(bits: u8): TagClass;
export enum DerTag {
    End = 0,
    Bool = 1,
    Int = 2,
    BitStr = 3,
    OctStr = 4,
    Null = 5,
    ObjId = 6,
    ObjDesc = 7,
    External = 8,
    Real = 9,
    Enum = 10,
    Embed = 11,
    Utf8Str = 12,
    RelativeOid = 13,
    Seq = 16,
    Set = 17,
    NumStr = 18,
    PrintStr = 19,
    T61Str = 20,
    VideoStr = 21,
    Ia5Str = 22,
    UtcTime = 23,
    GenTime = 24,
    GraphStr = 25,
    Iso646Str = 26,
    GenStr = 27,
    UniStr = 28,
    CharStr = 29,
    BmpStr = 30
}

export fn derTagToName(tag_num: u32): (&[]u8)?;
export fn derTagFromName(name: &[]u8): u32?;
export fn isNumstr(s: &[]u8): bool;
export fn isPrintstr(s: &[]u8): bool;
export fn isIa5str(s: &[]u8): bool;
export class ReporterError {
    path: []u8,
    message: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class Reporter {
    allocator: std.mem.Allocator,
    path_stack: std.ArrayList([]const u8),
    errors: std.ArrayList(ReporterError),
    partial: bool,
    fn init(allocator: std.mem.Allocator, partial: bool): Reporter;
    fn deinit(_: auto);
    fn enterKey(_: auto, key: &[]u8): !usize;
    fn leaveKey(_: auto, prev_len: usize);
    fn formatPath(allocator: std.mem.Allocator): ![]u8;
    fn recordError(_: auto, msg: &[]u8): !void;
    fn hasErrors(): bool;
    fn errorCount(): usize;
    fn getError(index: usize): ReporterError?;
    fn clear(_: auto);
}

export class BufferState {
    offset: usize,
    length: usize,
}

export class DecoderBuffer {
    base: &[]u8,
    offset: usize,
    length: usize,
    reporter: (&mut Reporter)?,
    fn init(data: &[]u8): DecoderBuffer;
    fn initWithReporter(data: &[]u8, reporter: &mut Reporter): DecoderBuffer;
    fn save(): BufferState;
    fn restore(_: auto, state: BufferState);
    fn isEmpty(): bool;
    fn remaining(): usize;
    fn peekUInt8(): !u8;
    fn readUInt8(_: auto, fail_msg: (&[]u8)?): !u8;
    fn skip(_: auto, bytes: usize, fail_msg: (&[]u8)?): !DecoderBuffer;
    fn raw(): &[]u8;
    fn rawSince(state: BufferState): &[]u8;
    fn readAll(_: auto): &[]u8;
}

export class EncoderBuffer {
    allocator: std.mem.Allocator,
    data: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator): EncoderBuffer;
    fn fromSlice(allocator: std.mem.Allocator, bytes: &[]u8): !EncoderBuffer;
    fn deinit(_: auto);
    fn appendByte(_: auto, b: u8): !void;
    fn appendSlice(_: auto, bytes: &[]u8): !void;
    fn appendBuffer(_: auto, other: &EncoderBuffer): !void;
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn join(allocator: std.mem.Allocator): ![]u8;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class DecodedTag {
    tag_class: TagClass,
    primitive: bool,
    tag_num: u32,
    tag_str: (&[]u8)?,
}

export class BitString {
    unused: u8,
    data: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Asn1Time {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    is_utc: bool,
}

export enum Asn1ValueKind {
    Null,
    Bool,
    Int,
    BigInt,
    BitStr,
    OctStr,
    ObjId,
    Utf8Str,
    PrintStr,
    Ia5Str,
    NumStr,
    BmpStr,
    UtcTime,
    GenTime,
    Seq,
    Set,
    ContextSpecific,
    Raw
}

export class Asn1Value {
    kind: Asn1ValueKind,
    tag_class: TagClass,
    tag_num: u32,
    bool_val: bool,
    int_val: i64,
    unused_bits: u8,
    bytes_val: []u8,
    oid_val: []u32,
    time_val: Asn1Time?,
    children: []Asn1Value,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn derDecodeTag(buf: &mut DecoderBuffer, fail_msg: (&[]u8)?): !DecodedTag;
export fn derDecodeLen(buf: &mut DecoderBuffer, primitive: bool, fail_msg: (&[]u8)?): !usize?;
export fn skipUntilEnd(buf: &mut DecoderBuffer, fail_msg: (&[]u8)?): !void;
export fn peekTag(buf: &mut DecoderBuffer): !DecodedTag?;
export fn decodeTagBody(buf: &mut DecoderBuffer, expected_tag: u32?, any_tag: bool): !struct { tag: DecodedTag, body: DecoderBuffer };
export fn decodeBoolBody(body: &mut DecoderBuffer): !bool;
export fn decodeIntBody(body: &mut DecoderBuffer): !i64;
export fn decodeBitStrBody(allocator: std.mem.Allocator, body: &mut DecoderBuffer): !BitString;
export fn decodeObjidBody(allocator: std.mem.Allocator, body: &mut DecoderBuffer, relative: bool): ![]u32;
export fn decodeTimeBody(body: &mut DecoderBuffer, is_utc: bool): !Asn1Time;
export fn decodeBmpStrBody(allocator: std.mem.Allocator, body: &mut DecoderBuffer): ![]u8;
export fn decodeDerValue(allocator: std.mem.Allocator, buf: &mut DecoderBuffer): !Asn1Value;
export class DERDecoder {
    enc: &[]u8,
    fn decode(allocator: std.mem.Allocator, data: &[]u8): !Asn1Value;
}

export fn encodeTagBytes(out: &mut EncoderBuffer, tag_num: u32, primitive: bool, cls: TagClass): !void;
export fn encodeLengthBytes(out: &mut EncoderBuffer, length: usize): !void;
export fn encodeComposite(allocator: std.mem.Allocator, tag_num: u32, primitive: bool, cls: TagClass, content: &[]u8): ![]u8;
export fn encodeNull(allocator: std.mem.Allocator): ![]u8;
export fn encodeBool(allocator: std.mem.Allocator, val: bool): ![]u8;
export fn encodeInt(allocator: std.mem.Allocator, val: i64): ![]u8;
export fn encodeBigIntUnsigned(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn encodeBitStr(allocator: std.mem.Allocator, unused: u8, data: &[]u8): ![]u8;
export fn encodeOctStr(allocator: std.mem.Allocator, data: &[]u8): ![]u8;
export fn encodeStr(allocator: std.mem.Allocator, tag_num: u32, text: &[]u8): ![]u8;
export fn encodeObjid(allocator: std.mem.Allocator, ids: &[]u32, relative: bool): ![]u8;
export fn encodeTime(allocator: std.mem.Allocator, t: Asn1Time): ![]u8;
export fn encodeSeqParts(allocator: std.mem.Allocator, parts: &[]&[]u8, is_set: bool): ![]u8;
export fn encodeExplicit(allocator: std.mem.Allocator, tag_num: u32, inner_der: &[]u8): ![]u8;
export fn encodeImplicit(allocator: std.mem.Allocator, tag_num: u32, primitive: bool, content: &[]u8): ![]u8;
export fn encodeDerValue(allocator: std.mem.Allocator, val: &Asn1Value): ![]u8;
export class DEREncoder {
    enc: &[]u8,
    fn encode(allocator: std.mem.Allocator, val: &Asn1Value): ![]u8;
}

export fn encodeDerToPem(allocator: std.mem.Allocator, der_bytes: &[]u8, label: &[]u8): ![]u8;
export fn decodePemToDer(allocator: std.mem.Allocator, pem_text: &[]u8, label: &[]u8): ![]u8;
export class PEMEncoder {
    enc: &[]u8,
    fn encode(allocator: std.mem.Allocator, val: &Asn1Value, label: &[]u8): ![]u8;
}

export class PEMDecoder {
    enc: &[]u8,
    fn decode(allocator: std.mem.Allocator, pem_text: &[]u8, label: &[]u8): !Asn1Value;
}

export enum SchemaFieldKind {
    Any,
    Null,
    Bool,
    Int,
    BitStr,
    OctStr,
    ObjId,
    Utf8Str,
    PrintStr,
    Ia5Str,
    UtcTime,
    GenTime,
    Seq,
    Set,
    Explicit,
    Implicit
}

export class SchemaField {
    key: &[]u8,
    kind: SchemaFieldKind,
    optional: bool,
    explicit_tag: u32?,
    implicit_tag: u32?,
}

export class DecodedNamedField {
    key: &[]u8,
    value: Asn1Value,
}

export class DecodedSchemaObject {
    fields: []DecodedNamedField,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(_: auto, key: &[]u8): (&Asn1Value)?;
}

export class Asn1Entity {
    name: &[]u8,
    fields: &[]SchemaField,
    fn define(name: &[]u8, fields: &[]SchemaField): Asn1Entity;
    fn decodeDer(allocator: std.mem.Allocator, data: &[]u8, reporter: (&mut Reporter)?): !DecodedSchemaObject;
    fn encode(allocator: std.mem.Allocator, val: &Asn1Value, enc: &[]u8, pem_label: (&[]u8)?): ![]u8;
    fn decodeValue(allocator: std.mem.Allocator, data: &[]u8, enc: &[]u8, pem_label: (&[]u8)?): !Asn1Value;
}

export fn define(name: &[]u8, fields: &[]SchemaField): Asn1Entity;
