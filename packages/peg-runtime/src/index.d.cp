// Type definitions for CP

export fn Matched(comptime T: type): type;
export fn RuleResult(comptime T: type): type;
export class LineCol {
    line: usize,
    column: usize,
    offset: usize,
    fn init(line: usize, column: usize, offset: usize): LineCol;
    fn eql(other: LineCol): bool;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export class ExpectedSet {
    items: std.ArrayListUnmanaged([]const u8),
    fn init(): ExpectedSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn tokens(): &[]&[]u8;
    fn contains(token: &[]u8): bool;
    fn insert(_: auto, allocator: std.mem.Allocator, token: &[]u8): !void;
    fn clone(allocator: std.mem.Allocator): !ExpectedSet;
    fn eql(other: ExpectedSet): bool;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export fn ParseError(comptime L: type): type;
export class ErrorState {
    max_err_pos: usize,
    suppress_fail: usize,
    reparsing_on_error: bool,
    expected: ExpectedSet,
    fn new(initial_pos: usize): ErrorState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reparseForError(_: auto);
    fn markFailureSlowPath(_: auto, allocator: std.mem.Allocator, pos: usize, expected: &[]u8): !void;
    fn markFailure(_: auto, allocator: std.mem.Allocator, pos: usize, expected: &[]u8): !RuleResult(void);
    fn intoParseError(_: auto, comptime L: type, loc: L): ParseError(L);
    fn intoStrParseError(_: auto, input: StrInput): ParseError(LineCol);
    fn intoByteSliceParseError(_: auto, input: ByteSliceInput): ParseError(usize);
}

export class StrInput {
    data: &[]u8,
    fn init(data: &[]u8): StrInput;
    fn start(): usize;
    fn isEof(pos: usize): bool;
    fn positionRepr(pos: usize): LineCol;
    fn parseElem(pos: usize): RuleResult(u21);
    fn parseStringLiteral(pos: usize, literal: &[]u8): RuleResult(void);
    fn parseSlice(p1: usize, p2: usize): &[]u8;
}

export class ByteSliceInput {
    data: &[]u8,
    fn init(data: &[]u8): ByteSliceInput;
    fn start(): usize;
    fn isEof(pos: usize): bool;
    fn positionRepr(pos: usize): usize;
    fn parseElem(pos: usize): RuleResult(u8);
    fn parseStringLiteral(pos: usize, literal: &[]u8): RuleResult(void);
    fn parseSlice(p1: usize, p2: usize): &[]u8;
}

export fn SliceInput(comptime T: type): type;
export fn callCustomClosure(comptime I: type, comptime T: type, f: (I, usize) => RuleResult(T), input: I, pos: usize): RuleResult(T);
