// Type definitions for CP

export enum TokenType {
    SingleLineComment,
    MultiLineComment,
    StringLiteral,
    NoSubstitutionTemplate,
    TemplateHead,
    TemplateMiddle,
    TemplateTail,
    RegularExpressionLiteral,
    IdentifierName,
    NumericLiteral,
    Punctuator,
    WhiteSpace,
    LineTerminatorSequence,
    Invalid
}

export class Token {
    kind: TokenType,
    value: &[]u8,
    closed: bool,
}

export class StripLiteralOptions {
    fillChar: u8,
    filter: FilterFn?,
}

export class StripLiteralDetailedResult {
    result: []u8,
    tokens: []Token,
    fn deinit(allocator: std.mem.Allocator);
}

export fn isIdentStart(b: u8): bool;
export fn isIdentPart(b: u8): bool;
export fn isDigit(b: u8): bool;
export fn isHexDigit(b: u8): bool;
export fn isSpace(b: u8): bool;
export fn isRegexPrecedingKeyword(word: &[]u8): bool;
export fn isRegexPrecedingPunctuator(tok: &[]u8): bool;
export fn scanTemplateContinuation(code: &[]u8, start: usize): Token;
export fn tokenize(allocator: std.mem.Allocator, code: &[]u8): ![]Token;
export fn appendFilledPreservingNewlines(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), body: &[]u8, fillChar: u8): !void;
export fn shouldStrip(body: &[]u8, filter: FilterFn?): bool;
export fn stripLiteralFromToken(allocator: std.mem.Allocator, token: Token, fillChar: u8, filter: FilterFn?): ![]u8;
export fn stripLiteral(allocator: std.mem.Allocator, code: &[]u8, options: StripLiteralOptions): ![]u8;
export fn stripLiteralDetailed(allocator: std.mem.Allocator, code: &[]u8, options: StripLiteralOptions): !StripLiteralDetailedResult;
export fn stripLiteralJsTokens(allocator: std.mem.Allocator, code: &[]u8, options: StripLiteralOptions): !StripLiteralDetailedResult;
