// CSS Component Value Parser (port of css/syntax/parser.ts)
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Token, TokenType, Tokenizer, asciiEqualsIgnoreCase } from "./tokenizer.cp";

pub enum CSSValueKind {
    Token,
    Function,
    SimpleBlock,
}

pub struct CSSValue {
    pub kind: CSSValueKind,
    pub token: Token,
    pub name: []const u8 = "",
    pub owned_name: bool = false,
    pub block_type: TokenType = TokenType.EofToken,
    pub values: ManagedVec<CSSValue> = ManagedVec<CSSValue>.init(std.heap.page_allocator),

    pub static fn fromToken(tok: Token): CSSValue {
        return CSSValue {
            kind: CSSValueKind.Token,
            token: tok,
        };
    }

    pub static fn eof(): CSSValue {
        return CSSValue.fromToken(Token.eof());
    }

    pub fn tokenType(): TokenType {
        if (_.kind == CSSValueKind.Function) return TokenType.Function;
        if (_.kind == CSSValueKind.SimpleBlock) return _.block_type;
        return _.token.kind;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.token.deinit(alloc);
        if (_.owned_name && _.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = "";
            _.owned_name = false;
        }
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].deinit(alloc);
            i += 1;
        }
        _.values.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !CSSValue {
        let out = CSSValue {
            kind: _.kind,
            token: try _.token.clone(alloc),
            block_type: _.block_type,
            values: ManagedVec<CSSValue>.init(alloc),
        };
        errdefer out.deinit(alloc);
        if (_.name.len > 0) {
            out.name = try unsafe { alloc.dupe(u8, _.name) };
            out.owned_name = true;
        }
        for (v of _.values.items) {
            try out.values.push(try v.clone(alloc));
        }
        return out;
    }
}

pub fn isEndingTokenFor(tok: Token, open_type: TokenType): bool {
    if (open_type == TokenType.LeftCurlyBracketToken && tok.kind == TokenType.RightCurlyBracketToken) {
        return true;
    }
    if (open_type == TokenType.LeftSquareBracketToken && tok.kind == TokenType.RightSquareBracketToken) {
        return true;
    }
    if (open_type == TokenType.LeftParenthesisToken && tok.kind == TokenType.RightParenthesisToken) {
        return true;
    }
    return false;
}

pub struct Parser {
    pub tokens: ManagedVec<Token>,
    pub pos: usize,
    pub alloc: std.mem.Allocator,

    pub static fn create(alloc: std.mem.Allocator, value: []const u8): !Parser {
        let tokenizer = Tokenizer.init(alloc);
        defer tokenizer.deinit();
        try tokenizer.write(value);
        const toks = try tokenizer.read();
        return Parser {
            tokens: toks,
            pos: 0,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        let i: usize = _.pos;
        while (i < _.tokens.items.len) {
            _.tokens.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tokens.deinit();
    }

    pub static fn parseValue(alloc: std.mem.Allocator, value: []const u8): !CSSValue {
        let p = try Parser.create(alloc, value);
        defer p.deinit();
        return try p.parseComponentValue();
    }

    pub static fn parseValues(alloc: std.mem.Allocator, value: []const u8): !ManagedVec<CSSValue> {
        let p = try Parser.create(alloc, value);
        defer p.deinit();
        return try p.parseComponentValues();
    }

    pub fn parseComponentValue(*_): !CSSValue {
        let tok = _.consumeToken();
        while (tok.kind == TokenType.WhitespaceToken) {
            tok.deinit(_.alloc);
            tok = _.consumeToken();
        }
        if (tok.kind == TokenType.EofToken) {
            return CSSValue.eof();
        }
        _.reconsumeToken(tok);
        let val = try _.consumeComponentValue();
        errdefer val.deinit(_.alloc);
        while (true) {
            let next = _.consumeToken();
            if (next.kind == TokenType.WhitespaceToken) {
                next.deinit(_.alloc);
                continue;
            }
            if (next.kind == TokenType.EofToken) {
                return val;
            }
            next.deinit(_.alloc);
            return val;
        }
    }

    pub fn parseComponentValues(*_): !ManagedVec<CSSValue> {
        let values = ManagedVec<CSSValue>.init(_.alloc);
        errdefer freeCSSValueList(_.alloc, &values);
        while (true) {
            let val = try _.consumeComponentValue();
            if (val.tokenType() == TokenType.EofToken) {
                val.deinit(_.alloc);
                return values;
            }
            try values.push(val);
        }
    }

    pub fn consumeComponentValue(*_): !CSSValue {
        const tok = _.consumeToken();
        if (tok.kind == TokenType.LeftCurlyBracketToken ||
            tok.kind == TokenType.LeftSquareBracketToken ||
            tok.kind == TokenType.LeftParenthesisToken)
        {
            return try _.consumeSimpleBlock(tok.kind);
        }
        if (tok.kind == TokenType.FunctionToken) {
            return try _.consumeFunction(tok);
        }
        return CSSValue.fromToken(tok);
    }

    fn consumeSimpleBlock(*_, block_type: TokenType): !CSSValue {
        let block = CSSValue {
            kind: CSSValueKind.SimpleBlock,
            token: Token.simple(block_type),
            block_type: block_type,
            values: ManagedVec<CSSValue>.init(_.alloc),
        };
        errdefer block.deinit(_.alloc);
        while (true) {
            let tok = _.consumeToken();
            if (tok.kind == TokenType.EofToken || isEndingTokenFor(tok, block_type)) {
                tok.deinit(_.alloc);
                return block;
            }
            _.reconsumeToken(tok);
            try block.values.push(try _.consumeComponentValue());
        }
    }

    fn consumeFunction(*_, fn_tok: Token): !CSSValue {
        let func = CSSValue {
            kind: CSSValueKind.Function,
            token: Token.simple(TokenType.Function),
            name: fn_tok.value,
            owned_name: fn_tok.owned_value,
            values: ManagedVec<CSSValue>.init(_.alloc),
        };
        errdefer func.deinit(_.alloc);
        while (true) {
            let tok = _.consumeToken();
            if (tok.kind == TokenType.EofToken || tok.kind == TokenType.RightParenthesisToken) {
                tok.deinit(_.alloc);
                return func;
            }
            _.reconsumeToken(tok);
            try func.values.push(try _.consumeComponentValue());
        }
    }

    fn consumeToken(*_): Token {
        if (_.pos >= _.tokens.items.len) {
            return Token.eof();
        }
        const tok = _.tokens.items[_.pos];
        _.pos += 1;
        return tok;
    }

    fn reconsumeToken(*_, tok: Token) {
        if (_.pos > 0) {
            _.pos -= 1;
            _.tokens.items[_.pos] = tok;
        }
    }
}

pub fn freeCSSValueList(alloc: std.mem.Allocator, list: *ManagedVec<CSSValue>) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(alloc);
        i += 1;
    }
    list.deinit();
}

