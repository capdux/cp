// Type definitions for CP

export class RegexOptions {
    bits: u32,
    fn empty(): RegexOptions;
    fn fromBits(bits: u32): RegexOptions;
    fn contains(flag: u32): bool;
    fn with(flag: u32): RegexOptions;
    fn without(flag: u32): RegexOptions;
    fn isIgnoreCase(): bool;
    fn isMultiline(): bool;
    fn isSingleline(): bool;
    fn isExtend(): bool;
    fn isFindNotEmpty(): bool;
}

export class SearchOptions {
    bits: u32,
    fn empty(): SearchOptions;
    fn fromBits(bits: u32): SearchOptions;
    fn contains(flag: u32): bool;
    fn with(flag: u32): SearchOptions;
    fn isNotBol(): bool;
    fn isNotEol(): bool;
    fn isWholeString(): bool;
}

export enum TraverseCallbackAt {
    CallbackAtFirst,
    CallbackAtLast,
    CallbackAtBoth
}

export enum OnigErrorCode {
    Normal,
    Mismatch,
    EmptyPattern,
    UnmatchedParen,
    UnclosedCharClass,
    InvalidQuantifier,
    InvalidEscape,
    InvalidNamedGroup,
    InvalidInterval,
    RetryLimitOver,
    NestLevelOver,
    InvalidUtf8
}

export class OnigError {
    code: OnigErrorCode,
    code_num: i32,
    description: string,
    fn create(code: OnigErrorCode, code_num: i32, desc: string): OnigError;
    fn errorCode(): i32;
    fn message(): string;
}

export fn version(): string;
export fn copyright(): string;
export class CodePointRange {
    start: u32,
    end: u32,
}

export class UserProperty {
    name: string,
    ranges: []CodePointRange,
    fn create(name: string, ranges: &[]CodePointRange): UserProperty;
    fn deinit(_: auto);
    fn contains(cp: u32): bool;
}

export enum MetaChar {
    Escape,
    AnyChar,
    AnyTime,
    ZeroOrOneTime,
    OneOrMoreTime,
    AnyCharAnyTime
}

export class Syntax {
    name: string,
    operators: u64,
    behavior: u32,
    default_options: RegexOptions,
    escape_char: u8,
    anychar_char: u8,
    anytime_char: u8,
    zero_or_one_char: u8,
    one_or_more_char: u8,
    fn oniguruma(): Syntax;
    fn defaultSyntax(): Syntax;
    fn asis(): Syntax;
    fn posixBasic(): Syntax;
    fn posixExtended(): Syntax;
    fn perl(): Syntax;
    fn perlNg(): Syntax;
    fn java(): Syntax;
    fn ruby(): Syntax;
    fn emacs(): Syntax;
    fn grep(): Syntax;
    fn gnuRegex(): Syntax;
    fn hasOperator(op: u64): bool;
    fn hasBehavior(beh: u32): bool;
    fn enableOperator(_: auto, op: u64);
    fn disableOperator(_: auto, op: u64);
    fn isLiteralAsis(): bool;
}

export class RegionPos {
    start: usize,
    end: usize,
    fn create(start: usize, end: usize): RegionPos;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eq(other: RegionPos): bool;
}

export class RegionIter {
    starts: &[]i64,
    ends: &[]i64,
    index: usize,
    fn next(_: auto): RegionPos?;
}

export class CaptureTreeNode {
    group: usize,
    start: usize,
    end: usize,
    child_indices: []usize,
    fn new(group: usize, start: usize, end: usize): CaptureTreeNode;
    fn deinit(_: auto);
    fn pos(): RegionPos;
    fn len(): usize;
    fn isEmpty(): bool;
    fn addChildIndex(_: auto, child_idx: usize);
}

export class CaptureTree {
    nodes: []CaptureTreeNode,
    fn new(): CaptureTree;
    fn deinit(_: auto);
    fn addNode(_: auto, group: usize, start: usize, end: usize): usize;
    fn linkChild(_: auto, parent_idx: usize, child_idx: usize);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
}

