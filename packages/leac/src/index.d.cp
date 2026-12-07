// Type definitions for CP

export class Options {
    line_numbers: bool,
}

export class Position {
    line: usize,
    column: usize,
}

export class PositionQuery {
    allocator: std.mem.Allocator,
    offsets: std.ArrayList(i64),
    line_index: usize,
    fn init(allocator: std.mem.Allocator, str: &[]u8): PositionQuery ! AnyErr;
    fn deinit(_: auto);
    fn query(_: auto, offset: usize): Position;
}

export class Token {
    state: &[]u8,
    name: &[]u8,
    text: &[]u8,
    text_owned: bool,
    offset: usize,
    len: usize,
    line: usize,
    column: usize,
}

export class LexerResult {
    allocator: std.mem.Allocator,
    tokens: std.ArrayList(Token),
    offset: usize,
    complete: bool,
    fn deinit(_: auto);
}

export union RuleKind {
    exact_name: void,
    exact_str: &[]u8,
    regex: &[]u8,
    custom: CustomMatcherFn,
}

export class Rule {
    name: &[]u8,
    kind: RuleKind,
    flags: &[]u8,
    discard: bool,
    push: (&Lexer)?,
    pop: bool,
    replace_str: (&[]u8)?,
    replace_fn: ReplacerFn?,
    fn literal(name: &[]u8): Rule;
    fn string(name: &[]u8, str: &[]u8): Rule;
    fn regex(name: &[]u8, pattern: &[]u8, flags: &[]u8): Rule;
    fn replacement(name: &[]u8, pattern: &[]u8, flags: &[]u8, replace_str: &[]u8): Rule;
    fn custom(name: &[]u8, matcher: CustomMatcherFn): Rule;
}

export fn escapeRegExp(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;
export fn toLowerAscii(c: u8): u8;
export fn eqChar(a: u8, b: u8, ci: bool): bool;
export fn isSpaceChar(c: u8): bool;
export fn isWordChar(c: u8): bool;
export fn isDigitChar(c: u8): bool;
export fn matchEscapeClass(esc: u8, c: u8, ci: bool): bool;
export fn matchSingleAtom(pat: &[]u8, pidx: usize, ch: u8, ci: bool): usize?;
export fn atomEnd(pat: &[]u8, pidx: usize): usize;
export class Quant {
    min_rep: usize,
    max_rep: usize,
    next_pidx: usize,
}

export fn parseQuantifier(pat: &[]u8, qidx: usize): Quant;
export fn matchSeq(pat: &[]u8, pidx: usize, input: &[]u8, pos: usize, ci: bool): usize?;
export fn matchStickyPattern(pattern: &[]u8, input: &[]u8, offset: usize, case_insensitive: bool): usize;
export fn applyReplaceTemplate(allocator: std.mem.Allocator, matched: &[]u8, template: &[]u8): []u8 ! AnyErr;
export fn hasFlag(flags: &[]u8, target: u8): bool;
export class Lexer {
    rules: &[]Rule,
    state: &[]u8,
    options: Options,
    fn init(rules: &[]Rule, state: &[]u8, options: Options): Lexer ! AnyErr;
    fn lex(allocator: std.mem.Allocator, str: &[]u8, offset: usize): LexerResult ! AnyErr;
}

export fn createLexer(rules: &[]Rule, state: &[]u8, options: Options): Lexer ! AnyErr;
export fn createLexerWithOptions(rules: &[]Rule, options: Options): Lexer ! AnyErr;
