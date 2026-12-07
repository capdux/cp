// Source: npm/jsdoc-type-pratt-parser@9.5.1 (https://github.com/jsdoc-type-pratt-parser/jsdoc-type-pratt-parser, MIT) | Upstream LOC: 3170 -> CP LOC: 2710 (85.5%)
const std = @import("std");
import {
    ParseMode, QuoteStyle, ModifierPosition, PathType, SpecialNamePathType,
    BracketStyle, NodeKind, NodeMeta, AstNode, AstPool, nodeTypeName, visitorKeys
} from "./ast.cp";
import { TokenKind, Token, Lexer, tokenToString } from "./lexer.cp";
import {
    Precedence, precVal, GrammarConfig,
    jsdocGrammarConfig, closureGrammarConfig, typescriptGrammarConfig,
    permissiveGrammarConfig, grammarConfigForMode
} from "./precedence.cp";
import { Parser } from "./parser.cp";
import { StringifyOptions, quoteString, stringify, stringifyWithOptions } from "./stringify.cp";
import {
    CatharsisKind, CatharsisNode, catharsisKindName,
    catharsisTransform, identityTransform, traverse, countNodes, collectNodeKinds
} from "./transform.cp";

pub {
    ParseMode, QuoteStyle, ModifierPosition, PathType, SpecialNamePathType,
    BracketStyle, NodeKind, NodeMeta, AstNode, AstPool, nodeTypeName, visitorKeys,
    TokenKind, Token, Lexer, tokenToString,
    Precedence, precVal, GrammarConfig,
    jsdocGrammarConfig, closureGrammarConfig, typescriptGrammarConfig,
    permissiveGrammarConfig, grammarConfigForMode,
    Parser,
    StringifyOptions, quoteString, stringify, stringifyWithOptions,
    CatharsisKind, CatharsisNode, catharsisKindName,
    catharsisTransform, identityTransform, traverse, countNodes, collectNodeKinds
};

pub const VERSION: []const u8 = "9.5.1";

pub struct ParseResult {
    pool: AstPool,
    root: *AstNode,

    pub fn deinit(*_) {
        _.pool.deinit();
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try stringify(allocator, _.root);
    }
}

pub fn parse(allocator: std.mem.Allocator, expression: []const u8, mode: ParseMode): !ParseResult {
    let pool = AstPool.init(allocator);
    errdefer pool.deinit();

    const cfg = grammarConfigForMode(mode);
    let lexer = Lexer.init(expression, cfg.allowHyphenInIdent);
    const tokens = try lexer.tokenizeAll(pool.allocator());
    let parser = Parser.init(&pool, tokens, mode);
    const root = try parser.parse();

    return ParseResult{
        pool: pool,
        root: root,
    };
}

pub fn tryParse(allocator: std.mem.Allocator, expression: []const u8, modes: []const ParseMode): !ParseResult {
    let lastErr: anyerror = error.InvalidModeList;
    for (m of modes) {
        const res = parse(allocator, expression, m) catch {
            continue;
        };
        return res;
    }
    return lastErr;
}

pub fn tryParseDefault(allocator: std.mem.Allocator, expression: []const u8): !ParseResult {
    const defaultModes: [3]ParseMode = [.typescript, .closure, .jsdoc];
    return try tryParse(allocator, expression, &defaultModes);
}

pub fn parseName(allocator: std.mem.Allocator, expression: []const u8, mode: ParseMode): !ParseResult {
    return try parse(allocator, expression, mode);
}

pub fn parseNamePath(allocator: std.mem.Allocator, expression: []const u8, mode: ParseMode): !ParseResult {
    return try parse(allocator, expression, mode);
}
