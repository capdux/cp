// Incremental Streaming JSON SAX Scanner, JSONPath Field Extractor, Partial JSON
// Auto-Closer & NDJSON/JSONL Streaming Parser for ai@7.1.1 structured streaming.
// Supports arbitrary byte-chunk boundaries across escapes, UTF-16 surrogate pairs,
// numbers, literals, and deeply nested containers.

import { strEq } from "cap:ascii";
import { escapeJsonString, appendEscapedJsonString, trimWhitespace, startsWith } from "./util.cp";
const std = @import("std");

// ============================================================================
// Core Token, Position, Container & Error Definitions
// ============================================================================

pub enum JsonStreamTokenKind {
    ObjectStart,
    ObjectEnd,
    ArrayStart,
    ArrayEnd,
    Key,
    String,
    Number,
    Bool,
    Null,
    PartialString,
    Error,
    Eof,
}

pub fn tokenKindName(kind: JsonStreamTokenKind): string {
    return switch (kind) {
        .ObjectStart => "object_start",
        .ObjectEnd => "object_end",
        .ArrayStart => "array_start",
        .ArrayEnd => "array_end",
        .Key => "key",
        .String => "string",
        .Number => "number",
        .Bool => "bool",
        .Null => "null",
        .PartialString => "partial_string",
        .Error => "error",
        .Eof => "eof",
    };
}

pub enum JsonStreamErrorKind {
    None,
    UnexpectedByte,
    InvalidEscape,
    InvalidUnicode,
    InvalidSurrogate,
    InvalidNumber,
    InvalidLiteral,
    MaxDepthExceeded,
    BufferOverflow,
    UnexpectedEof,
    TrailingComma,
    MissingColon,
    MissingComma,
    UnterminatedString,
    UnterminatedComment,
}

pub fn errorKindMessage(err: JsonStreamErrorKind): string {
    return switch (err) {
        .None => "no error",
        .UnexpectedByte => "unexpected byte in JSON stream",
        .InvalidEscape => "invalid escape sequence in JSON string",
        .InvalidUnicode => "invalid unicode hex escape sequence",
        .InvalidSurrogate => "unpaired or invalid UTF-16 surrogate escape",
        .InvalidNumber => "malformed JSON number literal",
        .InvalidLiteral => "malformed JSON literal (expected true, false, or null)",
        .MaxDepthExceeded => "maximum JSON container nesting depth exceeded",
        .BufferOverflow => "token buffer limit exceeded",
        .UnexpectedEof => "unexpected end of JSON stream",
        .TrailingComma => "trailing comma not allowed in strict JSON",
        .MissingColon => "expected ':' after object key",
        .MissingComma => "expected ',' or closing delimiter",
        .UnterminatedString => "unterminated JSON string literal",
        .UnterminatedComment => "unterminated block comment",
    };
}

pub struct JsonStreamPosition {
    byte_offset: u64 = 0,
    line: u64 = 1,
    column: u64 = 1,
}

pub struct JsonStreamToken {
    kind: JsonStreamTokenKind,
    raw: string = "",
    text: string = "",
    number_val: f64 = 0.0,
    bool_val: bool = false,
    depth: usize = 0,
    path: string = "$",
    pos: JsonStreamPosition = JsonStreamPosition{},
    error_kind: JsonStreamErrorKind = .None,

    pub fn isScalar(): bool {
        return switch (_.kind) {
            .String, .Number, .Bool, .Null => true,
            else => false,
        };
    }

    pub fn isContainerBoundary(): bool {
        return switch (_.kind) {
            .ObjectStart, .ObjectEnd, .ArrayStart, .ArrayEnd => true,
            else => false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.raw.len > 0) unsafe { allocator.free(_.raw); }
        if (_.text.len > 0) unsafe { allocator.free(_.text); }
        if (_.path.len > 0 && !strEq(_.path, "$")) unsafe { allocator.free(_.path); }
    }
}

pub enum JsonContainerKind {
    Object,
    Array,
}

pub enum ContainerExpectation {
    KeyOrEnd,
    Colon,
    Value,
    CommaOrEnd,
    ArrayValueOrEnd,
}

pub struct JsonContainerFrame {
    kind: JsonContainerKind,
    current_key: string = "",
    current_index: usize = 0,
    element_count: usize = 0,
    expectation: ContainerExpectation = .KeyOrEnd,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.current_key.len > 0) unsafe { allocator.free(_.current_key); }
    }
}

// ============================================================================
// UTF-16 Surrogate Pair & Escape Sequence Utilities
// ============================================================================

