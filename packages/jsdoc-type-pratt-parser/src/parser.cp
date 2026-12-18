const std = @import("std");
import {
    ParseMode, QuoteStyle, ModifierPosition, PathType, SpecialNamePathType,
    BracketStyle, NodeKind, NodeMeta, AstNode, AstPool
} from "./ast.cp";
import { TokenKind, Token, Lexer, isKeywordToken } from "./lexer.cp";
import { Precedence, precVal, GrammarConfig, grammarConfigForMode } from "./precedence.cp";

pub struct Parser {
    pool: *AstPool,
    tokens: []const Token,
    pos: usize = 0,
    config: GrammarConfig,

    pub static fn init(pool: *AstPool, tokens: []const Token, mode: ParseMode): Parser {
        return Parser{
            pool: pool,
            tokens: tokens,
            pos: 0,
            config: grammarConfigForMode(mode),
        };
    }

    pub fn current(): Token {
        if (_.pos < _.tokens.len) return _.tokens[_.pos];
        return Token{ kind: .eof, text: "" };
    }

    pub fn peek(offset: usize): Token {
        const idx = _.pos + offset;
        if (idx < _.tokens.len) return _.tokens[idx];
        return Token{ kind: .eof, text: "" };
    }

    pub fn consume(*_): Token {
        const tok = _.current();
        if (_.pos < _.tokens.len && tok.kind != .eof) {
            _.pos += 1;
        }
        return tok;
    }

    pub fn match(*_, kind: TokenKind): bool {
        if (_.current().kind == kind) {
            * = _.consume();
            return true;
        }
        return false;
    }

    pub fn expect(*_, kind: TokenKind): !Token {
        const tok = _.current();
        if (tok.kind != kind) return error.UnexpectedToken;
        return _.consume();
    }

    pub fn parse(*_): !*AstNode {
        const res = try _.parseType(precVal(.all));
        if (_.current().kind != .eof) {
            return error.UnexpectedTrailingTokens;
        }
        return res;
    }

    pub fn parseIntermediateType(*_, prec: Precedence): !*AstNode {
        return try _.parseType(precVal(prec));
    }

    pub fn parseType(*_, minPrec: u8): !*AstNode {
        let left = try _.parsePrefix();
        while (true) {
            const tok = _.current();
            const infixPrec = _.getInfixPrecedence(tok.kind, left);
            if (infixPrec == 0 || infixPrec <= minPrec) break;
            left = try _.parseInfix(left, infixPrec);
        }
        return left;
    }

    fn getInfixPrecedence(kind: TokenKind, left: *AstNode): u8 {
        return switch (kind) {
            .pipe => precVal(.union_prec),
            .amp => if (_.config.allowIntersection) precVal(.intersection_prec) else 0,
            .equals => precVal(.optional),
            .question => precVal(.nullable),
            .bang => precVal(.nullable),
            .dot_dot_dot => if (_.config.allowPostfixVariadic) precVal(.optional) else 0,
            .langle => precVal(.generic),
            .dot => {
                if (_.peek(1).kind == .langle && _.config.allowDotGeneric) return precVal(.generic);
                return precVal(.name_path);
            },
            .tilde, .hash => if (_.config.allowJsdocNamePaths) precVal(.name_path) else 0,
            .lbracket => {
                if (_.peek(1).kind == .rbracket) return precVal(.array_brackets);
                if (_.config.allowSquareBracketsOnAnyType || left.kind == .name || left.kind == .name_path) {
                    return precVal(.index_brackets);
                }
                return 0;
            },
            .colon => {
                if (left.kind == .name || left.kind == .string_value || left.kind == .number_lit ||
                    left.kind == .variadic || left.kind == .optional) {
                    return precVal(.key_value);
                }
                return 0;
            },
            .kw_is => if (_.config.allowPredicate) precVal(.infix) else 0,
            .kw_extends => if (_.config.allowConditional) precVal(.conditional) else 0,
            .arrow => if (_.config.allowArrowFunction) precVal(.arrow) else 0,
            else => 0,
        };
    }

    fn isQuestionMarkUnknown(nextKind: TokenKind): bool {
        return switch (nextKind) {
            .eof, .rparen, .rbrace, .rbracket, .rangle, .comma, .semicolon,
            .pipe, .amp, .equals, .colon, .arrow => true,
            else => false,
        };
    }

