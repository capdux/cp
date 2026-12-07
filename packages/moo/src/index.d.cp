// Type definitions for CP

import { strEq, startsWith, findByte, rfindByte } from "cap:ascii";
import { RegexLite, RegexMatch } from "../../regex-lite/src/index.cp";
export class KeywordEntry {
    type_name: string,
    words: &[]string,
}

export class KeywordMap {
    allocator: std.mem.Allocator,
    map: std.StringHashMap(string),
    fn init(allocator: std.mem.Allocator, entries: &[]KeywordEntry): KeywordMap ! MooError;
    fn deinit(_: auto);
    fn lookup(text: string): string?;
}

export fn keywords(allocator: std.mem.Allocator, entries: &[]KeywordEntry): KeywordMap ! MooError;
export class RuleSpec {
    type_name: string,
    match: &[]Pattern,
    include: string?,
    lineBreaks: bool,
    pop: u32,
    next: string?,
    push: string?,
    error_rule: bool,
    fallback: bool,
    value: ValueTransformFn?,
    type_fn: TypeTransformFn?,
    keywords: (&KeywordMap)?,
}

export class StateSpec {
    name: string,
    rules: &[]RuleSpec,
}

export fn errorRule(type_name: string): RuleSpec;
export fn fallbackRule(type_name: string): RuleSpec;
export fn includeState(state_name: string): RuleSpec;
export fn reEscape(allocator: std.mem.Allocator, s: string): []u8 ! MooError;
export fn countCaptureGroups(pat: string): usize;
export fn padLeft(allocator: std.mem.Allocator, s: string, length: usize): []u8 ! MooError;
export fn lastNLines(allocator: std.mem.Allocator, input: string, num_lines: usize): []string ! MooError;
export fn defaultErrorGroup(): CompiledGroup;
export fn patternLessThan(_ctx: void, a: Pattern, b: Pattern): bool;
export fn compileRegexPattern(allocator: std.mem.Allocator, pat: string, line_breaks: bool): CompiledRegex ! MooError;
export fn freeState(allocator: std.mem.Allocator, st: &mut CompiledState);
export fn compileRulesList(allocator: std.mem.Allocator, name: string, rules: &[]RuleSpec, has_states: bool): CompiledState ! MooError;
export fn findStateIndex(states: &[]CompiledState, name: string): usize?;
export fn checkStateGroup(g: CompiledGroup, states: &[]CompiledState): void ! MooError;
export fn compile(allocator: std.mem.Allocator, rules: &[]RuleSpec): Lexer ! MooError;
export fn compileStates(allocator: std.mem.Allocator, raw_states: &[]StateSpec, start: string?): Lexer ! MooError;
export class Token {
    type: string,
    value: string,
    text: string,
    offset: usize,
    lineBreaks: usize,
    line: usize,
    col: usize,
    fn toString(): string;
}

export class LexerState {
    line: usize,
    col: usize,
    state: string,
    stack: []usize,
    queued_group: usize?,
    queued_text: string,
    fn deinit(allocator: std.mem.Allocator);
}

export class Lexer {
    allocator: std.mem.Allocator,
    states: []CompiledState,
    start_state: usize,
    state_idx: usize,
    buffer: string,
    index: usize,
    line: usize,
    col: usize,
    stack: std.ArrayList(usize),
    queued_group: usize?,
    queued_text: string,
    fn initInternal(allocator: std.mem.Allocator, states: []CompiledState, start_state: usize): Lexer;
    fn deinit(_: auto);
    fn currentState(): string;
    fn reset(_: auto, data: string, info: LexerState?): void ! MooError;
    fn save(allocator: std.mem.Allocator): LexerState ! MooError;
    fn setState(_: auto, state_name: string);
    fn pushState(_: auto, state_name: string): void ! MooError;
    fn popState(_: auto);
    fn matchGroupSticky(g: CompiledGroup, slice: string): usize?;
    fn matchGroupFind(g: CompiledGroup, buf: string, start_pos: usize): RegexMatch;
    fn makeToken(_: auto, group: CompiledGroup, text: string, offset: usize): Token ! MooError;
    fn next(_: auto): Token? ! MooError;
    fn formatError(allocator: std.mem.Allocator, token_opt: Token?, message: string): []u8 ! MooError;
    fn has(token_type: string): bool;
    fn clone(allocator: std.mem.Allocator): Lexer ! MooError;
}

