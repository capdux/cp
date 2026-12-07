// Source: npm/jsonparse@1.3.1 (https://github.com/creationix/jsonparse, MIT) | Upstream LOC: 413 -> CP LOC: 799 (193.5%)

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

// Parser States
pub const VALUE: u8 = 0x71;
pub const KEY: u8 = 0x72;

// Parser Modes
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

/// Errors emitted by `Parser.write` when encountering invalid syntax or UTF-8.
pub const ParseError = error {
    UnexpectedChar,
    InvalidUtf8,
    UnexpectedToken,
    OutOfMemory,
};

/// Heap pointer to a `JsonValue` node.
pub const JsonValuePtr = *JsonValue;

/// Object entry preserving insertion order.
pub struct JsonField {
    pub key: []u8,
    pub val: JsonValuePtr,
}

/// Dynamic JSON value constructed incrementally by `Parser`.
pub const JsonValue = union(enum) {
    null_val: void,
    bool_val: bool,
    number_val: f64,
    string_val: []u8,
    array_val: std.ArrayListUnmanaged(*JsonValue),
    object_val: std.ArrayListUnmanaged(JsonField),

    /// Recursively free all memory owned by this `JsonValue` and destroy the heap node.
    pub fn destroy(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .string_val => |s| allocator.free(s),
            .array_val => |*arr| {
                for (item of arr.items) {
                    item.destroy(allocator);
                }
                arr.deinit(allocator);
            },
            .object_val => |*obj| {
                for (entry of obj.items) {
                    allocator.free(entry.key);
                    entry.val.destroy(allocator);
                }
                obj.deinit(allocator);
            },
            else => {},
        }
        allocator.destroy(_);
    }

    /// Look up a field by key on an object `JsonValue`.
    pub fn get(name: []const u8): (*JsonValue)? {
        switch (_.*) {
            .object_val => |obj| {
                for (entry of obj.items) {
                    if (std.mem.eql(u8, entry.key, name)) {
                        return entry.val;
                    }
                }
                return null;
            },
            else => return null,
        }
    }
};

/// Current container key (object property name or array index).
pub const ParserKey = union(enum) {
    none: void,
    str: []u8,
    index: usize,
};

/// Stack entry saved when descending into a nested object or array.
pub struct StackFrame {
    pub value: (*JsonValue)?,
    pub key: ParserKey,
    pub mode: u8,
}

/// Opaque user context pointer passed to `OnValueFn`.
pub const UserCtx = (*anyopaque)?;

/// Callback invoked whenever a complete JSON value is emitted (mirrors `Parser.prototype.onValue`).
pub const OnValueFn = *const fn (ctx: UserCtx, parser: *Parser, val: JsonValuePtr) void;

/// Streaming JSON parser (1:1 port of `creationix/jsonparse@1.3.1`).
pub struct Parser {
    pub allocator: std.mem.Allocator,
    pub tState: u8,
    pub value: (*JsonValue)?,
    pub string: std.ArrayListUnmanaged(u8),
    pub has_string: bool,
    pub stringBuffer: []u8,
    pub stringBufferOffset: usize,
    pub unicode: [4]u8,
    pub unicode_len: usize,
    pub highSurrogate: u16?,
    pub key: ParserKey,
    pub mode: u8,
    pub stack: std.ArrayListUnmanaged(StackFrame),
    pub state: u8,
    pub bytes_remaining: usize,
    pub bytes_in_sequence: usize,
    pub temp_buff2: [2]u8,
    pub temp_buff3: [3]u8,
    pub temp_buff4: [4]u8,
    pub offset: i64,
    pub last_error: ([]u8)?,
    pub root_values: std.ArrayListUnmanaged(*JsonValue),
    pub on_value_cb: OnValueFn?,
    pub user_ctx: (*anyopaque)?,

    /// Create and initialize a new streaming `Parser`.
    pub static fn init(allocator: std.mem.Allocator): !Parser {
        const str_buf = try allocator.alloc(u8, STRING_BUFFER_SIZE);
        return Parser {
            allocator: allocator,
            tState: START,
            value: null,
            string: .empty,
            has_string: false,
            stringBuffer: str_buf,
            stringBufferOffset: 0,
            unicode: [0, 0, 0, 0],
            unicode_len: 0,
            highSurrogate: null,
            key: .none,
            mode: NONE_MODE,
            stack: .empty,
            state: VALUE,
            bytes_remaining: 0,
            bytes_in_sequence: 0,
            temp_buff2: [0, 0],
            temp_buff3: [0, 0, 0],
            temp_buff4: [0, 0, 0, 0],
            offset: -1,
            last_error: null,
            root_values: .empty,
            on_value_cb: null,
            user_ctx: null,
        };
    }

