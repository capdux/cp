// packages/utoipa-gen/src/attr_lexer.cp — Rust/CP attribute & item lexer and parser for utoipa-gen macros
// Ported from crates.io/utoipa-gen@6.0.1 (src/lib.rs, src/parse_utils.rs, src/component.rs, src/path.rs)

import { Vec } from "cap:collections";
import {
    TextBuf,
    trimAscii,
    unquote,
    strEq,
    strStartsWith,
    isAsciiSpace,
    isAsciiDigit,
    isAsciiIdentChar,
    isAsciiLower,
    isAsciiUpper,
    splitTopLevel,
} from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { ComponentSchemaSpec, FieldSpec, StructStyle } from "./component_schema.cp";
import { EnumSchemaSpec, EnumVariantSpec } from "./schema_xml_enum.cp";
import { SerdeContainer, SerdeValue, findAssignPos } from "./serde_attrs.cp";
import { SchemaFeatures } from "./features_validation.cp";

/// Token kinds produced by `AttrLexer`.
pub enum TokenKind {
    Ident,
    StringLit,
    IntLit,
    LParen,
    RParen,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    LAngle,
    RAngle,
    Comma,
    Colon,
    ColonColon,
    Semi,
    Eq,
    Hash,
    Bang,
    Arrow,
    Dot,
    Question,
    Slash,
    Other,
    Eof,
}

/// Single lexical token with byte span and line/column coordinates.
pub struct Token {
    pub kind: TokenKind;
    pub text: string;
    pub start: usize;
    pub end: usize;
    pub line: usize;
    pub col: usize;

    pub static fn eof(pos: usize, line: usize, col: usize): Token {
        return Token {
            kind: TokenKind.Eof,
            text: "",
            start: pos,
            end: pos,
            line: line,
            col: col,
        };
    }
}

/// Zero-copy lexer for Rust/CP struct, enum, fn, and `#[...]` attribute declarations.
pub struct AttrLexer {
    pub src: string;
    pub pos: usize;
    pub line: usize;
    pub col: usize;

    pub static fn new(src: string): AttrLexer {
        return AttrLexer {
            src: src,
            pos: 0,
            line: 1,
            col: 1,
        };
    }

    pub fn isAtEnd(): bool {
        return _.pos >= _.src.len;
    }

    pub fn peek(): u8 {
        if (_.pos >= _.src.len) {
            return 0;
        }
        return _.src[_.pos];
    }

    pub fn peekAt(offset: usize): u8 {
        if (_.pos + offset >= _.src.len) {
            return 0;
        }
        return _.src[_.pos + offset];
    }

    pub fn advance(*_): u8 {
        if (_.pos >= _.src.len) {
            return 0;
        }
        let b = _.src[_.pos];
        _.pos += 1;
        if (b == 10) {
            _.line += 1;
            _.col = 1;
        } else {
            _.col += 1;
        }
        return b;
    }

    pub fn skipWhitespaceAndComments(*_) {
        while (!_.isAtEnd()) {
            let c = _.peek();
            if (isAsciiSpace(c)) {
                * = _.advance();
            } else if (c == 47 && _.peekAt(1) == 47) {
                while (!_.isAtEnd() && _.peek() != 10) {
                    * = _.advance();
                }
            } else if (c == 47 && _.peekAt(1) == 42) {
                * = _.advance();
                * = _.advance();
                while (!_.isAtEnd()) {
                    if (_.peek() == 42 && _.peekAt(1) == 47) {
                        * = _.advance();
                        * = _.advance();
                        break;
                    }
                    * = _.advance();
                }
            } else {
                break;
            }
        }
    }

