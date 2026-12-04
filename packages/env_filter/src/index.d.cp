// Type definitions for CP

import { trim, eqIgnoreCase, strEq, startsWith, findByte } from "cap:ascii";
export trait Default {
    fn defaultVal(): Self;
}

export trait Display {
    fn fmtDisplay(out: []u8): usize;
}

export trait DebugFmt {
    fn fmtDebug(out: []u8): usize;
}

export trait ErrorTrait {
    fn description(): string;
}

export trait Log {
    fn logEnabled(metadata: Metadata): bool;
    fn logRecord(_: auto, record: Record);
    fn logFlush(_: auto);
}

export fn efltCopyBytes(dst: []u8, offset: usize, src: string): usize;
export fn efltCopyByte(dst: []u8, offset: usize, ch: u8): usize;
export fn efltWriteU32(dst: []u8, offset: usize, val: u32): usize;
export fn efltStrContains(haystack: string, needle: string): bool;
export fn efltOptStrEq(a: string?, b: string?): bool;
export enum LogLevel {
    Off = 0,
    Error = 1,
    Warn = 2,
    Info = 3,
    Debug = 4,
    Trace = 5
}

export class FilterDirective {
    target: string,
    level: LogLevel,
}

export fn efltLevelRank(lvl: LogLevel): u8;
export fn parseLogLevel(s: string): LogLevel?;
export fn efltMatchesTarget(target: string, directive_target: string): bool;
export class EnvFilter {
    directives: [32]FilterDirective,
    count: usize,
    fn empty(): EnvFilter;
    fn sortDesc(_: auto);
    fn addDirective(_: auto, target: string, level: LogLevel): bool;
    fn parse(spec: string): EnvFilter;
    fn directiveCount(): usize;
    fn getDirective(idx: usize): FilterDirective?;
    fn maxLevelFor(target: string): LogLevel;
    fn enabled(target: string, level: LogLevel): bool;
}

export enum Level {
    Error = 1,
    Warn = 2,
    Info = 3,
    Debug = 4,
    Trace = 5
}

export fn levelRank(lvl: Level): u8;
export fn levelAsStr(lvl: Level): string;
export fn levelToFilter(lvl: Level): LevelFilter;
export fn levelMax(): Level;
export enum LevelFilter {
    Off = 0,
    Error = 1,
    Warn = 2,
    Info = 3,
    Debug = 4,
    Trace = 5
}

export fn levelFilterRank(lf: LevelFilter): u8;
export fn levelFilterMax(): LevelFilter;
export fn levelFilterAsStr(lf: LevelFilter): string;
export fn levelFilterToLevel(lf: LevelFilter): Level?;
export fn logLevelToFilter(lvl: LogLevel): LevelFilter;
export fn filterToLogLevel(lf: LevelFilter): LogLevel;
export fn parseLevelFilter(s: string): LevelFilter?;
export fn levelAllowedByFilter(level: Level, filter: LevelFilter): bool;
export class Metadata {
    level_val: Level,
    target_val: string,
    fn new(lvl: Level, tgt: string): Metadata;
    fn level(): Level;
    fn target(): string;
}

export class Record {
    meta: Metadata,
    args_val: string,
    module_path_val: string?,
    file_val: string?,
    line_val: u32?,
    fn new(lvl: Level, tgt: string, msg: string): Record;
    fn withLocation(lvl: Level, tgt: string, msg: string, mod_path: string?, file_name: string?, line_num: u32?): Record;
    fn metadata(): Metadata;
    fn level(): Level;
    fn target(): string;
    fn args(): string;
    fn modulePath(): string?;
    fn file(): string?;
    fn line(): u32?;
}

export class Directive {
    name: string?,
    level: LevelFilter,
    fn new(name: string?, level: LevelFilter): Directive;
    fn global(level: LevelFilter): Directive;
    fn nameLen(): usize;
    fn sameName(other: string?): bool;
}

export fn directivesEnabled(directives: &[]Directive, level: Level, target: string): bool;
export fn sortDirectivesAsc(directives: []Directive);
export enum RegexCompileError {
    UnclosedClass = 1,
    TrailingEscape = 2,
    DanglingQuantifier = 3,
    PatternTooLong = 4
}