    fn parsePrefix(*_): !*AstNode {
        const tok = _.current();
        return switch (tok.kind) {
            .star => {
                * = _.consume();
                return try _.pool.makeSimple(.any_type, tok.start, tok.end);
            },
            .kw_null => {
                * = _.consume();
                return try _.pool.makeSimple(.null_type, tok.start, tok.end);
            },
            .kw_undefined => {
                * = _.consume();
                return try _.pool.makeSimple(.undefined_type, tok.start, tok.end);
            },
            .question => {
                * = _.consume();
                if (_.isQuestionMarkUnknown(_.current().kind)) {
                    return try _.pool.makeSimple(.unknown_type, tok.start, tok.end);
                }
                const elem = try _.parseType(precVal(.nullable));
                return try _.pool.makeUnary(.nullable, elem, NodeMeta{ position: .prefix }, tok.start, elem.end);
            },
            .bang => {
                * = _.consume();
                const elem = try _.parseType(precVal(.nullable));
                return try _.pool.makeUnary(.not_nullable, elem, NodeMeta{ position: .prefix }, tok.start, elem.end);
            },
            .dot_dot_dot => try _.parseVariadicPrefix(),
            .lparen => try _.parseParenthesisOrArrow(),
            .lbrace => try _.parseObject(),
            .lbracket => try _.parseTupleOrVariadicBracket(),
            .langle => try _.parseGenericArrow(),
            .kw_function, .kw_new => try _.parseFunctionType(),
            .kw_typeof => try _.parseTypeof(),
            .kw_keyof => try _.parseKeyof(),
            .kw_readonly => try _.parseReadonlyPrefix(),
            .kw_import => try _.parseImport(),
            .kw_infer => try _.parseInfer(),
            .kw_asserts => try _.parseAsserts(),
            .kw_unique => try _.parseUniqueSymbol(),
            .kw_symbol => try _.parseSymbol(),
            .kw_module, .kw_event, .kw_external => try _.parseSpecialNamePathOrIdent(),
            .string_tok => {
                * = _.consume();
                return try _.pool.create(AstNode{
                    kind: .string_value,
                    text: try _.pool.dupeStr(tok.text),
                    meta: NodeMeta{ quote: tok.quote },
                    start: tok.start,
                    end: tok.end,
                });
            },
            .template_tok => try _.parseTemplateLiteral(),
            .number_tok => try _.parseNumber(),
            .identifier => {
                * = _.consume();
                return try _.pool.makeName(tok.text, tok.start, tok.end);
            },
            else => {
                if (isKeywordToken(tok.kind)) {
                    * = _.consume();
                    return try _.pool.makeName(tok.text, tok.start, tok.end);
                }
                return error.UnexpectedToken;
            },
        };
    }

    fn parseNumber(*_): !*AstNode {
        const tok = _.consume();
        let cleaned = std.ArrayList(u8).empty;
        defer cleaned.deinit(_.pool.allocator());
        for (c of tok.text) {
            if (c != '_' && c != 'n') try cleaned.append(_.pool.allocator(), c);
        }
        const parsed = std.fmt.parseFloat(f64, cleaned.items) catch 0.0;
        return try _.pool.create(AstNode{
            kind: .number_lit,
            text: try _.pool.dupeStr(tok.text),
            numValue: parsed,
            start: tok.start,
            end: tok.end,
        });
    }

    fn parseVariadicPrefix(*_): !*AstNode {
        const tok = _.consume();
        const nextKind = _.current().kind;
        if (nextKind == .eof || nextKind == .rparen || nextKind == .rbracket ||
            nextKind == .comma || nextKind == .equals) {
            return try _.pool.makeUnary(.variadic, null, NodeMeta{
                position: .prefix,
                hasSquareBrackets: false,
            }, tok.start, tok.end);
        }
        const elem = try _.parseType(precVal(.prefix));
        return try _.pool.makeUnary(.variadic, elem, NodeMeta{
            position: .prefix,
            hasSquareBrackets: false,
        }, tok.start, elem.end);
    }