    /// Release all internal buffers, stack frames, and owned parsed values.
    pub fn deinit(*_) {
        _.allocator.free(_.stringBuffer);
        _.string.deinit(_.allocator);
        switch (_.key) {
            .str => |s| _.allocator.free(s),
            else => {},
        }
        if (_.stack.items.len > 0) {
            let root_in_stack: (*JsonValue)? = null;
            for (*frame of _.stack.items) {
                if (root_in_stack == null && frame.value != null) {
                    root_in_stack = frame.value;
                }
                switch (frame.key) {
                    .str => |s| _.allocator.free(s),
                    else => {},
                }
            }
            if (rv := root_in_stack) {
                rv.destroy(_.allocator);
            } else if (v := _.value) {
                v.destroy(_.allocator);
            }
        } else if (v := _.value) {
            v.destroy(_.allocator);
        }
        _.stack.deinit(_.allocator);
        for (rv of _.root_values.items) {
            rv.destroy(_.allocator);
        }
        _.root_values.deinit(_.allocator);
        if (msg := _.last_error) {
            _.allocator.free(msg);
        }
    }

    /// Convert a token/state integer code to its symbolic name (mirrors `Parser.toknam`).
    pub static fn toknam(code: u8): []const u8 {
        return switch (code) {
            LEFT_BRACE => "LEFT_BRACE",
            RIGHT_BRACE => "RIGHT_BRACE",
            LEFT_BRACKET => "LEFT_BRACKET",
            RIGHT_BRACKET => "RIGHT_BRACKET",
            COLON => "COLON",
            COMMA => "COMMA",
            TRUE => "TRUE",
            FALSE => "FALSE",
            NULL => "NULL",
            STRING => "STRING",
            NUMBER => "NUMBER",
            START => "START",
            STOP => "STOP",
            TRUE1 => "TRUE1",
            TRUE2 => "TRUE2",
            TRUE3 => "TRUE3",
            FALSE1 => "FALSE1",
            FALSE2 => "FALSE2",
            FALSE3 => "FALSE3",
            FALSE4 => "FALSE4",
            NULL1 => "NULL1",
            NULL2 => "NULL2",
            NULL3 => "NULL3",
            NUMBER1 => "NUMBER1",
            NUMBER3 => "NUMBER3",
            STRING1 => "STRING1",
            STRING2 => "STRING2",
            STRING3 => "STRING3",
            STRING4 => "STRING4",
            STRING5 => "STRING5",
            STRING6 => "STRING6",
            VALUE => "VALUE",
            KEY => "KEY",
            OBJECT => "OBJECT",
            ARRAY => "ARRAY",
            else => "UNKNOWN",
        };
    }

    fn recordError(*_, msg: []u8) {
        if (old := _.last_error) {
            _.allocator.free(old);
        }
        _.last_error = msg;
    }

    /// Report an unexpected character error and transition tokenizer to `STOP`.
    pub fn charError(*_, buffer: []const u8, idx: usize): ParseError {
        _.tState = STOP;
        const ch = buffer[idx];
        const msg = std.fmt.allocPrint(
            _.allocator,
            "Unexpected byte 0x{x} at position {d} in state {s}",
            .{ ch, idx, Parser.toknam(_.tState) },
        ) catch return error.UnexpectedChar;
        _.recordError(msg);
        return error.UnexpectedChar;
    }

    /// Report an unexpected token error and transition tokenizer to `STOP`.
    pub fn parseError(*_, token: u8): ParseError {
        _.tState = STOP;
        const msg = std.fmt.allocPrint(
            _.allocator,
            "Unexpected {s} in state {s}",
            .{ Parser.toknam(token), Parser.toknam(_.state) },
        ) catch return error.UnexpectedToken;
        _.recordError(msg);
        return error.UnexpectedToken;
    }

