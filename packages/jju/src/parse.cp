// jju/src/parse.cp — Recursive-descent JSON5 / CJSON / JSON parser & tokenizer
const std = @import("std");
import { isDigit, isHexDigit, hexVal, strEq } from "cap:ascii";
import {
    isWhiteSpace,
    isWhiteSpaceJSON,
    isLineTerminator,
    isLineTerminatorJSON,
    isIdentifierStart,
    isIdentifierPart,
    decodeAt,
} from "./unicode.cp";

pub const ParseError = error{
    SyntaxError,
    ReservedKey,
    UnclosedComment,
    TrailingComma,
    BadEscape,
    BadNumber,
    EmptyInput,
    UnexpectedToken,
    OutOfMemory,
};

pub enum ParseMode {
    json5,
    cjson,
    json,
}

pub enum ReservedKeys {
    ignore,
    throw_err,
    replace,
}

pub enum TokenType {
    whitespace,
    comment,
    key,
    literal,
    separator,
    newline,
}

pub struct Token {
    raw: string;
    kind: TokenType;
    stack: []string;
    value: std.json.Value? = null;
}

pub struct TokenizeResult {
    tokens: []Token;
    data: std.json.Value;
}

pub struct ErrorDetail {
    message: []u8;
    row: usize;
    column: usize;
}

pub type ReviverFn = *const fn (allocator: std.mem.Allocator, key: string, value: std.json.Value) ParseError!std.json.Value?;

pub struct ParseOptions {
    mode: ParseMode = .json5;
    legacy: bool = false;
    reserved_keys: ReservedKeys = .ignore;
    reviver: ReviverFn? = null;
    add_stack: []const string = &.{};
}

fn isOctDigit(b: u8): bool {
    return b >= '0' && b <= '7';
}

fn isReservedKey(key: string): bool {
    return strEq(key, "__proto__")
        || strEq(key, "constructor")
        || strEq(key, "toString")
        || strEq(key, "valueOf")
        || strEq(key, "hasOwnProperty")
        || strEq(key, "isPrototypeOf")
        || strEq(key, "propertyIsEnumerable")
        || strEq(key, "toLocaleString");
}

fn unescapeSimple(b: u8, json5: bool): u8? {
    switch (b) {
        '"' => return '"',
        '\\' => return '\\',
        '/' => return '/',
        'b' => return 0x08,
        'f' => return 0x0C,
        'n' => return '\n',
        'r' => return '\r',
        't' => return '\t',
        '\'' => return if (json5) '\'' else null,
        'v' => return if (json5) 0x0B else null,
        else => return null,
    }
}

fn isStrictJsonNumber(s: string): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[i] == '-') {
        i += 1;
        if (i >= s.len) return false;
    }
    if (s[i] == '0') {
        i += 1;
    } else if (s[i] >= '1' && s[i] <= '9') {
        i += 1;
        while (i < s.len && isDigit(s[i])) : (i += 1) {}
    } else {
        return false;
    }
    if (i < s.len && s[i] == '.') {
        i += 1;
        if (i >= s.len || !isDigit(s[i])) return false;
        while (i < s.len && isDigit(s[i])) : (i += 1) {}
    }
    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        i += 1;
        if (i < s.len && (s[i] == '+' || s[i] == '-')) i += 1;
        if (i >= s.len || !isDigit(s[i])) return false;
        while (i < s.len && isDigit(s[i])) : (i += 1) {}
    }
    return i == s.len;
}