    fn parseParenthesisOrArrow(*_): !*AstNode {
        const openTok = _.consume(); // '('
        if (_.current().kind == .rparen) {
            const closeTok = _.consume();
            if (_.config.allowArrowFunction && _.match(.arrow)) {
                const ret = try _.parseType(precVal(.all));
                return try _.pool.create(AstNode{
                    kind: .function_type,
                    parameters: try _.pool.dupeNodes(&.{}),
                    returnType: ret,
                    meta: NodeMeta{ arrow: true, hasParenthesis: true, hasReturnType: true },
                    start: openTok.start,
                    end: ret.end,
                });
            }
            return try _.pool.makeList(.parameter_list, &.{}, NodeMeta{}, openTok.start, closeTok.end);
        }

        let items = std.ArrayList(*AstNode).empty;
        defer items.deinit(_.pool.allocator());
        while (true) {
            const elem = try _.parseType(precVal(.all));
            try items.append(_.pool.allocator(), elem);
            if (!_.match(.comma)) break;
            if (_.config.allowTrailingComma && _.current().kind == .rparen) break;
        }
        const closeTok = try _.expect(.rparen);

        if (_.config.allowArrowFunction && _.match(.arrow)) {
            const ret = try _.parseType(precVal(.all));
            return try _.pool.create(AstNode{
                kind: .function_type,
                parameters: try _.pool.dupeNodes(items.items),
                returnType: ret,
                meta: NodeMeta{ arrow: true, hasParenthesis: true, hasReturnType: true },
                start: openTok.start,
                end: ret.end,
            });
        }

        if (items.items.len == 1) {
            return try _.pool.makeUnary(.parenthesis, items.items[0], NodeMeta{}, openTok.start, closeTok.end);
        }
        return try _.pool.makeList(.parameter_list, items.items, NodeMeta{}, openTok.start, closeTok.end);
    }

    fn parseTypeParameterList(*_): ![]*AstNode {
        * = try _.expect(.langle);
        let params = std.ArrayList(*AstNode).empty;
        defer params.deinit(_.pool.allocator());
        if (_.current().kind != .rangle) {
            while (true) {
                const nameTok = _.consume();
                const nameNode = try _.pool.makeName(nameTok.text, nameTok.start, nameTok.end);
                let constraint: (*AstNode)? = null;
                let defaultVal: (*AstNode)? = null;
                let endPos = nameTok.end;
                if (_.match(.kw_extends)) {
                    const c = try _.parseType(precVal(.all));
                    endPos = c.end;
                    constraint = c;
                }
                if (_.match(.equals)) {
                    const d = try _.parseType(precVal(.all));
                    endPos = d.end;
                    defaultVal = d;
                }
                const tp = try _.pool.create(AstNode{
                    kind: .type_parameter,
                    text: nameNode.text,
                    element: nameNode,
                    constraint: constraint,
                    defaultValue: defaultVal,
                    start: nameTok.start,
                    end: endPos,
                });
                try params.append(_.pool.allocator(), tp);
                if (!_.match(.comma)) break;
                if (_.current().kind == .rangle) break;
            }
        }
        * = try _.expect(.rangle);
        return try _.pool.dupeNodes(params.items);
    }

    fn parseGenericArrow(*_): !*AstNode {
        const startPos = _.current().start;
        const typeParams = try _.parseTypeParameterList();
        * = try _.expect(.lparen);
        let params = std.ArrayList(*AstNode).empty;
        defer params.deinit(_.pool.allocator());
        if (_.current().kind != .rparen) {
            while (true) {
                const p = try _.parseType(precVal(.all));
                try params.append(_.pool.allocator(), p);
                if (!_.match(.comma)) break;
                if (_.current().kind == .rparen) break;
            }
        }
        * = try _.expect(.rparen);
        * = try _.expect(.arrow);
        const ret = try _.parseType(precVal(.all));
        return try _.pool.create(AstNode{
            kind: .function_type,
            typeParameters: typeParams,
            parameters: try _.pool.dupeNodes(params.items),
            returnType: ret,
            meta: NodeMeta{ arrow: true, hasParenthesis: true, hasReturnType: true },
            start: startPos,
            end: ret.end,
        });
    }

    fn parseFunctionType(*_): !*AstNode {
        const kwTok = _.consume();
        const isCtor = kwTok.kind == .kw_new;
        if (isCtor && !_.config.allowNewAsFunctionKeyword) {
            return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
        }

        let typeParams: []*AstNode = try _.pool.dupeNodes(&.{});
        if (_.current().kind == .langle) {
            typeParams = try _.parseTypeParameterList();
        }

        if (_.current().kind != .lparen) {
            if (!_.config.allowWithoutParenthesis) return error.UnexpectedToken;
            return try _.pool.create(AstNode{
                kind: .function_type,
                typeParameters: typeParams,
                meta: NodeMeta{
                    constructorFlag: isCtor,
                    hasParenthesis: false,
                    hasReturnType: false,
                },
                start: kwTok.start,
                end: kwTok.end,
            });
        }

        * = _.consume(); // '('
        let params = std.ArrayList(*AstNode).empty;
        defer params.deinit(_.pool.allocator());
        if (_.current().kind != .rparen) {
            while (true) {
                const p = try _.parseType(precVal(.all));
                try params.append(_.pool.allocator(), p);
                if (!_.match(.comma)) break;
                if (_.config.allowTrailingComma && _.current().kind == .rparen) break;
            }
        }
        const closeTok = try _.expect(.rparen);

        let retType: (*AstNode)? = null;
        let isArrow = false;
        let endPos = closeTok.end;
        if (_.match(.colon)) {
            const r = try _.parseType(precVal(.function));
            endPos = r.end;
            retType = r;
        } else if (_.config.allowArrowFunction && _.match(.arrow)) {
            const r = try _.parseType(precVal(.all));
            endPos = r.end;
            retType = r;
            isArrow = true;
        }

        return try _.pool.create(AstNode{
            kind: .function_type,
            typeParameters: typeParams,
            parameters: try _.pool.dupeNodes(params.items),
            returnType: retType,
            meta: NodeMeta{
                constructorFlag: isCtor,
                arrow: isArrow,
                hasParenthesis: true,
                hasReturnType: retType != null,
            },
            start: kwTok.start,
            end: endPos,
        });
    }