    pub fn nextToken(*_): Token {
        _.skipWhitespaceAndComments();
        if (_.isAtEnd()) {
            return Token.eof(_.pos, _.line, _.col);
        }
        let start = _.pos;
        let tok_line = _.line;
        let tok_col = _.col;
        let c = _.peek();

        // String literal
        if (c == 34) {
            * = _.advance();
            while (!_.isAtEnd()) {
                let ch = _.advance();
                if (ch == 92 && !_.isAtEnd()) {
                    * = _.advance();
                } else if (ch == 34) {
                    break;
                }
            }
            return Token {
                kind: TokenKind.StringLit,
                text: _.src[start.._.pos],
                start: start,
                end: _.pos,
                line: tok_line,
                col: tok_col,
            };
        }

        // Identifier
        if (isAsciiLower(c) || isAsciiUpper(c) || c == 95) {
            while (!_.isAtEnd() && isAsciiIdentChar(_.peek())) {
                * = _.advance();
            }
            return Token {
                kind: TokenKind.Ident,
                text: _.src[start.._.pos],
                start: start,
                end: _.pos,
                line: tok_line,
                col: tok_col,
            };
        }

        // Integer literal
        if (isAsciiDigit(c)) {
            while (!_.isAtEnd() && (isAsciiDigit(_.peek()) || _.peek() == 95)) {
                * = _.advance();
            }
            return Token {
                kind: TokenKind.IntLit,
                text: _.src[start.._.pos],
                start: start,
                end: _.pos,
                line: tok_line,
                col: tok_col,
            };
        }

        // Multi-char punctuation
        if (c == 58 && _.peekAt(1) == 58) {
            * = _.advance();
            * = _.advance();
            return Token { kind: TokenKind.ColonColon, text: "::", start: start, end: _.pos, line: tok_line, col: tok_col };
        }
        if (c == 45 && _.peekAt(1) == 62) {
            * = _.advance();
            * = _.advance();
            return Token { kind: TokenKind.Arrow, text: "->", start: start, end: _.pos, line: tok_line, col: tok_col };
        }

        * = _.advance();
        let kind = TokenKind.Other;
        if (c == 40) { kind = TokenKind.LParen; }
        else if (c == 41) { kind = TokenKind.RParen; }
        else if (c == 91) { kind = TokenKind.LBracket; }
        else if (c == 93) { kind = TokenKind.RBracket; }
        else if (c == 123) { kind = TokenKind.LBrace; }
        else if (c == 125) { kind = TokenKind.RBrace; }
        else if (c == 60) { kind = TokenKind.LAngle; }
        else if (c == 62) { kind = TokenKind.RAngle; }
        else if (c == 44) { kind = TokenKind.Comma; }
        else if (c == 58) { kind = TokenKind.Colon; }
        else if (c == 59) { kind = TokenKind.Semi; }
        else if (c == 61) { kind = TokenKind.Eq; }
        else if (c == 35) { kind = TokenKind.Hash; }
        else if (c == 33) { kind = TokenKind.Bang; }
        else if (c == 46) { kind = TokenKind.Dot; }
        else if (c == 63) { kind = TokenKind.Question; }
        else if (c == 47) { kind = TokenKind.Slash; }

        return Token {
            kind: kind,
            text: _.src[start.._.pos],
            start: start,
            end: _.pos,
            line: tok_line,
            col: tok_col,
        };
    }

    /// Tokenizes the entire input into a `Vec<Token>`.
    pub fn tokenizeAll(*_): Vec<Token> {
        let toks = Vec<Token>.new();
        while (true) {
            let tok = _.nextToken();
            toks.push(tok);
            if (tok.kind == TokenKind.Eof) {
                break;
            }
        }
        return toks;
    }
}

/// Parsed outer attribute `#[name(args)]` attached to a struct, enum, field, or handler.
pub struct ParsedAttribute {
    pub name: string;
    pub body: string;

    pub static fn new(name: string, body: string): ParsedAttribute {
        return ParsedAttribute { name: name, body: body };
    }
}