pub fn formatError(
    allocator: std.mem.Allocator,
    input: string,
    msg: string,
    position: usize,
    lineno: usize,
    column: usize,
    json5: bool,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let header_buf: [256]u8 = undefined;
    const header = std.fmt.bufPrint(&header_buf, "{s} at {d}:{d}\n", .{ msg, lineno + 1, column + 1 }) catch msg;
    try out.appendSlice(allocator, header);

    let line_start: usize = if (position >= column) position - column else 0;
    if (position > 70 && line_start < position - 70) {
        line_start = position - 70;
    }
    let srcline = std.ArrayList(u8).empty;
    defer srcline.deinit(allocator);
    let underline = std.ArrayList(u8).empty;
    defer underline.deinit(allocator);

    let p = line_start;
    while (true) {
        if (p >= input.len) {
            if (position >= p) try underline.append(allocator, '^');
            break;
        }
        const ch = decodeAt(input, p);
        const is_lt = if (json5) isLineTerminator(ch.cp) else isLineTerminatorJSON(ch.cp);
        if (is_lt) {
            if (position >= p) try underline.append(allocator, '^');
            break;
        }
        try srcline.appendSlice(allocator, input[p .. p + ch.len]);
        if (position == p) {
            try underline.append(allocator, '^');
        } else if (position > p) {
            try underline.append(allocator, if (input[p] == '\t') '\t' else ' ');
        }
        p += ch.len;
        if (srcline.items.len > 78) break;
    }

    try out.appendSlice(allocator, srcline.items);
    try out.append(allocator, '\n');
    try out.appendSlice(allocator, underline.items);
    return try out.toOwnedSlice(allocator);
}

struct Parser {
    allocator: std.mem.Allocator;
    input: string;
    json5: bool;
    cjson: bool;
    options: ParseOptions;
    position: usize = 0;
    lineno: usize = 0;
    linestart: usize = 0;
    stack: std.ArrayList(string);
    collect_tokens: bool;
    tokens: std.ArrayList(Token);
    tok_start: usize? = null;
    last_error_msg: string = "";
    last_error_pos: usize = 0;
    last_error_line: usize = 0;
    last_error_col: usize = 0;

    fn isWs(cp: u32): bool {
        return if (_.json5) isWhiteSpace(cp) else isWhiteSpaceJSON(cp);
    }

    fn isLt(cp: u32): bool {
        return if (_.json5) isLineTerminator(cp) else isLineTerminatorJSON(cp);
    }

    fn tokenStart(*_) {
        if (!_.collect_tokens) return;
        _.tok_start = _.position;
    }

    fn tokenEnd(*_, val: std.json.Value?, kind: TokenType?): ParseError!void {
        if (!_.collect_tokens) return;
        const start = _.tok_start orelse return;
        _.tok_start = null;
        if (start == _.position) return;
        const k = kind orelse return;
        let stack_copy = try _.allocator.alloc(string, _.options.add_stack.len + _.stack.items.len);
        for (i of 0.._.options.add_stack.len) {
            stack_copy[i] = try _.allocator.dupe(u8, _.options.add_stack[i]);
        }
        for (i of 0.._.stack.items.len) {
            stack_copy[_.options.add_stack.len + i] = try _.allocator.dupe(u8, _.stack.items[i]);
        }
        try _.tokens.append(_.allocator, Token{
            raw: _.input[start.._.position],
            kind: k,
            stack: stack_copy,
            value: val,
        });
    }

    fn fail(*_, err: ParseError, msg: string): ParseError {
        _.last_error_msg = msg;
        _.last_error_pos = _.position;
        _.last_error_line = _.lineno;
        _.last_error_col = if (_.position >= _.linestart) _.position - _.linestart else 0;
        return err;
    }

    fn advanceNewline(*_, cp: u32) {
        if (cp == 0x000D && _.position < _.input.len && _.input[_.position] == '\n') {
            _.position += 1;
        }
        _.linestart = _.position;
        _.lineno += 1;
    }

    fn skipComment(*_, multi: bool): ParseError!void {
        while (_.position < _.input.len) {
            const ch = decodeAt(_.input, _.position);
            _.position += ch.len;
            if (_.isLt(ch.cp)) {
                if (!multi) {
                    _.position -= ch.len;
                    return;
                }
                _.advanceNewline(ch.cp);
            } else if (multi && ch.cp == '*' && _.position < _.input.len && _.input[_.position] == '/') {
                _.position += 1;
                return;
            }
        }
        if (multi) return _.fail(ParseError.UnclosedComment, "Unclosed multiline comment");
    }