    fn parseObject(*_): !*AstNode {
        const openTok = _.consume(); // '{'
        let fields = std.ArrayList(*AstNode).empty;
        defer fields.deinit(_.pool.allocator());
        let sep: u8 = ',';

        while (_.current().kind != .rbrace && _.current().kind != .eof) {
            const field = try _.parseObjectMember();
            try fields.append(_.pool.allocator(), field);
            if (_.match(.comma)) {
                sep = ',';
            } else if (_.match(.semicolon)) {
                sep = ';';
            } else {
                break;
            }
        }
        const closeTok = try _.expect(.rbrace);
        return try _.pool.makeList(.object_type, fields.items, NodeMeta{ separator: sep }, openTok.start, closeTok.end);
    }

    fn parseObjectMember(*_): !*AstNode {
        const startPos = _.current().start;
        let isReadonly = false;
        if (_.current().kind == .kw_readonly && _.peek(1).kind != .colon && _.peek(1).kind != .comma && _.peek(1).kind != .semicolon && _.peek(1).kind != .rbrace) {
            * = _.consume();
            isReadonly = true;
        }

        // Constructor signature: new (...): R
        if (_.current().kind == .kw_new && (_.peek(1).kind == .lparen || _.peek(1).kind == .langle)) {
            * = _.consume();
            let tps: []*AstNode = try _.pool.dupeNodes(&.{});
            if (_.current().kind == .langle) tps = try _.parseTypeParameterList();
            * = try _.expect(.lparen);
            let params = std.ArrayList(*AstNode).empty;
            defer params.deinit(_.pool.allocator());
            if (_.current().kind != .rparen) {
                while (true) {
                    try params.append(_.pool.allocator(), try _.parseType(precVal(.all)));
                    if (!_.match(.comma)) break;
                    if (_.current().kind == .rparen) break;
                }
            }
            const rp = try _.expect(.rparen);
            let ret: (*AstNode)? = null;
            let endPos = rp.end;
            if (_.match(.colon)) {
                const r = try _.parseType(precVal(.all));
                endPos = r.end;
                ret = r;
            }
            return try _.pool.create(AstNode{
                kind: .constructor_signature,
                typeParameters: tps,
                parameters: try _.pool.dupeNodes(params.items),
                returnType: ret,
                start: startPos,
                end: endPos,
            });
        }

        // Call signature: (...): R or <T>(...): R
        if (_.current().kind == .lparen || _.current().kind == .langle) {
            let tps: []*AstNode = try _.pool.dupeNodes(&.{});
            if (_.current().kind == .langle) tps = try _.parseTypeParameterList();
            * = try _.expect(.lparen);
            let params = std.ArrayList(*AstNode).empty;
            defer params.deinit(_.pool.allocator());
            if (_.current().kind != .rparen) {
                while (true) {
                    try params.append(_.pool.allocator(), try _.parseType(precVal(.all)));
                    if (!_.match(.comma)) break;
                    if (_.current().kind == .rparen) break;
                }
            }
            const rp = try _.expect(.rparen);
            let ret: (*AstNode)? = null;
            let endPos = rp.end;
            if (_.match(.colon)) {
                const r = try _.parseType(precVal(.all));
                endPos = r.end;
                ret = r;
            }
            return try _.pool.create(AstNode{
                kind: .call_signature,
                typeParameters: tps,
                parameters: try _.pool.dupeNodes(params.items),
                returnType: ret,
                start: startPos,
                end: endPos,
            });
        }

        // Index / squared property: [k: string]: T or [K in keyof T]: U
        if (_.current().kind == .lbracket) {
            * = _.consume();
            const keyIdent = _.consume();
            const keyName = try _.pool.makeName(keyIdent.text, keyIdent.start, keyIdent.end);
            let keyType: (*AstNode)? = null;
            if (_.match(.colon) || _.match(.kw_in)) {
                keyType = try _.parseType(precVal(.all));
            }
            * = try _.expect(.rbracket);
            const isOpt = _.match(.question);
            let valType: (*AstNode)? = null;
            let endPos = _.current().start;
            if (_.match(.colon)) {
                const v = try _.parseType(precVal(.all));
                endPos = v.end;
                valType = v;
            }
            return try _.pool.create(AstNode{
                kind: .object_square_bracket_property,
                text: keyName.text,
                keyNode: keyType orelse keyName,
                right: valType,
                meta: NodeMeta{ readonlyFlag: isReadonly, optional: isOpt },
                start: startPos,
                end: endPos,
            });
        }

        // Regular field or method signature
        const keyTok = _.consume();
        const keyNode = if (keyTok.kind == .string_tok)
            try _.pool.create(AstNode{
                kind: .string_value,
                text: try _.pool.dupeStr(keyTok.text),
                meta: NodeMeta{ quote: keyTok.quote },
                start: keyTok.start,
                end: keyTok.end,
            })
        else
            try _.pool.makeName(keyTok.text, keyTok.start, keyTok.end);

        const isOpt = _.match(.question);

        // Method signature: foo<T>(a: number): void
        if (_.current().kind == .lparen || _.current().kind == .langle) {
            let tps: []*AstNode = try _.pool.dupeNodes(&.{});
            if (_.current().kind == .langle) tps = try _.parseTypeParameterList();
            * = try _.expect(.lparen);
            let params = std.ArrayList(*AstNode).empty;
            defer params.deinit(_.pool.allocator());
            if (_.current().kind != .rparen) {
                while (true) {
                    try params.append(_.pool.allocator(), try _.parseType(precVal(.all)));
                    if (!_.match(.comma)) break;
                    if (_.current().kind == .rparen) break;
                }
            }
            const rp = try _.expect(.rparen);
            let ret: (*AstNode)? = null;
            let endPos = rp.end;
            if (_.match(.colon)) {
                const r = try _.parseType(precVal(.all));
                endPos = r.end;
                ret = r;
            }
            return try _.pool.create(AstNode{
                kind: .method_signature,
                text: keyNode.text,
                keyNode: keyNode,
                typeParameters: tps,
                parameters: try _.pool.dupeNodes(params.items),
                returnType: ret,
                meta: NodeMeta{ optional: isOpt, readonlyFlag: isReadonly },
                start: startPos,
                end: endPos,
            });
        }

        let rightNode: (*AstNode)? = null;
        let endPos = keyTok.end;
        if (_.match(.colon)) {
            const val = try _.parseType(precVal(.all));
            endPos = val.end;
            rightNode = val;
        }
        return try _.pool.create(AstNode{
            kind: .object_field,
            text: keyNode.text,
            keyNode: keyNode,
            right: rightNode,
            meta: NodeMeta{
                quote: keyTok.quote,
                optional: isOpt,
                readonlyFlag: isReadonly,
            },
            start: startPos,
            end: endPos,
        });
    }

