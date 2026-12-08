// W3C XPath 1.0 Lexical Scanner (Section 3.7) with operator/NCName disambiguation.

const std = @import("std");
import { XPathError } from "./types.cp";

pub const TokenKind = enum(u8) {
    Eof = 0,
    LParen,
    RParen,
    LBracket,
    RBracket,
    Dot,
    DotDot,
    At,
    Comma,
    DoubleColon,
    Slash,
    DoubleSlash,
    Pipe,
    Plus,
    Minus,
    Eq,
    Neq,
    Lt,
    Lte,
    Gt,
    Gte,
    Star,
    OpMul,
    OpAnd,
    OpOr,
    OpMod,
    OpDiv,
    Literal,
    Number,
    NameTest,
    AxisName,
    NodeType,
    FunctionName,
    VarRef,
};

pub struct Token {
    kind: TokenKind,
    text: []const u8,
    pos: usize,
}

pub fn isWhitespace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\n' or c == '\r';
}

pub fn isNameStartChar(c: u8): bool {
    return (c >= 'A' and c <= 'Z') or (c >= 'a' and c <= 'z') or c == '_' or c >= 0x80;
}

pub fn isNameChar(c: u8): bool {
    return isNameStartChar(c) or (c >= '0' and c <= '9') or c == '-' or c == '.';
}

pub fn isNodeTypeName(name: []const u8): bool {
    return std.mem.eql(u8, name, "comment") or
        std.mem.eql(u8, name, "text") or
        std.mem.eql(u8, name, "processing-instruction") or
        std.mem.eql(u8, name, "node");
}

pub fn isAxisName(name: []const u8): bool {
    return std.mem.eql(u8, name, "ancestor") or
        std.mem.eql(u8, name, "ancestor-or-self") or
        std.mem.eql(u8, name, "attribute") or
        std.mem.eql(u8, name, "child") or
        std.mem.eql(u8, name, "descendant") or
        std.mem.eql(u8, name, "descendant-or-self") or
        std.mem.eql(u8, name, "following") or
        std.mem.eql(u8, name, "following-sibling") or
        std.mem.eql(u8, name, "namespace") or
        std.mem.eql(u8, name, "parent") or
        std.mem.eql(u8, name, "preceding") or
        std.mem.eql(u8, name, "preceding-sibling") or
        std.mem.eql(u8, name, "self");
}

/// Returns true when the preceding token allows an operator name (`and`/`or`/`mod`/`div`/`*`)
/// per W3C XPath 1.0 Section 3.7 lexical disambiguation rule.
fn prevAllowsOperator(prev: TokenKind?): bool {
    if (p := prev) {
        return p != TokenKind.At and
            p != TokenKind.DoubleColon and
            p != TokenKind.LParen and
            p != TokenKind.LBracket and
            p != TokenKind.Comma and
            p != TokenKind.Slash and
            p != TokenKind.DoubleSlash and
            p != TokenKind.Pipe and
            p != TokenKind.Plus and
            p != TokenKind.Minus and
            p != TokenKind.Eq and
            p != TokenKind.Neq and
            p != TokenKind.Lt and
            p != TokenKind.Lte and
            p != TokenKind.Gt and
            p != TokenKind.Gte and
            p != TokenKind.OpMul and
            p != TokenKind.OpAnd and
            p != TokenKind.OpOr and
            p != TokenKind.OpMod and
            p != TokenKind.OpDiv;
    }
    return false;
}

pub struct Lexer {
    src: []const u8,
    pos: usize = 0,
    prev_kind: TokenKind? = null,