    fn skipWhiteSpace(*_): ParseError!void {
        _.tokenStart();
        while (_.position < _.input.len) {
            const ch = decodeAt(_.input, _.position);
            if (_.isLt(ch.cp)) {
                try _.tokenEnd(null, .whitespace);
                _.tokenStart();
                _.position += ch.len;
                _.advanceNewline(ch.cp);
                try _.tokenEnd(null, .newline);
                _.tokenStart();
            } else if (_.isWs(ch.cp)) {
                _.position += ch.len;
            } else if (ch.cp == '/' && (_.json5 || _.cjson) && _.position + 1 < _.input.len && (_.input[_.position + 1] == '/' || _.input[_.position + 1] == '*')) {
                try _.tokenEnd(null, .whitespace);
                _.tokenStart();
                const multi = _.input[_.position + 1] == '*';
                _.position += 2;
                try _.skipComment(multi);
                try _.tokenEnd(null, .comment);
                _.tokenStart();
            } else {
                break;
            }
        }
        try _.tokenEnd(null, .whitespace);
    }

    fn parseKeyword(*_, keyword: string): ParseError!void {
        const start_pos = _.position;
        for (i of 1..keyword.len) {
            if (_.position >= _.input.len || _.input[_.position] != keyword[i]) {
                _.position = start_pos - 1;
                return _.fail(ParseError.UnexpectedToken, "Unexpected token");
            }
            _.position += 1;
        }
    }

    fn parseHexEscape(*_, digits: usize): ParseError!u32 {
        let val: u32 = 0;
        for (i of 0..digits) {
            * = i;
            if (_.position >= _.input.len) return _.fail(ParseError.BadEscape, "Unexpected end of input");
            const h = hexVal(_.input[_.position]) orelse return _.fail(ParseError.BadEscape, "Bad escape sequence");
            val = (val << 4) | u32(h);
            _.position += 1;
        }
        return val;
    }

    fn appendCodepoint(*_, buf: *std.ArrayList(u8), cp: u32): ParseError!void {
        let tmp: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(@intCast(cp), &tmp) catch {
            try buf.appendSlice(_.allocator, "\u{FFFD}");
            return;
        };
        try buf.appendSlice(_.allocator, tmp[0..n]);
    }

