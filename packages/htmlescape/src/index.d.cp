// Type definitions for CP

export fn encodeMinimalW(s: &[]u8, writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): !void;
export fn encodeMinimal(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn encodeAttributeW(s: &[]u8, writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): !void;
export fn encodeAttribute(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export enum DecodeErrKind {
    UnknownEntity,
    MalformedNumEscape,
    InvalidCharacter,
    PrematureEnd,
    IoError,
    EncodingError
}

export class DecodeErr {
    position: usize,
    kind: DecodeErrKind,
}

export class DecodeOutcome {
    ok: bool,
    value: &[]u8,
    err_info: DecodeErr,
    fn success(v: &[]u8): DecodeOutcome;
    fn failure(position: usize, kind: DecodeErrKind): DecodeOutcome;
}

export fn decodeHtmlRw(s: &[]u8, writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): DecodeErr?;
export fn decodeHtml(allocator: std.mem.Allocator, s: &[]u8): DecodeOutcome;
export class NamedEntity {
    name: &[]u8,
    codepoint: u21,
}

export fn lookupMinimalEntity(c: u21): (&[]u8)?;
export fn lookupNamedEntity(entity: &[]u8): u21?;
export error CharsError { NotUtf8 }

export fn encodeCharUtf8(c: u21, buf: &mut [4]u8): usize;
export fn writeChar(writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, c: u21): !void;
export fn utf8CharBytes(first: u8): usize;
export class Chars {
    bytes: &[]u8,
    offset: usize,
    fn init(bytes: &[]u8): Chars;
    fn next(_: auto): !u21?;
}

export fn chars(bytes: &[]u8): Chars;