    fn parseTupleOrVariadicBracket(*_): !*AstNode {
        const openTok = _.consume(); // '['
        if (_.current().kind == .rbracket) {
            const closeTok = _.consume();
            return try _.pool.makeList(.tuple_type, &.{}, NodeMeta{}, openTok.start, closeTok.end);
        }
        // Check JSDoc enclosing bracket variadic: [...number]
        if (_.config.allowEnclosingBracketsVariadic && _.current().kind == .dot_dot_dot && !_.config.allowTuple) {
            * = _.consume();
            const elem = try _.parseType(precVal(.all));
            const closeTok = try _.expect(.rbracket);
            return try _.pool.makeUnary(.variadic, elem, NodeMeta{
                position: .prefix,
                hasSquareBrackets: true,
            }, openTok.start, closeTok.end);
        }

        let elems = std.ArrayList(*AstNode).empty;
        defer elems.deinit(_.pool.allocator());
        while (true) {
            const elem = try _.parseType(precVal(.all));
            try elems.append(_.pool.allocator(), elem);
            if (!_.match(.comma)) break;
            if (_.config.allowTrailingComma && _.current().kind == .rbracket) break;
        }
        const closeTok = try _.expect(.rbracket);
        return try _.pool.makeList(.tuple_type, elems.items, NodeMeta{}, openTok.start, closeTok.end);
    }