    fn parseString(*_, end_char: u8): ParseError![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.allocator);
        while (_.position < _.input.len) {
            const ch = decodeAt(_.input, _.position);
            _.position += ch.len;
            if (ch.len == 1 && ch.cp == u32(end_char)) {
                return try out.toOwnedSlice(_.allocator);
            }
            if (ch.len == 1 && ch.cp == '\\') {
                if (_.position >= _.input.len) return _.fail(ParseError.BadEscape, "Unexpected end of input");
                const esc = decodeAt(_.input, _.position);
                _.position += esc.len;
                if (esc.len == 1) {
                    const b: u8 = @intCast(esc.cp);
                    if (mapped := unescapeSimple(b, _.json5)) {
                        try out.append(_.allocator, mapped);
                        continue;
                    }
                    if (_.json5 && _.isLt(esc.cp)) {
                        _.advanceNewline(esc.cp);
                        continue;
                    }
                    if (b == 'u' || (b == 'x' && _.json5)) {
                        const off: usize = if (b == 'u') 4 else 2;
                        const cp = try _.parseHexEscape(off);
                        // Handle UTF-16 surrogate pairs
                        if (b == 'u' && cp >= 0xD800 && cp <= 0xDBFF && _.position + 6 <= _.input.len && _.input[_.position] == '\\' && _.input[_.position + 1] == 'u') {
                            const saved = _.position;
                            _.position += 2;
                            const lo = try _.parseHexEscape(4);
                            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                                const combined = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                                try _.appendCodepoint(&out, combined);
                                continue;
                            }
                            _.position = saved;
                        }
                        try _.appendCodepoint(&out, cp);
                        continue;
                    }
                    if (_.json5 && isOctDigit(b)) {
                        let oct: u32 = u32(b - '0');
                        if (_.position < _.input.len && isOctDigit(_.input[_.position])) {
                            oct = (oct << 3) | u32(_.input[_.position] - '0');
                            _.position += 1;
                            if (b < '4' && _.position < _.input.len && isOctDigit(_.input[_.position])) {
                                oct = (oct << 3) | u32(_.input[_.position] - '0');
                                _.position += 1;
                            }
                        }
                        try _.appendCodepoint(&out, oct);
                        continue;
                    }
                    if (_.json5) {
                        try out.append(_.allocator, b);
                        continue;
                    }
                    _.position -= 1;
                    return _.fail(ParseError.BadEscape, "Bad escape sequence");
                } else {
                    if (_.json5 && _.isLt(esc.cp)) {
                        _.advanceNewline(esc.cp);
                        continue;
                    }
                    if (_.json5) {
                        try _.appendCodepoint(&out, esc.cp);
                        continue;
                    }
                    return _.fail(ParseError.BadEscape, "Bad escape sequence");
                }
            } else if (_.isLt(ch.cp)) {
                return _.fail(ParseError.SyntaxError, "Unexpected line terminator in string");
            } else {
                if (!_.json5 && ch.cp < 32) {
                    _.position -= ch.len;
                    return _.fail(ParseError.SyntaxError, "Unexpected control character");
                }
                try out.appendSlice(_.allocator, _.input[_.position - ch.len .. _.position]);
            }
        }
        return _.fail(ParseError.SyntaxError, "Unexpected end of input");
    }

    fn parseIdentifier(*_): ParseError!([]u8)? {
        _.position -= 1;
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(_.allocator);
        while (_.position < _.input.len) {
            const start = _.position;
            let cp: u32 = 0;
            if (_.input[_.position] == '\\' && _.position + 5 < _.input.len && _.input[_.position + 1] == 'u') {
                _.position += 2;
                cp = try _.parseHexEscape(4);
            } else {
                const ch = decodeAt(_.input, _.position);
                cp = ch.cp;
                _.position += ch.len;
            }
            if (out.items.len > 0) {
                if (isIdentifierPart(cp)) {
                    try _.appendCodepoint(&out, cp);
                } else {
                    _.position = start;
                    return try out.toOwnedSlice(_.allocator);
                }
            } else {
                if (isIdentifierStart(cp)) {
                    try _.appendCodepoint(&out, cp);
                } else {
                    out.deinit(_.allocator);
                    _.position = start;
                    return null;
                }
            }
        }
        if (out.items.len > 0) return try out.toOwnedSlice(_.allocator);
        out.deinit(_.allocator);
        return null;
    }

    fn parseNumber(*_): ParseError!std.json.Value {
        _.position -= 1;
        const start = _.position;
        let sign: i64 = 1;
        let has_sign = false;
        if (_.position < _.input.len && (_.input[_.position] == '-' || (_.input[_.position] == '+' && _.json5))) {
            if (_.input[_.position] == '-') sign = -1;
            has_sign = true;
            _.position += 1;
        }
        if (_.json5 && _.position < _.input.len && _.input[_.position] == 'N') {
            _.position += 1;
            try _.parseKeyword("NaN");
            return std.json.Value{ .float = std.math.nan(f64) };
        }
        if (_.json5 && _.position < _.input.len && _.input[_.position] == 'I') {
            _.position += 1;
            try _.parseKeyword("Infinity");
            const inf = std.math.inf(f64);
            return std.json.Value{ .float = if (sign < 0) -inf else inf };
        }
        if (_.position < _.input.len && _.input[_.position] == '0') {
            _.position += 1;
            if (_.json5 && _.position < _.input.len) {
                const nxt = _.input[_.position];
                const is_hex = nxt == 'x' || nxt == 'X';
                const is_oct = nxt == 'o' || nxt == 'O' || isOctDigit(nxt);
                if (is_hex || is_oct) {
                    const num_start = if (is_hex || nxt == 'o' || nxt == 'O') _.position + 1 else _.position;
                    _.position = num_start;
                    while (_.position < _.input.len && (if (is_hex) isHexDigit(_.input[_.position]) else isOctDigit(_.input[_.position]))) {
                        _.position += 1;
                    }
                    const digits = _.input[num_start.._.position];
                    if (digits.len == 0) return _.fail(ParseError.BadNumber, "Bad numeric literal");
                    const base: u8 = if (is_hex) 16 else 8;
                    const parsed = std.fmt.parseInt(i64, digits, base) catch return _.fail(ParseError.BadNumber, "Bad numeric literal");
                    return std.json.Value{ .integer = sign * parsed };
                }
            }
        } else if (_.position < _.input.len && _.input[_.position] >= '1' && _.input[_.position] <= '9') {
            while (_.position < _.input.len && isDigit(_.input[_.position])) : (_.position += 1) {}
        }
        let is_float = false;
        if (_.position < _.input.len && _.input[_.position] == '.') {
            is_float = true;
            _.position += 1;
            while (_.position < _.input.len && isDigit(_.input[_.position])) : (_.position += 1) {}
        }
        if (_.position < _.input.len && (_.input[_.position] == 'e' || _.input[_.position] == 'E')) {
            is_float = true;
            _.position += 1;
            if (_.position < _.input.len && (_.input[_.position] == '+' || _.input[_.position] == '-')) _.position += 1;
            while (_.position < _.input.len && isDigit(_.input[_.position])) : (_.position += 1) {}
        }
        const raw = _.input[start.._.position];
        if (raw.len == 0 || (has_sign && raw.len == 1) || strEq(raw, ".") || strEq(raw, "+.") || strEq(raw, "-.")) {
            return _.fail(ParseError.BadNumber, "Bad numeric literal");
        }
        if (!_.json5 && !isStrictJsonNumber(raw)) {
            return _.fail(ParseError.BadNumber, "Non-json numeric literal");
        }
        if (!is_float) {
            if (raw.len > 1 && raw[0] == '-' && raw[1] == '0' && raw.len == 2) {
                return std.json.Value{ .float = -0.0 };
            }
            const clean = if (raw[0] == '+') raw[1..] else raw;
            if (iv := std.fmt.parseInt(i64, clean, 10) catch null) {
                return std.json.Value{ .integer = iv };
            }
        }
        const fval = std.fmt.parseFloat(f64, raw) catch return _.fail(ParseError.BadNumber, "Bad numeric literal");
        return std.json.Value{ .float = fval };
    }

    fn parseKey(*_): ParseError!([]u8)? {
        if (_.position >= _.input.len) return null;
        _.tokenStart();
        const b = _.input[_.position];
        _.position += 1;
        if (b == '"' || (b == '\'' && _.json5)) {
            const s = try _.parseString(b);
            try _.tokenEnd(std.json.Value{ .string = s }, .key);
            return s;
        }
        if (_.json5 && (b == '.' || isDigit(b))) {
            const num = try _.parseNumber();
            let buf: [64]u8 = undefined;
            const ks = switch (num) {
                .integer => |n| std.fmt.bufPrint(&buf, "{d}", .{n}) catch "0",
                .float => |f| std.fmt.bufPrint(&buf, "{d}", .{f}) catch "0",
                else => "0",
            };
            const duped = try _.allocator.dupe(u8, ks);
            try _.tokenEnd(std.json.Value{ .string = duped }, .key);
            return duped;
        }
        if (_.json5) {
            const ch = decodeAt(_.input, _.position - 1);
            if (isIdentifierStart(ch.cp) || (b == '\\' && _.position < _.input.len && _.input[_.position] == 'u')) {
                const rollback = _.position - 1;
                if (ident := try _.parseIdentifier()) {
                    try _.tokenEnd(std.json.Value{ .string = ident }, .key);
                    return ident;
                }
                _.position = rollback;
                try _.tokenEnd(null, null);
                return null;
            }
        }
        _.position -= 1;
        try _.tokenEnd(null, null);
        return null;
    }

    fn parseObject(*_): ParseError!std.json.Value {
        let result: std.json.ObjectMap = .empty;
        errdefer result.deinit(_.allocator);
        let is_non_empty = false;

        while (_.position < _.input.len) {
            try _.skipWhiteSpace();
            const key_opt = try _.parseKey();
            try _.skipWhiteSpace();
            _.tokenStart();
            if (_.position >= _.input.len) return _.fail(ParseError.UnexpectedToken, "Unexpected end of input");
            const sep = _.input[_.position];
            _.position += 1;
            try _.tokenEnd(null, .separator);

            if (sep == '}' && key_opt == null) {
                if (!_.json5 && is_non_empty) {
                    _.position -= 1;
                    return _.fail(ParseError.TrailingComma, "Trailing comma in object");
                }
                return std.json.Value{ .object = result };
            } else if (sep == ':' && key_opt != null) {
                const key = key_opt.?;
                try _.skipWhiteSpace();
                try _.stack.append(_.allocator, key);
                const val_opt = try _.parseGeneric();
                * = _.stack.pop();
                const val = val_opt orelse return _.fail(ParseError.SyntaxError, "No value found for key");

                if (isReservedKey(key) && _.options.reserved_keys != .replace) {
                    if (_.options.reserved_keys == .throw_err) {
                        return _.fail(ParseError.ReservedKey, "Reserved key");
                    }
                } else {
                    let final_val: std.json.Value? = val;
                    if (rev := _.options.reviver) {
                        final_val = try rev(_.allocator, key, val);
                    }
                    if (v := final_val) {
                        is_non_empty = true;
                        try result.put(_.allocator, key, v);
                    }
                }

                try _.skipWhiteSpace();
                _.tokenStart();
                if (_.position >= _.input.len) return _.fail(ParseError.UnexpectedToken, "Unexpected end of input");
                const next_sep = _.input[_.position];
                _.position += 1;
                try _.tokenEnd(null, .separator);
                if (next_sep == ',') continue;
                if (next_sep == '}') return std.json.Value{ .object = result };
                return _.fail(ParseError.UnexpectedToken, "Unexpected token");
            } else {
                _.position -= 1;
                return _.fail(ParseError.UnexpectedToken, "Unexpected token");
            }
        }
        return _.fail(ParseError.UnexpectedToken, "Unexpected end of input");
    }

    fn parseArray(*_): ParseError!std.json.Value {
        let result = std.json.Array.init(_.allocator);
        errdefer result.deinit();

        while (_.position < _.input.len) {
            try _.skipWhiteSpace();
            let idx_buf: [32]u8 = undefined;
            const idx_str = std.fmt.bufPrint(&idx_buf, "{d}", .{result.items.len}) catch "0";
            try _.stack.append(_.allocator, idx_str);
            const item_opt = try _.parseGeneric();
            * = _.stack.pop();
            try _.skipWhiteSpace();

            _.tokenStart();
            if (_.position >= _.input.len) return _.fail(ParseError.UnexpectedToken, "Unexpected end of input");
            const sep = _.input[_.position];
            _.position += 1;
            try _.tokenEnd(null, .separator);

            if (item := item_opt) {
                let final_item: std.json.Value? = item;
                if (rev := _.options.reviver) {
                    final_item = try rev(_.allocator, idx_str, item);
                }
                if (v := final_item) {
                    try result.append(v);
                }
            }

            if (sep == ',') {
                if (item_opt == null) return _.fail(ParseError.SyntaxError, "Elisions are not supported");
            } else if (sep == ']') {
                if (!_.json5 && item_opt == null && result.items.len > 0) {
                    _.position -= 1;
                    return _.fail(ParseError.TrailingComma, "Trailing comma in array");
                }
                return std.json.Value{ .array = result };
            } else {
                _.position -= 1;
                return _.fail(ParseError.UnexpectedToken, "Unexpected token");
            }
        }
        return _.fail(ParseError.UnexpectedToken, "Unexpected end of input");
    }

    fn parseGeneric(*_): ParseError!std.json.Value? {
        if (_.position >= _.input.len) return null;
        _.tokenStart();
        const b = _.input[_.position];
        _.position += 1;

        if (b == '"' || (b == '\'' && _.json5)) {
            const s = try _.parseString(b);
            const v = std.json.Value{ .string = s };
            try _.tokenEnd(v, .literal);
            return v;
        }
        if (b == '{') {
            try _.tokenEnd(null, .separator);
            return try _.parseObject();
        }
        if (b == '[') {
            try _.tokenEnd(null, .separator);
            return try _.parseArray();
        }
        if (b == '-' || b == '.' || isDigit(b) || (_.json5 && (b == '+' || b == 'I' || b == 'N'))) {
            const n = try _.parseNumber();
            try _.tokenEnd(n, .literal);
            return n;
        }
        if (b == 'n') {
            try _.parseKeyword("null");
            const v = std.json.Value.null;
            try _.tokenEnd(v, .literal);
            return v;
        }
        if (b == 't') {
            try _.parseKeyword("true");
            const v = std.json.Value{ .bool = true };
            try _.tokenEnd(v, .literal);
            return v;
        }
        if (b == 'f') {
            try _.parseKeyword("false");
            const v = std.json.Value{ .bool = false };
            try _.tokenEnd(v, .literal);
            return v;
        }
        _.position -= 1;
        try _.tokenEnd(null, null);
        return null;
    }

    fn run(*_): ParseError!std.json.Value {
        try _.skipWhiteSpace();
        const val_opt = try _.parseGeneric();
        if (val_opt != null || _.position < _.input.len) {
            try _.skipWhiteSpace();
            if (_.position >= _.input.len) {
                let ret = val_opt orelse return _.fail(ParseError.UnexpectedToken, "Unexpected token");
                if (rev := _.options.reviver) {
                    ret = (try rev(_.allocator, "", ret)) orelse std.json.Value.null;
                }
                return ret;
            }
            return _.fail(ParseError.UnexpectedToken, "Unexpected token");
        }
        if (_.position > 0) return _.fail(ParseError.EmptyInput, "No data, only a whitespace");
        return _.fail(ParseError.EmptyInput, "No data, empty input");
    }
}