pub fn hexDigitValue(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

pub fn parseHex4Bytes(buf: [4]u8): u16? {
    let d0 = hexDigitValue(buf[0]) orelse return null;
    let d1 = hexDigitValue(buf[1]) orelse return null;
    let d2 = hexDigitValue(buf[2]) orelse return null;
    let d3 = hexDigitValue(buf[3]) orelse return null;
    let v0: u16 = @intCast(d0);
    let v1: u16 = @intCast(d1);
    let v2: u16 = @intCast(d2);
    let v3: u16 = @intCast(d3);
    return (v0 << 12) | (v1 << 8) | (v2 << 4) | v3;
}

pub fn isHighSurrogate(code_unit: u16): bool {
    return code_unit >= 0xD800 && code_unit <= 0xDBFF;
}

pub fn isLowSurrogate(code_unit: u16): bool {
    return code_unit >= 0xDC00 && code_unit <= 0xDFFF;
}

pub fn combineSurrogatePair(high: u16, low: u16): u21? {
    if (!isHighSurrogate(high) || !isLowSurrogate(low)) return null;
    let hi_bits: u21 = @intCast(high - 0xD800);
    let lo_bits: u21 = @intCast(low - 0xDC00);
    return 0x10000 + (hi_bits << 10) + lo_bits;
}

pub fn appendUtf8Codepoint(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    cp: u21,
): !void {
    let utf8_buf: [4]u8 = [0, 0, 0, 0];
    let n = std.unicode.utf8Encode(cp, &utf8_buf) catch return error.InvalidUnicode;
    try out.appendSlice(allocator, utf8_buf[0..n]);
}

pub fn decodeJsonStringContent(allocator: std.mem.Allocator, raw_inner: string): !string {
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < raw_inner.len) {
        let b = raw_inner[i];
        if (b != '\\') {
            try out.append(allocator, b);
            i += 1;
            continue;
        }
        i += 1;
        if (i >= raw_inner.len) return error.InvalidEscape;
        let esc = raw_inner[i];
        i += 1;
        switch (esc) {
            '"' => try out.append(allocator, '"'),
            '\\' => try out.append(allocator, '\\'),
            '/' => try out.append(allocator, '/'),
            'b' => try out.append(allocator, 0x08),
            'f' => try out.append(allocator, 0x0C),
            'n' => try out.append(allocator, '\n'),
            'r' => try out.append(allocator, '\r'),
            't' => try out.append(allocator, '\t'),
            'u' => {
                if (i + 4 > raw_inner.len) return error.InvalidUnicode;
                let hex_arr: [4]u8 = [raw_inner[i], raw_inner[i + 1], raw_inner[i + 2], raw_inner[i + 3]];
                let unit = parseHex4Bytes(hex_arr) orelse return error.InvalidUnicode;
                i += 4;
                if (isHighSurrogate(unit)) {
                    if (i + 6 <= raw_inner.len && raw_inner[i] == '\\' && raw_inner[i + 1] == 'u') {
                        let low_arr: [4]u8 = [raw_inner[i + 2], raw_inner[i + 3], raw_inner[i + 4], raw_inner[i + 5]];
                        let low_unit = parseHex4Bytes(low_arr) orelse return error.InvalidUnicode;
                        let combined = combineSurrogatePair(unit, low_unit) orelse return error.InvalidSurrogate;
                        try appendUtf8Codepoint(allocator, &out, combined);
                        i += 6;
                    } else {
                        return error.InvalidSurrogate;
                    }
                } else if (isLowSurrogate(unit)) {
                    return error.InvalidSurrogate;
                } else {
                    let cp: u21 = @intCast(unit);
                    try appendUtf8Codepoint(allocator, &out, cp);
                }
            },
            else => return error.InvalidEscape,
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn isJsonWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}

fn isJsonDelimiter(b: u8): bool {
    return isJsonWhitespace(b) || b == ',' || b == ']' || b == '}' || b == ':' || b == '/';
}

// ============================================================================
// Incremental Byte-by-Byte Streaming JSON SAX Scanner
// ============================================================================

pub enum ScannerLexState {
    Ready,
    InString,
    InStringEscape,
    InStringUnicode,
    InStringSurrogateBackslash,
    InStringSurrogateU,
    InStringSurrogateHex,
    InNumberSign,
    InNumberZero,
    InNumberInt,
    InNumberFracStart,
    InNumberFrac,
    InNumberExpSign,
    InNumberExpStart,
    InNumberExp,
    InLiteralTrue,
    InLiteralFalse,
    InLiteralNull,
    InSlashStart,
    InLineComment,
    InBlockComment,
    InBlockCommentStar,
    Failed,
}

pub struct StreamScannerConfig {
    max_depth: usize = 128,
    max_string_bytes: usize = 4 * 1024 * 1024,
    max_number_bytes: usize = 128,
    emit_partial_strings: bool = false,
    partial_emit_threshold: usize = 64,
    allow_trailing_comma: bool = false,
    allow_comments: bool = false,
    track_paths: bool = true,
    allow_multiple_roots: bool = false,
}

pub struct ScannerStats {
    bytes_processed: u64 = 0,
    chunks_fed: u64 = 0,
    tokens_emitted: u64 = 0,
    objects_parsed: u64 = 0,
    arrays_parsed: u64 = 0,
    strings_parsed: u64 = 0,
    numbers_parsed: u64 = 0,
    bools_parsed: u64 = 0,
    nulls_parsed: u64 = 0,
    errors_encountered: u64 = 0,
    max_depth_seen: usize = 0,
}

pub struct StreamJsonScanner {
    allocator: std.mem.Allocator,
    config: StreamScannerConfig,
    lex_state: ScannerLexState = .Ready,
    pos: JsonStreamPosition = JsonStreamPosition{},
    token_start_pos: JsonStreamPosition = JsonStreamPosition{},
    stack: std.ArrayListUnmanaged(JsonContainerFrame) = std.ArrayListUnmanaged(JsonContainerFrame).empty,
    str_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    raw_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    hex_buf: [4]u8 = [0, 0, 0, 0],
    hex_len: usize = 0,
    pending_high_surrogate: u16 = 0,
    literal_index: usize = 0,
    string_is_key: bool = false,
    partial_emitted_len: usize = 0,
    root_completed: bool = false,
    root_started: bool = false,
    last_error: JsonStreamErrorKind = .None,
    stats: ScannerStats = ScannerStats{},

    pub static fn init(allocator: std.mem.Allocator, config: StreamScannerConfig): StreamJsonScanner {
        return StreamJsonScanner{ allocator: allocator, config: config };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.stack.items.len) {
            _.stack.items[i].deinit(_.allocator);
            i += 1;
        }
        _.stack.deinit(_.allocator);
        _.str_buf.deinit(_.allocator);
        _.raw_buf.deinit(_.allocator);
    }

    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.stack.items.len) {
            _.stack.items[i].deinit(_.allocator);
            i += 1;
        }
        _.stack.clearRetainingCapacity();
        _.str_buf.clearRetainingCapacity();
        _.raw_buf.clearRetainingCapacity();
        _.lex_state = .Ready;
        _.pos = JsonStreamPosition{};
        _.token_start_pos = JsonStreamPosition{};
        _.hex_len = 0;
        _.pending_high_surrogate = 0;
        _.literal_index = 0;
        _.string_is_key = false;
        _.partial_emitted_len = 0;
        _.root_completed = false;
        _.root_started = false;
        _.last_error = .None;
        _.stats = ScannerStats{};
    }

    pub fn currentDepth(): usize {
        return _.stack.items.len;
    }

    pub fn isComplete(): bool {
        return _.root_completed && _.stack.items.len == 0 && _.lex_state == .Ready && _.last_error == .None;
    }

    pub fn hasError(): bool {
        return _.last_error != .None || _.lex_state == .Failed;
    }

    pub fn getStats(): ScannerStats {
        return _.stats;
    }

    pub fn buildCurrentPath(): !string {
        if (!_.config.track_paths || _.stack.items.len == 0) {
            return "$";
        }
        let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(_.allocator);
        try buf.append(_.allocator, '$');

        for (frame of _.stack.items) {
            switch (frame.kind) {
                .Object => {
                    if (frame.current_key.len > 0) {
                        if (isSimplePathIdentifier(frame.current_key)) {
                            try buf.append(_.allocator, '.');
                            try buf.appendSlice(_.allocator, frame.current_key);
                        } else {
                            try buf.appendSlice(_.allocator, "[\"");
                            try appendEscapedJsonString(_.allocator, &buf, frame.current_key);
                            try buf.appendSlice(_.allocator, "\"]");
                        }
                    }
                },
                .Array => {
                    let idx_str = try std.fmt.allocPrint(_.allocator, "[{d}]", .{frame.current_index});
                    defer { unsafe { _.allocator.free(idx_str); } }
                    try buf.appendSlice(_.allocator, idx_str);
                },
            }
        }
        return try buf.toOwnedSlice(_.allocator);
    }

    fn advancePos(*_, b: u8) {
        _.pos.byte_offset += 1;
        if (b == '\n') {
            _.pos.line += 1;
            _.pos.column = 1;
        } else {
            _.pos.column += 1;
        }
    }

    fn emitError(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), err: JsonStreamErrorKind): !void {
        _.last_error = err;
        _.lex_state = .Failed;
        _.stats.errors_encountered += 1;
        _.stats.tokens_emitted += 1;
        let path_str = try _.buildCurrentPath();
        let msg = try unsafe { _.allocator.dupe(u8, errorKindMessage(err)) };
        try out.append(_.allocator, JsonStreamToken{
            kind: .Error,
            text: msg,
            depth: _.stack.items.len,
            path: path_str,
            pos: _.pos,
            error_kind: err,
        });
    }

    fn recordValueCompleted(*_) {
        if (_.stack.items.len == 0) {
            _.root_completed = true;
            return;
        }
        let top = &_.stack.items[_.stack.items.len - 1];
        top.element_count += 1;
        top.expectation = .CommaOrEnd;
    }

    fn canStartValue(): bool {
        if (_.stack.items.len == 0) {
            if (_.root_completed && !_.config.allow_multiple_roots) return false;
            return true;
        }
        let top = _.stack.items[_.stack.items.len - 1];
        return switch (top.expectation) {
            .Value, .ArrayValueOrEnd => true,
            else => false,
        };
    }

    fn canStartKey(): bool {
        if (_.stack.items.len == 0) return false;
        let top = _.stack.items[_.stack.items.len - 1];
        return top.kind == .Object && top.expectation == .KeyOrEnd;
    }

    fn emitSimpleToken(
        *_,
        out: *std.ArrayListUnmanaged(JsonStreamToken),
        kind: JsonStreamTokenKind,
        raw_slice: string,
        text_slice: string,
        num_val: f64,
        bool_val: bool,
    ): !void {
        let path_str = try _.buildCurrentPath();
        let raw_copy = if (raw_slice.len > 0) try unsafe { _.allocator.dupe(u8, raw_slice) } else "";
        let text_copy = if (text_slice.len > 0) try unsafe { _.allocator.dupe(u8, text_slice) } else "";
        _.stats.tokens_emitted += 1;
        try out.append(_.allocator, JsonStreamToken{
            kind: kind,
            raw: raw_copy,
            text: text_copy,
            number_val: num_val,
            bool_val: bool_val,
            depth: _.stack.items.len,
            path: path_str,
            pos: _.token_start_pos,
            error_kind: .None,
        });
    }

    fn finishNumberToken(*_, out: *std.ArrayListUnmanaged(JsonStreamToken)): !void {
        let raw_num = _.raw_buf.items;
        let parsed = std.fmt.parseFloat(f64, raw_num) catch {
            try _.emitError(out, .InvalidNumber);
            return;
        };
        _.stats.numbers_parsed += 1;
        try _.emitSimpleToken(out, .Number, raw_num, raw_num, parsed, false);
        _.raw_buf.clearRetainingCapacity();
        _.lex_state = .Ready;
        _.recordValueCompleted();
    }

    fn finishStringToken(*_, out: *std.ArrayListUnmanaged(JsonStreamToken)): !void {
        let decoded = _.str_buf.items;
        if (_.string_is_key) {
            if (_.stack.items.len > 0) {
                let top = &_.stack.items[_.stack.items.len - 1];
                if (top.current_key.len > 0) unsafe { _.allocator.free(top.current_key); }
                top.current_key = try unsafe { _.allocator.dupe(u8, decoded) };
                top.expectation = .Colon;
            }
            try _.emitSimpleToken(out, .Key, _.raw_buf.items, decoded, 0.0, false);
        } else {
            _.stats.strings_parsed += 1;
            try _.emitSimpleToken(out, .String, _.raw_buf.items, decoded, 0.0, false);
            _.recordValueCompleted();
        }
        _.str_buf.clearRetainingCapacity();
        _.raw_buf.clearRetainingCapacity();
        _.partial_emitted_len = 0;
        _.string_is_key = false;
        _.lex_state = .Ready;
    }

    fn maybeEmitPartialString(*_, out: *std.ArrayListUnmanaged(JsonStreamToken)): !void {
        if (!_.config.emit_partial_strings || _.string_is_key) return;
        if (_.str_buf.items.len <= _.partial_emitted_len) return;
        let delta_len = _.str_buf.items.len - _.partial_emitted_len;
        if (delta_len < _.config.partial_emit_threshold) return;
        let delta = _.str_buf.items[_.partial_emitted_len.._.str_buf.items.len];
        try _.emitSimpleToken(out, .PartialString, "", delta, 0.0, false);
        _.partial_emitted_len = _.str_buf.items.len;
    }

    fn handleReadyByte(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void {
        if (isJsonWhitespace(b)) return;
        if (b == '/' && _.config.allow_comments) {
            _.lex_state = .InSlashStart;
            return;
        }
        if (b == '{') {
            if (!_.canStartValue()) { try _.emitError(out, .UnexpectedByte); return; }
            if (_.stack.items.len >= _.config.max_depth) { try _.emitError(out, .MaxDepthExceeded); return; }
            _.root_started = true;
            _.token_start_pos = _.pos;
            try _.emitSimpleToken(out, .ObjectStart, "{", "", 0.0, false);
            try _.stack.append(_.allocator, JsonContainerFrame{ kind: .Object, expectation: .KeyOrEnd });
            _.stats.objects_parsed += 1;
            if (_.stack.items.len > _.stats.max_depth_seen) _.stats.max_depth_seen = _.stack.items.len;
            return;
        }
        if (b == '}') {
            if (_.stack.items.len == 0) { try _.emitError(out, .UnexpectedByte); return; }
            let top = &_.stack.items[_.stack.items.len - 1];
            if (top.kind != .Object || top.expectation == .Colon || top.expectation == .Value) {
                try _.emitError(out, .UnexpectedByte);
                return;
            }
            if (top.expectation == .KeyOrEnd && top.element_count > 0 && !_.config.allow_trailing_comma) {
                try _.emitError(out, .TrailingComma);
                return;
            }
            top.deinit(_.allocator);
            * = _.stack.pop();
            _.token_start_pos = _.pos;
            try _.emitSimpleToken(out, .ObjectEnd, "}", "", 0.0, false);
            _.recordValueCompleted();
            return;
        }
        if (b == '[') {
            if (!_.canStartValue()) { try _.emitError(out, .UnexpectedByte); return; }
            if (_.stack.items.len >= _.config.max_depth) { try _.emitError(out, .MaxDepthExceeded); return; }
            _.root_started = true;
            _.token_start_pos = _.pos;
            try _.emitSimpleToken(out, .ArrayStart, "[", "", 0.0, false);
            try _.stack.append(_.allocator, JsonContainerFrame{ kind: .Array, expectation: .ArrayValueOrEnd });
            _.stats.arrays_parsed += 1;
            if (_.stack.items.len > _.stats.max_depth_seen) _.stats.max_depth_seen = _.stack.items.len;
            return;
        }
        if (b == ']') {
            if (_.stack.items.len == 0) { try _.emitError(out, .UnexpectedByte); return; }
            let top = &_.stack.items[_.stack.items.len - 1];
            if (top.kind != .Array) { try _.emitError(out, .UnexpectedByte); return; }
            if (top.expectation == .Value && !_.config.allow_trailing_comma) {
                try _.emitError(out, .TrailingComma);
                return;
            }
            top.deinit(_.allocator);
            * = _.stack.pop();
            _.token_start_pos = _.pos;
            try _.emitSimpleToken(out, .ArrayEnd, "]", "", 0.0, false);
            _.recordValueCompleted();
            return;
        }
        if (b == ':') {
            if (_.stack.items.len == 0) { try _.emitError(out, .UnexpectedByte); return; }
            let top = &_.stack.items[_.stack.items.len - 1];
            if (top.kind != .Object || top.expectation != .Colon) {
                try _.emitError(out, .UnexpectedByte);
                return;
            }
            top.expectation = .Value;
            return;
        }
        if (b == ',') {
            if (_.stack.items.len == 0) { try _.emitError(out, .UnexpectedByte); return; }
            let top = &_.stack.items[_.stack.items.len - 1];
            if (top.expectation != .CommaOrEnd) { try _.emitError(out, .UnexpectedByte); return; }
            if (top.kind == .Object) {
                if (top.current_key.len > 0) { unsafe { _.allocator.free(top.current_key); } top.current_key = ""; }
                top.expectation = .KeyOrEnd;
            } else {
                top.current_index += 1;
                top.expectation = .Value;
            }
            return;
        }
        if (b == '"') {
            if (_.canStartKey()) {
                _.string_is_key = true;
            } else if (_.canStartValue()) {
                _.string_is_key = false;
                _.root_started = true;
            } else {
                try _.emitError(out, .UnexpectedByte);
                return;
            }
            _.token_start_pos = _.pos;
            _.str_buf.clearRetainingCapacity();
            _.raw_buf.clearRetainingCapacity();
            _.partial_emitted_len = 0;
            _.lex_state = .InString;
            return;
        }
        if (b == '-' || (b >= '0' && b <= '9')) {
            if (!_.canStartValue()) { try _.emitError(out, .UnexpectedByte); return; }
            _.root_started = true;
            _.token_start_pos = _.pos;
            _.raw_buf.clearRetainingCapacity();
            try _.raw_buf.append(_.allocator, b);
            _.lex_state = if (b == '-') .InNumberSign else if (b == '0') .InNumberZero else .InNumberInt;
            return;
        }
        if (b == 't' || b == 'f' || b == 'n') {
            if (!_.canStartValue()) { try _.emitError(out, .UnexpectedByte); return; }
            _.root_started = true;
            _.token_start_pos = _.pos;
            _.literal_index = 1;
            _.lex_state = if (b == 't') .InLiteralTrue else if (b == 'f') .InLiteralFalse else .InLiteralNull;
            return;
        }
        try _.emitError(out, .UnexpectedByte);
    }

    fn handleStringByte(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void {
        if (b == '"') { try _.finishStringToken(out); return; }
        if (b == '\\') {
            try _.raw_buf.append(_.allocator, b);
            _.lex_state = .InStringEscape;
            return;
        }
        if (b < 0x20) { try _.emitError(out, .UnexpectedByte); return; }
        if (_.str_buf.items.len >= _.config.max_string_bytes) { try _.emitError(out, .BufferOverflow); return; }
        try _.str_buf.append(_.allocator, b);
        try _.raw_buf.append(_.allocator, b);
        try _.maybeEmitPartialString(out);
    }

    fn handleStringEscapeByte(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void {
        try _.raw_buf.append(_.allocator, b);
        switch (b) {
            '"' => { try _.str_buf.append(_.allocator, '"'); _.lex_state = .InString; },
            '\\' => { try _.str_buf.append(_.allocator, '\\'); _.lex_state = .InString; },
            '/' => { try _.str_buf.append(_.allocator, '/'); _.lex_state = .InString; },
            'b' => { try _.str_buf.append(_.allocator, 0x08); _.lex_state = .InString; },
            'f' => { try _.str_buf.append(_.allocator, 0x0C); _.lex_state = .InString; },
            'n' => { try _.str_buf.append(_.allocator, '\n'); _.lex_state = .InString; },
            'r' => { try _.str_buf.append(_.allocator, '\r'); _.lex_state = .InString; },
            't' => { try _.str_buf.append(_.allocator, '\t'); _.lex_state = .InString; },
            'u' => { _.hex_len = 0; _.lex_state = .InStringUnicode; },
            else => { try _.emitError(out, .InvalidEscape); return; },
        }
        if (_.lex_state == .InString) try _.maybeEmitPartialString(out);
    }

    fn handleStringUnicodeByte(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void {
        if (hexDigitValue(b) == null) { try _.emitError(out, .InvalidUnicode); return; }
        try _.raw_buf.append(_.allocator, b);
        _.hex_buf[_.hex_len] = b;
        _.hex_len += 1;
        if (_.hex_len < 4) return;

        let unit = parseHex4Bytes(_.hex_buf) orelse { try _.emitError(out, .InvalidUnicode); return; };
        if (isHighSurrogate(unit)) {
            _.pending_high_surrogate = unit;
            _.lex_state = .InStringSurrogateBackslash;
            return;
        }
        if (isLowSurrogate(unit)) { try _.emitError(out, .InvalidSurrogate); return; }
        let cp: u21 = @intCast(unit);
        appendUtf8Codepoint(_.allocator, &_.str_buf, cp) catch { try _.emitError(out, .InvalidUnicode); return; };
        _.lex_state = .InString;
        try _.maybeEmitPartialString(out);
    }

    fn handleSurrogateHexByte(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void {
        if (hexDigitValue(b) == null) { try _.emitError(out, .InvalidUnicode); return; }
        try _.raw_buf.append(_.allocator, b);
        _.hex_buf[_.hex_len] = b;
        _.hex_len += 1;
        if (_.hex_len < 4) return;

        let low_unit = parseHex4Bytes(_.hex_buf) orelse { try _.emitError(out, .InvalidUnicode); return; };
        let combined = combineSurrogatePair(_.pending_high_surrogate, low_unit) orelse {
            try _.emitError(out, .InvalidSurrogate);
            return;
        };
        appendUtf8Codepoint(_.allocator, &_.str_buf, combined) catch { try _.emitError(out, .InvalidUnicode); return; };
        _.pending_high_surrogate = 0;
        _.lex_state = .InString;
        try _.maybeEmitPartialString(out);
    }

    fn handleNumberByte(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), b: u8): !bool {
        if (_.raw_buf.items.len >= _.config.max_number_bytes) { try _.emitError(out, .BufferOverflow); return true; }
        switch (_.lex_state) {
            .InNumberSign => {
                if (b == '0') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberZero; return true; }
                if (b >= '1' && b <= '9') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberInt; return true; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            .InNumberZero => {
                if (b == '.') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberFracStart; return true; }
                if (b == 'e' || b == 'E') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberExpSign; return true; }
                if (isJsonDelimiter(b)) { try _.finishNumberToken(out); return false; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            .InNumberInt => {
                if (b >= '0' && b <= '9') { try _.raw_buf.append(_.allocator, b); return true; }
                if (b == '.') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberFracStart; return true; }
                if (b == 'e' || b == 'E') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberExpSign; return true; }
                if (isJsonDelimiter(b)) { try _.finishNumberToken(out); return false; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            .InNumberFracStart => {
                if (b >= '0' && b <= '9') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberFrac; return true; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            .InNumberFrac => {
                if (b >= '0' && b <= '9') { try _.raw_buf.append(_.allocator, b); return true; }
                if (b == 'e' || b == 'E') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberExpSign; return true; }
                if (isJsonDelimiter(b)) { try _.finishNumberToken(out); return false; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            .InNumberExpSign => {
                if (b == '+' || b == '-') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberExpStart; return true; }
                if (b >= '0' && b <= '9') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberExp; return true; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            .InNumberExpStart => {
                if (b >= '0' && b <= '9') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InNumberExp; return true; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            .InNumberExp => {
                if (b >= '0' && b <= '9') { try _.raw_buf.append(_.allocator, b); return true; }
                if (isJsonDelimiter(b)) { try _.finishNumberToken(out); return false; }
                try _.emitError(out, .InvalidNumber);
                return true;
            },
            else => return true,
        }
    }

    fn handleLiteralByte(*_, out: *std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void {
        const expected: string = switch (_.lex_state) {
            .InLiteralTrue => "true",
            .InLiteralFalse => "false",
            .InLiteralNull => "null",
            else => "",
        };
        if (_.literal_index >= expected.len || b != expected[_.literal_index]) {
            try _.emitError(out, .InvalidLiteral);
            return;
        }
        _.literal_index += 1;
        if (_.literal_index == expected.len) {
            switch (_.lex_state) {
                .InLiteralTrue => { _.stats.bools_parsed += 1; try _.emitSimpleToken(out, .Bool, "true", "true", 0.0, true); },
                .InLiteralFalse => { _.stats.bools_parsed += 1; try _.emitSimpleToken(out, .Bool, "false", "false", 0.0, false); },
                .InLiteralNull => { _.stats.nulls_parsed += 1; try _.emitSimpleToken(out, .Null, "null", "null", 0.0, false); },
                else => {},
            }
            _.lex_state = .Ready;
            _.recordValueCompleted();
        }
    }

    pub fn feed(*_, chunk: []const u8): ![]JsonStreamToken {
        let out: std.ArrayListUnmanaged(JsonStreamToken) = std.ArrayListUnmanaged(JsonStreamToken).empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) { out.items[k].deinit(_.allocator); k += 1; }
            out.deinit(_.allocator);
        }

        _.stats.chunks_fed += 1;
        let i: usize = 0;
        while (i < chunk.len) {
            if (_.lex_state == .Failed) break;
            let b = chunk[i];

            switch (_.lex_state) {
                .Ready => { try _.handleReadyByte(&out, b); _.advancePos(b); _.stats.bytes_processed += 1; i += 1; },
                .InString => { try _.handleStringByte(&out, b); _.advancePos(b); _.stats.bytes_processed += 1; i += 1; },
                .InStringEscape => { try _.handleStringEscapeByte(&out, b); _.advancePos(b); _.stats.bytes_processed += 1; i += 1; },
                .InStringUnicode => { try _.handleStringUnicodeByte(&out, b); _.advancePos(b); _.stats.bytes_processed += 1; i += 1; },
                .InStringSurrogateBackslash => {
                    if (b == '\\') { try _.raw_buf.append(_.allocator, b); _.lex_state = .InStringSurrogateU; }
                    else { try _.emitError(&out, .InvalidSurrogate); }
                    _.advancePos(b); _.stats.bytes_processed += 1; i += 1;
                },
                .InStringSurrogateU => {
                    if (b == 'u') { try _.raw_buf.append(_.allocator, b); _.hex_len = 0; _.lex_state = .InStringSurrogateHex; }
                    else { try _.emitError(&out, .InvalidSurrogate); }
                    _.advancePos(b); _.stats.bytes_processed += 1; i += 1;
                },
                .InStringSurrogateHex => { try _.handleSurrogateHexByte(&out, b); _.advancePos(b); _.stats.bytes_processed += 1; i += 1; },
                .InNumberSign, .InNumberZero, .InNumberInt, .InNumberFracStart, .InNumberFrac, .InNumberExpSign, .InNumberExpStart, .InNumberExp => {
                    let consumed = try _.handleNumberByte(&out, b);
                    if (consumed) { _.advancePos(b); _.stats.bytes_processed += 1; i += 1; }
                },
                .InLiteralTrue, .InLiteralFalse, .InLiteralNull => {
                    try _.handleLiteralByte(&out, b); _.advancePos(b); _.stats.bytes_processed += 1; i += 1;
                },
                .InSlashStart => {
                    if (b == '/') _.lex_state = .InLineComment
                    else if (b == '*') _.lex_state = .InBlockComment
                    else try _.emitError(&out, .UnexpectedByte);
                    _.advancePos(b); _.stats.bytes_processed += 1; i += 1;
                },
                .InLineComment => {
                    if (b == '\n') _.lex_state = .Ready;
                    _.advancePos(b); _.stats.bytes_processed += 1; i += 1;
                },
                .InBlockComment => {
                    if (b == '*') _.lex_state = .InBlockCommentStar;
                    _.advancePos(b); _.stats.bytes_processed += 1; i += 1;
                },
                .InBlockCommentStar => {
                    if (b == '/') _.lex_state = .Ready
                    else if (b != '*') _.lex_state = .InBlockComment;
                    _.advancePos(b); _.stats.bytes_processed += 1; i += 1;
                },
                .Failed => break,
            }
        }

        if (_.lex_state == .InString && _.config.emit_partial_strings && !_.string_is_key) {
            if (_.str_buf.items.len > _.partial_emitted_len) {
                let tail = _.str_buf.items[_.partial_emitted_len.._.str_buf.items.len];
                try _.emitSimpleToken(&out, .PartialString, "", tail, 0.0, false);
                _.partial_emitted_len = _.str_buf.items.len;
            }
        }

        return try out.toOwnedSlice(_.allocator);
    }

    pub fn flush(*_): ![]JsonStreamToken {
        let out: std.ArrayListUnmanaged(JsonStreamToken) = std.ArrayListUnmanaged(JsonStreamToken).empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) { out.items[k].deinit(_.allocator); k += 1; }
            out.deinit(_.allocator);
        }

        if (_.lex_state == .Failed) return try out.toOwnedSlice(_.allocator);

        switch (_.lex_state) {
            .InNumberZero, .InNumberInt, .InNumberFrac, .InNumberExp => try _.finishNumberToken(&out),
            .InNumberSign, .InNumberFracStart, .InNumberExpSign, .InNumberExpStart => {
                try _.emitError(&out, .InvalidNumber);
                return try out.toOwnedSlice(_.allocator);
            },
            .InString, .InStringEscape, .InStringUnicode, .InStringSurrogateBackslash, .InStringSurrogateU, .InStringSurrogateHex => {
                try _.emitError(&out, .UnterminatedString);
                return try out.toOwnedSlice(_.allocator);
            },
            .InLiteralTrue, .InLiteralFalse, .InLiteralNull => {
                try _.emitError(&out, .InvalidLiteral);
                return try out.toOwnedSlice(_.allocator);
            },
            .InBlockComment, .InBlockCommentStar => {
                try _.emitError(&out, .UnterminatedComment);
                return try out.toOwnedSlice(_.allocator);
            },
            .InLineComment => _.lex_state = .Ready,
            .InSlashStart => {
                try _.emitError(&out, .UnexpectedEof);
                return try out.toOwnedSlice(_.allocator);
            },
            .Ready, .Failed => {},
        }

        if (_.stack.items.len > 0 || !_.root_started) {
            try _.emitError(&out, .UnexpectedEof);
            return try out.toOwnedSlice(_.allocator);
        }

        try _.emitSimpleToken(&out, .Eof, "", "", 0.0, false);
        return try out.toOwnedSlice(_.allocator);
    }
}

fn isSimplePathIdentifier(s: string): bool {
    if (s.len == 0) return false;
    let first = s[0];
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' || first == '$')) {
        return false;
    }
    let i: usize = 1;
    while (i < s.len) {
        let ch = s[i];
        let ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

// ============================================================================
// JSONPath Compiler & Streaming Field Extractor
// ============================================================================

pub enum JsonPathSegmentKind {
    Root,
    Field,
    Index,
    Wildcard,
    RecursiveField,
}

pub struct JsonPathSegment {
    kind: JsonPathSegmentKind,
    field: string = "",
    index: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.field.len > 0) unsafe { allocator.free(_.field); }
    }
}

pub struct CompiledJsonPath {
    allocator: std.mem.Allocator,
    raw_expr: string,
    segments: []JsonPathSegment,

    pub static fn compile(allocator: std.mem.Allocator, expr_raw: string): !CompiledJsonPath {
        let expr = trimWhitespace(expr_raw);
        let segs: std.ArrayListUnmanaged(JsonPathSegment) = std.ArrayListUnmanaged(JsonPathSegment).empty;
        errdefer {
            let k: usize = 0;
            while (k < segs.items.len) { segs.items[k].deinit(allocator); k += 1; }
            segs.deinit(allocator);
        }

        let i: usize = 0;
        try segs.append(allocator, JsonPathSegment{ kind: .Root });
        if (i < expr.len && expr[i] == '$') i += 1;

        while (i < expr.len) {
            if (expr[i] == '.') {
                if (i + 1 < expr.len && expr[i + 1] == '.') {
                    i += 2;
                    let start = i;
                    while (i < expr.len && expr[i] != '.' && expr[i] != '[') i += 1;
                    let name = expr[start..i];
                    if (name.len > 0) {
                        try segs.append(allocator, JsonPathSegment{ kind: .RecursiveField, field: try unsafe { allocator.dupe(u8, name) } });
                    }
                    continue;
                }
                i += 1;
                if (i < expr.len && expr[i] == '*') {
                    try segs.append(allocator, JsonPathSegment{ kind: .Wildcard });
                    i += 1;
                    continue;
                }
                let start = i;
                while (i < expr.len && expr[i] != '.' && expr[i] != '[') i += 1;
                let name = expr[start..i];
                if (name.len > 0) {
                    try segs.append(allocator, JsonPathSegment{ kind: .Field, field: try unsafe { allocator.dupe(u8, name) } });
                }
                continue;
            }

            if (expr[i] == '[') {
                i += 1;
                if (i < expr.len && expr[i] == '*') {
                    i += 1;
                    if (i < expr.len && expr[i] == ']') i += 1;
                    try segs.append(allocator, JsonPathSegment{ kind: .Wildcard });
                    continue;
                }
                if (i < expr.len && (expr[i] == '"' || expr[i] == '\'')) {
                    let quote = expr[i];
                    i += 1;
                    let start = i;
                    while (i < expr.len && expr[i] != quote) i += 1;
                    let name = expr[start..i];
                    if (i < expr.len && expr[i] == quote) i += 1;
                    if (i < expr.len && expr[i] == ']') i += 1;
                    try segs.append(allocator, JsonPathSegment{ kind: .Field, field: try unsafe { allocator.dupe(u8, name) } });
                    continue;
                }
                let start = i;
                while (i < expr.len && expr[i] != ']') i += 1;
                let idx_str = trimWhitespace(expr[start..i]);
                if (i < expr.len && expr[i] == ']') i += 1;
                let idx_val = std.fmt.parseInt(usize, idx_str, 10) catch 0;
                try segs.append(allocator, JsonPathSegment{ kind: .Index, index: idx_val });
                continue;
            }

            let start = i;
            while (i < expr.len && expr[i] != '.' && expr[i] != '[') i += 1;
            let name = expr[start..i];
            if (name.len > 0) {
                try segs.append(allocator, JsonPathSegment{ kind: .Field, field: try unsafe { allocator.dupe(u8, name) } });
            }
        }

        return CompiledJsonPath{
            allocator: allocator,
            raw_expr: try unsafe { allocator.dupe(u8, expr) },
            segments: try segs.toOwnedSlice(allocator),
        };
    }

    pub fn deinit(*_) {
        if (_.raw_expr.len > 0) unsafe { _.allocator.free(_.raw_expr); }
        let k: usize = 0;
        while (k < _.segments.len) { _.segments[k].deinit(_.allocator); k += 1; }
        unsafe { _.allocator.free(_.segments); }
    }

    pub fn matchesPath(actual_path: string): !bool {
        let actual_parsed = try CompiledJsonPath.compile(_.allocator, actual_path);
        defer actual_parsed.deinit();
        return matchSegments(_.segments, 0, actual_parsed.segments, 0);
    }
}

fn matchSegments(
    pattern: []const JsonPathSegment,
    pi: usize,
    actual: []const JsonPathSegment,
    ai: usize,
): bool {
    if (pi == pattern.len && ai == actual.len) return true;
    if (pi == pattern.len) return false;

    let pat = pattern[pi];
    switch (pat.kind) {
        .Root => {
            if (ai < actual.len && actual[ai].kind == .Root) {
                return matchSegments(pattern, pi + 1, actual, ai + 1);
            }
            return false;
        },
        .Wildcard => {
            if (ai >= actual.len) return false;
            return matchSegments(pattern, pi + 1, actual, ai + 1);
        },
        .Field => {
            if (ai >= actual.len) return false;
            if (actual[ai].kind == .Field && strEq(actual[ai].field, pat.field)) {
                return matchSegments(pattern, pi + 1, actual, ai + 1);
            }
            return false;
        },
        .Index => {
            if (ai >= actual.len) return false;
            if (actual[ai].kind == .Index && actual[ai].index == pat.index) {
                return matchSegments(pattern, pi + 1, actual, ai + 1);
            }
            return false;
        },
        .RecursiveField => {
            let k = ai;
            while (k < actual.len) {
                if (actual[k].kind == .Field && strEq(actual[k].field, pat.field)) {
                    if (matchSegments(pattern, pi + 1, actual, k + 1)) return true;
                }
                k += 1;
            }
            return false;
        },
    }
}

pub struct ExtractedFieldEvent {
    rule_name: string,
    matched_path: string,
    token_kind: JsonStreamTokenKind,
    value: string,
    number_val: f64 = 0.0,
    bool_val: bool = false,
    is_partial: bool = false,
    byte_offset: u64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.rule_name.len > 0) unsafe { allocator.free(_.rule_name); }
        if (_.matched_path.len > 0) unsafe { allocator.free(_.matched_path); }
        if (_.value.len > 0) unsafe { allocator.free(_.value); }
    }
}