    /// Append a single byte into the internal string accumulation buffer.
    pub fn appendStringChar(*_, ch: u8): !void {
        if (_.stringBufferOffset >= STRING_BUFFER_SIZE) {
            try _.string.appendSlice(_.allocator, _.stringBuffer[0.._.stringBufferOffset]);
            _.stringBufferOffset = 0;
        }
        _.stringBuffer[_.stringBufferOffset] = ch;
        _.stringBufferOffset += 1;
    }

    /// Append a slice `buf[start..end]` into the internal string accumulation buffer.
    pub fn appendStringBuf(*_, buf: []const u8, start: usize, end: usize): !void {
        if (end <= start || start >= buf.len) {
            return;
        }
        const clamped_end = if (end > buf.len) buf.len else end;
        const size = clamped_end - start;
        if (_.stringBufferOffset + size > STRING_BUFFER_SIZE) {
            try _.string.appendSlice(_.allocator, _.stringBuffer[0.._.stringBufferOffset]);
            _.stringBufferOffset = 0;
        }
        if (size > STRING_BUFFER_SIZE) {
            try _.string.appendSlice(_.allocator, buf[start..clamped_end]);
        } else {
            @memcpy(
                _.stringBuffer[_.stringBufferOffset .. _.stringBufferOffset + size],
                buf[start..clamped_end],
            );
            _.stringBufferOffset += size;
        }
    }

    fn appendCodepoint(*_, cp: u21): !void {
        let utf8_buf: [4]u8 = [0, 0, 0, 0];
        const len = std.unicode.utf8Encode(cp, &utf8_buf) catch return error.InvalidUtf8;
        try _.appendStringBuf(&utf8_buf, 0, len);
    }

    fn createValue(*_, init_val: JsonValue): !JsonValuePtr {
        let ptr = try _.allocator.create(JsonValue);
        ptr.* = init_val;
        return ptr;
    }

    fn attachToContainer(*_, child: JsonValuePtr): !void {
        const container = _.value orelse return;
        switch (container.*) {
            .array_val => |*arr| {
                try arr.append(_.allocator, child);
            },
            .object_val => |*obj| {
                const key_slice = switch (_.key) {
                    .str => |s| s,
                    else => try _.allocator.dupe(u8, ""),
                };
                _.key = .none;
                try obj.append(_.allocator, JsonField { key: key_slice, val: child });
            },
            else => {},
        }
    }

    /// Push the current container state onto `_.stack`.
    pub fn push(*_): !void {
        try _.stack.append(_.allocator, StackFrame {
            value: _.value,
            key: _.key,
            mode: _.mode,
        });
        _.key = .none;
    }

    /// Pop the enclosing container state from `_.stack` and emit the completed value.
    pub fn pop(*_): !void {
        let completed = _.value orelse return;
        const parent = _.stack.pop() orelse return;
        _.value = parent.value;
        _.key = parent.key;
        _.mode = parent.mode;
        try _.emit(completed);
        if (_.mode == NONE_MODE) {
            _.state = VALUE;
        }
    }

    /// Emit a completed `JsonValue`, invoking `on_value_cb` if registered and recording
    /// root-level values in `_.root_values`.
    pub fn emit(*_, val: JsonValuePtr): !void {
        if (_.mode != NONE_MODE) {
            _.state = COMMA;
        } else {
            try _.root_values.append(_.allocator, val);
        }
        if (cb := _.on_value_cb) {
            cb(_.user_ctx, _, val);
        }
    }