fn initParser(allocator: std.mem.Allocator, input: string, options: ParseOptions, collect_tokens: bool): Parser {
    const is_json = options.legacy || options.mode == .json;
    const is_cjson = !is_json && options.mode == .cjson;
    const is_json5 = !is_json && !is_cjson;
    return Parser{
        allocator: allocator,
        input: input,
        json5: is_json5,
        cjson: is_cjson,
        options: options,
        stack: std.ArrayList(string).empty,
        collect_tokens: collect_tokens,
        tokens: std.ArrayList(Token).empty,
    };
}

pub fn parse(allocator: std.mem.Allocator, input: string, options: ParseOptions): ParseError!std.json.Value {
    let p = initParser(allocator, input, options, false);
    defer p.stack.deinit(allocator);
    defer p.tokens.deinit(allocator);
    return try p.run();
}

pub fn tokenize(allocator: std.mem.Allocator, input: string, options: ParseOptions): ParseError!TokenizeResult {
    let p = initParser(allocator, input, options, true);
    defer p.stack.deinit(allocator);
    errdefer p.tokens.deinit(allocator);
    const data = try p.run();
    return TokenizeResult{
        tokens: try p.tokens.toOwnedSlice(allocator),
        data: data,
    };
}

pub fn diagnoseError(allocator: std.mem.Allocator, input: string, options: ParseOptions): !ErrorDetail? {
    let p = initParser(allocator, input, options, false);
    defer p.stack.deinit(allocator);
    defer p.tokens.deinit(allocator);
    if (val := p.run() catch null) {
        * = val;
        return null;
    }
    const formatted = try formatError(
        allocator,
        input,
        p.last_error_msg,
        p.last_error_pos,
        p.last_error_line,
        p.last_error_col,
        p.json5,
    );
    return ErrorDetail{
        message: formatted,
        row: p.last_error_line + 1,
        column: p.last_error_col + 1,
    };
}