pub struct FieldWatchRule {
    name: string,
    path: CompiledJsonPath,
    emit_partials: bool = false,
    deduplicate: bool = false,
    match_count: u64 = 0,
    last_value: string = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        _.path.deinit();
        if (_.last_value.len > 0) unsafe { allocator.free(_.last_value); }
    }
}

pub struct StreamFieldExtractor {
    allocator: std.mem.Allocator,
    scanner: StreamJsonScanner,
    rules: std.ArrayListUnmanaged(FieldWatchRule) = std.ArrayListUnmanaged(FieldWatchRule).empty,
    events_emitted: u64 = 0,

    pub static fn init(allocator: std.mem.Allocator, emit_partials: bool): StreamFieldExtractor {
        let cfg = StreamScannerConfig{
            emit_partial_strings: emit_partials,
            partial_emit_threshold: 1,
            track_paths: true,
        };
        return StreamFieldExtractor{
            allocator: allocator,
            scanner: StreamJsonScanner.init(allocator, cfg),
        };
    }

    pub fn deinit(*_) {
        _.scanner.deinit();
        let i: usize = 0;
        while (i < _.rules.items.len) { _.rules.items[i].deinit(_.allocator); i += 1; }
        _.rules.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.scanner.reset();
        let i: usize = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].match_count = 0;
            if (_.rules.items[i].last_value.len > 0) {
                unsafe { _.allocator.free(_.rules.items[i].last_value); }
                _.rules.items[i].last_value = "";
            }
            i += 1;
        }
        _.events_emitted = 0;
    }

    pub fn addRule(*_, name: string, path_expr: string, emit_partials: bool, deduplicate: bool): !void {
        let compiled = try CompiledJsonPath.compile(_.allocator, path_expr);
        try _.rules.append(_.allocator, FieldWatchRule{
            name: try unsafe { _.allocator.dupe(u8, name) },
            path: compiled,
            emit_partials: emit_partials,
            deduplicate: deduplicate,
        });
    }

    pub fn removeRule(*_, name: string): bool {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (strEq(_.rules.items[i].name, name)) {
                _.rules.items[i].deinit(_.allocator);
                * = _.rules.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn getLatestValue(rule_name: string): string? {
        for (r of _.rules.items) {
            if (strEq(r.name, rule_name) && r.match_count > 0) return r.last_value;
        }
        return null;
    }

    pub fn getMatchCount(rule_name: string): u64 {
        for (r of _.rules.items) {
            if (strEq(r.name, rule_name)) return r.match_count;
        }
        return 0;
    }

    fn processTokens(*_, tokens: []const JsonStreamToken): ![]ExtractedFieldEvent {
        let events: std.ArrayListUnmanaged(ExtractedFieldEvent) = std.ArrayListUnmanaged(ExtractedFieldEvent).empty;
        errdefer {
            let k: usize = 0;
            while (k < events.items.len) { events.items[k].deinit(_.allocator); k += 1; }
            events.deinit(_.allocator);
        }

        for (tok of tokens) {
            let is_partial = tok.kind == .PartialString;
            if (!tok.isScalar() && !is_partial) continue;

            let ri: usize = 0;
            while (ri < _.rules.items.len) {
                let rule = &_.rules.items[ri];
                ri += 1;
                if (is_partial && !rule.emit_partials) continue;
                let matched = try rule.path.matchesPath(tok.path);
                if (!matched) continue;
                if (rule.deduplicate && !is_partial && rule.match_count > 0 && strEq(rule.last_value, tok.text)) continue;

                if (!is_partial) {
                    if (rule.last_value.len > 0) unsafe { _.allocator.free(rule.last_value); }
                    rule.last_value = try unsafe { _.allocator.dupe(u8, tok.text) };
                    rule.match_count += 1;
                }

                _.events_emitted += 1;
                try events.append(_.allocator, ExtractedFieldEvent{
                    rule_name: try unsafe { _.allocator.dupe(u8, rule.name) },
                    matched_path: try unsafe { _.allocator.dupe(u8, tok.path) },
                    token_kind: tok.kind,
                    value: try unsafe { _.allocator.dupe(u8, tok.text) },
                    number_val: tok.number_val,
                    bool_val: tok.bool_val,
                    is_partial: is_partial,
                    byte_offset: tok.pos.byte_offset,
                });
            }
        }
        return try events.toOwnedSlice(_.allocator);
    }

    pub fn feed(*_, chunk: []const u8): ![]ExtractedFieldEvent {
        let tokens = try _.scanner.feed(chunk);
        defer {
            let i: usize = 0;
            while (i < tokens.len) { tokens[i].deinit(_.allocator); i += 1; }
            unsafe { _.allocator.free(tokens); }
        }
        return try _.processTokens(tokens);
    }

    pub fn flush(*_): ![]ExtractedFieldEvent {
        let tokens = try _.scanner.flush();
        defer {
            let i: usize = 0;
            while (i < tokens.len) { tokens[i].deinit(_.allocator); i += 1; }
            unsafe { _.allocator.free(tokens); }
        }
        return try _.processTokens(tokens);
    }
}

// ============================================================================
// NDJSON / JSONL Streaming Parser with Error Recovery & Statistics
// ============================================================================

pub enum NdjsonErrorPolicy {
    SkipInvalid,
    EmitError,
    StopOnError,
}

pub enum NdjsonRecordKind {
    ValidJson,
    RawLine,
    ParseError,
    EmptyLine,
}

pub struct NdjsonRecord {
    line_number: u64 = 0,
    byte_offset: u64 = 0,
    raw_line: string = "",
    kind: NdjsonRecordKind = .ValidJson,
    error_message: string = "",
    token_count: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.raw_line.len > 0) unsafe { allocator.free(_.raw_line); }
        if (_.error_message.len > 0) unsafe { allocator.free(_.error_message); }
    }
}

