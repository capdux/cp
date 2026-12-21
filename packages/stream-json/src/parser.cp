import { isSpace, isDigit, hexVal } from "cap:ascii";
import { TokenName, Token, DEFAULT_MAX_DEPTH, DEFAULT_MAX_PACKED_LENGTH } from "./tokens.cp";
const std = @import("std");

pub struct ParserOptions {
    pub json_streaming: bool = false,
    pub pack_keys: bool = true,
    pub pack_strings: bool = true,
    pub pack_numbers: bool = true,
    pub stream_keys: bool = true,
    pub stream_strings: bool = true,
    pub stream_numbers: bool = true,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
    pub max_packed_length: usize = DEFAULT_MAX_PACKED_LENGTH,
}

enum ContainerKind {
    object,
    array,
}

enum ExpectState {
    value,
    key1,
    key,
    colon,
    object_stop,
    array_stop,
    done,
    in_string,
    in_string_escape,
    in_string_unicode,
    in_number_start,
    in_number_int,
    in_number_frac_start,
    in_number_frac,
    in_number_exp_sign,
    in_number_exp_start,
    in_number_exp,
    in_literal,
}

pub struct Parser {
    pub options: ParserOptions,
    pub stack: std.ArrayList(ContainerKind),
    pub state: ExpectState = ExpectState.value,
    pub is_key_string: bool = false,
    pub str_buf: std.ArrayList(u8),
    pub num_buf: std.ArrayList(u8),
    pub lit_target: []const u8 = "",
    pub lit_pos: usize = 0,
    pub lit_token: TokenName = TokenName.nullValue,
    pub uni_buf: [4]u8 = .{ 0, 0, 0, 0 },
    pub uni_len: usize = 0,
    pub high_surrogate: u16 = 0,
    pub line: usize = 1,
    pub offset: usize = 0,
    pub finished: bool = false,

