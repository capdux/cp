// cpc_cp/src/lexer.cp
// 1:1 high-speed zero-copy hand-written lexer matching cpc/src/lexer.rs exactly.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Span } from "./span.cp";
import { Token, TokenKind } from "./token.cp";

pub struct LexerOutput {
    pub tokens: ManagedVec<Token>,
    pub string_pool: OwnedBytes,
    pub error_count: u32 = 0,

    ~init() {
        _.tokens.~init();
        _.string_pool.~init();
    }
}

fn isAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn isDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isHexDigit(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

fn isOctDigit(b: u8): bool {
    return b >= '0' && b <= '7';
}

fn isIdentStart(b: u8): bool {
    return isAlpha(b) || b == '_';
}

fn isIdentChar(b: u8): bool {
    return isAlpha(b) || isDigit(b) || b == '_';
}

fn hexVal(b: u8): u8 {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    return b - 'A' + 10;
}

/// Match regex `\$\{?[a-zA-Z0-9_]+\}?` starting at `pos` (where `src[pos] == '$'`).
fn scanDollarSegment(src: []const u8, pos: usize): usize? {
    if (pos >= src.len || src[pos] != '$') return null;
    let j = pos + 1;
    if (j < src.len && src[j] == '{') {
        j += 1;
    }
    const body_start = j;
    while (j < src.len && isIdentChar(src[j])) : (j += 1) {}
    if (j == body_start) return null;
    if (j < src.len && src[j] == '}') {
        j += 1;
    }
    return j;
}

/// Match optional scientific exponent `[eE][+-]?[0-9][0-9_]*` starting at `pos`.
fn scanExponent(src: []const u8, pos: usize): usize? {
    if (pos >= src.len || (src[pos] != 'e' && src[pos] != 'E')) return null;
    let j = pos + 1;
    if (j < src.len && (src[j] == '+' || src[j] == '-')) {
        j += 1;
    }
    if (j >= src.len || !isDigit(src[j])) return null;
    j += 1;
    while (j < src.len && (isDigit(src[j]) || src[j] == '_')) : (j += 1) {}
    return j;
}

fn parseIntRadix(digits: []const u8, base: u128): i128? {
    const max_i128: u128 = 170141183460469231731687303715884105727;
    let acc: u128 = 0;
    let has_digit = false;
    let i: usize = 0;
    while (i < digits.len) : (i += 1) {
        const b = digits[i];
        if (b == '_') continue;
        has_digit = true;
        const dv: u128 = hexVal(b) as u128;
        if (dv >= base) return null;
        acc = std.math.mul(u128, acc, base) catch return null;
        acc = std.math.add(u128, acc, dv) catch return null;
        if (acc > max_i128) return null;
    }
    if (!has_digit) return null;
    return acc as i128;
}

fn parseFloatStripped(raw: []const u8, pool: *OwnedBytes): RaiiColError!f64? {
    if (std.mem.indexOfScalar(u8, raw, '_') == null) {
        return std.fmt.parseFloat(f64, raw) catch null;
    }
    let stack_buf: [256]u8 = undefined;
    if (raw.len <= 256) {
        let out_len: usize = 0;
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] != '_') {
                stack_buf[out_len] = raw[i];
                out_len += 1;
            }
        }
        return std.fmt.parseFloat(f64, stack_buf[0..out_len]) catch null;
    }
    let dyn_buf = OwnedBytes.init(pool.alloc);
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        if (raw[i] != '_') {
            dyn_buf.appendByte(raw[i])?;
        }
    }
    return std.fmt.parseFloat(f64, dyn_buf.asSlice()) catch null;
}

fn appendEscapedMultilineSegment(pool: *OwnedBytes, raw_line: []const u8): RaiiColError!void {
    let end = raw_line.len;
    while (end > 0 && raw_line[end - 1] == '\r') : (end -= 1) {}
    let i: usize = 0;
    while (i < end) : (i += 1) {
        const b = raw_line[i];
        if (b == '\\') {
            pool.appendSlice("\\\\")?;
        } else if (b == '"') {
            pool.appendSlice("\\\"")?;
        } else {
            pool.appendByte(b)?;
        }
    }
}

