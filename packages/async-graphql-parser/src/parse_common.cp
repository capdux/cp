// Core GraphQL recursive-descent parser primitives: values, types, directives, and arguments.
// Mirrors crates.io/async-graphql-parser parse/mod.rs.
const std = @import("std");
import { Name, Number, ConstValue, Value } from "../../async-graphql-value/src/index.cp";
import { Pos } from "./pos.cp";
import { Lexer, Token, TokenKind, blockStringValue, unescapeString } from "./lexer.cp";
import { GqlType, ConstArgument, Argument, ConstDirective, Directive } from "./types_common.cp";

pub struct Parser {
    alloc: std.mem.Allocator,
    lexer: Lexer,
    cur: Token,
    has_cur: bool,
    depth: usize,

    pub static fn init(alloc: std.mem.Allocator, src: []const u8): !Parser {
        let p = Parser {
            alloc: alloc,
            lexer: Lexer.init(src),
            cur: Token { kind: TokenKind.Eof, lexeme: "", pos: Pos.init(1, 1) },
            has_cur: false,
            depth: 0,
        };
        * = try p.peek();
        return p;
    }

    pub fn peek(*_): !Token {
        if (!_.has_cur) {
            _.cur = try _.lexer.nextToken();
            _.has_cur = true;
        }
        return _.cur;
    }

    pub fn peekKind(*_): !TokenKind {
        const t = try _.peek();
        return t.kind;
    }

    pub fn next(*_): !Token {
        const tok = try _.peek();
        _.has_cur = false;
        return tok;
    }

    pub fn expect(*_, kind: TokenKind): !Token {
        const tok = try _.next();
        if (tok.kind != kind) return error.UnexpectedToken;
        return tok;
    }

    pub fn expectName(*_): !Token {
        const tok = try _.next();
        if (tok.kind != TokenKind.Name) return error.ExpectedName;
        return tok;
    }

    pub fn expectKeyword(*_, kw: []const u8): !Token {
        const tok = try _.expectName();
        if (!std.mem.eql(u8, tok.lexeme, kw)) return error.UnexpectedKeyword;
        return tok;
    }

    pub fn peekIsKeyword(*_, kw: []const u8): !bool {
        const tok = try _.peek();
        return tok.kind == TokenKind.Name && std.mem.eql(u8, tok.lexeme, kw);
    }

    pub fn parseStringToken(*_): ![]u8 {
        const tok = try _.next();
        if (tok.kind == TokenKind.String) {
            return try unescapeString(_.alloc, tok.lexeme);
        }
        if (tok.kind == TokenKind.BlockString) {
            return try blockStringValue(_.alloc, tok.lexeme);
        }
        return error.ExpectedString;
    }

    pub fn parseOptDescription(*_): !([]u8)? {
        const tok = try _.peek();
        if (tok.kind == TokenKind.String || tok.kind == TokenKind.BlockString) {
            return try _.parseStringToken();
        }
        return null;
    }

    pub fn parseType(*_): !GqlType {
        if (_.depth > 64) return error.RecursionLimit;
        _.depth += 1;
        defer _.depth -= 1;

        const tok = try _.peek();
        let ty: GqlType = undefined;
        if (tok.kind == TokenKind.LBracket) {
            * = try _.next();
            let inner = try _.parseType();
            errdefer inner.deinit(_.alloc);
            * = try _.expect(TokenKind.RBracket);
            ty = try GqlType.listType(_.alloc, inner, true);
        } else if (tok.kind == TokenKind.Name) {
            * = try _.next();
            ty = try GqlType.namedType(_.alloc, tok.lexeme, true);
        } else {
            return error.ExpectedType;
        }
        errdefer ty.deinit(_.alloc);

        const next_tok = try _.peek();
        if (next_tok.kind == TokenKind.Bang) {
            * = try _.next();
            ty.nullable = false;
        }
        return ty;
    }

    pub fn parseConstValue(*_): !ConstValue {
        if (_.depth > 128) return error.RecursionLimit;
        _.depth += 1;
        defer _.depth -= 1;

        const tok = try _.peek();
        switch (tok.kind) {
            TokenKind.Int, TokenKind.Float => {
                * = try _.next();
                const num = try Number.parse(tok.lexeme);
                return ConstValue.fromNumber(num);
            },
            TokenKind.String, TokenKind.BlockString => {
                const s = try _.parseStringToken();
                defer { unsafe { _.alloc.free(s); } }
                return try ConstValue.fromStr(_.alloc, s);
            },
            TokenKind.Name => {
                * = try _.next();
                if (std.mem.eql(u8, tok.lexeme, "true")) return ConstValue.fromBool(true);
                if (std.mem.eql(u8, tok.lexeme, "false")) return ConstValue.fromBool(false);
                if (std.mem.eql(u8, tok.lexeme, "null")) return ConstValue.nullValue();
                return try ConstValue.fromEnum(_.alloc, tok.lexeme);
            },
            TokenKind.LBracket => {
                * = try _.next();
                let list = ConstValue.emptyList();
                errdefer list.deinit(_.alloc);
                while ((try _.peekKind()) != TokenKind.RBracket) {
                    const item = try _.parseConstValue();
                    try list.listPush(_.alloc, item);
                }
                * = try _.expect(TokenKind.RBracket);
                return list;
            },
            TokenKind.LBrace => {
                * = try _.next();
                let obj = ConstValue.emptyObject();
                errdefer obj.deinit(_.alloc);
                while ((try _.peekKind()) != TokenKind.RBrace) {
                    const key_tok = try _.expectName();
                    * = try _.expect(TokenKind.Colon);
                    let val = try _.parseConstValue();
                    errdefer val.deinit(_.alloc);
                    try obj.objectInsert(_.alloc, key_tok.lexeme, val);
                }
                * = try _.expect(TokenKind.RBrace);
                return obj;
            },
            else => return error.ExpectedConstValue,
        }
    }