pub fn isDimensionToken(val: CSSValue): bool {
    return val.kind == CSSValueKind.Token && val.token.kind == TokenType.DimensionToken;
}

pub fn isNumberToken(val: CSSValue): bool {
    return val.kind == CSSValueKind.Token && val.token.kind == TokenType.NumberToken;
}

pub fn isPercentageToken(val: CSSValue): bool {
    return val.kind == CSSValueKind.Token && val.token.kind == TokenType.PercentageToken;
}

pub fn isIdentToken(val: CSSValue): bool {
    return val.kind == CSSValueKind.Token && val.token.kind == TokenType.IdentToken;
}

pub fn isStringToken(val: CSSValue): bool {
    return val.kind == CSSValueKind.Token && val.token.kind == TokenType.StringToken;
}

pub fn isUrlToken(val: CSSValue): bool {
    return val.kind == CSSValueKind.Token && val.token.kind == TokenType.UrlToken;
}

pub fn isHashToken(val: CSSValue): bool {
    return val.kind == CSSValueKind.Token && val.token.kind == TokenType.HashToken;
}

pub fn isFunctionValue(val: CSSValue): bool {
    return val.kind == CSSValueKind.Function;
}

pub fn isIdentWithValue(val: CSSValue, expected: []const u8): bool {
    return isIdentToken(val) && asciiEqualsIgnoreCase(val.token.value, expected);
}

pub fn nonWhiteSpace(val: CSSValue): bool {
    return val.tokenType() != TokenType.WhitespaceToken;
}

pub fn nonFunctionArgSeparator(val: CSSValue): bool {
    const t = val.tokenType();
    return t != TokenType.WhitespaceToken && t != TokenType.CommaToken;
}

pub struct FunctionArgSlice {
    pub items: ManagedVec<CSSValue>,
}

pub fn parseFunctionArgs(alloc: std.mem.Allocator, values: []const CSSValue): !ManagedVec<FunctionArgSlice> {
    let args = ManagedVec<FunctionArgSlice>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < args.items.len) {
            args.items[k].items.deinit();
            k += 1;
        }
        args.deinit();
    }

    let has_current = false;
    for (val of values) {
        if (val.tokenType() == TokenType.CommaToken) {
            if (!has_current) {
                try args.push(FunctionArgSlice { items: ManagedVec<CSSValue>.init(alloc) });
            }
            try args.push(FunctionArgSlice { items: ManagedVec<CSSValue>.init(alloc) });
            has_current = true;
        } else if (nonWhiteSpace(val)) {
            if (!has_current) {
                try args.push(FunctionArgSlice { items: ManagedVec<CSSValue>.init(alloc) });
                has_current = true;
            }
            try args.items[args.items.len - 1].items.push(val);
        }
    }
    return args;
}

pub fn freeFunctionArgs(alloc: std.mem.Allocator, args: *ManagedVec<FunctionArgSlice>) {
    * = alloc;
    let i: usize = 0;
    while (i < args.items.len) {
        args.items[i].items.deinit();
        i += 1;
    }
    args.deinit();
}
