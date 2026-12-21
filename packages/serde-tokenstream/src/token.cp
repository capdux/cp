// serde_tokenstream::token — proc_macro2 TokenStream, TokenTree, Ident, Punct, Literal, Group & Lexer
const std = @import("std");
import { SerdeTokenStreamError, Span } from "./error.cp";

/// Delimiter wrapping a `Group` token tree (`()`, `{}`, `[]`, or implicit `None`).
pub const Delimiter = enum {
    Parenthesis,
    Brace,
    Bracket,
    None,

    pub fn openChar(): u8 {
        return switch (_) {
            .Parenthesis => '(',
            .Brace => '{',
            .Bracket => '[',
            .None => 0,
        };
    }

    pub fn closeChar(): u8 {
        return switch (_) {
            .Parenthesis => ')',
            .Brace => '}',
            .Bracket => ']',
            .None => 0,
        };
    }

    pub static fn fromOpenChar(ch: u8): Delimiter? {
        return switch (ch) {
            '(' => .Parenthesis,
            '{' => .Brace,
            '[' => .Bracket,
            else => null,
        };
    }
};

/// Punctuation spacing (`Joint` when immediately followed by another punct character).
pub const Spacing = enum {
    Alone,
    Joint,
};

/// Identifier token (`foo`, `r#type`, `true`, etc.).
pub struct Ident {
    pub name: []u8,
    pub is_raw: bool,
    pub span: Span,

    pub static fn init(allocator: std.mem.Allocator, name: []const u8, span: Span): !Ident {
        const is_raw = std.mem.startsWith(u8, name, "r#");
        const clean = if (is_raw) name[2..] else name;
        return .{
            .name = try unsafe { allocator.dupe(u8, clean) },
            .is_raw = is_raw,
            .span = span,
        };
    }

    pub fn asStr(): []const u8 {
        return _.name;
    }