pub struct NdjsonStats {
    lines_processed: u64 = 0,
    valid_records: u64 = 0,
    error_records: u64 = 0,
    empty_lines_skipped: u64 = 0,
    bytes_processed: u64 = 0,
    max_line_bytes_seen: usize = 0,
}

pub struct NdjsonConfig {
    max_line_bytes: usize = 8 * 1024 * 1024,
    error_policy: NdjsonErrorPolicy = .EmitError,
    skip_empty_lines: bool = true,
    strip_utf8_bom: bool = true,
    trim_whitespace: bool = true,
    validate_json: bool = true,
}

pub struct NdjsonStreamParser {
    allocator: std.mem.Allocator,
    config: NdjsonConfig,
    line_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    line_number: u64 = 0,
    current_line_offset: u64 = 0,
    total_bytes: u64 = 0,
    bom_checked: bool = false,
    stopped: bool = false,
    overflow_dropping: bool = false,
    stats: NdjsonStats = NdjsonStats{},

    pub static fn init(allocator: std.mem.Allocator, config: NdjsonConfig): NdjsonStreamParser {
        return NdjsonStreamParser{ allocator: allocator, config: config };
    }

    pub fn deinit(*_) {
        _.line_buf.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.line_buf.clearRetainingCapacity();
        _.line_number = 0;
        _.current_line_offset = 0;
        _.total_bytes = 0;
        _.bom_checked = false;
        _.stopped = false;
        _.overflow_dropping = false;
        _.stats = NdjsonStats{};
    }