/// Fast length-dispatched keyword & primitive type lookup matching `cpc/src/lexer.rs` 1:1.
pub fn matchKeyword(word: []const u8): TokenKind? {
    switch (word.len) {
        2 => {
            if (std.mem.eql(u8, word, "if")) return TokenKind.If;
            if (std.mem.eql(u8, word, "fn")) return TokenKind.Fn;
            if (std.mem.eql(u8, word, "as")) return TokenKind.As;
            if (std.mem.eql(u8, word, "of")) return TokenKind.Of;
            if (std.mem.eql(u8, word, "in")) return TokenKind.In;
            if (std.mem.eql(u8, word, "u8")) return TokenKind.U8;
            if (std.mem.eql(u8, word, "i8")) return TokenKind.I8;
        }
        3 => {
            if (std.mem.eql(u8, word, "let")) return TokenKind.Let;
            if (std.mem.eql(u8, word, "var")) return TokenKind.Var;
            if (std.mem.eql(u8, word, "pub")) return TokenKind.Pub;
            if (std.mem.eql(u8, word, "for")) return TokenKind.For;
            if (std.mem.eql(u8, word, "try")) return TokenKind.Try;
            if (std.mem.eql(u8, word, "dyn")) return TokenKind.Dyn;
            if (std.mem.eql(u8, word, "mut")) return TokenKind.Mut;
            if (std.mem.eql(u8, word, "own")) return TokenKind.Own;
            if (std.mem.eql(u8, word, "ref")) return TokenKind.Ref;
            if (std.mem.eql(u8, word, "dec")) return TokenKind.Dec;
            if (std.mem.eql(u8, word, "new")) return TokenKind.New;
            if (std.mem.eql(u8, word, "err")) return TokenKind.ErrorKw;
            if (std.mem.eql(u8, word, "Err")) return TokenKind.ErrorKw;
            if (std.mem.eql(u8, word, "any")) return TokenKind.Any;
            if (std.mem.eql(u8, word, "zig")) return TokenKind.ZigEscape;
            if (std.mem.eql(u8, word, "u16")) return TokenKind.U16;
            if (std.mem.eql(u8, word, "i16")) return TokenKind.I16;
            if (std.mem.eql(u8, word, "i32")) return TokenKind.I32;
            if (std.mem.eql(u8, word, "u32")) return TokenKind.U32;
            if (std.mem.eql(u8, word, "i64")) return TokenKind.I64;
            if (std.mem.eql(u8, word, "u64")) return TokenKind.U64;
            if (std.mem.eql(u8, word, "f32")) return TokenKind.F32;
            if (std.mem.eql(u8, word, "f64")) return TokenKind.F64;
        }
        4 => {
            if (std.mem.eql(u8, word, "else")) return TokenKind.Else;
            if (std.mem.eql(u8, word, "null")) return TokenKind.Null;
            if (std.mem.eql(u8, word, "move")) return TokenKind.Move;
            if (std.mem.eql(u8, word, "meta")) return TokenKind.Meta;
            if (std.mem.eql(u8, word, "priv")) return TokenKind.Private;
            if (std.mem.eql(u8, word, "from")) return TokenKind.From;
            if (std.mem.eql(u8, word, "type")) return TokenKind.TypeKw;
            if (std.mem.eql(u8, word, "impl")) return TokenKind.Impl;
            if (std.mem.eql(u8, word, "enum")) return TokenKind.Enum;
            if (std.mem.eql(u8, word, "fuzz")) return TokenKind.Fuzz;
            if (std.mem.eql(u8, word, "void")) return TokenKind.Void;
            if (std.mem.eql(u8, word, "auto")) return TokenKind.Auto;
            if (std.mem.eql(u8, word, "i128")) return TokenKind.I128;
            if (std.mem.eql(u8, word, "u128")) return TokenKind.U128;
            if (std.mem.eql(u8, word, "bool")) return TokenKind.Bool;
            if (std.mem.eql(u8, word, "cstr")) return TokenKind.CStr;
        }
        5 => {
            if (std.mem.eql(u8, word, "const")) return TokenKind.Const;
            if (std.mem.eql(u8, word, "match")) return TokenKind.Match;
            if (std.mem.eql(u8, word, "catch")) return TokenKind.Catch;
            if (std.mem.eql(u8, word, "while")) return TokenKind.While;
            if (std.mem.eql(u8, word, "break")) return TokenKind.Break;
            if (std.mem.eql(u8, word, "super")) return TokenKind.Super;
            if (std.mem.eql(u8, word, "macro")) return TokenKind.Macro;
            if (std.mem.eql(u8, word, "async")) return TokenKind.Async;
            if (std.mem.eql(u8, word, "await")) return TokenKind.Await;
            if (std.mem.eql(u8, word, "class")) return TokenKind.Class;
            if (std.mem.eql(u8, word, "union")) return TokenKind.Union;
            if (std.mem.eql(u8, word, "trait")) return TokenKind.Trait;
            if (std.mem.eql(u8, word, "error")) return TokenKind.ErrorKw;
            if (std.mem.eql(u8, word, "Error")) return TokenKind.ErrorKw;
            if (std.mem.eql(u8, word, "defer")) return TokenKind.Defer;
            if (std.mem.eql(u8, word, "arena")) return TokenKind.Arena;
            if (std.mem.eql(u8, word, "isize")) return TokenKind.ISize;
            if (std.mem.eql(u8, word, "usize")) return TokenKind.USize;
        }
        6 => {
            if (std.mem.eql(u8, word, "switch")) return TokenKind.Switch;
            if (std.mem.eql(u8, word, "return")) return TokenKind.Return;
            if (std.mem.eql(u8, word, "struct")) return TokenKind.Struct;
            if (std.mem.eql(u8, word, "static")) return TokenKind.Static;
            if (std.mem.eql(u8, word, "unsafe")) return TokenKind.Unsafe;
            if (std.mem.eql(u8, word, "export")) return TokenKind.Export;
            if (std.mem.eql(u8, word, "import")) return TokenKind.Import;
            if (std.mem.eql(u8, word, "string")) return TokenKind.String;
        }
        7 => {
            if (std.mem.eql(u8, word, "private")) return TokenKind.Private;
            if (std.mem.eql(u8, word, "extends")) return TokenKind.Extends;
            if (std.mem.eql(u8, word, "anytype")) return TokenKind.Auto;
            if (std.mem.eql(u8, word, "__zig__")) return TokenKind.ZigEscape;
        }
        8 => {
            if (std.mem.eql(u8, word, "continue")) return TokenKind.Continue;
            if (std.mem.eql(u8, word, "errdefer")) return TokenKind.ErrDefer;
        }
        9 => {
            if (std.mem.eql(u8, word, "undefined")) return TokenKind.Undefined;
            if (std.mem.eql(u8, word, "interface")) return TokenKind.Interface;
        }
        10 => {
            if (std.mem.eql(u8, word, "implements")) return TokenKind.Implements;
        }
        11 => {
            if (std.mem.eql(u8, word, "threadlocal")) return TokenKind.ThreadLocal;
        }
        else => {}
    }
    return null;
}

