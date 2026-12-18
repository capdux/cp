// virtue/src/token.cp — Pure CP proc_macro-compatible TokenStream, TokenTree, Group, Ident, Punct, Literal, and Lexer.
// Provides the full token foundation for crates.io/virtue@0.0.19.

import { CpVec } from "cap:col";
import { VirtueError, VirtueResult, strEq, appendStr } from "./error.cp";

pub enum Delimiter {
    Parenthesis,
    Brace,
    Bracket,
    None,
}

pub enum Spacing {
    Alone,
    Joint,
}

pub enum TokenKind {
    Group,
    Ident,
    Punct,
    Literal,
}

pub struct Span {
    start: usize = 0;
    end: usize = 0;
    line: usize = 1;
    col: usize = 1;

    pub static fn callSite(): Span {
        return Span{ start: 0, end: 0, line: 1, col: 1 };
    }

    pub static fn new(start: usize, end: usize, line: usize, col: usize): Span {
        return Span{ start: start, end: end, line: line, col: col };
    }
}

pub struct TokenTree {
    kind: TokenKind = TokenKind.Ident;
    // For Ident / Literal: slice range in TokenArena.text
    text_start: usize = 0;
    text_len: usize = 0;
    // For Punct: ASCII char + spacing
    punct_char: u8 = 0;
    spacing: Spacing = Spacing.Alone;
    // For Group: delimiter + child stream range in TokenArena.stream_items
    delimiter: Delimiter = Delimiter.None;
    stream_start: usize = 0;
    stream_len: usize = 0;
    span: Span = Span{};

    pub fn isGroup(): bool {
        return _.kind == TokenKind.Group;
    }

    pub fn isIdent(): bool {
        return _.kind == TokenKind.Ident;
    }

    pub fn isPunct(): bool {
        return _.kind == TokenKind.Punct;
    }

    pub fn isLiteral(): bool {
        return _.kind == TokenKind.Literal;
    }

    pub fn isPunctChar(ch: u8): bool {
        return _.kind == TokenKind.Punct && _.punct_char == ch;
    }

    pub fn isDelim(d: Delimiter): bool {
        return _.kind == TokenKind.Group && _.delimiter == d;
    }
}

pub struct TokenArena {
    tokens: CpVec<TokenTree> = CpVec<TokenTree>.new();
    text: CpVec<u8> = CpVec<u8>.new();
    stream_items: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(): TokenArena {
        return TokenArena{
            tokens: CpVec<TokenTree>.new(),
            text: CpVec<u8>.new(),
            stream_items: CpVec<usize>.new(),
        };
    }

    pub fn allocText(*_, s: []const u8): [usize, usize] {
        const start = _.text.len;
        let i: usize = 0;
        while (i < s.len) {
            _.text.push(s[i]);
            i += 1;
        }
        return [start, s.len];
    }

    pub fn getToken(id: usize): TokenTree {
        if (id >= _.tokens.len) {
            return TokenTree{};
        }
        return _.tokens.at(id);
    }

    pub fn tokenText(id: usize): []const u8 {
        const t = _.getToken(id);
        if (t.kind == TokenKind.Ident || t.kind == TokenKind.Literal) {
            if (t.text_start + t.text_len <= _.text.len) {
                return _.text.asSlice()[t.text_start .. t.text_start + t.text_len];
            }
        }
        return "";
    }

    pub fn addIdent(*_, name: []const u8, span: Span): usize {
        const [start, len] = _.allocText(name);
        const id = _.tokens.len;
        _.tokens.push(TokenTree{
            kind: TokenKind.Ident,
            text_start: start,
            text_len: len,
            span: span,
        });
        return id;
    }

    pub fn addLiteral(*_, raw: []const u8, span: Span): usize {
        const [start, len] = _.allocText(raw);
        const id = _.tokens.len;
        _.tokens.push(TokenTree{
            kind: TokenKind.Literal,
            text_start: start,
            text_len: len,
            span: span,
        });
        return id;
    }

    pub fn addPunct(*_, ch: u8, spacing: Spacing, span: Span): usize {
        const id = _.tokens.len;
        _.tokens.push(TokenTree{
            kind: TokenKind.Punct,
            punct_char: ch,
            spacing: spacing,
            span: span,
        });
        return id;
    }