    pub fn clone(allocator: std.mem.Allocator): !Ident {
        return .{
            .name = try unsafe { allocator.dupe(u8, _.name) },
            .is_raw = _.is_raw,
            .span = _.span,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Punctuation character token.
pub struct Punct {
    pub ch: u8,
    pub spacing: Spacing,
    pub span: Span,

    pub static fn init(ch: u8, spacing: Spacing, span: Span): Punct {
        return .{ .ch = ch, .spacing = spacing, .span = span };
    }
}

/// Classification of a Rust literal token.
pub const LiteralKind = enum {
    Int,
    Float,
    Str,
    RawStr,
    ByteStr,
    Char,
    ByteChar,
};

/// Literal token preserving raw source lexeme + kind + span.
pub struct Literal {
    pub kind: LiteralKind,
    pub raw: []u8,
    pub span: Span,

    pub static fn init(allocator: std.mem.Allocator, kind: LiteralKind, raw: []const u8, span: Span): !Literal {
        return .{
            .kind = kind,
            .raw = try unsafe { allocator.dupe(u8, raw) },
            .span = span,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !Literal {
        return .{
            .kind = _.kind,
            .raw = try unsafe { allocator.dupe(u8, _.raw) },
            .span = _.span,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.raw); }
    }
}

/// Delimited group of nested `TokenTree` items.
pub struct Group {
    pub delimiter: Delimiter,
    pub stream: TokenStream,
    pub span: Span,

    pub fn clone(allocator: std.mem.Allocator): !Group {
        return .{
            .delimiter = _.delimiter,
            .stream = try _.stream.clone(allocator),
            .span = _.span,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.stream.deinit(allocator);
    }
}

/// Single element of a `TokenStream`.
pub const TokenTree = union(enum) {
    group: Group,
    ident: Ident,
    punct: Punct,
    literal: Literal,

    pub fn span(): Span {
        return switch (_) {
            .group => |g| g.span,
            .ident => |id| id.span,
            .punct => |p| p.span,
            .literal => |lit| lit.span,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !TokenTree {
        return switch (_) {
            .group => |g| .{ .group = try g.clone(allocator) },
            .ident => |id| .{ .ident = try id.clone(allocator) },
            .punct => |p| .{ .punct = p },
            .literal => |lit| .{ .literal = try lit.clone(allocator) },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .group => |*g| g.deinit(allocator),
            .ident => |*id| id.deinit(allocator),
            .punct => {},
            .literal => |*lit| lit.deinit(allocator),
        }
    }
};

/// Ordered sequence of `TokenTree` elements (`proc_macro2::TokenStream`).
pub struct TokenStream {
    pub trees: std.ArrayList(TokenTree),

    pub static fn empty(): TokenStream {
        return .{ .trees = .empty };
    }

    pub fn push(*_, allocator: std.mem.Allocator, tree: TokenTree): !void {
        try _.trees.append(allocator, tree);
    }

    pub fn len(): usize {
        return _.trees.items.len;
    }

    pub fn isEmpty(): bool {
        return _.trees.items.len == 0;
    }

    pub fn clone(allocator: std.mem.Allocator): !TokenStream {
        let out = TokenStream.empty();
        errdefer out.deinit(allocator);
        for (tt of _.trees.items) {
            try out.push(allocator, try tt.clone(allocator));
        }
        return out;
    }

    /// Render the `TokenStream` back to readable Rust-like token text.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        try _.writeToBuffer(allocator, &buf);
        return try buf.toOwnedSlice(allocator);
    }

    pub fn writeToBuffer(allocator: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
        let idx: usize = 0;
        while (idx < _.trees.items.len) : (idx += 1) {
            if (idx > 0) {
                const prev = _.trees.items[idx - 1];
                let need_space = true;
                switch (prev) {
                    .punct => |p| {
                        if (p.spacing == .Joint) need_space = false;
                    },
                    else => {},
                }
                if (need_space) try buf.append(allocator, ' ');
            }
            const tt = _.trees.items[idx];
            switch (tt) {
                .ident => |id| {
                    if (id.is_raw) try buf.appendSlice(allocator, "r#");
                    try buf.appendSlice(allocator, id.name);
                },
                .punct => |p| {
                    try buf.append(allocator, p.ch);
                },
                .literal => |lit| {
                    try buf.appendSlice(allocator, lit.raw);
                },
                .group => |g| {
                    const oc = g.delimiter.openChar();
                    const cc = g.delimiter.closeChar();
                    if (oc != 0) try buf.append(allocator, oc);
                    try g.stream.writeToBuffer(allocator, buf);
                    if (cc != 0) try buf.append(allocator, cc);
                },
            }
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.trees.items.len) : (i += 1) {
            _.trees.items[i].deinit(allocator);
        }
        _.trees.deinit(allocator);
    }
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '_';
}

fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) or (c >= '0' and c <= '9');
}

fn isPunctChar(c: u8): bool {
    return switch (c) {
        '!', '#', '$', '%', '&', '*', '+', ',', '-', '.', '/', ':', ';', '<', '=', '>', '?', '@', '^', '|', '~' => true,
        else => false,
    };
}

/// Stateful Rust proc-macro lexer converting UTF-8 source text into a nested `TokenStream`.
pub struct Lexer {
    pub src: []const u8,
    pub pos: usize = 0,
    pub line: u32 = 1,
    pub col: u32 = 1,

    pub static fn init(src: []const u8): Lexer {
        return .{ .src = src, .pos = 0, .line = 1, .col = 1 };
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn peekAt(offset: usize): u8? {
        if (_.pos + offset >= _.src.len) return null;
        return _.src[_.pos + offset];
    }

    fn advance(*_): u8? {
        if (_.pos >= _.src.len) return null;
        const c = _.src[_.pos];
        _.pos += 1;
        if (c == '\n') {
            _.line += 1;
            _.col = 1;
        } else {
            _.col += 1;
        }
        return c;
    }

    fn skipWhitespaceAndComments(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' or c == '\t' or c == '\r' or c == '\n') {
                * = _.advance();
            } else if (c == '/' and _.peekAt(1) == '/') {
                while (_.pos < _.src.len and _.src[_.pos] != '\n') {
                    * = _.advance();
                }
            } else if (c == '/' and _.peekAt(1) == '*') {
                * = _.advance();
                * = _.advance();
                let depth: usize = 1;
                while (_.pos < _.src.len and depth > 0) {
                    if (_.src[_.pos] == '/' and _.peekAt(1) == '*') {
                        * = _.advance();
                        * = _.advance();
                        depth += 1;
                    } else if (_.src[_.pos] == '*' and _.peekAt(1) == '/') {
                        * = _.advance();
                        * = _.advance();
                        depth -= 1;
                    } else {
                        * = _.advance();
                    }
                }
            } else {
                break;
            }
        }
    }

    pub fn lexStream(*_, allocator: std.mem.Allocator, stop_char: u8?): !TokenStream {
        let stream = TokenStream.empty();
        errdefer stream.deinit(allocator);

        while (true) {
            _.skipWhitespaceAndComments();
            const ch = _.peek() orelse {
                if (stop_char != null) return SerdeTokenStreamError.UnclosedDelimiter;
                break;
            };

            if (sc := stop_char) {
                if (ch == sc) {
                    * = _.advance();
                    break;
                }
            }

            if (ch == ')' or ch == '}' or ch == ']') {
                return SerdeTokenStreamError.UnexpectedToken;
            }

            const start_pos = _.pos;
            const start_line = _.line;
            const start_col = _.col;

            if (delim := Delimiter.fromOpenChar(ch)) {
                * = _.advance();
                const inner = try _.lexStream(allocator, delim.closeChar());
                const sp = Span.init(start_pos, _.pos, start_line, start_col);
                try stream.push(allocator, .{ .group = .{ .delimiter = delim, .stream = inner, .span = sp } });
                continue;
            }

            // Raw string literal: r"..." or r#"..."#
            if (ch == 'r' and (_.peekAt(1) == '"' or _.peekAt(1) == '#')) {
                const raw_lit = try _.lexRawString(allocator, start_pos, start_line, start_col);
                try stream.push(allocator, .{ .literal = raw_lit });
                continue;
            }

            // Byte string literal: b"..." or byte char b'...'
            if (ch == 'b' and (_.peekAt(1) == '"' or _.peekAt(1) == '\'')) {
                * = _.advance();
                if (_.peek() == '"') {
                    const lit = try _.lexQuoted(allocator, '"', .ByteStr, start_pos, start_line, start_col);
                    try stream.push(allocator, .{ .literal = lit });
                } else {
                    const lit = try _.lexQuoted(allocator, '\'', .ByteChar, start_pos, start_line, start_col);
                    try stream.push(allocator, .{ .literal = lit });
                }
                continue;
            }

            // String literal: "..."
            if (ch == '"') {
                const lit = try _.lexQuoted(allocator, '"', .Str, start_pos, start_line, start_col);
                try stream.push(allocator, .{ .literal = lit });
                continue;
            }

            // Char literal: '...'
            if (ch == '\'') {
                const lit = try _.lexQuoted(allocator, '\'', .Char, start_pos, start_line, start_col);
                try stream.push(allocator, .{ .literal = lit });
                continue;
            }

            // Number literal
            if (ch >= '0' and ch <= '9') {
                const lit = try _.lexNumber(allocator, start_pos, start_line, start_col);
                try stream.push(allocator, .{ .literal = lit });
                continue;
            }

            // Raw identifier r#foo or normal identifier
            if (isIdentStart(ch)) {
                if (ch == 'r' and _.peekAt(1) == '#' and _.peekAt(2) != null and isIdentStart(_.peekAt(2).?)) {
                    * = _.advance();
                    * = _.advance();
                }
                while (nc := _.peek()) {
                    if (!isIdentContinue(nc)) break;
                    * = _.advance();
                }
                const sp = Span.init(start_pos, _.pos, start_line, start_col);
                const id = try Ident.init(allocator, _.src[start_pos.._.pos], sp);
                try stream.push(allocator, .{ .ident = id });
                continue;
            }

            // Punctuation
            if (isPunctChar(ch)) {
                * = _.advance();
                const next_is_punct = if (nc := _.peek()) isPunctChar(nc) else false;
                const spacing: Spacing = if (next_is_punct) .Joint else .Alone;
                const sp = Span.init(start_pos, _.pos, start_line, start_col);
                try stream.push(allocator, .{ .punct = Punct.init(ch, spacing, sp) });
                continue;
            }

            return SerdeTokenStreamError.UnexpectedToken;
        }

        return stream;
    }

    fn lexQuoted(*_, allocator: std.mem.Allocator, quote: u8, kind: LiteralKind, start_pos: usize, start_line: u32, start_col: u32): !Literal {
        * = _.advance(); // opening quote
        while (c := _.advance()) {
            if (c == '\\') {
                if (_.advance() == null) return SerdeTokenStreamError.InvalidLiteral;
                continue;
            }
            if (c == quote) {
                const sp = Span.init(start_pos, _.pos, start_line, start_col);
                return try Literal.init(allocator, kind, _.src[start_pos.._.pos], sp);
            }
        }
        return SerdeTokenStreamError.InvalidLiteral;
    }

    fn lexRawString(*_, allocator: std.mem.Allocator, start_pos: usize, start_line: u32, start_col: u32): !Literal {
        * = _.advance(); // 'r'
        let hashes: usize = 0;
        while (_.peek() == '#') {
            * = _.advance();
            hashes += 1;
        }
        if (_.peek() != '"') return SerdeTokenStreamError.InvalidLiteral;
        * = _.advance(); // opening '"'

        while (c := _.advance()) {
            if (c == '"') {
                let matched: usize = 0;
                while (matched < hashes and _.peek() == '#') {
                    * = _.advance();
                    matched += 1;
                }
                if (matched == hashes) {
                    const sp = Span.init(start_pos, _.pos, start_line, start_col);
                    return try Literal.init(allocator, .RawStr, _.src[start_pos.._.pos], sp);
                }
            }
        }
        return SerdeTokenStreamError.InvalidLiteral;
    }

    fn lexNumber(*_, allocator: std.mem.Allocator, start_pos: usize, start_line: u32, start_col: u32): !Literal {
        let is_float = false;
        if (_.peek() == '0' and (_.peekAt(1) == 'x' or _.peekAt(1) == 'X' or _.peekAt(1) == 'b' or _.peekAt(1) == 'B' or _.peekAt(1) == 'o' or _.peekAt(1) == 'O')) {
            * = _.advance();
            * = _.advance();
            while (c := _.peek()) {
                if ((c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F') or c == '_') {
                    * = _.advance();
                } else {
                    break;
                }
            }
        } else {
            while (c := _.peek()) {
                if ((c >= '0' and c <= '9') or c == '_') {
                    * = _.advance();
                } else {
                    break;
                }
            }
            if (_.peek() == '.' and _.peekAt(1) != null and _.peekAt(1).? >= '0' and _.peekAt(1).? <= '9') {
                is_float = true;
                * = _.advance();
                while (c := _.peek()) {
                    if ((c >= '0' and c <= '9') or c == '_') {
                        * = _.advance();
                    } else {
                        break;
                    }
                }
            }
            if (_.peek() == 'e' or _.peek() == 'E') {
                is_float = true;
                * = _.advance();
                if (_.peek() == '+' or _.peek() == '-') * = _.advance();
                while (c := _.peek()) {
                    if ((c >= '0' and c <= '9') or c == '_') {
                        * = _.advance();
                    } else {
                        break;
                    }
                }
            }
        }
        // Optional type suffix like i32, u64, f64, usize
        while (c := _.peek()) {
            if (isIdentContinue(c)) {
                if (c == 'f') is_float = true;
                * = _.advance();
            } else {
                break;
            }
        }
        const sp = Span.init(start_pos, _.pos, start_line, start_col);
        return try Literal.init(allocator, if (is_float) .Float else .Int, _.src[start_pos.._.pos], sp);
    }
}

/// Tokenize a Rust attribute/macro string into a `TokenStream`.
pub fn tokenize(allocator: std.mem.Allocator, input: []const u8): !TokenStream {
    let lexer = Lexer.init(input);
    return try lexer.lexStream(allocator, null);
}