/// Stateful streaming lexer with `resetAt` and `nextToken` for parser lookahead/speculation.
pub struct Lexer {
    pub source: []const u8,
    pub pos: usize = 0,
    pub error_count: u32 = 0,

    pub static fn init(source: []const u8): Lexer {
        return Lexer{
            source: source,
            pos: 0,
            error_count: 0,
        };
    }

    pub fn resetAt(*_, full_input: []const u8, offset: usize) {
        _.source = full_input;
        _.pos = if (offset <= full_input.len) offset else full_input.len;
    }

    fn skipWhitespaceAndComments(*_) {
        const src = _.source;
        const len = src.len;
        while (_.pos < len) {
            const b = src[_.pos];
            if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0c) {
                _.pos += 1;
                continue;
            }
            if (b == '/' && _.pos + 1 < len) {
                const n = src[_.pos + 1];
                if (n == '/') {
                    _.pos += 2;
                    while (_.pos < len && src[_.pos] != '\n') : (_.pos += 1) {}
                    continue;
                }
                if (n == '*') {
                    let j = _.pos + 2;
                    let closed = false;
                    while (j + 1 < len) : (j += 1) {
                        if (src[j] == '*' && src[j + 1] == '/') {
                            j += 2;
                            closed = true;
                            break;
                        }
                    }
                    if (closed) {
                        _.pos = j;
                        continue;
                    }
                    break;
                }
            }
            break;
        }
    }

    fn lexCharLiteral(*_): Token {
        const src = _.source;
        const len = src.len;
        const start = _.pos;
        if (start + 2 >= len) {
            _.pos += 1;
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
        }
        const c1 = src[start + 1];
        if (c1 == '\\') {
            if (start + 3 >= len) {
                _.pos += 1;
                _.error_count += 1;
                return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
            }
            const esc = src[start + 2];
            // \xHH
            if (esc == 'x' && start + 5 < len && isHexDigit(src[start + 3]) && isHexDigit(src[start + 4]) && src[start + 5] == '\'') {
                const val = ((hexVal(src[start + 3]) as i128) * 16) + (hexVal(src[start + 4]) as i128);
                _.pos = start + 6;
                return Token{
                    kind: TokenKind.IntLiteral,
                    span: Span.fromUsize(start, _.pos),
                    int_val: val,
                };
            }
            // \u{H+}
            if (esc == 'u' && start + 4 < len && src[start + 3] == '{') {
                let j = start + 4;
                const hex_start = j;
                while (j < len && isHexDigit(src[j])) : (j += 1) {}
                if (j > hex_start && j + 1 < len && src[j] == '}' && src[j + 1] == '\'') {
                    const parsed = parseIntRadix(src[hex_start..j], 16);
                    if (v := parsed) {
                        if (v >= 0 && v <= 0xFFFFFFFF) {
                            _.pos = j + 2;
                            return Token{
                                kind: TokenKind.IntLiteral,
                                span: Span.fromUsize(start, _.pos),
                                int_val: v,
                            };
                        }
                    }
                    _.pos = j + 2;
                    _.error_count += 1;
                    return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
                }
            }
            // Single escaped character: \n, \r, \t, \0, \\, \', or \<ascii>
            if (src[start + 3] == '\'') {
                let val: i128 = esc as i128;
                if (esc == 'n') {
                    val = '\n';
                } else if (esc == 'r') {
                    val = '\r';
                } else if (esc == 't') {
                    val = '\t';
                } else if (esc == '0') {
                    val = 0;
                } else if (esc == '\\') {
                    val = '\\';
                } else if (esc == '\'') {
                    val = '\'';
                }
                _.pos = start + 4;
                return Token{
                    kind: TokenKind.IntLiteral,
                    span: Span.fromUsize(start, _.pos),
                    int_val: val,
                };
            }
            _.pos += 1;
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
        }

        if (c1 == '\'') {
            _.pos += 1;
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
        }

        const seq_len = std.unicode.utf8ByteSequenceLength(c1) catch 0;
        if (seq_len > 0 && start + 1 + seq_len < len && src[start + 1 + seq_len] == '\'') {
            const cp_opt: u21? = std.unicode.utf8Decode(src[start + 1 .. start + 1 + seq_len]) catch null;
            if (cp := cp_opt) {
                _.pos = start + 2 + seq_len;
                return Token{
                    kind: TokenKind.IntLiteral,
                    span: Span.fromUsize(start, _.pos),
                    int_val: cp as i128,
                };
            }
        }

        _.pos += 1;
        _.error_count += 1;
        return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
    }

    fn lexNumber(*_, pool: *OwnedBytes): RaiiColError!Token {
        const src = _.source;
        const len = src.len;
        const start = _.pos;
        const b = src[start];

        // Leading-dot float: .[0-9][0-9_]*([eE][+-]?[0-9][0-9_]*)?
        if (b == '.') {
            let j = start + 1;
            while (j < len && (isDigit(src[j]) || src[j] == '_')) : (j += 1) {}
            if (exp_end := scanExponent(src, j)) {
                j = exp_end;
            }
            _.pos = j;
            if (fv := parseFloatStripped(src[start..j], pool)?) {
                return Token{
                    kind: TokenKind.FloatLiteral,
                    span: Span.fromUsize(start, j),
                    float_val: fv,
                };
            }
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, j));
        }

        // Prefixed base literals: 0x / 0b / 0o
        if (b == '0' && start + 2 < len) {
            const p = src[start + 1];
            const d = src[start + 2];
            if ((p == 'x' || p == 'X') && isHexDigit(d)) {
                let j = start + 3;
                while (j < len && (isHexDigit(src[j]) || src[j] == '_')) : (j += 1) {}
                const digits_end = j;
                if (j < len && src[j] == 'n') j += 1;
                _.pos = j;
                if (iv := parseIntRadix(src[start + 2 .. digits_end], 16)) {
                    return Token{
                        kind: TokenKind.IntLiteral,
                        span: Span.fromUsize(start, j),
                        int_val: iv,
                    };
                }
                _.error_count += 1;
                return Token.simple(TokenKind.Error, Span.fromUsize(start, j));
            }
            if ((p == 'b' || p == 'B') && (d == '0' || d == '1')) {
                let j = start + 3;
                while (j < len && (src[j] == '0' || src[j] == '1' || src[j] == '_')) : (j += 1) {}
                const digits_end = j;
                if (j < len && src[j] == 'n') j += 1;
                _.pos = j;
                if (iv := parseIntRadix(src[start + 2 .. digits_end], 2)) {
                    return Token{
                        kind: TokenKind.IntLiteral,
                        span: Span.fromUsize(start, j),
                        int_val: iv,
                    };
                }
                _.error_count += 1;
                return Token.simple(TokenKind.Error, Span.fromUsize(start, j));
            }
            if ((p == 'o' || p == 'O') && isOctDigit(d)) {
                let j = start + 3;
                while (j < len && (isOctDigit(src[j]) || src[j] == '_')) : (j += 1) {}
                const digits_end = j;
                if (j < len && src[j] == 'n') j += 1;
                _.pos = j;
                if (iv := parseIntRadix(src[start + 2 .. digits_end], 8)) {
                    return Token{
                        kind: TokenKind.IntLiteral,
                        span: Span.fromUsize(start, j),
                        int_val: iv,
                    };
                }
                _.error_count += 1;
                return Token.simple(TokenKind.Error, Span.fromUsize(start, j));
            }
        }

        // Decimal integer or float
        let j = start + 1;
        while (j < len && (isDigit(src[j]) || src[j] == '_')) : (j += 1) {}

        // Fractional float: [0-9][0-9_]*.[0-9][0-9_]*([eE][+-]?[0-9][0-9_]*)?
        if (j + 1 < len && src[j] == '.' && isDigit(src[j + 1])) {
            j += 2;
            while (j < len && (isDigit(src[j]) || src[j] == '_')) : (j += 1) {}
            if (exp_end := scanExponent(src, j)) {
                j = exp_end;
            }
            _.pos = j;
            if (fv := parseFloatStripped(src[start..j], pool)?) {
                return Token{
                    kind: TokenKind.FloatLiteral,
                    span: Span.fromUsize(start, j),
                    float_val: fv,
                };
            }
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, j));
        }

        // Exponent float: [0-9][0-9_]*[eE][+-]?[0-9][0-9_]*
        if (exp_end := scanExponent(src, j)) {
            _.pos = exp_end;
            if (fv := parseFloatStripped(src[start..exp_end], pool)?) {
                return Token{
                    kind: TokenKind.FloatLiteral,
                    span: Span.fromUsize(start, exp_end),
                    float_val: fv,
                };
            }
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, exp_end));
        }

        // Decimal integer with optional trailing 'n'
        const digits_end = j;
        if (j < len && src[j] == 'n') j += 1;
        _.pos = j;
        if (iv := parseIntRadix(src[start..digits_end], 10)) {
            return Token{
                kind: TokenKind.IntLiteral,
                span: Span.fromUsize(start, j),
                int_val: iv,
            };
        }
        _.error_count += 1;
        return Token.simple(TokenKind.Error, Span.fromUsize(start, j));
    }

    fn lexMultilineString(*_, pool: *OwnedBytes): RaiiColError!Token {
        const src = _.source;
        const len = src.len;
        const start = _.pos;
        const pool_start = pool.len as u32;

        // First line: \\[^\n]*
        let j = start + 2;
        while (j < len && src[j] != '\n') : (j += 1) {}
        appendEscapedMultilineSegment(pool, src[start + 2 .. j])?;
        _.pos = j;

        // Continuation lines: (\r?\n[ \t]*\\[^\n]*)*
        while (_.pos < len) {
            let k = _.pos;
            if (k < len && src[k] == '\r') k += 1;
            if (k < len && src[k] == '\n') {
                k += 1;
            } else {
                break;
            }
            while (k < len && (src[k] == ' ' || src[k] == '\t')) : (k += 1) {}
            if (k + 1 < len && src[k] == '\\' && src[k + 1] == '\\') {
                const content_start = k + 2;
                let line_end = content_start;
                while (line_end < len && src[line_end] != '\n') : (line_end += 1) {}
                pool.appendSlice("\\n")?;
                appendEscapedMultilineSegment(pool, src[content_start..line_end])?;
                _.pos = line_end;
            } else {
                break;
            }
        }

        const pool_end = pool.len as u32;
        return Token{
            kind: TokenKind.StringLiteral,
            span: Span.fromUsize(start, _.pos),
            data_start: pool_start,
            data_len: pool_end - pool_start,
            in_pool: true,
        };
    }

    pub fn nextToken(*_, pool: *OwnedBytes): RaiiColError!Token {
        _.skipWhitespaceAndComments();
        const src = _.source;
        const len = src.len;
        if (_.pos >= len) {
            return Token.eof(len as u32);
        }

        const start = _.pos;
        const b = src[start];

        // 1. Quoted Zig identifier @"..."
        if (b == '@' && start + 1 < len && src[start + 1] == '"') {
            let j = start + 2;
            let closed = false;
            while (j < len) {
                if (src[j] == '\\' && j + 1 < len) {
                    j += 2;
                    continue;
                }
                if (src[j] == '"') {
                    j += 1;
                    closed = true;
                    break;
                }
                j += 1;
            }
            if (closed) {
                _.pos = j;
                return Token{
                    kind: TokenKind.Ident,
                    span: Span.fromUsize(start, j),
                    data_start: start as u32,
                    data_len: (j - start) as u32,
                    in_pool: false,
                };
            }
        }

        // 2. Identifiers & keywords: ([a-zA-Z_] | #[a-zA-Z_] | $\{?[a-zA-Z0-9_]+\}?) ...
        let ident_cursor: usize? = null;
        if (isIdentStart(b)) {
            ident_cursor = start + 1;
        } else if (b == '#' && start + 1 < len && isIdentStart(src[start + 1])) {
            ident_cursor = start + 2;
        } else if (b == '$') {
            ident_cursor = scanDollarSegment(src, start);
        }

        if (cur_init := ident_cursor) {
            let cur = cur_init;
            while (cur < len) {
                if (isIdentChar(src[cur])) {
                    cur += 1;
                } else if (src[cur] == '$') {
                    if (np := scanDollarSegment(src, cur)) {
                        cur = np;
                    } else {
                        break;
                    }
                } else {
                    break;
                }
            }
            _.pos = cur;
            const word = src[start..cur];
            if (kw := matchKeyword(word)) {
                return Token.simple(kw, Span.fromUsize(start, cur));
            }
            return Token{
                kind: TokenKind.Ident,
                span: Span.fromUsize(start, cur),
                data_start: start as u32,
                data_len: (cur - start) as u32,
                in_pool: false,
            };
        }

        // 3. Numbers (decimal/hex/bin/oct int, float, or leading-dot float .[0-9]...)
        if (isDigit(b) || (b == '.' && start + 1 < len && isDigit(src[start + 1]))) {
            return _.lexNumber(pool);
        }

        // 4. Char literal -> IntLiteral
        if (b == '\'') {
            return _.lexCharLiteral();
        }

        // 5. Double-quoted string literal
        if (b == '"') {
            let j = start + 1;
            let closed = false;
            while (j < len) {
                if (src[j] == '\\' && j + 1 < len) {
                    j += 2;
                    continue;
                }
                if (src[j] == '"') {
                    closed = true;
                    break;
                }
                j += 1;
            }
            if (closed) {
                _.pos = j + 1;
                return Token{
                    kind: TokenKind.StringLiteral,
                    span: Span.fromUsize(start, j + 1),
                    data_start: (start + 1) as u32,
                    data_len: (j - (start + 1)) as u32,
                    in_pool: false,
                };
            }
            _.pos += 1;
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
        }

        // 6. Zig multiline string literal \\...
        if (b == '\\' && start + 1 < len && src[start + 1] == '\\') {
            return _.lexMultilineString(pool);
        }

        // 7. Backtick template string literal `...`
        if (b == '`') {
            let j = start + 1;
            let closed = false;
            while (j < len) {
                if (src[j] == '\\' && j + 1 < len) {
                    j += 2;
                    continue;
                }
                if (src[j] == '`') {
                    closed = true;
                    break;
                }
                j += 1;
            }
            if (closed) {
                _.pos = j + 1;
                return Token{
                    kind: TokenKind.TemplateStringRaw,
                    span: Span.fromUsize(start, j + 1),
                    data_start: (start + 1) as u32,
                    data_len: (j - (start + 1)) as u32,
                    in_pool: false,
                };
            }
            _.pos += 1;
            _.error_count += 1;
            return Token.simple(TokenKind.Error, Span.fromUsize(start, _.pos));
        }

        // 8. Multi-char & single-char operators and punctuation (longest match first)
        const b1: u8 = if (start + 1 < len) src[start + 1] else 0;
        const b2: u8 = if (start + 2 < len) src[start + 2] else 0;
        const b3: u8 = if (start + 3 < len) src[start + 3] else 0;

        switch (b) {
            '+' => {
                if (b1 == '%' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.WrappingAddAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '|' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.SaturatingAddAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '%') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.WrappingAdd, Span.fromUsize(start, _.pos));
                }
                if (b1 == '|') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.SaturatingAdd, Span.fromUsize(start, _.pos));
                }
                if (b1 == '+') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.PlusPlus, Span.fromUsize(start, _.pos));
                }
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.PlusAssign, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Plus, Span.fromUsize(start, _.pos));
            }
            '-' => {
                if (b1 == '%' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.WrappingSubAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '|' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.SaturatingSubAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '%') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.WrappingSub, Span.fromUsize(start, _.pos));
                }
                if (b1 == '|') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.SaturatingSub, Span.fromUsize(start, _.pos));
                }
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.MinusAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '>') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.Arrow, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Minus, Span.fromUsize(start, _.pos));
            }
            '*' => {
                if (b1 == '%' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.WrappingMulAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '|' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.SaturatingMulAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '%') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.WrappingMul, Span.fromUsize(start, _.pos));
                }
                if (b1 == '|') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.SaturatingMul, Span.fromUsize(start, _.pos));
                }
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.StarAssign, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Star, Span.fromUsize(start, _.pos));
            }
            '/' => {
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.SlashAssign, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Slash, Span.fromUsize(start, _.pos));
            }
            '%' => {
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.PercentAssign, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Percent, Span.fromUsize(start, _.pos));
            }
            '^' => {
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.CaretAssign, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Caret, Span.fromUsize(start, _.pos));
            }
            '~' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.Tilde, Span.fromUsize(start, _.pos));
            }
            '=' => {
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.Eq, Span.fromUsize(start, _.pos));
                }
                if (b1 == '>') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.FatArrow, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Assign, Span.fromUsize(start, _.pos));
            }
            '!' => {
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.NotEq, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Bang, Span.fromUsize(start, _.pos));
            }
            '<' => {
                if (b1 == '<' && b2 == '|' && b3 == '=') {
                    _.pos = start + 4;
                    return Token.simple(TokenKind.SaturatingShlAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '<' && b2 == '|') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.SaturatingShl, Span.fromUsize(start, _.pos));
                }
                if (b1 == '<' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.ShlAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '<') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.Shl, Span.fromUsize(start, _.pos));
                }
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.LessEq, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Less, Span.fromUsize(start, _.pos));
            }
            '>' => {
                if (b1 == '>' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.ShrAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '>') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.Shr, Span.fromUsize(start, _.pos));
                }
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.GreaterEq, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Greater, Span.fromUsize(start, _.pos));
            }
            '&' => {
                if (b1 == '&') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.AmpAmp, Span.fromUsize(start, _.pos));
                }
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.AmpAssign, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Ampersand, Span.fromUsize(start, _.pos));
            }
            '|' => {
                if (b1 == '|') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.PipePipe, Span.fromUsize(start, _.pos));
                }
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.PipeAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '>') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.Pipeline, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Pipe, Span.fromUsize(start, _.pos));
            }
            '?' => {
                if (b1 == '?' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.QuestionQuestionAssign, Span.fromUsize(start, _.pos));
                }
                if (b1 == '?') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.QuestionQuestion, Span.fromUsize(start, _.pos));
                }
                if (b1 == '.') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.QuestionDot, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Question, Span.fromUsize(start, _.pos));
            }
            '.' => {
                if (b1 == '.' && b2 == '.') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.DotDotDot, Span.fromUsize(start, _.pos));
                }
                if (b1 == '.' && b2 == '=') {
                    _.pos = start + 3;
                    return Token.simple(TokenKind.DotDotEq, Span.fromUsize(start, _.pos));
                }
                if (b1 == '.') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.DotDot, Span.fromUsize(start, _.pos));
                }
                if (b1 == '?') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.DotQuestion, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Dot, Span.fromUsize(start, _.pos));
            }
            '#' => {
                if (b1 == '{') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.HashLBrace, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Hash, Span.fromUsize(start, _.pos));
            }
            ':' => {
                if (b1 == '=') {
                    _.pos = start + 2;
                    return Token.simple(TokenKind.ColonAssign, Span.fromUsize(start, _.pos));
                }
                _.pos = start + 1;
                return Token.simple(TokenKind.Colon, Span.fromUsize(start, _.pos));
            }
            '(' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.LParen, Span.fromUsize(start, _.pos));
            }
            ')' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.RParen, Span.fromUsize(start, _.pos));
            }
            '{' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.LBrace, Span.fromUsize(start, _.pos));
            }
            '}' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.RBrace, Span.fromUsize(start, _.pos));
            }
            '[' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.LBracket, Span.fromUsize(start, _.pos));
            }
            ']' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.RBracket, Span.fromUsize(start, _.pos));
            }
            ',' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.Comma, Span.fromUsize(start, _.pos));
            }
            ';' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.Semicolon, Span.fromUsize(start, _.pos));
            }
            '@' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.At, Span.fromUsize(start, _.pos));
            }
            '$' => {
                _.pos = start + 1;
                return Token.simple(TokenKind.Dollar, Span.fromUsize(start, _.pos));
            }
            else => {
                const step = std.unicode.utf8ByteSequenceLength(b) catch 1;
                const end = if (start + step <= len) (start + step) else (start + 1);
                _.pos = end;
                _.error_count += 1;
                return Token.simple(TokenKind.Error, Span.fromUsize(start, end));
            }
        }
    }
}

/// Tokenize an entire source buffer into a contiguous `ManagedVec<Token>` + `OwnedBytes` string pool.
/// Always appends a terminal `Token.eof(source.len as u32)`.
pub fn tokenize(alloc: std.mem.Allocator, source: []const u8): RaiiColError!LexerOutput {
    let tokens = ManagedVec<Token>.init(alloc);
    let pool = OwnedBytes.init(alloc);

    // Heuristic pre-allocation: ~1 token per 5 source bytes
    const est_tokens = (source.len / 5) + 16;
    tokens.reserve(est_tokens)?;

    let lex = Lexer.init(source);
    while (true) {
        const tok = lex.nextToken(&pool)?;
        tokens.push(tok)?;
        if (tok.kind == TokenKind.Eof) {
            break;
        }
    }

    return LexerOutput{
        tokens: tokens,
        string_pool: pool,
        error_count: lex.error_count,
    };
}