/// Extracts all `#[name(...)]` outer attributes from a token stream starting at `idx.*`.
pub fn parseLeadingAttributes(src: string, toks: []const Token, idx: *usize): Vec<ParsedAttribute> {
    let attrs = Vec<ParsedAttribute>.new();
    while (idx.* < toks.len && toks[idx.*].kind == TokenKind.Hash) {
        idx.* += 1;
        if (idx.* < toks.len && toks[idx.*].kind == TokenKind.LBracket) {
            idx.* += 1;
            let name_start = toks[idx.*].start;
            let name_end = name_start;
            while (idx.* < toks.len && (toks[idx.*].kind == TokenKind.Ident || toks[idx.*].kind == TokenKind.ColonColon)) {
                name_end = toks[idx.*].end;
                idx.* += 1;
            }
            let attr_name = src[name_start..name_end];
            let body = "";
            if (idx.* < toks.len && toks[idx.*].kind == TokenKind.LParen) {
                let body_start = toks[idx.*].end;
                let depth: usize = 1;
                idx.* += 1;
                let body_end = body_start;
                while (idx.* < toks.len && depth > 0) {
                    if (toks[idx.*].kind == TokenKind.LParen) {
                        depth += 1;
                    } else if (toks[idx.*].kind == TokenKind.RParen) {
                        depth -= 1;
                        if (depth == 0) {
                            body_end = toks[idx.*].start;
                            idx.* += 1;
                            break;
                        }
                    }
                    idx.* += 1;
                }
                body = trimAscii(src[body_start..body_end]);
            }
            // Advance past closing `]`
            while (idx.* < toks.len && toks[idx.*].kind != TokenKind.RBracket) {
                idx.* += 1;
            }
            if (idx.* < toks.len && toks[idx.*].kind == TokenKind.RBracket) {
                idx.* += 1;
            }
            attrs.push(ParsedAttribute.new(attr_name, body));
        } else {
            break;
        }
    }
    return attrs;
}