    fn parseTypeof(*_): !*AstNode {
        const kwTok = _.consume();
        if (!_.config.allowTypeof) return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
        const elem = try _.parseType(precVal(.keyof_typeof));
        return try _.pool.makeUnary(.typeof_type, elem, NodeMeta{}, kwTok.start, elem.end);
    }

    fn parseKeyof(*_): !*AstNode {
        const kwTok = _.consume();
        if (!_.config.allowKeyof) return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
        const elem = try _.parseType(precVal(.keyof_typeof));
        return try _.pool.makeUnary(.keyof_type, elem, NodeMeta{}, kwTok.start, elem.end);
    }

    fn parseReadonlyPrefix(*_): !*AstNode {
        const kwTok = _.consume();
        if (!_.config.allowReadonly) return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
        const elem = try _.parseType(precVal(.keyof_typeof));
        return try _.pool.makeUnary(.readonly_array, elem, NodeMeta{ readonlyFlag: true }, kwTok.start, elem.end);
    }

    fn parseImport(*_): !*AstNode {
        const kwTok = _.consume();
        if (!_.config.allowImport || _.current().kind != .lparen) {
            return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
        }
        * = _.consume(); // '('
        const modStr = try _.parseType(precVal(.all));
        const closeTok = try _.expect(.rparen);
        return try _.pool.makeUnary(.import_type, modStr, NodeMeta{}, kwTok.start, closeTok.end);
    }

    fn parseInfer(*_): !*AstNode {
        const kwTok = _.consume();
        if (!_.config.allowInfer) return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
        const elem = try _.parseType(precVal(.keyof_typeof));
        return try _.pool.makeUnary(.infer_type, elem, NodeMeta{}, kwTok.start, elem.end);
    }

    fn parseAsserts(*_): !*AstNode {
        const kwTok = _.consume();
        if (!_.config.allowAsserts) return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
        const left = try _.parseType(precVal(.keyof_typeof));
        if (_.match(.kw_is)) {
            const right = try _.parseType(precVal(.all));
            return try _.pool.create(AstNode{
                kind: .asserts_type,
                left: left,
                right: right,
                start: kwTok.start,
                end: right.end,
            });
        }
        return try _.pool.makeUnary(.asserts_plain, left, NodeMeta{}, kwTok.start, left.end);
    }

    fn parseUniqueSymbol(*_): !*AstNode {
        const kwTok = _.consume();
        if (_.current().kind == .kw_symbol) {
            const symTok = _.consume();
            return try _.pool.create(AstNode{
                kind: .symbol_type,
                text: "symbol",
                meta: NodeMeta{ uniqueFlag: true },
                start: kwTok.start,
                end: symTok.end,
            });
        }
        return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
    }

    fn parseSymbol(*_): !*AstNode {
        const kwTok = _.consume();
        if (_.match(.lparen)) {
            const elem = try _.parseType(precVal(.all));
            const rp = try _.expect(.rparen);
            return try _.pool.makeUnary(.symbol_type, elem, NodeMeta{}, kwTok.start, rp.end);
        }
        return try _.pool.create(AstNode{
            kind: .symbol_type,
            text: "symbol",
            start: kwTok.start,
            end: kwTok.end,
        });
    }

    fn parseSpecialNamePathOrIdent(*_): !*AstNode {
        const kwTok = _.consume();
        if (_.current().kind == .colon && _.peek(1).kind != .eof) {
            const specType: SpecialNamePathType = switch (kwTok.kind) {
                .kw_event => .event,
                .kw_external => .external,
                else => .module,
            };
            * = _.consume(); // ':'
            let pathBuf = std.ArrayList(u8).empty;
            defer pathBuf.deinit(_.pool.allocator());
            let endPos = _.current().end;
            let quote = QuoteStyle.none;
            if (_.current().kind == .string_tok) {
                const st = _.consume();
                try pathBuf.appendSlice(_.pool.allocator(), st.text);
                quote = st.quote;
                endPos = st.end;
            } else {
                while (_.current().kind == .identifier || _.current().kind == .slash ||
                    _.current().kind == .minus || isKeywordToken(_.current().kind)) {
                    const part = _.consume();
                    try pathBuf.appendSlice(_.pool.allocator(), part.text);
                    endPos = part.end;
                }
            }
            return try _.pool.create(AstNode{
                kind: .special_name_path,
                text: try _.pool.dupeStr(pathBuf.items),
                meta: NodeMeta{ specialType: specType, quote: quote },
                start: kwTok.start,
                end: endPos,
            });
        }
        return try _.pool.makeName(kwTok.text, kwTok.start, kwTok.end);
    }