    pub fn parseValue(*_): !Value {
        if (_.depth > 128) return error.RecursionLimit;
        _.depth += 1;
        defer _.depth -= 1;

        const tok = try _.peek();
        switch (tok.kind) {
            TokenKind.Dollar => {
                * = try _.next();
                const name_tok = try _.expectName();
                return try Value.fromVariable(_.alloc, name_tok.lexeme);
            },
            TokenKind.Int, TokenKind.Float => {
                * = try _.next();
                const num = try Number.parse(tok.lexeme);
                return Value.fromNumber(num);
            },
            TokenKind.String, TokenKind.BlockString => {
                const s = try _.parseStringToken();
                defer { unsafe { _.alloc.free(s); } }
                return try Value.fromStr(_.alloc, s);
            },
            TokenKind.Name => {
                * = try _.next();
                if (std.mem.eql(u8, tok.lexeme, "true")) return Value.fromBool(true);
                if (std.mem.eql(u8, tok.lexeme, "false")) return Value.fromBool(false);
                if (std.mem.eql(u8, tok.lexeme, "null")) return Value.nullValue();
                return try Value.fromEnum(_.alloc, tok.lexeme);
            },
            TokenKind.LBracket => {
                * = try _.next();
                let list = Value.emptyList();
                errdefer list.deinit(_.alloc);
                while ((try _.peekKind()) != TokenKind.RBracket) {
                    const item = try _.parseValue();
                    try list.listPush(_.alloc, item);
                }
                * = try _.expect(TokenKind.RBracket);
                return list;
            },
            TokenKind.LBrace => {
                * = try _.next();
                let obj = Value.emptyObject();
                errdefer obj.deinit(_.alloc);
                while ((try _.peekKind()) != TokenKind.RBrace) {
                    const key_tok = try _.expectName();
                    * = try _.expect(TokenKind.Colon);
                    let val = try _.parseValue();
                    errdefer val.deinit(_.alloc);
                    try obj.objectInsert(_.alloc, key_tok.lexeme, val);
                }
                * = try _.expect(TokenKind.RBrace);
                return obj;
            },
            else => return error.ExpectedValue,
        }
    }

    pub fn parseConstArguments(*_, out: *std.ArrayListUnmanaged(ConstArgument)): !void {
        if ((try _.peekKind()) != TokenKind.LParen) return;
        * = try _.next();
        while ((try _.peekKind()) != TokenKind.RParen) {
            const name_tok = try _.expectName();
            * = try _.expect(TokenKind.Colon);
            let val = try _.parseConstValue();
            errdefer val.deinit(_.alloc);
            const name = try Name.init(_.alloc, name_tok.lexeme);
            try out.append(_.alloc, ConstArgument { pos: name_tok.pos, name: name, value: val });
        }
        * = try _.expect(TokenKind.RParen);
    }

    pub fn parseArguments(*_, out: *std.ArrayListUnmanaged(Argument)): !void {
        if ((try _.peekKind()) != TokenKind.LParen) return;
        * = try _.next();
        while ((try _.peekKind()) != TokenKind.RParen) {
            const name_tok = try _.expectName();
            * = try _.expect(TokenKind.Colon);
            let val = try _.parseValue();
            errdefer val.deinit(_.alloc);
            const name = try Name.init(_.alloc, name_tok.lexeme);
            try out.append(_.alloc, Argument { pos: name_tok.pos, name: name, value: val });
        }
        * = try _.expect(TokenKind.RParen);
    }

    pub fn parseConstDirectives(*_, out: *std.ArrayListUnmanaged(ConstDirective)): !void {
        while ((try _.peekKind()) == TokenKind.At) {
            const at_tok = try _.next();
            const name_tok = try _.expectName();
            let dir = try ConstDirective.init(_.alloc, at_tok.pos, name_tok.lexeme);
            errdefer dir.deinit(_.alloc);
            try _.parseConstArguments(&dir.arguments);
            try out.append(_.alloc, dir);
        }
    }

    pub fn parseDirectives(*_, out: *std.ArrayListUnmanaged(Directive)): !void {
        while ((try _.peekKind()) == TokenKind.At) {
            const at_tok = try _.next();
            const name_tok = try _.expectName();
            let dir = try Directive.init(_.alloc, at_tok.pos, name_tok.lexeme);
            errdefer dir.deinit(_.alloc);
            try _.parseArguments(&dir.arguments);
            try out.append(_.alloc, dir);
        }
    }
}
