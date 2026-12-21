// Source: npm/jsonparse@1.3.1 (https://github.com/creationix/jsonparse, MIT) | Upstream LOC: 413 -> CP LOC: 429 (103.9%)

const std = @import("std");

// Tokens
pub const LEFT_BRACE: u8 = 0x1;
pub const RIGHT_BRACE: u8 = 0x2;
pub const LEFT_BRACKET: u8 = 0x3;
pub const RIGHT_BRACKET: u8 = 0x4;
pub const COLON: u8 = 0x5;
pub const COMMA: u8 = 0x6;
pub const TRUE: u8 = 0x7;
pub const FALSE: u8 = 0x8;
pub const NULL: u8 = 0x9;
pub const STRING: u8 = 0xa;
pub const NUMBER: u8 = 0xb;

// Tokenizer States
pub const START: u8 = 0x11;
pub const STOP: u8 = 0x12;
pub const TRUE1: u8 = 0x21;
pub const TRUE2: u8 = 0x22;
pub const TRUE3: u8 = 0x23;
pub const FALSE1: u8 = 0x31;
pub const FALSE2: u8 = 0x32;
pub const FALSE3: u8 = 0x33;
pub const FALSE4: u8 = 0x34;
pub const NULL1: u8 = 0x41;
pub const NULL2: u8 = 0x42;
pub const NULL3: u8 = 0x43;
pub const NUMBER1: u8 = 0x51;
pub const NUMBER3: u8 = 0x53;
pub const STRING1: u8 = 0x61;
pub const STRING2: u8 = 0x62;
pub const STRING3: u8 = 0x63;
pub const STRING4: u8 = 0x64;
pub const STRING5: u8 = 0x65;
pub const STRING6: u8 = 0x66;

// Parser States & Modes
pub const VALUE: u8 = 0x71;
pub const KEY: u8 = 0x72;
pub const NONE_MODE: u8 = 0x0;
pub const OBJECT: u8 = 0x81;
pub const ARRAY: u8 = 0x82;

// Character constants
pub const BACK_SLASH: u8 = '\\';
pub const FORWARD_SLASH: u8 = '/';
pub const BACKSPACE: u8 = 0x08;
pub const FORM_FEED: u8 = 0x0c;
pub const NEWLINE: u8 = '\n';
pub const CARRIAGE_RETURN: u8 = '\r';
pub const TAB: u8 = '\t';
pub const STRING_BUFFER_SIZE: usize = 64 * 1024;

pub const ParseError = error { UnexpectedChar, InvalidUtf8, UnexpectedToken, OutOfMemory };
pub const JsonValuePtr = *JsonValue;
pub struct JsonField { pub key: []u8, pub val: JsonValuePtr }

pub const JsonValue = union(enum) {
    null_val: void,
    bool_val: bool,
    number_val: f64,
    string_val: []u8,
    array_val: std.ArrayListUnmanaged(*JsonValue),
    object_val: std.ArrayListUnmanaged(JsonField),

    pub fn destroy(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .string_val => |s| unsafe { allocator.free(s) },
            .array_val => |*arr| {
                for (item of arr.items) { item.destroy(allocator); }
                arr.deinit(allocator);
            },
            .object_val => |*obj| {
                for (entry of obj.items) { unsafe { allocator.free(entry.key); } entry.val.destroy(allocator); }
                obj.deinit(allocator);
            },
            else => {},
        }
        unsafe { allocator.destroy(_); }
    }

    pub fn get(name: []const u8): (*JsonValue)? {
        switch (_.*) {
            .object_val => |obj| {
                for (entry of obj.items) { if (std.mem.eql(u8, entry.key, name)) { return entry.val; } }
                return null;
            },
            else => return null,
        }
    }
};

pub const ParserKey = union(enum) { none: void, str: []u8, index: usize };
pub struct StackFrame { pub value: (*JsonValue)?, pub key: ParserKey, pub mode: u8 }
pub const UserCtx = (*anyopaque)?;
pub const OnValueFn = *const fn (ctx: UserCtx, parser: *Parser, val: JsonValuePtr) void;

