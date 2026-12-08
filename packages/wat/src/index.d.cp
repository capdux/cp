// Type definitions for CP

export class Token {
    kind: TokenKind,
    text: &[]u8,
    offset: usize,
}

export class Lexer {
    src: &[]u8,
    pos: usize,
    fn init(src: &[]u8): Lexer;
    fn skipTrivia(_: auto): !void;
    fn next(_: auto): !Token?;
}

export class ErrorDetail {
    message: &[]u8,
    path: (&[]u8)?,
    offset: usize,
    fn init(message: &[]u8, offset: usize): ErrorDetail;
    fn setPath(_: auto, file_path: &[]u8);
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export class Parser {
    generate_dwarf: bool,
    fn init(): Parser;
    fn generateDwarf(_: auto, enable: bool): &mut Parser;
    fn parseBytes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
    fn parseStr(allocator: std.mem.Allocator, wat: &[]u8): ![]u8;
    fn parseFile(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;
}

export fn writeUleb128(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), value: u32): !void;
export fn appendSection(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), sec_id: u8, payload: &[]u8): !void;
export fn parseStr(allocator: std.mem.Allocator, wat: &[]u8): ![]u8;
export fn parseBytes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn parseFile(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;