    pub fn getStats(): NdjsonStats {
        return _.stats;
    }

    pub fn isStopped(): bool {
        return _.stopped;
    }

    fn processCompletedLine(*_, out: *std.ArrayListUnmanaged(NdjsonRecord)): !void {
        _.line_number += 1;
        _.stats.lines_processed += 1;

        if (_.overflow_dropping) {
            _.overflow_dropping = false;
            _.stats.error_records += 1;
            _.line_buf.clearRetainingCapacity();
            if (_.config.error_policy == .SkipInvalid) return;
            if (_.config.error_policy == .StopOnError) _.stopped = true;
            try out.append(_.allocator, NdjsonRecord{
                line_number: _.line_number,
                byte_offset: _.current_line_offset,
                kind: .ParseError,
                error_message: try unsafe { _.allocator.dupe(u8, "line exceeded max_line_bytes limit") },
            });
            return;
        }

        let line_slice: []const u8 = _.line_buf.items;
        if (line_slice.len > 0 && line_slice[line_slice.len - 1] == '\r') {
            line_slice = line_slice[0 .. line_slice.len - 1];
        }
        if (!_.bom_checked) {
            _.bom_checked = true;
            if (_.config.strip_utf8_bom && line_slice.len >= 3 && line_slice[0] == 0xEF && line_slice[1] == 0xBB && line_slice[2] == 0xBF) {
                line_slice = line_slice[3..line_slice.len];
            }
        }
        if (line_slice.len > _.stats.max_line_bytes_seen) {
            _.stats.max_line_bytes_seen = line_slice.len;
        }

        let effective = if (_.config.trim_whitespace) trimWhitespace(line_slice) else line_slice;
        if (effective.len == 0) {
            _.stats.empty_lines_skipped += 1;
            if (!_.config.skip_empty_lines) {
                try out.append(_.allocator, NdjsonRecord{
                    line_number: _.line_number,
                    byte_offset: _.current_line_offset,
                    kind: .EmptyLine,
                });
            }
            _.line_buf.clearRetainingCapacity();
            return;
        }

        if (!_.config.validate_json) {
            _.stats.valid_records += 1;
            try out.append(_.allocator, NdjsonRecord{
                line_number: _.line_number,
                byte_offset: _.current_line_offset,
                raw_line: try unsafe { _.allocator.dupe(u8, effective) },
                kind: .RawLine,
            });
            _.line_buf.clearRetainingCapacity();
            return;
        }

        let validation = try validateSingleJsonLine(_.allocator, effective);
        if (validation.valid) {
            _.stats.valid_records += 1;
            try out.append(_.allocator, NdjsonRecord{
                line_number: _.line_number,
                byte_offset: _.current_line_offset,
                raw_line: try unsafe { _.allocator.dupe(u8, effective) },
                kind: .ValidJson,
                token_count: validation.token_count,
            });
        } else {
            _.stats.error_records += 1;
            if (_.config.error_policy != .SkipInvalid) {
                if (_.config.error_policy == .StopOnError) _.stopped = true;
                try out.append(_.allocator, NdjsonRecord{
                    line_number: _.line_number,
                    byte_offset: _.current_line_offset,
                    raw_line: try unsafe { _.allocator.dupe(u8, effective) },
                    kind: .ParseError,
                    error_message: try unsafe { _.allocator.dupe(u8, errorKindMessage(validation.error_kind)) },
                });
            }
        }
        _.line_buf.clearRetainingCapacity();
    }