    pub fn addGroup(*_, delim: Delimiter, children: []const usize, span: Span): usize {
        const start = _.stream_items.len;
        let i: usize = 0;
        while (i < children.len) {
            _.stream_items.push(children[i]);
            i += 1;
        }
        const id = _.tokens.len;
        _.tokens.push(TokenTree{
            kind: TokenKind.Group,
            delimiter: delim,
            stream_start: start,
            stream_len: children.len,
            span: span,
        });
        return id;
    }

    pub fn groupChildren(group_id: usize): []const usize {
        const g = _.getToken(group_id);
        if (g.kind != TokenKind.Group) {
            return [];
        }
        if (g.stream_start + g.stream_len > _.stream_items.len) {
            return [];
        }
        return _.stream_items.asSlice()[g.stream_start .. g.stream_start + g.stream_len];
    }

    pub fn renderTokenInto(id: usize, out: *CpVec<u8>) {
        const t = _.getToken(id);
        match (t.kind) {
            TokenKind.Ident => appendStr(out, _.tokenText(id)),
            TokenKind.Literal => appendStr(out, _.tokenText(id)),
            TokenKind.Punct => out.push(t.punct_char),
            TokenKind.Group => {
                match (t.delimiter) {
                    Delimiter.Parenthesis => out.push('('),
                    Delimiter.Brace => out.push('{'),
                    Delimiter.Bracket => out.push('['),
                    Delimiter.None => {},
                }
                const kids = _.groupChildren(id);
                _.renderSliceInto(kids, out);
                match (t.delimiter) {
                    Delimiter.Parenthesis => out.push(')'),
                    Delimiter.Brace => out.push('}'),
                    Delimiter.Bracket => out.push(']'),
                    Delimiter.None => {},
                }
            },
        }
    }

    pub fn renderSliceInto(ids: []const usize, out: *CpVec<u8>) {
        let i: usize = 0;
        while (i < ids.len) {
            const id = ids[i];
            if (i > 0) {
                const prev = _.getToken(ids[i - 1]);
                const cur = _.getToken(id);
                if (needsSpaceBetween(prev, cur)) {
                    out.push(' ');
                }
            }
            _.renderTokenInto(id, out);
            i += 1;
        }
    }

    pub fn renderToString(ids: []const usize): CpVec<u8> {
        let out = CpVec<u8>.new();
        _.renderSliceInto(ids, *out);
        return out;
    }
}

fn needsSpaceBetween(prev: TokenTree, cur: TokenTree): bool {
    if (prev.kind == TokenKind.Punct && prev.spacing == Spacing.Joint) {
        return false;
    }
    if (prev.kind == TokenKind.Punct) {
        if (prev.punct_char == ':' || prev.punct_char == '.' || prev.punct_char == '&' || prev.punct_char == '#' || prev.punct_char == '\'' || prev.punct_char == '<') {
            return false;
        }
    }
    if (cur.kind == TokenKind.Punct) {
        if (cur.punct_char == ',' || cur.punct_char == ';' || cur.punct_char == ':' || cur.punct_char == '.' || cur.punct_char == '>' || cur.punct_char == '<') {
            return false;
        }
    }
    if (prev.kind == TokenKind.Ident && cur.kind == TokenKind.Group && cur.delimiter == Delimiter.Parenthesis) {
        return false;
    }
    return true;
}

pub struct TokenStream {
    items: CpVec<usize> = CpVec<usize>.new();

    pub static fn new(): TokenStream {
        return TokenStream{ items: CpVec<usize>.new() };
    }

    pub static fn fromSlice(ids: []const usize): TokenStream {
        let v = CpVec<usize>.withCapacity(ids.len);
        let i: usize = 0;
        while (i < ids.len) {
            v.push(ids[i]);
            i += 1;
        }
        return TokenStream{ items: v };
    }

    pub fn push(*_, id: usize) {
        _.items.push(id);
    }

    pub fn extend(*_, ids: []const usize) {
        let i: usize = 0;
        while (i < ids.len) {
            _.items.push(ids[i]);
            i += 1;
        }
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    pub fn asSlice(): []const usize {
        return _.items.asSlice();
    }

    pub fn toString(arena: TokenArena): CpVec<u8> {
        return arena.renderToString(_.items.asSlice());
    }
}

pub struct TokenCursor {
    items: []const usize = [];
    pos: usize = 0;