/// Parses a Rust/CP `struct` definition with `#[serde(...)]`, `#[schema(...)]`, and `#[xml(...)]`
/// attributes directly into a `ComponentSchemaSpec`.
pub fn parseStructToSchema(src: string, diags: *DiagnosticBag): ComponentSchemaSpec? {
    let lex = AttrLexer.new(src);
    let toks = lex.tokenizeAll();
    defer toks.deinit();

    let idx: usize = 0;
    let container_attrs = parseLeadingAttributes(src, toks.data[0..toks.len], idx.*);
    defer container_attrs.deinit();

    // Skip visibility (`pub`, `pub(crate)`)
    if (idx < toks.len && toks.data[idx].kind == TokenKind.Ident && strEq(toks.data[idx].text, "pub")) {
        idx += 1;
        if (idx < toks.len && toks.data[idx].kind == TokenKind.LParen) {
            while (idx < toks.len && toks.data[idx].kind != TokenKind.RParen) { idx += 1; }
            if (idx < toks.len) { idx += 1; }
        }
    }

    if (idx >= toks.len || !strEq(toks.data[idx].text, "struct")) {
        return null;
    }
    idx += 1;
    if (idx >= toks.len || toks.data[idx].kind != TokenKind.Ident) {
        return null;
    }
    let struct_name = toks.data[idx].text;
    idx += 1;

    // Skip optional generics `<...>`
    if (idx < toks.len && toks.data[idx].kind == TokenKind.LAngle) {
        let depth: usize = 1;
        idx += 1;
        while (idx < toks.len && depth > 0) {
            if (toks.data[idx].kind == TokenKind.LAngle) { depth += 1; }
            else if (toks.data[idx].kind == TokenKind.RAngle) { depth -= 1; }
            idx += 1;
        }
    }

    let spec = ComponentSchemaSpec.namedStruct(struct_name);
    let ai: usize = 0;
    while (ai < container_attrs.len) {
        let a = container_attrs.data[ai];
        if (strEq(a.name, "serde")) {
            spec.serde.parseInto(a.body, diags);
        } else if (strEq(a.name, "schema")) {
            spec.features.parseAttr(a.body, diags);
        } else if (strEq(a.name, "xml")) {
            spec.xml.parseAttr(a.body, diags);
        }
        ai += 1;
    }

    // Unit struct (`struct Foo;`)
    if (idx < toks.len && toks.data[idx].kind == TokenKind.Semi) {
        spec.style = StructStyle.Unit;
        return spec;
    }

    // Newtype / tuple struct (`struct Foo(T);`)
    if (idx < toks.len && toks.data[idx].kind == TokenKind.LParen) {
        spec.style = StructStyle.UnnamedNewtype;
        idx += 1;
        if (idx < toks.len && strEq(toks.data[idx].text, "pub")) { idx += 1; }
        let ty_start = toks.data[idx].start;
        let ty_end = ty_start;
        let depth: usize = 0;
        while (idx < toks.len) {
            let k = toks.data[idx].kind;
            if (k == TokenKind.LAngle) { depth += 1; }
            else if (k == TokenKind.RAngle && depth > 0) { depth -= 1; }
            else if (depth == 0 && (k == TokenKind.RParen || k == TokenKind.Comma)) { break; }
            ty_end = toks.data[idx].end;
            idx += 1;
        }
        spec.addField(FieldSpec.new("0", trimAscii(src[ty_start..ty_end])));
        return spec;
    }

    // Named struct (`struct Foo { ... }`)
    if (idx < toks.len && toks.data[idx].kind == TokenKind.LBrace) {
        idx += 1;
        while (idx < toks.len && toks.data[idx].kind != TokenKind.RBrace && toks.data[idx].kind != TokenKind.Eof) {
            let field_attrs = parseLeadingAttributes(src, toks.data[0..toks.len], idx.*);
            defer field_attrs.deinit();

            if (idx < toks.len && toks.data[idx].kind == TokenKind.RBrace) {
                break;
            }
            if (idx < toks.len && strEq(toks.data[idx].text, "pub")) {
                idx += 1;
            }
            if (idx >= toks.len || toks.data[idx].kind != TokenKind.Ident) {
                idx += 1;
                continue;
            }
            let fname = toks.data[idx].text;
            idx += 1;
            if (idx < toks.len && toks.data[idx].kind == TokenKind.Colon) {
                idx += 1;
            }
            let ty_start = toks.data[idx].start;
            let ty_end = ty_start;
            let angle: usize = 0;
            while (idx < toks.len) {
                let k = toks.data[idx].kind;
                if (k == TokenKind.LAngle) { angle += 1; }
                else if (k == TokenKind.RAngle && angle > 0) { angle -= 1; }
                else if (angle == 0 && (k == TokenKind.Comma || k == TokenKind.Semi || k == TokenKind.RBrace)) {
                    break;
                }
                ty_end = toks.data[idx].end;
                idx += 1;
            }
            let ftype = trimAscii(src[ty_start..ty_end]);
            let fspec = FieldSpec.new(fname, ftype);
            let fai: usize = 0;
            while (fai < field_attrs.len) {
                let fa = field_attrs.data[fai];
                if (strEq(fa.name, "serde")) {
                    fspec.serde.parseInto(fa.body, diags);
                } else if (strEq(fa.name, "schema")) {
                    fspec.features.parseAttr(fa.body, diags);
                } else if (strEq(fa.name, "xml")) {
                    fspec.xml.parseAttr(fa.body, diags);
                }
                fai += 1;
            }
            spec.addField(fspec);
            if (idx < toks.len && (toks.data[idx].kind == TokenKind.Comma || toks.data[idx].kind == TokenKind.Semi)) {
                idx += 1;
            }
        }
    }

    return spec;
}

