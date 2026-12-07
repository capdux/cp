// Type definitions for CP

export enum FmtError {
    FormatFailed,
    CustomError,
    OutOfMemory
}

export class Error {
    kind: FmtError,
    detail: &[]u8,
    fn init(): Error;
    fn custom(msg: &[]u8): Error;
    fn message(): &[]u8;
}

export class FormatOptions {
    alternate: bool,
    indent_spaces: usize,
    escape_non_ascii: bool,
    fn compact(): FormatOptions;
    fn pretty(): FormatOptions;
    fn prettyWithIndent(spaces: usize): FormatOptions;
}

export class FmtBuffer {
    buf: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    options: FormatOptions,
    depth: usize,
    fn init(allocator: std.mem.Allocator, options: FormatOptions): FmtBuffer;
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
    fn clear(_: auto);
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeIndent(_: auto): !void;
    fn writeEscapedChar(_: auto, cp: u21): !void;
    fn writeEscapedStr(_: auto, s: &[]u8): !void;
    fn writeEscapedCodepoint(_: auto, cp: u21, is_char_lit: bool): !void;
    fn writeUnicodeEscape(_: auto, cp: u21): !void;
    fn writeSigned(_: auto, val: i128): !void;
    fn writeUnsigned(_: auto, val: u128): !void;
    fn writeFloat(_: auto, val: f64): !void;
}

export class Formatter {
    out: &mut FmtBuffer,
    fn init(out: &mut FmtBuffer): Formatter;
    fn serializeBool(_: auto, v: bool): !void;
    fn serializeI8(_: auto, v: i8): !void;
    fn serializeI16(_: auto, v: i16): !void;
    fn serializeI32(_: auto, v: i32): !void;
    fn serializeI64(_: auto, v: i64): !void;
    fn serializeI128(_: auto, v: i128): !void;
    fn serializeU8(_: auto, v: u8): !void;
    fn serializeU16(_: auto, v: u16): !void;
    fn serializeU32(_: auto, v: u32): !void;
    fn serializeU64(_: auto, v: u64): !void;
    fn serializeU128(_: auto, v: u128): !void;
    fn serializeF32(_: auto, v: f32): !void;
    fn serializeF64(_: auto, v: f64): !void;
    fn serializeChar(_: auto, v: u21): !void;
    fn serializeStr(_: auto, v: &[]u8): !void;
    fn collectStr(_: auto, v: &[]u8): !void;
    fn serializeBytes(_: auto, v: &[]u8): !void;
    fn serializeNone(_: auto): !void;
    fn serializeSome(_: auto, v: auto): !void;
    fn serializeUnit(_: auto): !void;
    fn serializeUnitStruct(_: auto, name: &[]u8): !void;
    fn serializeUnitVariant(_: auto, _name: &[]u8, _idx: u32, variant: &[]u8): !void;
    fn serializeNewtypeStruct(_: auto, name: &[]u8, v: auto): !void;
    fn serializeNewtypeVariant(_: auto, _name: &[]u8, _idx: u32, variant: &[]u8, v: auto): !void;
    fn serializeSeq(_: auto, _len: usize?): !DebugSeq;
    fn serializeTuple(_: auto, _len: usize): !DebugTuple;
    fn serializeTupleStruct(_: auto, name: &[]u8, _len: usize): !DebugTupleStruct;
    fn serializeTupleVariant(_: auto, _name: &[]u8, _idx: u32, variant: &[]u8, _len: usize): !DebugTupleVariant;
    fn serializeMap(_: auto, _len: usize?): !DebugMap;
    fn serializeStruct(_: auto, name: &[]u8, _len: usize): !DebugStruct;
    fn serializeStructVariant(_: auto, _name: &[]u8, _idx: u32, variant: &[]u8, _len: usize): !DebugStructVariant;
    fn serializeValue(_: auto, v: auto): !void;
}

export class DebugSeq {
    out: &mut FmtBuffer,
    has_fields: bool,
    fn begin(out: &mut FmtBuffer): !DebugSeq;
    fn serializeElement(_: auto, v: auto): !void;
    fn end(_: auto): !void;
}

export class DebugTuple {
    out: &mut FmtBuffer,
    name: &[]u8,
    fields: usize,
    fn begin(out: &mut FmtBuffer, name: &[]u8): !DebugTuple;
    fn serializeElement(_: auto, v: auto): !void;
    fn field(_: auto, v: auto): !void;
    fn writeField(_: auto, v: auto): !void;
    fn end(_: auto): !void;
}

export class DebugTupleStruct {
    inner: DebugTuple,
    fn begin(out: &mut FmtBuffer, name: &[]u8): !DebugTupleStruct;
    fn serializeField(_: auto, v: auto): !void;
    fn end(_: auto): !void;
}

export class DebugTupleVariant {
    inner: DebugTuple,
    fn begin(out: &mut FmtBuffer, variant: &[]u8): !DebugTupleVariant;
    fn serializeField(_: auto, v: auto): !void;
    fn end(_: auto): !void;
}

export class DebugStruct {
    out: &mut FmtBuffer,
    has_fields: bool,
    fn begin(out: &mut FmtBuffer, name: &[]u8): !DebugStruct;
    fn serializeField(_: auto, k: &[]u8, v: auto): !void;
    fn end(_: auto): !void;
}

export class DebugStructVariant {
    inner: DebugStruct,
    fn begin(out: &mut FmtBuffer, variant: &[]u8): !DebugStructVariant;
    fn serializeField(_: auto, k: &[]u8, v: auto): !void;
    fn end(_: auto): !void;
}

export class DebugMap {
    out: &mut FmtBuffer,
    has_entries: bool,
    fn begin(out: &mut FmtBuffer): !DebugMap;
    fn serializeKey(_: auto, k: auto): !void;
    fn serializeValue(_: auto, v: auto): !void;
    fn serializeEntry(_: auto, k: auto, v: auto): !void;
    fn end(_: auto): !void;
}

export fn ToDebug(comptime T: type): type;
export fn toDebug(v: auto): ToDebug(@TypeOf(v));
export fn toWriter(v: auto, out: &mut FmtBuffer): !void;
export fn toString(allocator: std.mem.Allocator, v: auto): ![]u8;
export fn toStringPretty(allocator: std.mem.Allocator, v: auto): ![]u8;
export fn shortTypeName(full: &[]u8): &[]u8;