    /// Process a single parsed token and advance the parser state machine.
    pub fn onToken(*_, token: u8, val: JsonValuePtr?): ParseError!void {
        if (_.state == VALUE) {
            if (token == STRING || token == NUMBER || token == TRUE || token == FALSE || token == NULL) {
                let node = val orelse return error.UnexpectedToken;
                if (_.value != null) {
                    try _.attachToContainer(node);
                }
                try _.emit(node);
            } else if (token == LEFT_BRACE) {
                let obj = try _.createValue(JsonValue { .object_val = .empty });
                if (_.value != null) {
                    try _.attachToContainer(obj);
                }
                try _.push();
                _.value = obj;
                _.key = .none;
                _.state = KEY;
                _.mode = OBJECT;
            } else if (token == LEFT_BRACKET) {
                let arr = try _.createValue(JsonValue { .array_val = .empty });
                if (_.value != null) {
                    try _.attachToContainer(arr);
                }
                try _.push();
                _.value = arr;
                _.key = ParserKey { .index = 0 };
                _.mode = ARRAY;
                _.state = VALUE;
            } else if (token == RIGHT_BRACE) {
                if (_.mode == OBJECT) {
                    try _.pop();
                } else {
                    return _.parseError(token);
                }
            } else if (token == RIGHT_BRACKET) {
                if (_.mode == ARRAY) {
                    try _.pop();
                } else {
                    return _.parseError(token);
                }
            } else {
                return _.parseError(token);
            }
        } else if (_.state == KEY) {
            if (token == STRING) {
                let node = val orelse return error.UnexpectedToken;
                switch (node.*) {
                    .string_val => |s| {
                        _.key = ParserKey { .str = s };
                        _.allocator.destroy(node);
                    },
                    else => {
                        node.destroy(_.allocator);
                        return _.parseError(token);
                    },
                }
                _.state = COLON;
            } else if (token == RIGHT_BRACE) {
                try _.pop();
            } else {
                return _.parseError(token);
            }
        } else if (_.state == COLON) {
            if (token == COLON) {
                _.state = VALUE;
            } else {
                return _.parseError(token);
            }
        } else if (_.state == COMMA) {
            if (token == COMMA) {
                if (_.mode == ARRAY) {
                    switch (_.key) {
                        .index => |idx| {
                            _.key = ParserKey { .index = idx + 1 };
                        },
                        else => {
                            _.key = ParserKey { .index = 1 };
                        },
                    }
                    _.state = VALUE;
                } else if (_.mode == OBJECT) {
                    _.state = KEY;
                }
            } else if ((token == RIGHT_BRACKET && _.mode == ARRAY) ||
                (token == RIGHT_BRACE && _.mode == OBJECT))
            {
                try _.pop();
            } else {
                return _.parseError(token);
            }
        } else {
            return _.parseError(token);
        }
    }

    fn isAllDigits(s: []const u8): bool {
        if (s.len == 0) return false;
        for (c of s) {
            if (c < '0' || c > '9') return false;
        }
        return true;
    }

