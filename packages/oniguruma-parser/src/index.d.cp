// Type definitions for CP

export class UnicodePropertyAlias {
    alias: &[]u8,
    canonical: &[]u8,
}

export fn isPosixClass(name: &[]u8): bool;
export fn slugifyUnicodeName(alloc: std.mem.Allocator, name: &[]u8): ![]u8;
export fn resolveUnicodePropertyAlias(alloc: std.mem.Allocator, name: &[]u8): !&[]u8;
export fn shortenUnicodeProperty(alloc: std.mem.Allocator, name: &[]u8): !&[]u8;
export fn isHexDigit(b: u8): bool;
export fn onigHexVal(b: u8): u32;
export fn isWordByte(b: u8): bool;
export enum TokenType {
    alternator,
    assertion,
    backreference,
    character,
    character_class_close,
    character_class_hyphen,
    character_class_intersector,
    character_class_open,
    character_set,
    directive,
    group_close,
    group_open,
    named_callout,
    quantifier,
    subroutine
}

export enum TokenCharacterSetKind {
    any,
    digit,
    dot,
    hex,
    newline,
    posix,
    property,
    space,
    text_segment,
    word
}

export enum TokenDirectiveKind {
    flags,
    keep
}

export enum TokenGroupOpenKind {
    absence_repeater,
    atomic,
    capturing,
    group,
    lookahead,
    lookbehind
}

export enum TokenQuantifierKind {
    greedy,
    lazy,
    possessive
}

export enum TokenNamedCalloutKind {
    count,
    cmp,
    err,
    fail,
    max,
    mismatch,
    skip,
    total_count,
    custom
}

export class FlagProperties {
    ignore_case: bool,
    dot_all: bool,
    extended: bool,
    digit_is_ascii: bool,
    posix_is_ascii: bool,
    space_is_ascii: bool,
    word_is_ascii: bool,
    text_segment_grapheme: bool,
    text_segment_word: bool,
}

export class TokenizeRules {
    capture_group: bool,
    singleline: bool,
}

export class TokenizeOptions {
    flags: &[]u8,
    rules: TokenizeRules,
}

export class Token {
    kind: TokenType,
    raw: &[]u8,
    value: u32,
    negate: bool,
    name: &[]u8,
    min: u32,
    max: u32,
    has_max: bool,
    quantifier_kind: TokenQuantifierKind,
    charset_kind: TokenCharacterSetKind,
    group_kind: TokenGroupOpenKind,
    directive_kind: TokenDirectiveKind,
    callout_kind: TokenNamedCalloutKind,
    enable_flags: &[]u8,
    disable_flags: &[]u8,
}

export class TokenizeResult {
    tokens: []Token,
    flags: FlagProperties,
}

export fn parseFlagsString(flags_str: &[]u8): FlagProperties;
export fn formatFlagsString(alloc: std.mem.Allocator, f: FlagProperties): ![]u8;
export fn tokenize(alloc: std.mem.Allocator, pattern: &[]u8, options: TokenizeOptions): !TokenizeResult;
export enum NodeType {
    regex,
    alternative,
    character,
    character_set,
    character_class,
    character_class_range,
    assertion,
    lookaround_assertion,
    capturing_group,
    group,
    quantifier,
    backreference,
    subroutine,
    directive,
    absence_function,
    named_callout
}

export enum CharacterClassKind {
    union_kind,
    intersection_kind
}

export class AstNode {
    kind: NodeType,
    raw: &[]u8,
    value: u32,
    min_cp: u32,
    max_cp: u32,
    negate: bool,
    atomic: bool,
    lookbehind: bool,
    name: &[]u8,
    capture_number: u32,
    min: u32,
    max: u32,
    has_max: bool,
    quantifier_kind: TokenQuantifierKind,
    charset_kind: TokenCharacterSetKind,
    directive_kind: TokenDirectiveKind,
    callout_kind: TokenNamedCalloutKind,
    cc_kind: CharacterClassKind,
    enable_flags: &[]u8,
    disable_flags: &[]u8,
    flags: FlagProperties,
    body: []AstNode,
}

export fn hasOnlyChild(node: AstNode, expected: NodeType): bool;
export fn isAlternativeContainer(node: AstNode): bool;
export fn isQuantifiable(node: AstNode): bool;
export fn parse(alloc: std.mem.Allocator, pattern: &[]u8, options: TokenizeOptions): !AstNode;
export fn toOnigurumaAst(alloc: std.mem.Allocator, pattern: &[]u8, options: TokenizeOptions): !AstNode;
export class OnigurumaRegex {
    pattern: []u8,
    flags: []u8,
}

export fn generate(alloc: std.mem.Allocator, ast: AstNode): !OnigurumaRegex;
export class OptimizationStates {
    alternation_to_class: bool,
    expose_anchors: bool,
    merge_ranges: bool,
    optionalize: bool,
    remove_empty_groups: bool,
    remove_useless_flags: bool,
    unnest_useless_classes: bool,
    unwrap_useless_classes: bool,
    unwrap_useless_groups: bool,
    use_shorthands: bool,
    use_unicode_aliases: bool,
}

export class OptimizeOptions {
    flags: &[]u8,
    rules: TokenizeRules,
    states: OptimizationStates,
}

export fn getOptionalOptimizations(disable: bool): OptimizationStates;
export fn countAstNodes(node: AstNode): usize;
export fn optimizeAst(alloc: std.mem.Allocator, ast: AstNode, states: OptimizationStates): !AstNode;
export fn optimize(alloc: std.mem.Allocator, pattern: &[]u8, options: OptimizeOptions): !OnigurumaRegex;