    pub static fn init(opts: ParserOptions): Parser {
        return Parser{
            .options = opts,
            .stack = .empty,
            .str_buf = .empty,
            .num_buf = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stack.deinit(alloc);
        _.str_buf.deinit(alloc);
        _.num_buf.deinit(alloc);
    }

    fn currentStopState(): ExpectState {
        if (_.stack.items.len == 0) {
            return if (_.options.json_streaming) ExpectState.value else ExpectState.done;
        }
        const top = _.stack.items[_.stack.items.len - 1];
        return if (top == ContainerKind.object) ExpectState.object_stop else ExpectState.array_stop;
    }

    fn emit(*_, alloc: std.mem.Allocator, out: *std.ArrayList(Token), name: TokenName, val: []const u8): !void {
        try out.append(alloc, Token{
            .name = name,
            .value = val,
            .line = _.line,
            .offset = _.offset,
        });
    }

    fn finishNumber(*_, alloc: std.mem.Allocator, out: *std.ArrayList(Token)): !void {
        const val_copy = try unsafe { alloc.dupe(u8, _.num_buf.items) };
        if (_.options.stream_numbers) {
            try _.emit(alloc, out, TokenName.numberChunk, val_copy);
            try _.emit(alloc, out, TokenName.endNumber, "");
        }
        if (_.options.pack_numbers) {
            try _.emit(alloc, out, TokenName.numberValue, val_copy);
        }
        _.num_buf.clearRetainingCapacity();
        _.state = _.currentStopState();
    }

    fn appendCodepoint(*_, alloc: std.mem.Allocator, cp: u21): !void {
        let buf: [4]u8 = .{ @as(u8, 0), @as(u8, 0), @as(u8, 0), @as(u8, 0) };
        const n = std.unicode.utf8Encode(cp, &buf) catch return error.InvalidUnicodeEscape;
        if (_.str_buf.items.len + n > _.options.max_packed_length) return error.MaxPackedLengthExceeded;
        try _.str_buf.appendSlice(alloc, buf[0..n]);
    }

    pub fn write(*_, alloc: std.mem.Allocator, chunk: []const u8, out: *std.ArrayList(Token)): !void {
        let i: usize = 0;
        while (i < chunk.len) {
            const c = chunk[i];
            if (c == '\n') _.line += 1;

            switch (_.state) {
                .in_string => {
                    if (c == '"') {
                        const val_copy = try unsafe { alloc.dupe(u8, _.str_buf.items) };
                        if (_.is_key_string) {
                            if (_.options.stream_keys) {
                                if (val_copy.len > 0) try _.emit(alloc, out, TokenName.stringChunk, val_copy);
                                try _.emit(alloc, out, TokenName.endKey, "");
                            }
                            if (_.options.pack_keys) {
                                try _.emit(alloc, out, TokenName.keyValue, val_copy);
                            }
                            _.state = ExpectState.colon;
                        } else {
                            if (_.options.stream_strings) {
                                if (val_copy.len > 0) try _.emit(alloc, out, TokenName.stringChunk, val_copy);
                                try _.emit(alloc, out, TokenName.endString, "");
                            }
                            if (_.options.pack_strings) {
                                try _.emit(alloc, out, TokenName.stringValue, val_copy);
                            }
                            _.state = _.currentStopState();
                        }
                        _.str_buf.clearRetainingCapacity();
                        _.high_surrogate = 0;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (c == '\\') {
                        _.state = ExpectState.in_string_escape;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (c < 0x20) return error.UnescapedControlChar;
                    if (_.str_buf.items.len + 1 > _.options.max_packed_length) return error.MaxPackedLengthExceeded;
                    try _.str_buf.append(alloc, c);
                    i += 1;
                    _.offset += 1;
                    continue;
                },
                .in_string_escape => {
                    switch (c) {
                        '"', '\\', '/' => try _.str_buf.append(alloc, c),
                        'b' => try _.str_buf.append(alloc, 0x08),
                        'f' => try _.str_buf.append(alloc, 0x0c),
                        'n' => try _.str_buf.append(alloc, '\n'),
                        'r' => try _.str_buf.append(alloc, '\r'),
                        't' => try _.str_buf.append(alloc, '\t'),
                        'u' => {
                            _.uni_len = 0;
                            _.state = ExpectState.in_string_unicode;
                            i += 1;
                            _.offset += 1;
                            continue;
                        },
                        else => return error.InvalidEscapeSequence,
                    }
                    _.state = ExpectState.in_string;
                    i += 1;
                    _.offset += 1;
                    continue;
                },
                .in_string_unicode => {
                    if (hexVal(c) == null) return error.InvalidUnicodeEscape;
                    _.uni_buf[_.uni_len] = c;
                    _.uni_len += 1;
                    i += 1;
                    _.offset += 1;
                    if (_.uni_len == 4) {
                        const h0 = hexVal(_.uni_buf[0]).?;
                        const h1 = hexVal(_.uni_buf[1]).?;
                        const h2 = hexVal(_.uni_buf[2]).?;
                        const h3 = hexVal(_.uni_buf[3]).?;
                        const unit: u16 = (@as(u16, h0) << 12) | (@as(u16, h1) << 8) | (@as(u16, h2) << 4) | @as(u16, h3);
                        if (unit >= 0xD800 and unit <= 0xDBFF) {
                            _.high_surrogate = unit;
                        } else if (unit >= 0xDC00 and unit <= 0xDFFF and _.high_surrogate != 0) {
                            const hi: u21 = @as(u21, _.high_surrogate - 0xD800) << 10;
                            const lo: u21 = @as(u21, unit - 0xDC00);
                            try _.appendCodepoint(alloc, 0x10000 + hi + lo);
                            _.high_surrogate = 0;
                        } else {
                            _.high_surrogate = 0;
                            try _.appendCodepoint(alloc, @as(u21, unit));
                        }
                        _.state = ExpectState.in_string;
                    }
                    continue;
                },
                .in_number_start => {
                    if (!isDigit(c)) return error.InvalidNumber;
                    try _.num_buf.append(alloc, c);
                    _.state = if (c == '0') ExpectState.in_number_frac_start else ExpectState.in_number_int;
                    i += 1;
                    _.offset += 1;
                    continue;
                },
                .in_number_int => {
                    if (isDigit(c)) {
                        try _.num_buf.append(alloc, c);
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (c == '.') {
                        try _.num_buf.append(alloc, c);
                        _.state = ExpectState.in_number_frac_start;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (c == 'e' or c == 'E') {
                        try _.num_buf.append(alloc, c);
                        _.state = ExpectState.in_number_exp_sign;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    try _.finishNumber(alloc, out);
                    continue;
                },
                .in_number_frac_start => {
                    const last = _.num_buf.items[_.num_buf.items.len - 1];
                    if (last == '.') {
                        if (!isDigit(c)) return error.InvalidNumber;
                        try _.num_buf.append(alloc, c);
                        _.state = ExpectState.in_number_frac;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (c == '.') {
                        try _.num_buf.append(alloc, c);
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (c == 'e' or c == 'E') {
                        try _.num_buf.append(alloc, c);
                        _.state = ExpectState.in_number_exp_sign;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (isDigit(c)) return error.LeadingZeroInNumber;
                    try _.finishNumber(alloc, out);
                    continue;
                },
                .in_number_frac => {
                    if (isDigit(c)) {
                        try _.num_buf.append(alloc, c);
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (c == 'e' or c == 'E') {
                        try _.num_buf.append(alloc, c);
                        _.state = ExpectState.in_number_exp_sign;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    try _.finishNumber(alloc, out);
                    continue;
                },
                .in_number_exp_sign => {
                    if (c == '+' or c == '-') {
                        try _.num_buf.append(alloc, c);
                        _.state = ExpectState.in_number_exp_start;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    if (isDigit(c)) {
                        try _.num_buf.append(alloc, c);
                        _.state = ExpectState.in_number_exp;
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    return error.InvalidNumberExponent;
                },
                .in_number_exp_start => {
                    if (!isDigit(c)) return error.InvalidNumberExponent;
                    try _.num_buf.append(alloc, c);
                    _.state = ExpectState.in_number_exp;
                    i += 1;
                    _.offset += 1;
                    continue;
                },
                .in_number_exp => {
                    if (isDigit(c)) {
                        try _.num_buf.append(alloc, c);
                        i += 1;
                        _.offset += 1;
                        continue;
                    }
                    try _.finishNumber(alloc, out);
                    continue;
                },
                .in_literal => {
                    if (c != _.lit_target[_.lit_pos]) return error.UnexpectedToken;
                    _.lit_pos += 1;
                    i += 1;
                    _.offset += 1;
                    if (_.lit_pos == _.lit_target.len) {
                        const val_str = switch (_.lit_token) {
                            .trueValue => "true",
                            .falseValue => "false",
                            else => "null",
                        };
                        try _.emit(alloc, out, _.lit_token, val_str);
                        _.state = _.currentStopState();
                    }
                    continue;
                },
                else => {},
            }

            if (isSpace(c)) {
                i += 1;
                _.offset += 1;
                continue;
            }

            switch (_.state) {
                .value => {
                    if (c == '{') {
                        if (_.stack.items.len >= _.options.max_depth) return error.MaxDepthExceeded;
                        try _.stack.append(alloc, ContainerKind.object);
                        try _.emit(alloc, out, TokenName.startObject, "");
                        _.state = ExpectState.key1;
                    } else if (c == '[') {
                        if (_.stack.items.len >= _.options.max_depth) return error.MaxDepthExceeded;
                        try _.stack.append(alloc, ContainerKind.array);
                        try _.emit(alloc, out, TokenName.startArray, "");
                        _.state = ExpectState.value;
                    } else if (c == ']') {
                        if (_.stack.items.len == 0 or _.stack.items[_.stack.items.len - 1] != ContainerKind.array) {
                            return error.UnexpectedToken;
                        }
                        * = _.stack.pop();
                        try _.emit(alloc, out, TokenName.endArray, "");
                        _.state = _.currentStopState();
                    } else if (c == '"') {
                        _.is_key_string = false;
                        _.str_buf.clearRetainingCapacity();
                        if (_.options.stream_strings) try _.emit(alloc, out, TokenName.startString, "");
                        _.state = ExpectState.in_string;
                    } else if (c == '-') {
                        _.num_buf.clearRetainingCapacity();
                        if (_.options.stream_numbers) try _.emit(alloc, out, TokenName.startNumber, "");
                        try _.num_buf.append(alloc, '-');
                        _.state = ExpectState.in_number_start;
                    } else if (isDigit(c)) {
                        _.num_buf.clearRetainingCapacity();
                        if (_.options.stream_numbers) try _.emit(alloc, out, TokenName.startNumber, "");
                        try _.num_buf.append(alloc, c);
                        _.state = if (c == '0') ExpectState.in_number_frac_start else ExpectState.in_number_int;
                    } else if (c == 't') {
                        _.lit_target = "true";
                        _.lit_pos = 1;
                        _.lit_token = TokenName.trueValue;
                        _.state = ExpectState.in_literal;
                    } else if (c == 'f') {
                        _.lit_target = "false";
                        _.lit_pos = 1;
                        _.lit_token = TokenName.falseValue;
                        _.state = ExpectState.in_literal;
                    } else if (c == 'n') {
                        _.lit_target = "null";
                        _.lit_pos = 1;
                        _.lit_token = TokenName.nullValue;
                        _.state = ExpectState.in_literal;
                    } else {
                        return error.UnexpectedToken;
                    }
                    i += 1;
                    _.offset += 1;
                },
                .key1 => {
                    if (c == '}') {
                        * = _.stack.pop();
                        try _.emit(alloc, out, TokenName.endObject, "");
                        _.state = _.currentStopState();
                    } else if (c == '"') {
                        _.is_key_string = true;
                        _.str_buf.clearRetainingCapacity();
                        if (_.options.stream_keys) try _.emit(alloc, out, TokenName.startKey, "");
                        _.state = ExpectState.in_string;
                    } else {
                        return error.ExpectedObjectKey;
                    }
                    i += 1;
                    _.offset += 1;
                },
                .key => {
                    if (c == '"') {
                        _.is_key_string = true;
                        _.str_buf.clearRetainingCapacity();
                        if (_.options.stream_keys) try _.emit(alloc, out, TokenName.startKey, "");
                        _.state = ExpectState.in_string;
                    } else {
                        return error.ExpectedObjectKey;
                    }
                    i += 1;
                    _.offset += 1;
                },
                .colon => {
                    if (c != ':') return error.ExpectedColon;
                    _.state = ExpectState.value;
                    i += 1;
                    _.offset += 1;
                },
                .object_stop => {
                    if (c == ',') {
                        _.state = ExpectState.key;
                    } else if (c == '}') {
                        * = _.stack.pop();
                        try _.emit(alloc, out, TokenName.endObject, "");
                        _.state = _.currentStopState();
                    } else {
                        return error.UnexpectedToken;
                    }
                    i += 1;
                    _.offset += 1;
                },
                .array_stop => {
                    if (c == ',') {
                        _.state = ExpectState.value;
                    } else if (c == ']') {
                        * = _.stack.pop();
                        try _.emit(alloc, out, TokenName.endArray, "");
                        _.state = _.currentStopState();
                    } else {
                        return error.UnexpectedToken;
                    }
                    i += 1;
                    _.offset += 1;
                },
                .done => return error.TrailingCharacters,
                else => return error.UnexpectedToken,
            }
        }
    }

    pub fn end(*_, alloc: std.mem.Allocator, out: *std.ArrayList(Token)): !void {
        if (_.state == ExpectState.in_number_int or
            _.state == ExpectState.in_number_frac or
            _.state == ExpectState.in_number_exp or
            (_.state == ExpectState.in_number_frac_start and _.num_buf.items.len > 0 and _.num_buf.items[_.num_buf.items.len - 1] != '.'))
        {
            try _.finishNumber(alloc, out);
        }
        if (_.stack.items.len != 0) return error.UnexpectedEndOfInput;
        if (_.state != ExpectState.done and !( _.options.json_streaming and _.state == ExpectState.value )) {
            return error.UnexpectedEndOfInput;
        }
        _.finished = true;
    }
}