    pub fn feed(*_, chunk: []const u8): ![]NdjsonRecord {
        let out: std.ArrayListUnmanaged(NdjsonRecord) = std.ArrayListUnmanaged(NdjsonRecord).empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) { out.items[k].deinit(_.allocator); k += 1; }
            out.deinit(_.allocator);
        }
        if (_.stopped) return try out.toOwnedSlice(_.allocator);

        let i: usize = 0;
        while (i < chunk.len) {
            if (_.stopped) break;
            let b = chunk[i];
            _.total_bytes += 1;
            _.stats.bytes_processed += 1;
            if (b == '\n') {
                try _.processCompletedLine(&out);
                _.current_line_offset = _.total_bytes;
            } else if (!_.overflow_dropping) {
                if (_.line_buf.items.len >= _.config.max_line_bytes) _.overflow_dropping = true
                else try _.line_buf.append(_.allocator, b);
            }
            i += 1;
        }
        return try out.toOwnedSlice(_.allocator);
    }

    pub fn flush(*_): ![]NdjsonRecord {
        let out: std.ArrayListUnmanaged(NdjsonRecord) = std.ArrayListUnmanaged(NdjsonRecord).empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) { out.items[k].deinit(_.allocator); k += 1; }
            out.deinit(_.allocator);
        }
        if (!_.stopped && (_.line_buf.items.len > 0 || _.overflow_dropping)) {
            try _.processCompletedLine(&out);
        }
        return try out.toOwnedSlice(_.allocator);
    }
}