/// Parses a Rust/CP `enum` definition with `#[serde(...)]` attributes into an `EnumSchemaSpec`.
pub fn parseEnumToSchema(src: string, diags: *DiagnosticBag): EnumSchemaSpec? {
    let lex = AttrLexer.new(src);
    let toks = lex.tokenizeAll();
    defer toks.deinit();

    let idx: usize = 0;
    let container_attrs = parseLeadingAttributes(src, toks.data[0..toks.len], idx.*);
    defer container_attrs.deinit();

    if (idx < toks.len && strEq(toks.data[idx].text, "pub")) { idx += 1; }
    if (idx >= toks.len || !strEq(toks.data[idx].text, "enum")) { return null; }
    idx += 1;
    if (idx >= toks.len || toks.data[idx].kind != TokenKind.Ident) { return null; }
    let enum_name = toks.data[idx].text;
    idx += 1;

    let spec = EnumSchemaSpec.new(enum_name);
    let ai: usize = 0;
    while (ai < container_attrs.len) {
        if (strEq(container_attrs.data[ai].name, "serde")) {
            spec.serde.parseInto(container_attrs.data[ai].body, diags);
        }
        ai += 1;
    }

    if (idx < toks.len && toks.data[idx].kind == TokenKind.LBrace) {
        idx += 1;
        while (idx < toks.len && toks.data[idx].kind != TokenKind.RBrace && toks.data[idx].kind != TokenKind.Eof) {
            let vattrs = parseLeadingAttributes(src, toks.data[0..toks.len], idx.*);
            defer vattrs.deinit();
            if (idx < toks.len && toks.data[idx].kind == TokenKind.RBrace) { break; }
            if (idx >= toks.len || toks.data[idx].kind != TokenKind.Ident) { idx += 1; continue; }
            let vname = toks.data[idx].text;
            idx += 1;

            let vspec = EnumVariantSpec.unit(vname);
            if (idx < toks.len && toks.data[idx].kind == TokenKind.LParen) {
                idx += 1;
                let ty_start = toks.data[idx].start;
                let ty_end = ty_start;
                while (idx < toks.len && toks.data[idx].kind != TokenKind.RParen) {
                    ty_end = toks.data[idx].end;
                    idx += 1;
                }
                if (idx < toks.len && toks.data[idx].kind == TokenKind.RParen) { idx += 1; }
                vspec = EnumVariantSpec.unnamed(vname, trimAscii(src[ty_start..ty_end]));
            } else if (idx < toks.len && toks.data[idx].kind == TokenKind.LBrace) {
                vspec = EnumVariantSpec.named(vname);
                idx += 1;
                while (idx < toks.len && toks.data[idx].kind != TokenKind.RBrace && toks.data[idx].kind != TokenKind.Eof) {
                    if (toks.data[idx].kind == TokenKind.Ident) {
                        let fnm = toks.data[idx].text;
                        idx += 1;
                        if (idx < toks.len && toks.data[idx].kind == TokenKind.Colon) { idx += 1; }
                        let ts = toks.data[idx].start;
                        let te = ts;
                        while (idx < toks.len && toks.data[idx].kind != TokenKind.Comma && toks.data[idx].kind != TokenKind.RBrace) {
                            te = toks.data[idx].end;
                            idx += 1;
                        }
                        vspec.addField(fnm, trimAscii(src[ts..te]), true);
                    }
                    if (idx < toks.len && toks.data[idx].kind == TokenKind.Comma) { idx += 1; }
                }
                if (idx < toks.len && toks.data[idx].kind == TokenKind.RBrace) { idx += 1; }
            }

            let vai: usize = 0;
            while (vai < vattrs.len) {
                if (strEq(vattrs.data[vai].name, "serde")) {
                    vspec.serde.parseInto(vattrs.data[vai].body, diags);
                }
                vai += 1;
            }
            spec.addVariant(vspec);
            if (idx < toks.len && toks.data[idx].kind == TokenKind.Comma) { idx += 1; }
        }
    }

    return spec;
}
