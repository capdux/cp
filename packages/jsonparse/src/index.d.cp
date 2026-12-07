// Type definitions for CP

export class JsonField {
    key: []u8,
    val: JsonValuePtr,
}

export class StackFrame {
    value: (&mut JsonValue)?,
    key: ParserKey,
    mode: u8,
}

export class Parser {
    allocator: std.mem.Allocator,
    tState: u8,
    value: (&mut JsonValue)?,
    string: std.ArrayListUnmanaged(u8),
    has_string: bool,
    stringBuffer: []u8,
    stringBufferOffset: usize,
    unicode: [4]u8,
    unicode_len: usize,
    highSurrogate: u16?,
    key: ParserKey,
    mode: u8,
    stack: std.ArrayListUnmanaged(StackFrame),
    state: u8,
    bytes_remaining: usize,
    bytes_in_sequence: usize,
    temp_buff2: [2]u8,
    temp_buff3: [3]u8,
    temp_buff4: [4]u8,
    offset: i64,
    last_error: ([]u8)?,
    root_values: std.ArrayListUnmanaged(*JsonValue),
    on_value_cb: OnValueFn?,
    user_ctx: (&mut anyopaque)?,
    fn init(allocator: std.mem.Allocator): !Parser;
    fn deinit(_: auto);
    fn toknam(code: u8): &[]u8;
    fn recordError(_: auto, msg: []u8);
    fn charError(_: auto, buffer: &[]u8, idx: usize): ParseError;
    fn parseError(_: auto, token: u8): ParseError;
    fn appendStringChar(_: auto, ch: u8): !void;
    fn appendStringBuf(_: auto, buf: &[]u8, start: usize, end: usize): !void;
    fn appendCodepoint(_: auto, cp: u21): !void;
    fn createValue(_: auto, init_val: JsonValue): !JsonValuePtr;
    fn attachToContainer(_: auto, child: JsonValuePtr): !void;
    fn push(_: auto): !void;
    fn pop(_: auto): !void;
    fn emit(_: auto, val: JsonValuePtr): !void;
    fn onToken(_: auto, token: u8, val: JsonValuePtr?): void ! ParseError;
    fn isAllDigits(s: &[]u8): bool;
    fn write(_: auto, buffer: &[]u8): void ! ParseError;
}