    fn parseTemplateLiteral(*_): !*AstNode {
        const tok = _.consume();
        let lits = std.ArrayList([]const u8).empty;
        defer lits.deinit(_.pool.allocator());
        let interps = std.ArrayList(*AstNode).empty;
        defer interps.deinit(_.pool.allocator());

        let i: usize = 0;
        let litStart: usize = 0;
        while (i < tok.text.len) {
            if (tok.text[i] == '$' && i + 1 < tok.text.len && tok.text[i + 1] == '{') {
                try lits.append(_.pool.allocator(), try _.pool.dupeStr(tok.text[litStart..i]));
                i += 2;
                const exprStart = i;
                let depth: usize = 1;
                while (i < tok.text.len && depth > 0) {
                    if (tok.text[i] == '{') depth += 1;
                    if (tok.text[i] == '}') depth -= 1;
                    if (depth > 0) i += 1;
                }
                const exprSrc = tok.text[exprStart..i];
                let subLex = Lexer.init(exprSrc, _.config.allowHyphenInIdent);
                const subToks = try subLex.tokenizeAll(_.pool.allocator());
                let subParser = Parser.init(_.pool, subToks, _.config.mode);
                const subNode = try subParser.parse();
                try interps.append(_.pool.allocator(), subNode);
                if (i < tok.text.len && tok.text[i] == '}') i += 1;
                litStart = i;
            } else {
                i += 1;
            }
        }
        try lits.append(_.pool.allocator(), try _.pool.dupeStr(tok.text[litStart..]));
        return try _.pool.create(AstNode{
            kind: .template_literal,
            literals: try _.pool.dupeStrings(lits.items),
            elements: try _.pool.dupeNodes(interps.items),
            meta: NodeMeta{ quote: .backtick },
            start: tok.start,
            end: tok.end,
        });
    }

    fn parseInfix(*_, left: *AstNode, prec: u8): !*AstNode {
        const tok = _.current();
        return switch (tok.kind) {
            .pipe => try _.parseUnion(left, prec),
            .amp => try _.parseIntersection(left, prec),
            .equals => {
                * = _.consume();
                return try _.pool.makeUnary(.optional, left, NodeMeta{ position: .suffix }, left.start, tok.end);
            },
            .question => {
                * = _.consume();
                return try _.pool.makeUnary(.nullable, left, NodeMeta{ position: .suffix }, left.start, tok.end);
            },
            .bang => {
                * = _.consume();
                return try _.pool.makeUnary(.not_nullable, left, NodeMeta{ position: .suffix }, left.start, tok.end);
            },
            .dot_dot_dot => {
                * = _.consume();
                return try _.pool.makeUnary(.variadic, left, NodeMeta{ position: .suffix }, left.start, tok.end);
            },
            .langle => try _.parseGeneric(left, false),
            .dot => {
                if (_.peek(1).kind == .langle && _.config.allowDotGeneric) {
                    * = _.consume(); // '.'
                    return try _.parseGeneric(left, true);
                }
                return try _.parseNamePath(left, .property);
            },
            .tilde => try _.parseNamePath(left, .inner),
            .hash => try _.parseNamePath(left, .instance),
            .lbracket => try _.parseBracketsInfix(left),
            .colon => {
                * = _.consume();
                const right = try _.parseType(precVal(.key_value));
                let isOpt = false;
                let isVar = false;
                let keyName = left.text;
                if (left.kind == .optional) {
                    isOpt = true;
                    if (inner := left.element) keyName = inner.text;
                } else if (left.kind == .variadic) {
                    isVar = true;
                    if (inner := left.element) keyName = inner.text;
                }
                return try _.pool.create(AstNode{
                    kind: .key_value,
                    text: keyName,
                    keyNode: left,
                    right: right,
                    meta: NodeMeta{ optional: isOpt, variadic: isVar },
                    start: left.start,
                    end: right.end,
                });
            },
            .kw_is => {
                * = _.consume();
                const right = try _.parseType(precVal(.infix));
                return try _.pool.makeBinary(.predicate, left, right, NodeMeta{});
            },
            .kw_extends => {
                * = _.consume();
                const extType = try _.parseType(precVal(.nullable));
                * = try _.expect(.question);
                const trueT = try _.parseType(precVal(.key_value));
                * = try _.expect(.colon);
                const falseT = try _.parseType(precVal(.all));
                return try _.pool.create(AstNode{
                    kind: .conditional,
                    checksType: left,
                    extendsType: extType,
                    trueType: trueT,
                    falseType: falseT,
                    start: left.start,
                    end: falseT.end,
                });
            },
            .arrow => {
                * = _.consume();
                const ret = try _.parseType(precVal(.all));
                let params: [1]*AstNode = [left];
                return try _.pool.create(AstNode{
                    kind: .function_type,
                    parameters: try _.pool.dupeNodes(&params),
                    returnType: ret,
                    meta: NodeMeta{ arrow: true, hasParenthesis: false, hasReturnType: true },
                    start: left.start,
                    end: ret.end,
                });
            },
            else => error.UnexpectedToken,
        };
    }