/// Streaming JSON parser (1:1 port of `creationix/jsonparse@1.3.1`).
pub struct Parser {
    pub allocator: std.mem.Allocator,
    pub tState: u8 = START,
    pub value: (*JsonValue)? = null,
    pub string: std.ArrayListUnmanaged(u8) = .empty,
    pub has_string: bool = false,
    pub stringBuffer: []u8,
    pub stringBufferOffset: usize = 0,
    pub unicode: [4]u8 = [0, 0, 0, 0],
    pub unicode_len: usize = 0,
    pub highSurrogate: u16? = null,
    pub key: ParserKey = .none,
    pub mode: u8 = NONE_MODE,
    pub stack: std.ArrayListUnmanaged(StackFrame) = .empty,
    pub state: u8 = VALUE,
    pub bytes_remaining: usize = 0,
    pub bytes_in_sequence: usize = 0,
    pub temp_buff: [4]u8 = [0, 0, 0, 0],
    pub offset: i64 = -1,
    pub last_error: ([]u8)? = null,
    pub root_values: std.ArrayListUnmanaged(*JsonValue) = .empty,
    pub on_value_cb: OnValueFn? = null,
    pub user_ctx: (*anyopaque)? = null,

    pub static fn init(allocator: std.mem.Allocator): !Parser {
        return Parser { allocator: allocator, stringBuffer: try unsafe { allocator.alloc(u8, STRING_BUFFER_SIZE) } };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.stringBuffer); }
        _.string.deinit(_.allocator);
        switch (_.key) { .str => |s| unsafe { _.allocator.free(s) }, else => {} }
        if (_.stack.items.len > 0) {
            let root_in_stack: (*JsonValue)? = null;
            for (*frame of _.stack.items) {
                if (root_in_stack == null && frame.value != null) { root_in_stack = frame.value; }
                switch (frame.key) { .str => |s| unsafe { _.allocator.free(s) }, else => {} }
            }
            if (rv := root_in_stack) { rv.destroy(_.allocator); } else if (v := _.value) { v.destroy(_.allocator); }
        } else if (v := _.value) { v.destroy(_.allocator); }
        _.stack.deinit(_.allocator);
        for (rv of _.root_values.items) { rv.destroy(_.allocator); }
        _.root_values.deinit(_.allocator);
        if (msg := _.last_error) { unsafe { _.allocator.free(msg); } }
    }

    pub static fn toknam(code: u8): []const u8 {
        return switch (code) {
            LEFT_BRACE => "LEFT_BRACE", RIGHT_BRACE => "RIGHT_BRACE", LEFT_BRACKET => "LEFT_BRACKET",
            RIGHT_BRACKET => "RIGHT_BRACKET", COLON => "COLON", COMMA => "COMMA",
            TRUE => "TRUE", FALSE => "FALSE", NULL => "NULL", STRING => "STRING", NUMBER => "NUMBER",
            START => "START", STOP => "STOP", TRUE1 => "TRUE1", TRUE2 => "TRUE2", TRUE3 => "TRUE3",
            FALSE1 => "FALSE1", FALSE2 => "FALSE2", FALSE3 => "FALSE3", FALSE4 => "FALSE4",
            NULL1 => "NULL1", NULL2 => "NULL2", NULL3 => "NULL3", NUMBER1 => "NUMBER1", NUMBER3 => "NUMBER3",
            STRING1 => "STRING1", STRING2 => "STRING2", STRING3 => "STRING3", STRING4 => "STRING4",
            STRING5 => "STRING5", STRING6 => "STRING6", VALUE => "VALUE", KEY => "KEY",
            OBJECT => "OBJECT", ARRAY => "ARRAY", else => "UNKNOWN",
        };
    }

    fn recordError(*_, msg: []u8) {
        if (old := _.last_error) { unsafe { _.allocator.free(old); } }
        _.last_error = msg;
    }

    pub fn charError(*_, buffer: []const u8, idx: usize): ParseError {
        _.tState = STOP;
        const msg = std.fmt.allocPrint(_.allocator, "Unexpected byte 0x{x} at position {d} in state {s}", .{ buffer[idx], idx, Parser.toknam(_.tState) }) catch return error.UnexpectedChar;
        _.recordError(msg);
        return error.UnexpectedChar;
    }

    pub fn parseError(*_, token: u8): ParseError {
        _.tState = STOP;
        const msg = std.fmt.allocPrint(_.allocator, "Unexpected {s} in state {s}", .{ Parser.toknam(token), Parser.toknam(_.state) }) catch return error.UnexpectedToken;
        _.recordError(msg);
        return error.UnexpectedToken;
    }

    pub fn appendStringChar(*_, ch: u8): !void {
        if (_.stringBufferOffset >= STRING_BUFFER_SIZE) {
            try _.string.appendSlice(_.allocator, _.stringBuffer[0.._.stringBufferOffset]);
            _.stringBufferOffset = 0;
        }
        _.stringBuffer[_.stringBufferOffset] = ch;
        _.stringBufferOffset += 1;
    }

    pub fn appendStringBuf(*_, buf: []const u8, start: usize, end: usize): !void {
        if (end <= start || start >= buf.len) { return; }
        const clamped_end = if (end > buf.len) buf.len else end;
        const size = clamped_end - start;
        if (_.stringBufferOffset + size > STRING_BUFFER_SIZE) {
            try _.string.appendSlice(_.allocator, _.stringBuffer[0.._.stringBufferOffset]);
            _.stringBufferOffset = 0;
        }
        if (size > STRING_BUFFER_SIZE) {
            try _.string.appendSlice(_.allocator, buf[start..clamped_end]);
        } else {
            @memcpy(_.stringBuffer[_.stringBufferOffset .. _.stringBufferOffset + size], buf[start..clamped_end]);
            _.stringBufferOffset += size;
        }
    }

    fn appendCodepoint(*_, cp: u21): !void {
        let utf8_buf: [4]u8 = [0, 0, 0, 0];
        const len = std.unicode.utf8Encode(cp, &utf8_buf) catch return error.InvalidUtf8;
        try _.appendStringBuf(&utf8_buf, 0, len);
    }

    fn createValue(*_, init_val: JsonValue): !JsonValuePtr {
        let ptr = try unsafe { _.allocator.create(JsonValue) };
        ptr.* = init_val;
        return ptr;
    }

    fn attachToContainer(*_, child: JsonValuePtr): !void {
        const container = _.value orelse return;
        switch (container.*) {
            .array_val => |*arr| try arr.append(_.allocator, child),
            .object_val => |*obj| {
                const key_slice = switch (_.key) { .str => |s| s, else => try unsafe { _.allocator.dupe(u8, "") } };
                _.key = .none;
                try obj.append(_.allocator, JsonField { key: key_slice, val: child });
            },
            else => {},
        }
    }

    pub fn push(*_): !void {
        try _.stack.append(_.allocator, StackFrame { value: _.value, key: _.key, mode: _.mode });
        _.key = .none;
    }

    pub fn pop(*_): !void {
        let completed = _.value orelse return;
        const parent = _.stack.pop() orelse return;
        _.value = parent.value;
        _.key = parent.key;
        _.mode = parent.mode;
        try _.emit(completed);
        if (_.mode == NONE_MODE) { _.state = VALUE; }
    }

    pub fn emit(*_, val: JsonValuePtr): !void {
        if (_.mode != NONE_MODE) { _.state = COMMA; } else { try _.root_values.append(_.allocator, val); }
        if (cb := _.on_value_cb) { cb(_.user_ctx, _, val); }
    }

    pub fn onToken(*_, token: u8, val: JsonValuePtr?): anyerror!void {
        if (_.state == VALUE) {
            if (token == STRING || token == NUMBER || token == TRUE || token == FALSE || token == NULL) {
                let node = val orelse return error.UnexpectedToken;
                if (_.value != null) { try _.attachToContainer(node); }
                try _.emit(node);
            } else if (token == LEFT_BRACE) {
                let obj = try _.createValue(JsonValue { .object_val = .empty });
                if (_.value != null) { try _.attachToContainer(obj); }
                try _.push();
                _.value = obj; _.key = .none; _.state = KEY; _.mode = OBJECT;
            } else if (token == LEFT_BRACKET) {
                let arr = try _.createValue(JsonValue { .array_val = .empty });
                if (_.value != null) { try _.attachToContainer(arr); }
                try _.push();
                _.value = arr; _.key = ParserKey { .index = 0 }; _.mode = ARRAY; _.state = VALUE;
            } else if ((token == RIGHT_BRACE && _.mode == OBJECT) || (token == RIGHT_BRACKET && _.mode == ARRAY)) {
                try _.pop();
            } else { return _.parseError(token); }
        } else if (_.state == KEY) {
            if (token == STRING) {
                let node = val orelse return error.UnexpectedToken;
                switch (node.*) {
                    .string_val => |s| { _.key = ParserKey { .str = s }; unsafe { _.allocator.destroy(node); } },
                    else => { node.destroy(_.allocator); return _.parseError(token); },
                }
                _.state = COLON;
            } else if (token == RIGHT_BRACE) { try _.pop(); } else { return _.parseError(token); }
        } else if (_.state == COLON) {
            if (token == COLON) { _.state = VALUE; } else { return _.parseError(token); }
        } else if (_.state == COMMA) {
            if (token == COMMA) {
                if (_.mode == ARRAY) {
                    _.key = ParserKey { .index = switch (_.key) { .index => |idx| idx + 1, else => 1 } };
                    _.state = VALUE;
                } else if (_.mode == OBJECT) { _.state = KEY; }
            } else if ((token == RIGHT_BRACKET && _.mode == ARRAY) || (token == RIGHT_BRACE && _.mode == OBJECT)) {
                try _.pop();
            } else { return _.parseError(token); }
        } else { return _.parseError(token); }
    }

    fn isAllDigits(s: []const u8): bool {
        if (s.len == 0) return false;
        for (c of s) { if (c < '0' || c > '9') return false; }
        return true;
    }

    pub fn write(*_, buffer: []const u8): anyerror!void {
        let i: usize = 0;
        while (i < buffer.len) {
            const n = buffer[i];
            if (_.tState == START) {
                _.offset += 1;
                switch (n) {
                    '{' => try _.onToken(LEFT_BRACE, null),
                    '}' => try _.onToken(RIGHT_BRACE, null),
                    '[' => try _.onToken(LEFT_BRACKET, null),
                    ']' => try _.onToken(RIGHT_BRACKET, null),
                    ':' => try _.onToken(COLON, null),
                    ',' => try _.onToken(COMMA, null),
                    't' => _.tState = TRUE1,
                    'f' => _.tState = FALSE1,
                    'n' => _.tState = NULL1,
                    '"' => { _.string.clearRetainingCapacity(); _.has_string = true; _.stringBufferOffset = 0; _.tState = STRING1; },
                    '-' => { _.string.clearRetainingCapacity(); try _.string.append(_.allocator, '-'); _.has_string = true; _.tState = NUMBER1; },
                    '0'...'9' => { _.string.clearRetainingCapacity(); try _.string.append(_.allocator, n); _.has_string = true; _.tState = NUMBER3; },
                    ' ', '\t', '\n', '\r' => {},
                    else => return _.charError(buffer, i),
                }
            } else if (_.tState == STRING1) {
                if (_.bytes_remaining > 0) {
                    let j: usize = 0;
                    while (j < _.bytes_remaining && j < buffer.len) {
                        _.temp_buff[_.bytes_in_sequence - _.bytes_remaining + j] = buffer[j];
                        j += 1;
                    }
                    try _.appendStringBuf(&_.temp_buff, 0, _.bytes_in_sequence);
                    _.bytes_in_sequence = 0; _.bytes_remaining = 0;
                    i = i + j - 1;
                } else if (n >= 128) {
                    if (n <= 193 || n > 244) {
                        const msg = std.fmt.allocPrint(_.allocator, "Invalid UTF-8 character at position {d} in state {s}", .{ i, Parser.toknam(_.tState) }) catch return error.InvalidUtf8;
                        _.recordError(msg);
                        return error.InvalidUtf8;
                    }
                    _.bytes_in_sequence = if (n <= 223) 2 else if (n <= 239) 3 else 4;
                    if (_.bytes_in_sequence + i > buffer.len) {
                        const avail = buffer.len - i;
                        @memcpy(_.temp_buff[0..avail], buffer[i..buffer.len]);
                        _.bytes_remaining = (i + _.bytes_in_sequence) - buffer.len;
                        i = buffer.len - 1;
                    } else {
                        try _.appendStringBuf(buffer, i, i + _.bytes_in_sequence);
                        i = i + _.bytes_in_sequence - 1;
                    }
                } else if (n == '"') {
                    _.tState = START;
                    try _.string.appendSlice(_.allocator, _.stringBuffer[0.._.stringBufferOffset]);
                    _.stringBufferOffset = 0;
                    const str_owned = try unsafe { _.allocator.dupe(u8, _.string.items) };
                    _.offset += @as(i64, @intCast(str_owned.len)) + 1;
                    _.string.clearRetainingCapacity(); _.has_string = false;
                    try _.onToken(STRING, try _.createValue(JsonValue { .string_val = str_owned }));
                } else if (n == '\\') { _.tState = STRING2; } else if (n >= 0x20) {
                    try _.appendStringChar(n);
                } else { return _.charError(buffer, i); }
            } else if (_.tState == STRING2) {
                switch (n) {
                    '"' => { try _.appendStringChar('"'); _.tState = STRING1; },
                    '\\' => { try _.appendStringChar(BACK_SLASH); _.tState = STRING1; },
                    '/' => { try _.appendStringChar(FORWARD_SLASH); _.tState = STRING1; },
                    'b' => { try _.appendStringChar(BACKSPACE); _.tState = STRING1; },
                    'f' => { try _.appendStringChar(FORM_FEED); _.tState = STRING1; },
                    'n' => { try _.appendStringChar(NEWLINE); _.tState = STRING1; },
                    'r' => { try _.appendStringChar(CARRIAGE_RETURN); _.tState = STRING1; },
                    't' => { try _.appendStringChar(TAB); _.tState = STRING1; },
                    'u' => { _.unicode_len = 0; _.tState = STRING3; },
                    else => return _.charError(buffer, i),
                }
            } else if (_.tState >= STRING3 && _.tState <= STRING6) {
                if ((n >= '0' && n <= '9') || (n >= 'A' && n <= 'F') || (n >= 'a' && n <= 'f')) {
                    _.unicode[_.unicode_len] = n;
                    _.unicode_len += 1;
                    const was_last = _.tState == STRING6;
                    _.tState += 1;
                    if (was_last) {
                        const int_val = std.fmt.parseInt(u16, &_.unicode, 16) catch return error.UnexpectedChar;
                        _.unicode_len = 0;
                        if (_.highSurrogate != null && int_val >= 0xDC00 && int_val <= 0xDFFF) {
                            const combined: u21 = 0x10000 + (@as(u21, _.highSurrogate.? - 0xD800) << 10) + @as(u21, int_val - 0xDC00);
                            try _.appendCodepoint(combined);
                            _.highSurrogate = null;
                        } else if (_.highSurrogate == null && int_val >= 0xD800 && int_val <= 0xDBFF) {
                            _.highSurrogate = int_val;
                        } else {
                            if (_.highSurrogate != null) { try _.appendCodepoint(0xFFFD); _.highSurrogate = null; }
                            try _.appendCodepoint(@as(u21, int_val));
                        }
                        _.tState = STRING1;
                    }
                } else { return _.charError(buffer, i); }
            } else if (_.tState == NUMBER1 || _.tState == NUMBER3) {
                if ((n >= '0' && n <= '9') || n == '.' || n == 'e' || n == 'E' || n == '+' || n == '-') {
                    try _.string.append(_.allocator, n);
                    _.tState = NUMBER3;
                } else {
                    _.tState = START;
                    const num_slice = _.string.items;
                    const parsed = std.fmt.parseFloat(f64, num_slice) catch return _.charError(buffer, i);
                    if (std.math.isNan(parsed)) { return _.charError(buffer, i); }
                    if (isAllDigits(num_slice) && num_slice.len > 15) {
                        try _.onToken(STRING, try _.createValue(JsonValue { .string_val = try unsafe { _.allocator.dupe(u8, num_slice) } }));
                    } else {
                        try _.onToken(NUMBER, try _.createValue(JsonValue { .number_val = parsed }));
                    }
                    _.offset += @as(i64, @intCast(num_slice.len)) - 1;
                    _.string.clearRetainingCapacity(); _.has_string = false;
                    continue;
                }
            } else {
                switch (_.tState) {
                    TRUE1 => { if (n == 'r') { _.tState = TRUE2; } else return _.charError(buffer, i); },
                    TRUE2 => { if (n == 'u') { _.tState = TRUE3; } else return _.charError(buffer, i); },
                    TRUE3 => { if (n == 'e') { _.tState = START; try _.onToken(TRUE, try _.createValue(JsonValue { .bool_val = true })); _.offset += 3; } else return _.charError(buffer, i); },
                    FALSE1 => { if (n == 'a') { _.tState = FALSE2; } else return _.charError(buffer, i); },
                    FALSE2 => { if (n == 'l') { _.tState = FALSE3; } else return _.charError(buffer, i); },
                    FALSE3 => { if (n == 's') { _.tState = FALSE4; } else return _.charError(buffer, i); },
                    FALSE4 => { if (n == 'e') { _.tState = START; try _.onToken(FALSE, try _.createValue(JsonValue { .bool_val = false })); _.offset += 4; } else return _.charError(buffer, i); },
                    NULL1 => { if (n == 'u') { _.tState = NULL2; } else return _.charError(buffer, i); },
                    NULL2 => { if (n == 'l') { _.tState = NULL3; } else return _.charError(buffer, i); },
                    NULL3 => { if (n == 'l') { _.tState = START; try _.onToken(NULL, try _.createValue(JsonValue.null_val)); _.offset += 3; } else return _.charError(buffer, i); },
                    else => {},
                }
            }
            i += 1;
        }
    }
}