export class Region {
    beg: []i64,
    end: []i64,
    fn new(): Region;
    fn withCapacity(capacity: usize): Region;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn reserve(_: auto, new_len: usize);
    fn len(): usize;
    fn isEmpty(): bool;
    fn pos(index: usize): RegionPos?;
    fn setPos(_: auto, index: usize, start: usize, end: usize);
    fn unsetPos(_: auto, index: usize);
    fn iter(): RegionIter;
    fn clone(): Region;
    fn eq(other: Region): bool;
    fn buildCaptureTree(): CaptureTree;
}

export class MatchParam {
    retry_limit_in_match: u64,
    retry_limit_in_search: u64,
    subexp_call_max_nest_level: u32,
    match_stack_limit: u32,
    fn defaultParam(): MatchParam;
    fn setRetryLimitInMatch(_: auto, limit: u64);
    fn setRetryLimitInSearch(_: auto, limit: u64);
    fn setSubexpCallMaxNestLevel(_: auto, level: u32);
    fn setMatchStackLimit(_: auto, limit: u32);
    fn retryLimitInMatch(): u64;
    fn retryLimitInSearch(): u64;
    fn subexpCallMaxNestLevel(): u32;
}

export enum EncodingKind {
    Utf8,
    Ascii,
    Iso8859_1,
    Utf16Le,
    Utf16Be,
    Utf32Le,
    Utf32Be
}

export fn encodingName(enc: EncodingKind): string;
export fn encodingMinByteWidth(enc: EncodingKind): usize;
export class EncodedBytes {
    bytes: &[]u8,
    encoding: EncodingKind,
    fn utf8(s: string): EncodedBytes;
    fn ascii(bytes: &[]u8): EncodedBytes;
    fn withEncoding(bytes: &[]u8, enc: EncodingKind): EncodedBytes;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
}

export class EncodedChars {
    text: string,
    fn fromStr(s: string): EncodedChars;
    fn byteLen(): usize;
    fn charCount(): usize;
    fn charToByteOffset(char_idx: usize): usize;
    fn byteToCharOffset(byte_idx: usize): usize;
}

export enum OpCode {
    Char,
    AnyChar,
    Shorthand,
    CharClass,
    Anchor,
    Jump,
    Split,
    Save,
    Match
}

export class Inst {
    op: OpCode,
    arg1: usize,
    target1: usize,
    target2: usize,
}

export class ByteRange {
    lo: u8,
    hi: u8,
}

export class CompiledCharClass {
    negated: bool,
    ranges: []ByteRange,
    shorthand_mask: u8,
    fn new(negated: bool): CompiledCharClass;
    fn deinit(_: auto);
    fn addRange(_: auto, lo: u8, hi: u8);
    fn matchesByte(b: u8, ignore_case: bool): bool;
}

export class CaptureNameEntry {
    name: string,
    group_index: usize,
}

export class CompiledProgram {
    pattern: string,
    options: RegexOptions,
    syntax: Syntax,
    code: []Inst,
    classes: []CompiledCharClass,
    capture_count: usize,
    named_groups: []CaptureNameEntry,
    fn empty(pattern: string, options: RegexOptions, syntax: Syntax): CompiledProgram;
    fn deinit(_: auto);
    fn lookupNamedGroup(name: string): usize?;
}

export class CompileResult {
    ok: bool,
    program: CompiledProgram,
    err: OnigError?,
    fn deinit(_: auto);
}

export fn compilePattern(pattern: string, options: RegexOptions, syntax: Syntax): CompileResult;
export fn vmMatchAt(prog: CompiledProgram, text: string, start_pos: usize, end_pos: usize, search_opts: SearchOptions, param: MatchParam, region: &mut Region): bool;
export class Captures {
    text: string,
    region: Region,
    offset: usize,
    fn fromRegion(text: string, region: Region, offset: usize): Captures;
    fn deinit(_: auto);
    fn pos(index: usize): RegionPos?;
    fn at(index: usize): string?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn iter(): SubCaptures;
    fn iterPos(): SubCapturesPos;
    fn expand(template: string): []u8;
}