pub struct JsonLineValidation {
    valid: bool = false,
    token_count: usize = 0,
    error_kind: JsonStreamErrorKind = .None,
}

pub fn validateSingleJsonLine(allocator: std.mem.Allocator, line: string): !JsonLineValidation {
    let scanner = StreamJsonScanner.init(allocator, StreamScannerConfig{ track_paths: false, max_depth: 128 });
    defer scanner.deinit();

    let toks1 = try scanner.feed(line);
    let count: usize = toks1.len;
    let i: usize = 0;
    while (i < toks1.len) { toks1[i].deinit(allocator); i += 1; }
    unsafe { allocator.free(toks1); }

    if (scanner.hasError()) {
        return JsonLineValidation{ valid: false, token_count: count, error_kind: scanner.last_error };
    }

    let toks2 = try scanner.flush();
    count += toks2.len;
    let j: usize = 0;
    while (j < toks2.len) { toks2[j].deinit(allocator); j += 1; }
    unsafe { allocator.free(toks2); }

    if (scanner.hasError()) {
        return JsonLineValidation{ valid: false, token_count: count, error_kind: scanner.last_error };
    }
    return JsonLineValidation{ valid: scanner.isComplete(), token_count: count, error_kind: .None };
}

// ============================================================================
// High-Level Batch & Formatting Utilities
// ============================================================================