    fn parseUnion(*_, left: *AstNode, prec: u8): !*AstNode {
        let elems = std.ArrayList(*AstNode).empty;
        defer elems.deinit(_.pool.allocator());
        if (left.kind == .union_type) {
            try elems.appendSlice(_.pool.allocator(), left.elements);
        } else {
            try elems.append(_.pool.allocator(), left);
        }
        let endPos = left.end;
        while (_.match(.pipe)) {
            const rhs = try _.parseType(prec);
            if (rhs.kind == .union_type) {
                try elems.appendSlice(_.pool.allocator(), rhs.elements);
            } else {
                try elems.append(_.pool.allocator(), rhs);
            }
            endPos = rhs.end;
        }
        return try _.pool.makeList(.union_type, elems.items, NodeMeta{}, left.start, endPos);
    }

    fn parseIntersection(*_, left: *AstNode, prec: u8): !*AstNode {
        let elems = std.ArrayList(*AstNode).empty;
        defer elems.deinit(_.pool.allocator());
        if (left.kind == .intersection_type) {
            try elems.appendSlice(_.pool.allocator(), left.elements);
        } else {
            try elems.append(_.pool.allocator(), left);
        }
        let endPos = left.end;
        while (_.match(.amp)) {
            const rhs = try _.parseType(prec);
            if (rhs.kind == .intersection_type) {
                try elems.appendSlice(_.pool.allocator(), rhs.elements);
            } else {
                try elems.append(_.pool.allocator(), rhs);
            }
            endPos = rhs.end;
        }
        return try _.pool.makeList(.intersection_type, elems.items, NodeMeta{}, left.start, endPos);
    }

    fn parseGeneric(*_, left: *AstNode, hasDot: bool): !*AstNode {
        * = try _.expect(.langle);
        let args = std.ArrayList(*AstNode).empty;
        defer args.deinit(_.pool.allocator());
        if (_.current().kind != .rangle) {
            while (true) {
                const arg = try _.parseType(precVal(.all));
                try args.append(_.pool.allocator(), arg);
                if (!_.match(.comma)) break;
                if (_.config.allowTrailingComma && _.current().kind == .rangle) break;
            }
        }
        const closeTok = try _.expect(.rangle);
        return try _.pool.create(AstNode{
            kind: .generic,
            left: left,
            elements: try _.pool.dupeNodes(args.items),
            meta: NodeMeta{ brackets: .angle, dot: hasDot },
            start: left.start,
            end: closeTok.end,
        });
    }

    fn parseBracketsInfix(*_, left: *AstNode): !*AstNode {
        * = _.consume(); // '['
        if (_.current().kind == .rbracket) {
            const closeTok = _.consume();
            const arrayName = try _.pool.makeName("Array", left.start, closeTok.end);
            let elems: [1]*AstNode = [left];
            return try _.pool.create(AstNode{
                kind: .generic,
                left: arrayName,
                elements: try _.pool.dupeNodes(&elems),
                meta: NodeMeta{ brackets: .square, dot: false },
                start: left.start,
                end: closeTok.end,
            });
        }
        const indexNode = try _.parseType(precVal(.all));
        const closeTok = try _.expect(.rbracket);
        return try _.pool.create(AstNode{
            kind: .indexed_access_index,
            left: left,
            right: indexNode,
            start: left.start,
            end: closeTok.end,
        });
    }

    fn parseNamePath(*_, left: *AstNode, pathType: PathType): !*AstNode {
        * = _.consume(); // '.', '~', or '#'
        const tok = _.consume();
        const right = if (tok.kind == .string_tok)
            try _.pool.create(AstNode{
                kind: .property,
                text: try _.pool.dupeStr(tok.text),
                meta: NodeMeta{ quote: tok.quote },
                start: tok.start,
                end: tok.end,
            })
        else
            try _.pool.create(AstNode{
                kind: .property,
                text: try _.pool.dupeStr(tok.text),
                start: tok.start,
                end: tok.end,
            });
        return try _.pool.makeBinary(.name_path, left, right, NodeMeta{ pathType: pathType });
    }
}