export class SubCaptures {
    text: string,
    region: Region,
    offset: usize,
    index: usize,
    fn deinit(_: auto);
    fn next(_: auto): string?;
}

export class SubCapturesPos {
    region: Region,
    offset: usize,
    index: usize,
    fn deinit(_: auto);
    fn next(_: auto): RegionPos?;
}

export class Regex {
    program: CompiledProgram,
    valid: bool,
    compile_error: OnigError?,
    fn new(pat: string): Regex;
    fn withOptions(pat: string, options: RegexOptions, syntax: Syntax): Regex;
    fn deinit(_: auto);
    fn isValid(): bool;
    fn pattern(): string;
    fn capturesLen(): usize;
    fn captureNamesLen(): usize;
    fn captureNameIndex(name: string): usize?;
    fn captureNames(): &[]CaptureNameEntry;
    fn matchWithOptions(text: string, at: usize, options: SearchOptions, region: &mut Region): usize?;
    fn searchWithOptions(text: string, from_pos: usize, to_pos: usize, options: SearchOptions, region: &mut Region): usize?;
    fn isMatchWhole(text: string): bool;
    fn isMatch(text: string): bool;
    fn find(text: string): RegionPos?;
    fn captures(text: string): Captures?;
    fn captureByName(caps: Captures, name: string): string?;
    fn findAll(text: string): []RegionPos;
    fn split(text: string): []string;
    fn splitN(text: string, limit: usize): []string;
    fn replace(text: string, replacement: string): []u8;
    fn replaceAll(text: string, replacement: string): []u8;
    fn replaceN(text: string, limit: usize, replacement: string): []u8;
}

export class FindMatches {
    matches: []RegionPos,
    index: usize,
    fn collect(re: Regex, text: string): FindMatches;
    fn deinit(_: auto);
    fn next(_: auto): RegionPos?;
    fn remaining(): usize;
}

export class Replacer {
    template: string,
    literal_only: bool,
    fn fromTemplate(template: string): Replacer;
    fn literal(text: string): Replacer;
    fn apply(caps: Captures): []u8;
}

export enum SearchStepKind {
    Match,
    Reject,
    Done
}

export class SearchStep {
    kind: SearchStepKind,
    start: usize,
    end: usize,
    fn matchSpan(start: usize, end: usize): SearchStep;
    fn rejectSpan(start: usize, end: usize): SearchStep;
    fn done(): SearchStep;
    fn isMatch(): bool;
    fn isReject(): bool;
    fn isDone(): bool;
}

export class RegexSearcher {
    haystack: string,
    matches: []RegionPos,
    match_idx: usize,
    cursor: usize,
    finished: bool,
    fn new(re: Regex, haystack: string): RegexSearcher;
    fn deinit(_: auto);
    fn haystackStr(): string;
    fn nextStep(_: auto): SearchStep;
    fn nextMatch(_: auto): RegionPos?;
    fn nextReject(_: auto): RegionPos?;
}

export class CaptureNamesIter {
    entries: &[]CaptureNameEntry,
    index: usize,
    fn fromRegex(re: Regex): CaptureNamesIter;
    fn next(_: auto): CaptureNameEntry?;
    fn remaining(): usize;
}

export class UserPropertyRegistry {
    props: []UserProperty,
    fn new(): UserPropertyRegistry;
    fn deinit(_: auto);
    fn define(_: auto, name: string, ranges: &[]CodePointRange): bool;
    fn containsCodePoint(prop_name: string, cp: u32): bool;
    fn len(): usize;
}

export fn isRegexMetaChar(b: u8): bool;
export fn escapeRegexLiteral(literal: string): []u8;
export class RegexSet {
    patterns: []Regex,
    fn new(): RegexSet;
    fn deinit(_: auto);
    fn addPattern(_: auto, pat: string): bool;
    fn len(): usize;
    fn isMatchAny(text: string): bool;
    fn matchingIndices(text: string): []usize;
}

export fn countMatches(re: Regex, text: string): usize;
export fn shortestMatchEnd(re: Regex, text: string): usize?;
export fn findFirstCapture(re: Regex, text: string, group_idx: usize): string?;