pub fn scanJsonComplete(
    allocator: std.mem.Allocator,
    input: []const u8,
    config: StreamScannerConfig,
): ![]JsonStreamToken {
    let scanner = StreamJsonScanner.init(allocator, config);
    defer scanner.deinit();

    let all: std.ArrayListUnmanaged(JsonStreamToken) = std.ArrayListUnmanaged(JsonStreamToken).empty;
    errdefer {
        let k: usize = 0;
        while (k < all.items.len) { all.items[k].deinit(allocator); k += 1; }
        all.deinit(allocator);
    }

    let t1 = try scanner.feed(input);
    defer { unsafe { allocator.free(t1); } }
    try all.appendSlice(allocator, t1);

    let t2 = try scanner.flush();
    defer { unsafe { allocator.free(t2); } }
    try all.appendSlice(allocator, t2);
    return try all.toOwnedSlice(allocator);
}

pub fn scanJsonChunked(
    allocator: std.mem.Allocator,
    input: []const u8,
    chunk_size: usize,
    config: StreamScannerConfig,
): ![]JsonStreamToken {
    let step = if (chunk_size == 0) 1 else chunk_size;
    let scanner = StreamJsonScanner.init(allocator, config);
    defer scanner.deinit();

    let all: std.ArrayListUnmanaged(JsonStreamToken) = std.ArrayListUnmanaged(JsonStreamToken).empty;
    errdefer {
        let k: usize = 0;
        while (k < all.items.len) { all.items[k].deinit(allocator); k += 1; }
        all.deinit(allocator);
    }

    let offset: usize = 0;
    while (offset < input.len) {
        let end = if (offset + step < input.len) offset + step else input.len;
        let part = try scanner.feed(input[offset..end]);
        defer { unsafe { allocator.free(part); } }
        try all.appendSlice(allocator, part);
        offset = end;
    }
    let tail = try scanner.flush();
    defer { unsafe { allocator.free(tail); } }
    try all.appendSlice(allocator, tail);
    return try all.toOwnedSlice(allocator);
}

pub fn parseNdjsonComplete(
    allocator: std.mem.Allocator,
    input: []const u8,
    config: NdjsonConfig,
): ![]NdjsonRecord {
    let parser = NdjsonStreamParser.init(allocator, config);
    defer parser.deinit();

    let all: std.ArrayListUnmanaged(NdjsonRecord) = std.ArrayListUnmanaged(NdjsonRecord).empty;
    errdefer {
        let k: usize = 0;
        while (k < all.items.len) { all.items[k].deinit(allocator); k += 1; }
        all.deinit(allocator);
    }

    let r1 = try parser.feed(input);
    defer { unsafe { allocator.free(r1); } }
    try all.appendSlice(allocator, r1);

    let r2 = try parser.flush();
    defer { unsafe { allocator.free(r2); } }
    try all.appendSlice(allocator, r2);
    return try all.toOwnedSlice(allocator);
}

pub fn formatNdjsonLines(allocator: std.mem.Allocator, json_lines: []const string): !string {
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (line of json_lines) {
        let trimmed = trimWhitespace(line);
        if (trimmed.len == 0) continue;
        try out.appendSlice(allocator, trimmed);
        try out.append(allocator, '\n');
    }
    return try out.toOwnedSlice(allocator);
}

pub fn extractAllStringsAtPath(
    allocator: std.mem.Allocator,
    input: []const u8,
    path_expr: string,
): ![]string {
    let extractor = StreamFieldExtractor.init(allocator, false);
    defer extractor.deinit();
    try extractor.addRule("target", path_expr, false, false);

    let out: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }

    let ev1 = try extractor.feed(input);
    defer {
        let i: usize = 0;
        while (i < ev1.len) { ev1[i].deinit(allocator); i += 1; }
        unsafe { allocator.free(ev1); }
    }
    for (e of ev1) try out.append(allocator, try unsafe { allocator.dupe(u8, e.value) });

    let ev2 = try extractor.flush();
    defer {
        let i: usize = 0;
        while (i < ev2.len) { ev2[i].deinit(allocator); i += 1; }
        unsafe { allocator.free(ev2); }
    }
    for (e of ev2) try out.append(allocator, try unsafe { allocator.dupe(u8, e.value) });

    return try out.toOwnedSlice(allocator);
}

pub fn buildJsonStreamStatsReport(allocator: std.mem.Allocator, stats: ScannerStats): !string {
    return try std.fmt.allocPrint(
        allocator,
        "bytes={d} chunks={d} tokens={d} objects={d} arrays={d} strings={d} numbers={d} bools={d} nulls={d} errors={d} max_depth={d}",
        .{
            stats.bytes_processed,
            stats.chunks_fed,
            stats.tokens_emitted,
            stats.objects_parsed,
            stats.arrays_parsed,
            stats.strings_parsed,
            stats.numbers_parsed,
            stats.bools_parsed,
            stats.nulls_parsed,
            stats.errors_encountered,
            stats.max_depth_seen,
        },
    );
}