    pub static fn new(items: []const usize): TokenCursor {
        return TokenCursor{ items: items, pos: 0 };
    }

    pub fn isEof(): bool {
        return _.pos >= _.items.len;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.items.len) {
            return 0;
        }
        return _.items.len - _.pos;
    }

    pub fn peek(): usize? {
        if (_.pos >= _.items.len) {
            return null;
        }
        return _.items[_.pos];
    }

    pub fn peekNth(offset: usize): usize? {
        if (_.pos + offset >= _.items.len) {
            return null;
        }
        return _.items[_.pos + offset];
    }

    pub fn next(*_): usize? {
        if (_.pos >= _.items.len) {
            return null;
        }
        const id = _.items[_.pos];
        _.pos += 1;
        return id;
    }

    pub fn save(): usize {
        return _.pos;
    }

    pub fn restore(*_, saved: usize) {
        _.pos = saved;
    }
}

// ============================================================================
// Rust-compatible Lexer -> TokenStream
// ============================================================================

pub struct TokenLexer {
    src: []const u8 = "";
    pos: usize = 0;
    line: usize = 1;
    col: usize = 1;

    pub static fn new(src: []const u8): TokenLexer {
        return TokenLexer{ src: src, pos: 0, line: 1, col: 1 };
    }

    fn peek(): u8 {
        if (_.pos >= _.src.len) {
            return 0;
        }
        return _.src[_.pos];
    }

    fn peekAt(offset: usize): u8 {
        if (_.pos + offset >= _.src.len) {
            return 0;
        }
        return _.src[_.pos + offset];
    }