    pub static fn init(src: []const u8): Lexer {
        return Lexer{ .src = src, .pos = 0, .prev_kind = null };
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len and isWhitespace(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peekNextNonWs(from_pos: usize): u8 {
        let i = from_pos;
        while (i < _.src.len and isWhitespace(_.src[i])) i += 1;
        return if (i < _.src.len) _.src[i] else 0;
    }

    fn peekDoubleColonAfterWs(from_pos: usize): bool {
        let i = from_pos;
        while (i < _.src.len and isWhitespace(_.src[i])) i += 1;
        return i + 1 < _.src.len and _.src[i] == ':' and _.src[i + 1] == ':';
    }

    fn emit(*_, kind: TokenKind, text: []const u8, start: usize): Token {
        _.prev_kind = kind;
        return Token{ .kind = kind, .text = text, .pos = start };
    }

    pub fn nextToken(*_): Token ! XPathError {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return Token{ .kind = TokenKind.Eof, .text = "", .pos = _.pos };
        }

        const start = _.pos;
        const c = _.src[_.pos];

        // Single-char & two-char punctuation
        if (c == '(') { _.pos += 1; return _.emit(TokenKind.LParen, _.src[start .. _.pos], start); }
        if (c == ')') { _.pos += 1; return _.emit(TokenKind.RParen, _.src[start .. _.pos], start); }
        if (c == '[') { _.pos += 1; return _.emit(TokenKind.LBracket, _.src[start .. _.pos], start); }
        if (c == ']') { _.pos += 1; return _.emit(TokenKind.RBracket, _.src[start .. _.pos], start); }
        if (c == '@') { _.pos += 1; return _.emit(TokenKind.At, _.src[start .. _.pos], start); }
        if (c == ',') { _.pos += 1; return _.emit(TokenKind.Comma, _.src[start .. _.pos], start); }
        if (c == '|') { _.pos += 1; return _.emit(TokenKind.Pipe, _.src[start .. _.pos], start); }
        if (c == '+') { _.pos += 1; return _.emit(TokenKind.Plus, _.src[start .. _.pos], start); }
        if (c == '-') { _.pos += 1; return _.emit(TokenKind.Minus, _.src[start .. _.pos], start); }
        if (c == '=') { _.pos += 1; return _.emit(TokenKind.Eq, _.src[start .. _.pos], start); }

        if (c == ':') {
            if (_.pos + 1 < _.src.len and _.src[_.pos + 1] == ':') {
                _.pos += 2;
                return _.emit(TokenKind.DoubleColon, _.src[start .. _.pos], start);
            }
            return XPathError.UnexpectedToken;
        }

        if (c == '/') {
            if (_.pos + 1 < _.src.len and _.src[_.pos + 1] == '/') {
                _.pos += 2;
                return _.emit(TokenKind.DoubleSlash, _.src[start .. _.pos], start);
            }
            _.pos += 1;
            return _.emit(TokenKind.Slash, _.src[start .. _.pos], start);
        }

        if (c == '!') {
            if (_.pos + 1 < _.src.len and _.src[_.pos + 1] == '=') {
                _.pos += 2;
                return _.emit(TokenKind.Neq, _.src[start .. _.pos], start);
            }
            return XPathError.UnexpectedToken;
        }

        if (c == '<') {
            if (_.pos + 1 < _.src.len and _.src[_.pos + 1] == '=') {
                _.pos += 2;
                return _.emit(TokenKind.Lte, _.src[start .. _.pos], start);
            }
            _.pos += 1;
            return _.emit(TokenKind.Lt, _.src[start .. _.pos], start);
        }

        if (c == '>') {
            if (_.pos + 1 < _.src.len and _.src[_.pos + 1] == '=') {
                _.pos += 2;
                return _.emit(TokenKind.Gte, _.src[start .. _.pos], start);
            }
            _.pos += 1;
            return _.emit(TokenKind.Gt, _.src[start .. _.pos], start);
        }

        if (c == '*') {
            _.pos += 1;
            if (prevAllowsOperator(_.prev_kind)) {
                return _.emit(TokenKind.OpMul, _.src[start .. _.pos], start);
            }
            return _.emit(TokenKind.Star, _.src[start .. _.pos], start);
        }

        // Dot, DotDot, or fractional number `.5`
        if (c == '.') {
            if (_.pos + 1 < _.src.len and _.src[_.pos + 1] == '.') {
                _.pos += 2;
                return _.emit(TokenKind.DotDot, _.src[start .. _.pos], start);
            }
            if (_.pos + 1 < _.src.len and _.src[_.pos + 1] >= '0' and _.src[_.pos + 1] <= '9') {
                _.pos += 1;
                while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') _.pos += 1;
                return _.emit(TokenKind.Number, _.src[start .. _.pos], start);
            }
            _.pos += 1;
            return _.emit(TokenKind.Dot, _.src[start .. _.pos], start);
        }

        // Numeric literal
        if (c >= '0' and c <= '9') {
            while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') _.pos += 1;
            if (_.pos < _.src.len and _.src[_.pos] == '.') {
                _.pos += 1;
                while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') _.pos += 1;
            }
            return _.emit(TokenKind.Number, _.src[start .. _.pos], start);
        }

        // String literal ('...' or "...")
        if (c == '\'' or c == '"') {
            const quote = c;
            _.pos += 1;
            const lit_start = _.pos;
            while (_.pos < _.src.len and _.src[_.pos] != quote) _.pos += 1;
            if (_.pos >= _.src.len) return XPathError.UnexpectedEof;
            const lit = _.src[lit_start .. _.pos];
            _.pos += 1;
            return _.emit(TokenKind.Literal, lit, start);
        }

        // Variable reference ($QName)
        if (c == '$') {
            _.pos += 1;
            const vstart = _.pos;
            if (_.pos >= _.src.len or !isNameStartChar(_.src[_.pos])) return XPathError.SyntaxError;
            while (_.pos < _.src.len and isNameChar(_.src[_.pos])) _.pos += 1;
            if (_.pos < _.src.len and _.src[_.pos] == ':') {
                _.pos += 1;
                if (_.pos >= _.src.len or !isNameStartChar(_.src[_.pos])) return XPathError.SyntaxError;
                while (_.pos < _.src.len and isNameChar(_.src[_.pos])) _.pos += 1;
            }
            return _.emit(TokenKind.VarRef, _.src[vstart .. _.pos], start);
        }

        // Identifiers, OperatorNames, AxisNames, NodeTypes, FunctionNames, QNames, NCName:*
        if (isNameStartChar(c)) {
            while (_.pos < _.src.len and isNameChar(_.src[_.pos])) _.pos += 1;
            const first_part = _.src[start .. _.pos];

            // OperatorName disambiguation when preceded by an operand token
            if (prevAllowsOperator(_.prev_kind)) {
                if (std.mem.eql(u8, first_part, "and")) return _.emit(TokenKind.OpAnd, first_part, start);
                if (std.mem.eql(u8, first_part, "or")) return _.emit(TokenKind.OpOr, first_part, start);
                if (std.mem.eql(u8, first_part, "mod")) return _.emit(TokenKind.OpMod, first_part, start);
                if (std.mem.eql(u8, first_part, "div")) return _.emit(TokenKind.OpDiv, first_part, start);
            }

            // Axis specifier: `axis::`
            if (_.peekDoubleColonAfterWs(_.pos)) {
                if (!isAxisName(first_part)) return XPathError.InvalidAxis;
                return _.emit(TokenKind.AxisName, first_part, start);
            }

            // QName `prefix:local` or wildcard `prefix:*`
            if (_.pos < _.src.len and _.src[_.pos] == ':') {
                if (_.pos + 1 < _.src.len and _.src[_.pos + 1] == '*') {
                    _.pos += 2;
                    return _.emit(TokenKind.NameTest, _.src[start .. _.pos], start);
                }
                if (_.pos + 1 < _.src.len and isNameStartChar(_.src[_.pos + 1])) {
                    _.pos += 1;
                    while (_.pos < _.src.len and isNameChar(_.src[_.pos])) _.pos += 1;
                }
            }

            const full_name = _.src[start .. _.pos];
            if (_.peekNextNonWs(_.pos) == '(') {
                if (isNodeTypeName(full_name)) {
                    return _.emit(TokenKind.NodeType, full_name, start);
                }
                return _.emit(TokenKind.FunctionName, full_name, start);
            }

            return _.emit(TokenKind.NameTest, full_name, start);
        }

        return XPathError.UnexpectedToken;
    }

    pub static fn tokenizeAll(alloc: std.mem.Allocator, src: []const u8): ([]Token) ! XPathError {
        let lex = Lexer.init(src);
        let list = std.ArrayList(Token).empty;
        errdefer list.deinit(alloc);
        while (true) {
            const tok = try lex.nextToken();
            list.append(alloc, tok) catch return XPathError.OutOfMemory;
            if (tok.kind == TokenKind.Eof) break;
        }
        return list.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
    }
}
