// Type definitions for CP

import { ParseMode, QuoteStyle, ModifierPosition, PathType, SpecialNamePathType, BracketStyle, NodeKind, NodeMeta, AstNode, AstPool, nodeTypeName, visitorKeys } from "./ast.cp";
import { TokenKind, Token, Lexer, tokenToString } from "./lexer.cp";
import { Precedence, precVal, GrammarConfig, jsdocGrammarConfig, closureGrammarConfig, typescriptGrammarConfig, permissiveGrammarConfig, grammarConfigForMode } from "./precedence.cp";
import { Parser } from "./parser.cp";
import { StringifyOptions, quoteString, stringify, stringifyWithOptions } from "./stringify.cp";
import { CatharsisKind, CatharsisNode, catharsisKindName, catharsisTransform, identityTransform, traverse, countNodes, collectNodeKinds } from "./transform.cp";
export class ParseResult {
    pool: AstPool,
    root: &mut AstNode,
    fn deinit(_: auto);
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn parse(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;
export fn tryParse(allocator: std.mem.Allocator, expression: &[]u8, modes: &[]ParseMode): !ParseResult;
export fn tryParseDefault(allocator: std.mem.Allocator, expression: &[]u8): !ParseResult;
export fn parseName(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;
export fn parseNamePath(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;