    /// Feed a chunk of UTF-8 JSON bytes into the streaming parser.
    pub fn write(*_, buffer: []const u8): ParseError!void {
        let i: usize = 0;
        while (i < buffer.len) {
            if (_.tState == START) {
                const n = buffer[i];
                _.offset += 1;
                if (n == 0x7b) {
                    try _.onToken(LEFT_BRACE, null);
                } else if (n == 0x7d) {
                    try _.onToken(RIGHT_BRACE, null);
                } else if (n == 0x5b) {
                    try _.onToken(LEFT_BRACKET, null);
                } else if (n == 0x5d) {
                    try _.onToken(RIGHT_BRACKET, null);
                } else if (n == 0x3a) {
                    try _.onToken(COLON, null);
                } else if (n == 0x2c) {
                    try _.onToken(COMMA, null);
                } else if (n == 0x74) {
                    _.tState = TRUE1;
                } else if (n == 0x66) {
                    _.tState = FALSE1;
                } else if (n == 0x6e) {
                    _.tState = NULL1;
                } else if (n == 0x22) {
                    _.string.clearRetainingCapacity();
                    _.has_string = true;
                    _.stringBufferOffset = 0;
                    _.tState = STRING1;
                } else if (n == 0x2d) {
                    _.string.clearRetainingCapacity();
                    try _.string.append(_.allocator, '-');
                    _.has_string = true;
                    _.tState = NUMBER1;
                } else if (n >= 0x30 && n < 0x40) {
                    _.string.clearRetainingCapacity();
                    try _.string.append(_.allocator, n);
                    _.has_string = true;
                    _.tState = NUMBER3;
                } else if (n == 0x20 || n == 0x09 || n == 0x0a || n == 0x0d) {
                    // whitespace
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == STRING1) {
                const n = buffer[i];
                if (_.bytes_remaining > 0) {
                    let j: usize = 0;
                    while (j < _.bytes_remaining && j < buffer.len) {
                        const dest_idx = _.bytes_in_sequence - _.bytes_remaining + j;
                        if (_.bytes_in_sequence == 2) {
                            _.temp_buff2[dest_idx] = buffer[j];
                        } else if (_.bytes_in_sequence == 3) {
                            _.temp_buff3[dest_idx] = buffer[j];
                        } else if (_.bytes_in_sequence == 4) {
                            _.temp_buff4[dest_idx] = buffer[j];
                        }
                        j += 1;
                    }
                    if (_.bytes_in_sequence == 2) {
                        try _.appendStringBuf(&_.temp_buff2, 0, 2);
                    } else if (_.bytes_in_sequence == 3) {
                        try _.appendStringBuf(&_.temp_buff3, 0, 3);
                    } else if (_.bytes_in_sequence == 4) {
                        try _.appendStringBuf(&_.temp_buff4, 0, 4);
                    }
                    _.bytes_in_sequence = 0;
                    _.bytes_remaining = 0;
                    i = i + j - 1;
                } else if (_.bytes_remaining == 0 && n >= 128) {
                    if (n <= 193 || n > 244) {
                        const msg = std.fmt.allocPrint(
                            _.allocator,
                            "Invalid UTF-8 character at position {d} in state {s}",
                            .{ i, Parser.toknam(_.tState) },
                        ) catch return error.InvalidUtf8;
                        _.recordError(msg);
                        return error.InvalidUtf8;
                    }
                    if (n >= 194 && n <= 223) _.bytes_in_sequence = 2;
                    if (n >= 224 && n <= 239) _.bytes_in_sequence = 3;
                    if (n >= 240 && n <= 244) _.bytes_in_sequence = 4;

                    if (_.bytes_in_sequence + i > buffer.len) {
                        const avail = buffer.len - i;
                        let k: usize = 0;
                        while (k < avail) {
                            if (_.bytes_in_sequence == 2) {
                                _.temp_buff2[k] = buffer[i + k];
                            } else if (_.bytes_in_sequence == 3) {
                                _.temp_buff3[k] = buffer[i + k];
                            } else if (_.bytes_in_sequence == 4) {
                                _.temp_buff4[k] = buffer[i + k];
                            }
                            k += 1;
                        }
                        _.bytes_remaining = (i + _.bytes_in_sequence) - buffer.len;
                        i = buffer.len - 1;
                    } else {
                        try _.appendStringBuf(buffer, i, i + _.bytes_in_sequence);
                        i = i + _.bytes_in_sequence - 1;
                    }
                } else if (n == 0x22) {
                    _.tState = START;
                    try _.string.appendSlice(_.allocator, _.stringBuffer[0.._.stringBufferOffset]);
                    _.stringBufferOffset = 0;
                    const str_owned = try _.allocator.dupe(u8, _.string.items);
                    _.offset += @as(i64, @intCast(str_owned.len)) + 1;
                    _.string.clearRetainingCapacity();
                    _.has_string = false;
                    const node = try _.createValue(JsonValue { .string_val = str_owned });
                    try _.onToken(STRING, node);
                } else if (n == 0x5c) {
                    _.tState = STRING2;
                } else if (n >= 0x20) {
                    try _.appendStringChar(n);
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == STRING2) {
                const n = buffer[i];
                if (n == 0x22) {
                    try _.appendStringChar(n);
                    _.tState = STRING1;
                } else if (n == 0x5c) {
                    try _.appendStringChar(BACK_SLASH);
                    _.tState = STRING1;
                } else if (n == 0x2f) {
                    try _.appendStringChar(FORWARD_SLASH);
                    _.tState = STRING1;
                } else if (n == 0x62) {
                    try _.appendStringChar(BACKSPACE);
                    _.tState = STRING1;
                } else if (n == 0x66) {
                    try _.appendStringChar(FORM_FEED);
                    _.tState = STRING1;
                } else if (n == 0x6e) {
                    try _.appendStringChar(NEWLINE);
                    _.tState = STRING1;
                } else if (n == 0x72) {
                    try _.appendStringChar(CARRIAGE_RETURN);
                    _.tState = STRING1;
                } else if (n == 0x74) {
                    try _.appendStringChar(TAB);
                    _.tState = STRING1;
                } else if (n == 0x75) {
                    _.unicode_len = 0;
                    _.tState = STRING3;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == STRING3 || _.tState == STRING4 || _.tState == STRING5 || _.tState == STRING6) {
                const n = buffer[i];
                if ((n >= 0x30 && n < 0x40) || (n > 0x40 && n <= 0x46) || (n > 0x60 && n <= 0x66)) {
                    _.unicode[_.unicode_len] = n;
                    _.unicode_len += 1;
                    const was_last = _.tState == STRING6;
                    _.tState += 1;
                    if (was_last) {
                        const int_val = std.fmt.parseInt(u16, &_.unicode, 16) catch return error.UnexpectedChar;
                        _.unicode_len = 0;
                        if (_.highSurrogate != null && int_val >= 0xDC00 && int_val <= 0xDFFF) {
                            const hi: u21 = @as(u21, _.highSurrogate.? - 0xD800);
                            const lo: u21 = @as(u21, int_val - 0xDC00);
                            const combined: u21 = 0x10000 + (hi << 10) + lo;
                            try _.appendCodepoint(combined);
                            _.highSurrogate = null;
                        } else if (_.highSurrogate == null && int_val >= 0xD800 && int_val <= 0xDBFF) {
                            _.highSurrogate = int_val;
                        } else {
                            if (_.highSurrogate != null) {
                                try _.appendCodepoint(0xFFFD);
                                _.highSurrogate = null;
                            }
                            try _.appendCodepoint(@as(u21, int_val));
                        }
                        _.tState = STRING1;
                    }
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == NUMBER1 || _.tState == NUMBER3) {
                const n = buffer[i];
                const is_num_char = (n >= 0x30 && n <= 0x39) ||
                    n == 0x2e || n == 0x65 || n == 0x45 || n == 0x2b || n == 0x2d;
                if (is_num_char) {
                    try _.string.append(_.allocator, n);
                    _.tState = NUMBER3;
                } else {
                    _.tState = START;
                    const num_slice = _.string.items;
                    const parsed = std.fmt.parseFloat(f64, num_slice) catch {
                        return _.charError(buffer, i);
                    };
                    if (std.math.isNan(parsed)) {
                        return _.charError(buffer, i);
                    }
                    // Long string of digits that exceeds JS safe integer precision -> emit as STRING
                    if (isAllDigits(num_slice) && num_slice.len > 15) {
                        const id_str = try _.allocator.dupe(u8, num_slice);
                        const node = try _.createValue(JsonValue { .string_val = id_str });
                        try _.onToken(STRING, node);
                    } else {
                        const node = try _.createValue(JsonValue { .number_val = parsed });
                        try _.onToken(NUMBER, node);
                    }
                    _.offset += @as(i64, @intCast(num_slice.len)) - 1;
                    _.string.clearRetainingCapacity();
                    _.has_string = false;
                    continue;
                }
            } else if (_.tState == TRUE1) {
                if (buffer[i] == 0x72) {
                    _.tState = TRUE2;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == TRUE2) {
                if (buffer[i] == 0x75) {
                    _.tState = TRUE3;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == TRUE3) {
                if (buffer[i] == 0x65) {
                    _.tState = START;
                    const node = try _.createValue(JsonValue { .bool_val = true });
                    try _.onToken(TRUE, node);
                    _.offset += 3;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == FALSE1) {
                if (buffer[i] == 0x61) {
                    _.tState = FALSE2;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == FALSE2) {
                if (buffer[i] == 0x6c) {
                    _.tState = FALSE3;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == FALSE3) {
                if (buffer[i] == 0x73) {
                    _.tState = FALSE4;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == FALSE4) {
                if (buffer[i] == 0x65) {
                    _.tState = START;
                    const node = try _.createValue(JsonValue { .bool_val = false });
                    try _.onToken(FALSE, node);
                    _.offset += 4;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == NULL1) {
                if (buffer[i] == 0x75) {
                    _.tState = NULL2;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == NULL2) {
                if (buffer[i] == 0x6c) {
                    _.tState = NULL3;
                } else {
                    return _.charError(buffer, i);
                }
            } else if (_.tState == NULL3) {
                if (buffer[i] == 0x6c) {
                    _.tState = START;
                    const node = try _.createValue(JsonValue { .null_val = {} });
                    try _.onToken(NULL, node);
                    _.offset += 3;
                } else {
                    return _.charError(buffer, i);
                }
            }
            i += 1;
        }
    }
}
