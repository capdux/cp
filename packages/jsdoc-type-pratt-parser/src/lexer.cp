const std = @import("std");
import { QuoteStyle } from "./ast.cp";

pub enum TokenKind {
    eof,
    identifier,
    number_tok,
    string_tok,
    template_tok,
    lparen,
    rparen,
    lbrace,
    rbrace,
    lbracket,
    rbracket,
    langle,
    rangle,
    comma,
    colon,
    semicolon,
    pipe,
    amp,
    question,
    bang,
    equals,
    star,
    dot,
    dot_dot_dot,
    arrow,
    tilde,
    hash,
    minus,
    slash,
    kw_function,
    kw_new,
    kw_typeof,
    kw_keyof,
    kw_readonly,
    kw_import,
    kw_infer,
    kw_is,
    kw_asserts,
    kw_extends,
    kw_in,
    kw_null,
    kw_undefined,
    kw_unique,
    kw_symbol,
    kw_module,
    kw_event,
    kw_external,
}

pub struct Token {
    kind: TokenKind,
    text: []const u8,
    quote: QuoteStyle = .none,
    start: usize = 0,
    end: usize = 0,
    line: usize = 1,
    col: usize = 1,
}

pub fn tokenToString(kind: TokenKind): []const u8 {
    return switch (kind) {
        .eof => "EOF",
        .identifier => "Identifier",
        .number_tok => "Number",
        .string_tok => "StringValue",
        .template_tok => "TemplateLiteral",
        .lparen => "(",
        .rparen => ")",
        .lbrace => "{",
        .rbrace => "}",
        .lbracket => "[",
        .rbracket => "]",
        .langle => "<",
        .rangle => ">",
        .comma => ",",
        .colon => ":",
        .semicolon => ";",
        .pipe => "|",
        .amp => "&",
        .question => "?",
        .bang => "!",
        .equals => "=",
        .star => "*",
        .dot => ".",
        .dot_dot_dot => "...",
        .arrow => "=>",
        .tilde => "~",
        .hash => "#",
        .minus => "-",
        .slash => "/",
        .kw_function => "function",
        .kw_new => "new",
        .kw_typeof => "typeof",
        .kw_keyof => "keyof",
        .kw_readonly => "readonly",
        .kw_import => "import",
        .kw_infer => "infer",
        .kw_is => "is",
        .kw_asserts => "asserts",
        .kw_extends => "extends",
        .kw_in => "in",
        .kw_null => "null",
        .kw_undefined => "undefined",
        .kw_unique => "unique",
        .kw_symbol => "symbol",
        .kw_module => "module",
        .kw_event => "event",
        .kw_external => "external",
    };
}

pub fn isKeywordToken(kind: TokenKind): bool {
    return switch (kind) {
        .kw_function, .kw_new, .kw_typeof, .kw_keyof, .kw_readonly,
        .kw_import, .kw_infer, .kw_is, .kw_asserts, .kw_extends,
        .kw_in, .kw_null, .kw_undefined, .kw_unique, .kw_symbol,
        .kw_module, .kw_event, .kw_external => true,
        else => false,
    };
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || c >= 0x80;
}

fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9') || c == '-';
}

fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isHexDigit(c: u8): bool {
    return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn classifyKeyword(text: []const u8): TokenKind {
    if (std.mem.eql(u8, text, "function")) return .kw_function;
    if (std.mem.eql(u8, text, "new")) return .kw_new;
    if (std.mem.eql(u8, text, "typeof")) return .kw_typeof;
    if (std.mem.eql(u8, text, "keyof")) return .kw_keyof;
    if (std.mem.eql(u8, text, "readonly")) return .kw_readonly;
    if (std.mem.eql(u8, text, "import")) return .kw_import;
    if (std.mem.eql(u8, text, "infer")) return .kw_infer;
    if (std.mem.eql(u8, text, "is")) return .kw_is;
    if (std.mem.eql(u8, text, "asserts")) return .kw_asserts;
    if (std.mem.eql(u8, text, "extends")) return .kw_extends;
    if (std.mem.eql(u8, text, "in")) return .kw_in;
    if (std.mem.eql(u8, text, "null")) return .kw_null;
    if (std.mem.eql(u8, text, "undefined")) return .kw_undefined;
    if (std.mem.eql(u8, text, "unique")) return .kw_unique;
    if (std.mem.eql(u8, text, "symbol")) return .kw_symbol;
    if (std.mem.eql(u8, text, "module")) return .kw_module;
    if (std.mem.eql(u8, text, "event")) return .kw_event;
    if (std.mem.eql(u8, text, "external")) return .kw_external;
    return .identifier;
}

pub struct Lexer {
    source: []const u8,
    pos: usize = 0,
    line: usize = 1,
    col: usize = 1,
    allowHyphenInIdent: bool = false,

    pub static fn init(source: []const u8, allowHyphenInIdent: bool): Lexer {
        return Lexer{
            source: source,
            pos: 0,
            line: 1,
            col: 1,
            allowHyphenInIdent: allowHyphenInIdent,
        };
    }

    fn advanceChar(*_): u8 {
        const c = _.source[_.pos];
        _.pos += 1;
        if (c == '\n') {
            _.line += 1;
            _.col = 1;
        } else {
            _.col += 1;
        }
        return c;
    }

    fn skipWhitespace(*_) {
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                * = _.advanceChar();
            } else if (c == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '*') {
                * = _.advanceChar();
                * = _.advanceChar();
                while (_.pos + 1 < _.source.len && !(_.source[_.pos] == '*' && _.source[_.pos + 1] == '/')) {
                    * = _.advanceChar();
                }
                if (_.pos + 1 < _.source.len) {
                    * = _.advanceChar();
                    * = _.advanceChar();
                }
            } else if (c == '/' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '/') {
                while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                    * = _.advanceChar();
                }
            } else {
                break;
            }
        }
    }

    fn scanQuoted(*_, quoteChar: u8, style: QuoteStyle): !Token {
        const start = _.pos;
        const line = _.line;
        const col = _.col;
        * = _.advanceChar(); // opening quote
        const innerStart = _.pos;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '\\' && _.pos + 1 < _.source.len) {
                * = _.advanceChar();
                * = _.advanceChar();
                continue;
            }
            if (c == quoteChar) {
                const innerEnd = _.pos;
                * = _.advanceChar();
                return Token{
                    kind: if (style == .backtick) .template_tok else .string_tok,
                    text: _.source[innerStart..innerEnd],
                    quote: style,
                    start: start,
                    end: _.pos,
                    line: line,
                    col: col,
                };
            }
            * = _.advanceChar();
        }
        return error.UnterminatedString;
    }

    fn scanNumber(*_): Token {
        const start = _.pos;
        const line = _.line;
        const col = _.col;
        if (_.source[_.pos] == '-') * = _.advanceChar();

        if (_.pos + 1 < _.source.len && _.source[_.pos] == '0' &&
            (_.source[_.pos + 1] == 'x' || _.source[_.pos + 1] == 'X')) {
            * = _.advanceChar();
            * = _.advanceChar();
            while (_.pos < _.source.len && (isHexDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
                * = _.advanceChar();
            }
        } else if (_.pos + 1 < _.source.len && _.source[_.pos] == '0' &&
            (_.source[_.pos + 1] == 'b' || _.source[_.pos + 1] == 'B' || _.source[_.pos + 1] == 'o' || _.source[_.pos + 1] == 'O')) {
            * = _.advanceChar();
            * = _.advanceChar();
            while (_.pos < _.source.len && (isDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
                * = _.advanceChar();
            }
        } else {
            while (_.pos < _.source.len && (isDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
                * = _.advanceChar();
            }
            if (_.pos + 1 < _.source.len && _.source[_.pos] == '.' && isDigit(_.source[_.pos + 1])) {
                * = _.advanceChar();
                while (_.pos < _.source.len && (isDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
                    * = _.advanceChar();
                }
            }
            if (_.pos < _.source.len && (_.source[_.pos] == 'e' || _.source[_.pos] == 'E')) {
                * = _.advanceChar();
                if (_.pos < _.source.len && (_.source[_.pos] == '+' || _.source[_.pos] == '-')) {
                    * = _.advanceChar();
                }
                while (_.pos < _.source.len && isDigit(_.source[_.pos])) {
                    * = _.advanceChar();
                }
            }
        }
        if (_.pos < _.source.len && _.source[_.pos] == 'n') {
            * = _.advanceChar(); // BigInt suffix
        }
        return Token{
            kind: .number_tok,
            text: _.source[start.._.pos],
            start: start,
            end: _.pos,
            line: line,
            col: col,
        };
    }

    fn scanIdent(*_): Token {
        const start = _.pos;
        const line = _.line;
        const col = _.col;
        * = _.advanceChar();
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (isIdentStart(c) || isDigit(c) || (_.allowHyphenInIdent && c == '-')) {
                * = _.advanceChar();
            } else {
                break;
            }
        }
        const text = _.source[start.._.pos];
        return Token{
            kind: classifyKeyword(text),
            text: text,
            start: start,
            end: _.pos,
            line: line,
            col: col,
        };
    }

    pub fn nextToken(*_): !Token {
        _.skipWhitespace();
        if (_.pos >= _.source.len) {
            return Token{
                kind: .eof,
                text: "",
                start: _.pos,
                end: _.pos,
                line: _.line,
                col: _.col,
            };
        }

        const start = _.pos;
        const line = _.line;
        const col = _.col;
        const c = _.source[_.pos];

        if (c == '\'') return try _.scanQuoted('\'', .single);
        if (c == '"') return try _.scanQuoted('"', .double);
        if (c == '`') return try _.scanQuoted('`', .backtick);

        if (isDigit(c)) return _.scanNumber();
        if (c == '-' && _.pos + 1 < _.source.len && isDigit(_.source[_.pos + 1])) {
            return _.scanNumber();
        }
        if (isIdentStart(c)) return _.scanIdent();

        // Multi-char punctuation
        if (c == '.' && _.pos + 2 < _.source.len && _.source[_.pos + 1] == '.' && _.source[_.pos + 2] == '.') {
            * = _.advanceChar();
            * = _.advanceChar();
            * = _.advanceChar();
            return Token{ kind: .dot_dot_dot, text: "...", start: start, end: _.pos, line: line, col: col };
        }
        if (c == '=' && _.pos + 1 < _.source.len && _.source[_.pos + 1] == '>') {
            * = _.advanceChar();
            * = _.advanceChar();
            return Token{ kind: .arrow, text: "=>", start: start, end: _.pos, line: line, col: col };
        }

        * = _.advanceChar();
        const tokText = _.source[start.._.pos];
        const kind: TokenKind = switch (c) {
            '(' => .lparen,
            ')' => .rparen,
            '{' => .lbrace,
            '}' => .rbrace,
            '[' => .lbracket,
            ']' => .rbracket,
            '<' => .langle,
            '>' => .rangle,
            ',' => .comma,
            ':' => .colon,
            ';' => .semicolon,
            '|' => .pipe,
            '&' => .amp,
            '?' => .question,
            '!' => .bang,
            '=' => .equals,
            '*' => .star,
            '.' => .dot,
            '~' => .tilde,
            '#' => .hash,
            '-' => .minus,
            '/' => .slash,
            else => return error.UnexpectedCharacter,
        };
        return Token{ kind: kind, text: tokText, start: start, end: _.pos, line: line, col: col };
    }

    pub fn tokenizeAll(*_, allocator: std.mem.Allocator): ![]Token {
        let list = std.ArrayList(Token).empty;
        errdefer list.deinit(allocator);
        while (true) {
            const tok = try _.nextToken();
            try list.append(allocator, tok);
            if (tok.kind == .eof) break;
        }
        return try list.toOwnedSlice(allocator);
    }
}