    fn advance(*_): u8 {
        if (_.pos >= _.src.len) {
            return 0;
        }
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
            const c = _.peek();
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                * = _.advance();
                continue;
            }
            if (c == '/' && _.peekAt(1) == '/') {
                while (_.pos < _.src.len && _.peek() != '\n') {
                    * = _.advance();
                }
                continue;
            }
            if (c == '/' && _.peekAt(1) == '*') {
                * = _.advance();
                * = _.advance();
                let depth: usize = 1;
                while (_.pos < _.src.len && depth > 0) {
                    if (_.peek() == '/' && _.peekAt(1) == '*') {
                        depth += 1;
                        * = _.advance();
                        * = _.advance();
                    } else if (_.peek() == '*' && _.peekAt(1) == '/') {
                        depth -= 1;
                        * = _.advance();
                        * = _.advance();
                    } else {
                        * = _.advance();
                    }
                }
                continue;
            }
            break;
        }
    }

    pub fn tokenize(*_, arena: *TokenArena): VirtueResult<TokenStream> {
        return _.lexUntil(arena, 0);
    }

    fn lexUntil(*_, arena: *TokenArena, closing: u8): VirtueResult<TokenStream> {
        let stream = TokenStream.new();
        while (true) {
            _.skipWhitespaceAndComments();
            if (_.pos >= _.src.len) {
                if (closing != 0) {
                    return VirtueResult<TokenStream>.fail(VirtueError.unexpectedEof("closing delimiter"));
                }
                return VirtueResult<TokenStream>.success(stream);
            }
            const c = _.peek();
            if (closing != 0 && c == closing) {
                * = _.advance();
                return VirtueResult<TokenStream>.success(stream);
            }
            const start = _.pos;
            const sline = _.line;
            const scol = _.col;

            if (c == '(' || c == '{' || c == '[') {
                * = _.advance();
                let delim = Delimiter.Parenthesis;
                let close_ch: u8 = ')';
                if (c == '{') {
                    delim = Delimiter.Brace;
                    close_ch = '}';
                } else if (c == '[') {
                    delim = Delimiter.Bracket;
                    close_ch = ']';
                }
                const inner_res = _.lexUntil(arena, close_ch);
                if (!inner_res.ok) {
                    return inner_res;
                }
                const gid = arena.addGroup(delim, inner_res.value.asSlice(), Span.new(start, _.pos, sline, scol));
                stream.push(gid);
                continue;
            }

            if (c == ')' || c == '}' || c == ']') {
                return VirtueResult<TokenStream>.fail(VirtueError.customAt("unmatched closing delimiter", sline, scol));
            }

            // String literal
            if (c == '"') {
                * = _.advance();
                while (_.pos < _.src.len) {
                    const sc = _.advance();
                    if (sc == '\\' && _.pos < _.src.len) {
                        * = _.advance();
                    } else if (sc == '"') {
                        break;
                    }
                }
                const lid = arena.addLiteral(_.src[start .. _.pos], Span.new(start, _.pos, sline, scol));
                stream.push(lid);
                continue;
            }

            // Raw identifier r#ident
            if (c == 'r' && _.peekAt(1) == '#' && isIdentStart(_.peekAt(2))) {
                * = _.advance();
                * = _.advance();
                while (_.pos < _.src.len && isIdentContinue(_.peek())) {
                    * = _.advance();
                }
                const iid = arena.addIdent(_.src[start .. _.pos], Span.new(start, _.pos, sline, scol));
                stream.push(iid);
                continue;
            }

            // Byte string b"..."
            if (c == 'b' && _.peekAt(1) == '"') {
                * = _.advance();
                * = _.advance();
                while (_.pos < _.src.len) {
                    const sc = _.advance();
                    if (sc == '\\' && _.pos < _.src.len) {
                        * = _.advance();
                    } else if (sc == '"') {
                        break;
                    }
                }
                const lid = arena.addLiteral(_.src[start .. _.pos], Span.new(start, _.pos, sline, scol));
                stream.push(lid);
                continue;
            }

            // Char literal vs lifetime ('a vs 'x')
            if (c == '\'') {
                if (_.peekAt(1) == '\\' || (_.peekAt(1) != 0 && _.peekAt(2) == '\'')) {
                    * = _.advance();
                    if (_.peek() == '\\' && _.pos + 1 < _.src.len) {
                        * = _.advance();
                        * = _.advance();
                    } else if (_.pos < _.src.len) {
                        * = _.advance();
                    }
                    if (_.peek() == '\'') {
                        * = _.advance();
                    }
                    const lid = arena.addLiteral(_.src[start .. _.pos], Span.new(start, _.pos, sline, scol));
                    stream.push(lid);
                    continue;
                }
                * = _.advance();
                const pid = arena.addPunct('\'', Spacing.Joint, Span.new(start, _.pos, sline, scol));
                stream.push(pid);
                continue;
            }

            // Identifier
            if (isIdentStart(c)) {
                while (_.pos < _.src.len && isIdentContinue(_.peek())) {
                    * = _.advance();
                }
                const iid = arena.addIdent(_.src[start .. _.pos], Span.new(start, _.pos, sline, scol));
                stream.push(iid);
                continue;
            }

            // Numeric literal
            if (c >= '0' && c <= '9') {
                while (_.pos < _.src.len) {
                    const nc = _.peek();
                    if (isIdentContinue(nc) || (nc == '.' && _.peekAt(1) >= '0' && _.peekAt(1) <= '9')) {
                        * = _.advance();
                    } else {
                        break;
                    }
                }
                const lid = arena.addLiteral(_.src[start .. _.pos], Span.new(start, _.pos, sline, scol));
                stream.push(lid);
                continue;
            }

            // Punctuation
            * = _.advance();
            let sp = Spacing.Alone;
            if (_.pos < _.src.len && isPunctChar(_.peek())) {
                sp = Spacing.Joint;
            }
            const pid = arena.addPunct(c, sp, Span.new(start, _.pos, sline, scol));
            stream.push(pid);
        }
        return VirtueResult<TokenStream>.success(stream);
    }
}

pub fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

pub fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

pub fn isPunctChar(c: u8): bool {
    if (c == '!' || c == '#' || c == '$' || c == '%' || c == '&' || c == '*' || c == '+') {
        return true;
    }
    if (c == ',' || c == '-' || c == '.' || c == '/' || c == ':' || c == ';' || c == '<') {
        return true;
    }
    if (c == '=' || c == '>' || c == '?' || c == '@' || c == '^' || c == '|' || c == '~') {
        return true;
    }
    return false;
}

pub fn parseTokenStream(arena: *TokenArena, src: []const u8): VirtueResult<TokenStream> {
    let lexer = TokenLexer.new(src);
    return lexer.tokenize(arena);
}
