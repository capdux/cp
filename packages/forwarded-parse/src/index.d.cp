// Type definitions for CP

export fn isDelimiter(code: u8): bool;
export fn isTokenChar(code: u8): bool;
export fn isPrint(code: u8): bool;
export fn isExtended(code: u8): bool;
export class ParseError {
    name: &[]u8,
    message: []u8,
    input: []u8,
    fn init(allocator: std.mem.Allocator, message: &[]u8, input: &[]u8): !ParseError;
    fn deinit(allocator: std.mem.Allocator);
}

export class ForwardedParam {
    key: []u8,
    value: []u8,
    fn deinit(allocator: std.mem.Allocator);
}

export class ForwardedElement {
    params: std.ArrayList(ForwardedParam),
    fn init(): ForwardedElement;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setParam(_: auto, allocator: std.mem.Allocator, key: []u8, val: []u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn len(): usize;
}

export class ForwardedList {
    items: []ForwardedElement,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
}

export union ParseResult {
    ok: ForwardedList,
    fail: ParseError,
}

export fn decode(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export fn unexpectedCharacterMessage(allocator: std.mem.Allocator, header: &[]u8, position: usize): ![]u8;
export fn toLowerAscii(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
export fn parseDetailed(allocator: std.mem.Allocator, header: &[]u8): !ParseResult;
export fn parse(allocator: std.mem.Allocator, header: &[]u8): ForwardedList ! ParseErr;