export fn regexErrorStr(err: RegexCompileError): string;
export fn validateRegexPattern(pat: string): RegexCompileError?;
export fn regexMatchEscape(esc: u8, ch: u8): bool;
export fn regexAtomEnd(pat: string, p: usize): usize;
export fn regexAtomMatchesByte(pat: string, p: usize, atom_end: usize, ch: u8): bool;
export fn regexMatchHere(pat: string, p: usize, text: string, t: usize, depth: u32): bool;
export fn regexMatchBranch(branch: string, text: string): bool;
export fn regexIsMatch(pat: string, text: string): bool;
export class FilterOpResult {
    value: FilterOp,
    err: RegexCompileError?,
    ok: bool,
}

export class FilterOp {
    inner: string,
    fn pattern(): string;
    fn new(spec: string): FilterOpResult;
    fn new(spec: string): FilterOpResult;
    fn isMatch(s: string): bool;
    fn isMatch(s: string): bool;
}

export enum ParseErrorKind {
    TooManySlashes = 1,
    InvalidSpec = 2,
    InvalidLevel = 3,
    InvalidRegex = 4,
    TooManyDirectives = 5
}

export class ParseError {
    kind: ParseErrorKind,
    details_buf: [256]u8,
    details_len: usize,
    fn new(kind: ParseErrorKind, msg: string): ParseError;
    fn invalidSpec(kind: ParseErrorKind, part: string): ParseError;
    fn tooManySlashes(spec: string): ParseError;
    fn invalidRegex(err: RegexCompileError): ParseError;
    fn detailBytes(): &[]u8;
    fn detailLen(): usize;
}

export class ParseResult {
    directives: [64]Directive,
    directive_count: usize,
    filter_val: FilterOp?,
    errors: [16]ParseError,
    error_count: usize,
    fn empty(): ParseResult;
    fn addDirective(_: auto, directive: Directive);
    fn setFilter(_: auto, op: FilterOp);
    fn addError(_: auto, err: ParseError);
    fn directiveCount(): usize;
    fn getDirective(idx: usize): Directive?;
    fn filter(): FilterOp?;
    fn errorCount(): usize;
    fn getError(idx: usize): ParseError?;
    fn isOk(): bool;
    fn firstError(): ParseError?;
}

export fn parseSpec(spec: string): ParseResult;
export class Filter {
    directives: [64]Directive,
    directive_count: usize,
    filter_op: FilterOp?,
    fn fromParts(dirs: &[]Directive, op: FilterOp?): Filter;
    fn filter(): LevelFilter;
    fn enabled(metadata: Metadata): bool;
    fn matches(record: Record): bool;
    fn enabledTarget(level: Level, target: string): bool;
    fn matchesArgs(level: Level, target: string, args: string): bool;
    fn directiveCount(): usize;
    fn getDirective(idx: usize): Directive?;
    fn messageFilter(): FilterOp?;
}

export class Builder {
    directives: [64]Directive,
    directive_count: usize,
    filter_op: FilterOp?,
    built: bool,
    ignored_error_count: usize,
    fn new(): Builder;
    fn fromEnvValue(env_val: string?): Builder;
    fn insertDirective(_: auto, directive: Directive);
    fn filterModule(_: auto, module: string, level: LevelFilter);
    fn filterLevel(_: auto, level: LevelFilter);
    fn filter(_: auto, module: string?, level: LevelFilter);
    fn parse(_: auto, filters: string);
    fn tryParse(_: auto, filters: string): ParseError?;
    fn build(_: auto): Filter;
    fn isBuilt(): bool;
    fn directiveCount(): usize;
    fn ignoredErrorCount(): usize;
}

export class NullLogger {
    logged_count: usize,
    flush_count: usize,
    fn new(): NullLogger;
}

export class RecordingLogger {
    records: [64]Record,
    count: usize,
    flush_count: usize,
    min_level: LevelFilter,
    fn new(): RecordingLogger;
    fn withMaxLevel(max_level: LevelFilter): RecordingLogger;
    fn recordCount(): usize;
    fn getRecord(idx: usize): Record?;
    fn flushCount(): usize;
    fn clear(_: auto);
}

export class FilteredLog {
    log: T,
    filter: Filter,
    fn new(log: T, filter: Filter): FilteredLog<T>;
    fn enabled(metadata: Metadata): bool;
    fn dispatch(_: auto, record: Record);
    fn flush(_: auto);
}

export fn tryBuildFilter(spec: string): Filter?;
export fn buildFilterLossy(spec: string): Filter;
export fn filterToEnvFilter(f: Filter): EnvFilter;
export fn formatFilterSpec(f: Filter, out: []u8): usize;
