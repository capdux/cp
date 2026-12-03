// Source: crates.io/env_filter (https://github.com/rust-cli/env_logger)
/// Filtering for log records (1:1 port of Rust `env_filter` v2.0.0).
///
/// You can use the `Filter` and `Builder` types in your own logger implementation
/// to use the same `RUST_LOG`-style filter parsing and matching as `env_logger`.
///
/// ## Using `env_filter` in your own logger
///
/// Call `Builder.parse` or `Builder.tryParse` to parse directives from a string
/// when constructing your logger, then call `Builder.build` to obtain a `Filter`.
/// Call `Filter.matches` to check whether a `Record` should be logged based on
/// the parsed module directives and optional `/filter` message matcher.
///
/// ## Preserved Zero-Allocation Fast-Path API
///
/// All original `@cap/env-filter` exports (`LogLevel`, `FilterDirective`,
/// `EnvFilter`, `parseLogLevel`) are preserved with 100% backward compatibility.

import { trim, eqIgnoreCase, strEq, startsWith, findByte } from "cap:ascii";

// ============================================================================
// Compile-Time Feature Gates (Mirroring Cargo.toml features)
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag mirroring Cargo's `regex` feature (`#[cfg(feature = "regex")]`).
pub const FEATURE_REGEX: bool = true;

/// Maximum number of directives stored in a fixed-capacity `Builder` / `Filter`.
pub const MAX_DIRECTIVES: usize = 64;

/// Maximum number of parse errors collected during a single `parseSpec` call.
pub const MAX_PARSE_ERRORS: usize = 16;

/// Maximum length in bytes of a formatted `ParseError` detail message.
pub const MAX_ERROR_LEN: usize = 256;

/// Maximum number of recorded log entries in `RecordingLogger`.
pub const MAX_LOG_RECORDS: usize = 64;

// ============================================================================
// Core Traits (1:1 parity with core::fmt, Default, std::error::Error, log::Log)
// ============================================================================

/// Trait for types that have a sensible default value (`core::default::Default`).
pub trait Default {
    fn defaultVal(): Self;
}

/// Trait for user-facing formatting into a byte buffer (`core::fmt::Display`).
pub trait Display {
    fn fmtDisplay(out: []u8): usize;
}

/// Trait for programmer-facing debug formatting into a byte buffer (`core::fmt::Debug`).
pub trait DebugFmt {
    fn fmtDebug(out: []u8): usize;
}

/// Trait for error types with a textual description (`std::error::Error`).
@cfg(FEATURE_STD)
pub trait ErrorTrait {
    fn description(): string;
}

/// Trait representing a logger sink (`log::Log`).
///
/// Implementations decide whether metadata is enabled, process matching log
/// records, and flush any buffered output.
pub trait Log {
    /// Determines if a log message with the specified metadata would be logged.
    fn logEnabled(metadata: Metadata): bool;
    /// Logs the `Record`.
    fn logRecord(*_, record: Record);
    /// Flushes any buffered records.
    fn logFlush(*_);
}

// ============================================================================
// Internal Buffer Formatting Helpers
// ============================================================================

fn efltCopyBytes(dst: []u8, offset: usize, src: string): usize {
    let pos: usize = offset;
    let i: usize = 0;
    while (i < src.len && pos < dst.len) : (i += 1) {
        dst[pos] = src[i];
        pos += 1;
    }
    return pos;
}

fn efltCopyByte(dst: []u8, offset: usize, ch: u8): usize {
    if (offset < dst.len) {
        dst[offset] = ch;
        return offset + 1;
    }
    return offset;
}

fn efltWriteU32(dst: []u8, offset: usize, val: u32): usize {
    let tmp: [16]u8 = undefined;
    let n: usize = 0;
    let v: u32 = val;
    if (v == 0) {
        return efltCopyByte(dst, offset, '0');
    }
    while (v > 0) {
        tmp[n] = ('0' as u8) + ((v % 10) as u8);
        v = v / 10;
        n += 1;
    }
    let pos: usize = offset;
    let i: usize = 0;
    while (i < n && pos < dst.len) : (i += 1) {
        dst[pos] = tmp[n - 1 - i];
        pos += 1;
    }
    return pos;
}

fn efltStrContains(haystack: string, needle: string): bool {
    if (needle.len == 0) {
        return true;
    }
    if (needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    const limit: usize = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        let j: usize = 0;
        let matched: bool = true;
        while (j < needle.len) : (j += 1) {
            if (haystack[i + j] != needle[j]) {
                matched = false;
                break;
            }
        }
        if (matched) {
            return true;
        }
    }
    return false;
}

fn efltOptStrEq(a: string?, b: string?): bool {
    if (sa := a) {
        if (sb := b) {
            return strEq(sa, sb);
        }
        return false;
    }
    if (_ := b) {
        return false;
    }
    return true;
}

// ============================================================================
// Preserved Public API: LogLevel, FilterDirective, parseLogLevel, EnvFilter
// ============================================================================

/// Severity level for zero-allocation `EnvFilter` matching.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LogLevel: u8 {
    Off = 0,
    Error = 1,
    Warn = 2,
    Info = 3,
    Debug = 4,
    Trace = 5,
}

/// A single `(target, level)` rule in the zero-allocation `EnvFilter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FilterDirective {
    target: string,
    level: LogLevel,
}

fn efltLevelRank(lvl: LogLevel): u8 {
    switch (lvl) {
        LogLevel.Off => return 0,
        LogLevel.Error => return 1,
        LogLevel.Warn => return 2,
        LogLevel.Info => return 3,
        LogLevel.Debug => return 4,
        LogLevel.Trace => return 5,
    }
}

/// Parse a case-insensitive log level string (`off`, `error`, `warn`, `info`, `debug`, `trace`).
///
/// Leading and trailing ASCII whitespace is ignored. Returns `null` if the
/// string does not correspond to a valid `LogLevel`.
pub fn parseLogLevel(s: string): LogLevel? {
    const trimmed = trim(s);
    if (eqIgnoreCase(trimmed, "off")) {
        return LogLevel.Off;
    }
    if (eqIgnoreCase(trimmed, "error")) {
        return LogLevel.Error;
    }
    if (eqIgnoreCase(trimmed, "warn")) {
        return LogLevel.Warn;
    }
    if (eqIgnoreCase(trimmed, "info")) {
        return LogLevel.Info;
    }
    if (eqIgnoreCase(trimmed, "debug")) {
        return LogLevel.Debug;
    }
    if (eqIgnoreCase(trimmed, "trace")) {
        return LogLevel.Trace;
    }
    return null;
}

fn efltMatchesTarget(target: string, directive_target: string): bool {
    if (directive_target.len == 0) {
        return true;
    }
    if (!startsWith(target, directive_target)) {
        return false;
    }
    if (target.len == directive_target.len) {
        return true;
    }
    if (target.len >= directive_target.len + 2) {
        if (target[directive_target.len] == ':' && target[directive_target.len + 1] == ':') {
            return true;
        }
    }
    return false;
}

/// Zero-allocation `RUST_LOG`-style hierarchical module filter with `::` boundary matching.
///
/// Directives are kept sorted in descending order of `target.len` so the first
/// matching directive is always the most specific module prefix.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EnvFilter {
    directives: [32]FilterDirective,
    count: usize,

    /// Construct an empty `EnvFilter` with no active directives.
    static fn empty(): EnvFilter {
        let items: [32]FilterDirective = undefined;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            items[i] = FilterDirective{ target: "", level: LogLevel.Off };
        }
        return EnvFilter{
            directives: items,
            count: 0,
        };
    }

    /// Insertion-sort directives in descending order of `target.len`.
    fn sortDesc(*_) {
        let i: usize = 1;
        while (i < _.count) : (i += 1) {
            const key = _.directives[i];
            let j: usize = i;
            while (j > 0 && _.directives[j - 1].target.len < key.target.len) {
                _.directives[j] = _.directives[j - 1];
                j -= 1;
            }
            _.directives[j] = key;
        }
    }

    /// Add or replace a directive for `target` at `level`.
    ///
    /// Returns `false` if the 32-entry fixed table is full and `target` is new.
    fn addDirective(*_, target: string, level: LogLevel): bool {
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (strEq(_.directives[i].target, target)) {
                _.directives[i].level = level;
                return true;
            }
        }
        if (_.count >= 32) {
            return false;
        }
        _.directives[_.count] = FilterDirective{
            target: target,
            level: level,
        };
        _.count += 1;
        _.sortDesc();
        return true;
    }

    /// Parse a comma-separated `RUST_LOG` specification into an `EnvFilter`.
    static fn parse(spec: string): EnvFilter {
        let f = EnvFilter.empty();
        let pos: usize = 0;
        while (pos <= spec.len) {
            let end: usize = pos;
            while (end < spec.len && spec[end] != ',') {
                end += 1;
            }
            const part = trim(spec[pos..end]);
            if (part.len > 0) {
                if (eq_idx := findByte(part, '=', 0)) {
                    const lhs = trim(part[0..eq_idx]);
                    const rhs = trim(part[(eq_idx + 1)..part.len]);
                    if (lvl := parseLogLevel(rhs)) {
                        * = f.addDirective(lhs, lvl);
                    }
                } else {
                    if (lvl := parseLogLevel(part)) {
                        * = f.addDirective("", lvl);
                    } else {
                        * = f.addDirective(part, LogLevel.Trace);
                    }
                }
            }
            if (end >= spec.len) {
                break;
            }
            pos = end + 1;
        }
        return f;
    }

    /// Return the number of stored directives.
    fn directiveCount(): usize {
        return _.count;
    }

    /// Return the directive at `idx`, or `null` if out of bounds.
    fn getDirective(idx: usize): FilterDirective? {
        if (idx >= _.count) {
            return null;
        }
        return _.directives[idx];
    }

    /// Return the maximum enabled `LogLevel` for `target`.
    fn maxLevelFor(target: string): LogLevel {
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (efltMatchesTarget(target, _.directives[i].target)) {
                return _.directives[i].level;
            }
        }
        return LogLevel.Off;
    }

    /// Return `true` if a record at `(target, level)` should be logged.
    fn enabled(target: string, level: LogLevel): bool {
        const req = efltLevelRank(level);
        if (req == 0) {
            return false;
        }
        const max_lvl = _.maxLevelFor(target);
        return req <= efltLevelRank(max_lvl);
    }
}

impl Default for EnvFilter {
    pub fn defaultVal(): EnvFilter {
        return EnvFilter.empty();
    }
}

impl DebugFmt for EnvFilter {
    pub fn fmtDebug(out: []u8): usize {
        let pos = efltCopyBytes(out, 0, "EnvFilter { count: ");
        pos = efltWriteU32(out, pos, _.count as u32);
        pos = efltCopyBytes(out, pos, " }");
        return pos;
    }
}

// ============================================================================
// Log Domain Model (`log::Level`, `log::LevelFilter`, `Metadata`, `Record`)
// ============================================================================

/// An enum representing the available verbosity levels of the logger (`log::Level`).
///
/// Typical usage includes: checking if a certain `Level` is enabled with
/// `Filter.enabled`, specifying the `Level` of a `Record`, and comparing levels
/// against a `LevelFilter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Level: u8 {
    /// The "error" level. Designates very serious errors.
    Error = 1,
    /// The "warn" level. Designates hazardous situations.
    Warn = 2,
    /// The "info" level. Designates useful information.
    Info = 3,
    /// The "debug" level. Designates lower priority information.
    Debug = 4,
    /// The "trace" level. Designates very low priority, often extremely verbose, information.
    Trace = 5,
}

/// Return the numeric rank of a `Level` (`Error = 1` .. `Trace = 5`).
pub fn levelRank(lvl: Level): u8 {
    switch (lvl) {
        Level.Error => return 1,
        Level.Warn => return 2,
        Level.Info => return 3,
        Level.Debug => return 4,
        Level.Trace => return 5,
    }
}

/// Convert a `Level` to its uppercase ASCII name.
pub fn levelAsStr(lvl: Level): string {
    switch (lvl) {
        Level.Error => return "ERROR",
        Level.Warn => return "WARN",
        Level.Info => return "INFO",
        Level.Debug => return "DEBUG",
        Level.Trace => return "TRACE",
    }
}

/// Convert a `Level` to the corresponding `LevelFilter`.
pub fn levelToFilter(lvl: Level): LevelFilter {
    switch (lvl) {
        Level.Error => return LevelFilter.Error,
        Level.Warn => return LevelFilter.Warn,
        Level.Info => return LevelFilter.Info,
        Level.Debug => return LevelFilter.Debug,
        Level.Trace => return LevelFilter.Trace,
    }
}

/// Return the most verbose `Level` (`Level.Trace`).
pub fn levelMax(): Level {
    return Level.Trace;
}

/// An enum representing the available verbosity level filters of the logger (`log::LevelFilter`).
///
/// A `LevelFilter` may be compared directly to a `Level`. Use this type to
/// configure the maximum verbosity accepted by a `Builder` or `Filter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LevelFilter: u8 {
    /// A level lower than all log levels.
    Off = 0,
    /// Corresponds to the `Error` log level.
    Error = 1,
    /// Corresponds to the `Warn` log level.
    Warn = 2,
    /// Corresponds to the `Info` log level.
    Info = 3,
    /// Corresponds to the `Debug` log level.
    Debug = 4,
    /// Corresponds to the `Trace` log level.
    Trace = 5,
}

/// Return the numeric rank of a `LevelFilter` (`Off = 0` .. `Trace = 5`).
pub fn levelFilterRank(lf: LevelFilter): u8 {
    switch (lf) {
        LevelFilter.Off => return 0,
        LevelFilter.Error => return 1,
        LevelFilter.Warn => return 2,
        LevelFilter.Info => return 3,
        LevelFilter.Debug => return 4,
        LevelFilter.Trace => return 5,
    }
}

/// Return the most verbose `LevelFilter` (`LevelFilter.Trace`), matching `LevelFilter::max()`.
pub fn levelFilterMax(): LevelFilter {
    return LevelFilter.Trace;
}

/// Convert a `LevelFilter` to its uppercase ASCII name.
pub fn levelFilterAsStr(lf: LevelFilter): string {
    switch (lf) {
        LevelFilter.Off => return "OFF",
        LevelFilter.Error => return "ERROR",
        LevelFilter.Warn => return "WARN",
        LevelFilter.Info => return "INFO",
        LevelFilter.Debug => return "DEBUG",
        LevelFilter.Trace => return "TRACE",
    }
}

/// Convert a `LevelFilter` into a `Level`, returning `null` for `LevelFilter.Off`.
pub fn levelFilterToLevel(lf: LevelFilter): Level? {
    switch (lf) {
        LevelFilter.Off => return null,
        LevelFilter.Error => return Level.Error,
        LevelFilter.Warn => return Level.Warn,
        LevelFilter.Info => return Level.Info,
        LevelFilter.Debug => return Level.Debug,
        LevelFilter.Trace => return Level.Trace,
    }
}

/// Convert a legacy `LogLevel` into a `LevelFilter`.
pub fn logLevelToFilter(lvl: LogLevel): LevelFilter {
    switch (lvl) {
        LogLevel.Off => return LevelFilter.Off,
        LogLevel.Error => return LevelFilter.Error,
        LogLevel.Warn => return LevelFilter.Warn,
        LogLevel.Info => return LevelFilter.Info,
        LogLevel.Debug => return LevelFilter.Debug,
        LogLevel.Trace => return LevelFilter.Trace,
    }
}

/// Convert a `LevelFilter` into a legacy `LogLevel`.
pub fn filterToLogLevel(lf: LevelFilter): LogLevel {
    switch (lf) {
        LevelFilter.Off => return LogLevel.Off,
        LevelFilter.Error => return LogLevel.Error,
        LevelFilter.Warn => return LogLevel.Warn,
        LevelFilter.Info => return LogLevel.Info,
        LevelFilter.Debug => return LogLevel.Debug,
        LevelFilter.Trace => return LogLevel.Trace,
    }
}

/// Parse a `LevelFilter` from a case-insensitive string (`off`, `error`, `warn`,
/// `info`, `debug`, `trace`), matching Rust `log::LevelFilter::from_str`.
pub fn parseLevelFilter(s: string): LevelFilter? {
    if (eqIgnoreCase(s, "off")) {
        return LevelFilter.Off;
    }
    if (eqIgnoreCase(s, "error")) {
        return LevelFilter.Error;
    }
    if (eqIgnoreCase(s, "warn")) {
        return LevelFilter.Warn;
    }
    if (eqIgnoreCase(s, "info")) {
        return LevelFilter.Info;
    }
    if (eqIgnoreCase(s, "debug")) {
        return LevelFilter.Debug;
    }
    if (eqIgnoreCase(s, "trace")) {
        return LevelFilter.Trace;
    }
    return null;
}

/// Return `true` if `level <= filter` (`log::Level <= log::LevelFilter`).
pub fn levelAllowedByFilter(level: Level, filter: LevelFilter): bool {
    return levelRank(level) <= levelFilterRank(filter);
}

/// Metadata about a log message (`log::Metadata`).
///
/// Used by `Filter.enabled` to quickly decide whether a log event should be
/// evaluated before formatting message arguments.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Metadata {
    level_val: Level,
    target_val: string,

    /// Create a new `Metadata` with the specified `lvl` and `tgt`.
    static fn new(lvl: Level, tgt: string): Metadata {
        return Metadata{
            level_val: lvl,
            target_val: tgt,
        };
    }

    /// The verbosity level of the message.
    fn level(): Level {
        return _.level_val;
    }

    /// The name of the target of the directive.
    fn target(): string {
        return _.target_val;
    }
}

impl Default for Metadata {
    pub fn defaultVal(): Metadata {
        return Metadata.new(Level.Info, "");
    }
}

/// The "payload" of a log message (`log::Record`).
///
/// `Record` carries the `Metadata`, formatted message arguments (`args`), and
/// optional source location (`module_path`, `file`, `line`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Record {
    meta: Metadata,
    args_val: string,
    module_path_val: string?,
    file_val: string?,
    line_val: u32?,

    /// Construct a `Record` with the given `lvl`, `tgt`, and message `msg`.
    static fn new(lvl: Level, tgt: string, msg: string): Record {
        return Record{
            meta: Metadata.new(lvl, tgt),
            args_val: msg,
            module_path_val: null,
            file_val: null,
            line_val: null,
        };
    }

    /// Construct a `Record` with full source-location metadata.
    static fn withLocation(
        lvl: Level,
        tgt: string,
        msg: string,
        mod_path: string?,
        file_name: string?,
        line_num: u32?,
    ): Record {
        return Record{
            meta: Metadata.new(lvl, tgt),
            args_val: msg,
            module_path_val: mod_path,
            file_val: file_name,
            line_val: line_num,
        };
    }

    /// Metadata about the log directive.
    fn metadata(): Metadata {
        return _.meta;
    }

    /// The verbosity level of the message.
    fn level(): Level {
        return _.meta.level();
    }

    /// The name of the target of the directive.
    fn target(): string {
        return _.meta.target();
    }

    /// The message body.
    fn args(): string {
        return _.args_val;
    }

    /// The module path of the message, if known.
    fn modulePath(): string? {
        return _.module_path_val;
    }

    /// The source file containing the message, if known.
    fn file(): string? {
        return _.file_val;
    }

    /// The line containing the message, if known.
    fn line(): u32? {
        return _.line_val;
    }
}

impl Default for Record {
    pub fn defaultVal(): Record {
        return Record.new(Level.Info, "", "");
    }
}

// ============================================================================
// directive.rs — Directive struct & enabled() matching
// ============================================================================

/// A single parsed logging directive (`env_filter::directive::Directive`).
///
/// When `name` is `null`, the directive acts as a global fallback for all
/// targets. Otherwise it applies to any target starting with `name`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Directive {
    /// Optional target module prefix (`None` means global directive).
    pub name: string?,
    /// Maximum verbosity level enabled by this directive.
    pub level: LevelFilter,

    /// Create a module-scoped directive.
    static fn new(name: string?, level: LevelFilter): Directive {
        return Directive{
            name: name,
            level: level,
        };
    }

    /// Create a global directive (`name = null`).
    static fn global(level: LevelFilter): Directive {
        return Directive{
            name: null,
            level: level,
        };
    }

    /// Return the byte length of `name`, or `0` if global.
    fn nameLen(): usize {
        if (n := _.name) {
            return n.len;
        }
        return 0;
    }

    /// Check whether this directive's name equals `other`.
    fn sameName(other: string?): bool {
        return efltOptStrEq(_.name, other);
    }
}

impl Default for Directive {
    pub fn defaultVal(): Directive {
        return Directive.global(LevelFilter.Off);
    }
}

impl DebugFmt for Directive {
    pub fn fmtDebug(out: []u8): usize {
        let pos = efltCopyBytes(out, 0, "Directive { name: ");
        if (n := _.name) {
            pos = efltCopyBytes(out, pos, "Some(\"");
            pos = efltCopyBytes(out, pos, n);
            pos = efltCopyBytes(out, pos, "\")");
        } else {
            pos = efltCopyBytes(out, pos, "None");
        }
        pos = efltCopyBytes(out, pos, ", level: ");
        pos = efltCopyBytes(out, pos, levelFilterAsStr(_.level));
        pos = efltCopyBytes(out, pos, " }");
        return pos;
    }
}

/// Check whether a `level` and `target` are enabled by a pre-sorted slice of directives.
///
/// Mirrors Rust `env_filter::directive::enabled`: searches from the end of
/// `directives` (longest prefix first, assuming ascending `name.len` order)
/// and returns `level <= directive.level` for the first matching directive.
pub fn directivesEnabled(directives: []const Directive, level: Level, target: string): bool {
    let i: usize = directives.len;
    while (i > 0) {
        i -= 1;
        const d = directives[i];
        if (name := d.name) {
            if (!startsWith(target, name)) {
                continue;
            }
        }
        return levelAllowedByFilter(level, d.level);
    }
    return false;
}

/// Sort a mutable slice of `Directive`s in ascending order of `name.len`.
///
/// Uses stable insertion sort so equal-length directives preserve insertion order.
pub fn sortDirectivesAsc(directives: []Directive) {
    let i: usize = 1;
    while (i < directives.len) : (i += 1) {
        const key = directives[i];
        const key_len = key.nameLen();
        let j: usize = i;
        while (j > 0 && directives[j - 1].nameLen() > key_len) {
            directives[j] = directives[j - 1];
            j -= 1;
        }
        directives[j] = key;
    }
}

// ============================================================================
// op.rs — FilterOp (Message Filter with @cfg(FEATURE_REGEX) & Substring Fallback)
// ============================================================================

/// Error returned when compiling a regex `FilterOp` fails.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RegexCompileError: u8 {
    /// Unclosed character class `[...`.
    UnclosedClass = 1,
    /// Trailing backslash `\` with no escaped character.
    TrailingEscape = 2,
    /// Unmatched quantifier (`*`, `+`, `?`) with no preceding atom.
    DanglingQuantifier = 3,
    /// Pattern exceeded the maximum supported compiled instruction length.
    PatternTooLong = 4,
}

/// Return a human-readable description for a `RegexCompileError`.
pub fn regexErrorStr(err: RegexCompileError): string {
    switch (err) {
        RegexCompileError.UnclosedClass => return "unclosed character class '['",
        RegexCompileError.TrailingEscape => return "trailing escape '\\'",
        RegexCompileError.DanglingQuantifier => return "dangling repetition quantifier",
        RegexCompileError.PatternTooLong => return "regex pattern too long",
    }
}

/// Validate basic regex syntax before constructing a `FilterOp` in regex mode.
@cfg(FEATURE_REGEX)
pub fn validateRegexPattern(pat: string): RegexCompileError? {
    if (pat.len > 256) {
        return RegexCompileError.PatternTooLong;
    }
    let i: usize = 0;
    let in_class: bool = false;
    let can_quantify: bool = false;
    while (i < pat.len) : (i += 1) {
        const ch = pat[i];
        if (ch == '\\') {
            if (i + 1 >= pat.len) {
                return RegexCompileError.TrailingEscape;
            }
            i += 1;
            if (!in_class) {
                can_quantify = true;
            }
            continue;
        }
        if (in_class) {
            if (ch == ']') {
                in_class = false;
                can_quantify = true;
            }
            continue;
        }
        if (ch == '[') {
            in_class = true;
            can_quantify = false;
            continue;
        }
        if (ch == '*' || ch == '+' || ch == '?') {
            if (!can_quantify) {
                return RegexCompileError.DanglingQuantifier;
            }
            can_quantify = false;
            continue;
        }
        if (ch == '|' || ch == '^' || ch == '$') {
            can_quantify = false;
            continue;
        }
        can_quantify = true;
    }
    if (in_class) {
        return RegexCompileError.UnclosedClass;
    }
    return null;
}

@cfg(FEATURE_REGEX)
fn regexMatchEscape(esc: u8, ch: u8): bool {
    if (esc == 'd') {
        return ch >= '0' && ch <= '9';
    }
    if (esc == 'D') {
        return !(ch >= '0' && ch <= '9');
    }
    if (esc == 'w') {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
    }
    if (esc == 'W') {
        return !((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_');
    }
    if (esc == 's') {
        return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
    }
    if (esc == 'S') {
        return !(ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r');
    }
    return ch == esc;
}

@cfg(FEATURE_REGEX)
fn regexAtomEnd(pat: string, p: usize): usize {
    if (p >= pat.len) {
        return p;
    }
    if (pat[p] == '\\' && p + 1 < pat.len) {
        return p + 2;
    }
    if (pat[p] == '[') {
        let k: usize = p + 1;
        while (k < pat.len) : (k += 1) {
            if (pat[k] == '\\' && k + 1 < pat.len) {
                k += 1;
                continue;
            }
            if (pat[k] == ']') {
                return k + 1;
            }
        }
        return pat.len;
    }
    return p + 1;
}

@cfg(FEATURE_REGEX)
fn regexAtomMatchesByte(pat: string, p: usize, atom_end: usize, ch: u8): bool {
    if (pat[p] == '.') {
        return ch != '\n';
    }
    if (pat[p] == '\\' && p + 1 < atom_end) {
        return regexMatchEscape(pat[p + 1], ch);
    }
    if (pat[p] == '[') {
        let k: usize = p + 1;
        let negate: bool = false;
        if (k < atom_end && pat[k] == '^') {
            negate = true;
            k += 1;
        }
        let hit: bool = false;
        const limit: usize = if (atom_end > 0) atom_end - 1 else 0;
        while (k < limit) {
            let lo: u8 = pat[k];
            if (lo == '\\' && k + 1 < limit) {
                if (regexMatchEscape(pat[k + 1], ch)) {
                    hit = true;
                }
                k += 2;
                continue;
            }
            if (k + 2 < limit && pat[k + 1] == '-') {
                const hi: u8 = pat[k + 2];
                if (ch >= lo && ch <= hi) {
                    hit = true;
                }
                k += 3;
                continue;
            }
            if (ch == lo) {
                hit = true;
            }
            k += 1;
        }
        if (negate) {
            return !hit;
        }
        return hit;
    }
    return pat[p] == ch;
}

@cfg(FEATURE_REGEX)
fn regexMatchHere(pat: string, p: usize, text: string, t: usize, depth: u32): bool {
    if (depth > 512) {
        return false;
    }
    if (p >= pat.len) {
        return true;
    }
    if (pat[p] == '$' && p + 1 == pat.len) {
        return t == text.len;
    }
    const atom_end = regexAtomEnd(pat, p);
    const has_quant: bool = atom_end < pat.len && (pat[atom_end] == '*' || pat[atom_end] == '+' || pat[atom_end] == '?');
    if (has_quant) {
        const q = pat[atom_end];
        const next_p = atom_end + 1;
        if (q == '?') {
            if (t < text.len && regexAtomMatchesByte(pat, p, atom_end, text[t])) {
                if (regexMatchHere(pat, next_p, text, t + 1, depth + 1)) {
                    return true;
                }
            }
            return regexMatchHere(pat, next_p, text, t, depth + 1);
        }
        if (q == '*') {
            let max_t: usize = t;
            while (max_t < text.len && regexAtomMatchesByte(pat, p, atom_end, text[max_t])) {
                max_t += 1;
            }
            let cur: usize = max_t;
            while (true) {
                if (regexMatchHere(pat, next_p, text, cur, depth + 1)) {
                    return true;
                }
                if (cur == t) {
                    break;
                }
                cur -= 1;
            }
            return false;
        }
        // q == '+'
        if (t >= text.len || !regexAtomMatchesByte(pat, p, atom_end, text[t])) {
            return false;
        }
        let max_t: usize = t + 1;
        while (max_t < text.len && regexAtomMatchesByte(pat, p, atom_end, text[max_t])) {
            max_t += 1;
        }
        let cur: usize = max_t;
        while (true) {
            if (regexMatchHere(pat, next_p, text, cur, depth + 1)) {
                return true;
            }
            if (cur == t + 1) {
                break;
            }
            cur -= 1;
        }
        return false;
    }
    if (t < text.len && regexAtomMatchesByte(pat, p, atom_end, text[t])) {
        return regexMatchHere(pat, atom_end, text, t + 1, depth + 1);
    }
    return false;
}

@cfg(FEATURE_REGEX)
fn regexMatchBranch(branch: string, text: string): bool {
    if (branch.len == 0) {
        return true;
    }
    if (branch[0] == '^') {
        return regexMatchHere(branch, 1, text, 0, 0);
    }
    let start: usize = 0;
    while (start <= text.len) : (start += 1) {
        if (regexMatchHere(branch, 0, text, start, 0)) {
            return true;
        }
    }
    return false;
}

@cfg(FEATURE_REGEX)
fn regexIsMatch(pat: string, text: string): bool {
    if (pat.len == 0) {
        return true;
    }
    let pos: usize = 0;
    let branch_start: usize = 0;
    let in_class: bool = false;
    while (pos <= pat.len) : (pos += 1) {
        const at_end: bool = pos == pat.len;
        if (!at_end) {
            const ch = pat[pos];
            if (ch == '\\' && pos + 1 < pat.len) {
                pos += 1;
                continue;
            }
            if (ch == '[') {
                in_class = true;
                continue;
            }
            if (ch == ']') {
                in_class = false;
                continue;
            }
        }
        if (at_end || (!in_class && pat[pos] == '|')) {
            const branch = pat[branch_start..pos];
            if (regexMatchBranch(branch, text)) {
                return true;
            }
            branch_start = pos + 1;
        }
    }
    return false;
}

/// Result of constructing a `FilterOp` (`Result<FilterOp, RegexCompileError>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FilterOpResult {
    /// Compiled `FilterOp` when `ok` is `true`.
    pub value: FilterOp,
    /// Compilation error when `ok` is `false`.
    pub err: RegexCompileError?,
    /// `true` if compilation succeeded.
    pub ok: bool,
}

/// Optional message-content filter parsed after `/` in a `RUST_LOG` specification
/// (`env_filter::op::FilterOp`).
///
/// When `FEATURE_REGEX` is enabled, matches using regular expression semantics
/// (`.`, `*`, `+`, `?`, `^`, `$`, `[...]`, `|`, `\d`, `\w`, `\s`). When
/// `FEATURE_REGEX` is disabled, performs literal substring matching (`contains`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FilterOp {
    inner: string,

    /// Return the underlying pattern string.
    fn pattern(): string {
        return _.inner;
    }

    /// Construct a `FilterOp` in regex mode, validating the pattern syntax.
    @cfg(FEATURE_REGEX)
    static fn new(spec: string): FilterOpResult {
        if (err := validateRegexPattern(spec)) {
            return FilterOpResult{
                value: FilterOp{ inner: "" },
                err: err,
                ok: false,
            };
        }
        return FilterOpResult{
            value: FilterOp{ inner: spec },
            err: null,
            ok: true,
        };
    }

    /// Construct a `FilterOp` in literal substring mode (`#[cfg(not(feature = "regex"))]`).
    @cfg(not(FEATURE_REGEX))
    static fn new(spec: string): FilterOpResult {
        return FilterOpResult{
            value: FilterOp{ inner: spec },
            err: null,
            ok: true,
        };
    }

    /// Test whether `s` matches this `FilterOp` using regex matching.
    @cfg(FEATURE_REGEX)
    fn isMatch(s: string): bool {
        return regexIsMatch(_.inner, s);
    }

    /// Test whether `s` contains this `FilterOp`'s literal substring.
    @cfg(not(FEATURE_REGEX))
    fn isMatch(s: string): bool {
        return efltStrContains(s, _.inner);
    }
}

impl Display for FilterOp {
    pub fn fmtDisplay(out: []u8): usize {
        return efltCopyBytes(out, 0, _.inner);
    }
}

impl DebugFmt for FilterOp {
    pub fn fmtDebug(out: []u8): usize {
        let pos = efltCopyBytes(out, 0, "FilterOp(\"");
        pos = efltCopyBytes(out, pos, _.inner);
        pos = efltCopyBytes(out, pos, "\")");
        return pos;
    }
}

// ============================================================================
// parser.rs — ParseError, ParseResult, parseSpec()
// ============================================================================

/// Categorized cause of a `ParseError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseErrorKind: u8 {
    /// More than one `/` separator appeared in the spec.
    TooManySlashes = 1,
    /// A directive had an invalid structure (e.g. multiple `=` characters).
    InvalidSpec = 2,
    /// The level portion after `=` could not be parsed as a `LevelFilter`.
    InvalidLevel = 3,
    /// The regex filter after `/` failed to compile.
    InvalidRegex = 4,
    /// Too many directives exceeded fixed capacity.
    TooManyDirectives = 5,
}

/// Error during logger directive parsing process (`env_filter::ParseError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseError {
    /// Categorized error kind.
    pub kind: ParseErrorKind,
    details_buf: [256]u8,
    details_len: usize,

    /// Construct a `ParseError` with the given `kind` and detail message.
    static fn new(kind: ParseErrorKind, msg: string): ParseError {
        let buf: [256]u8 = [0; 256];
        const written = efltCopyBytes(buf[0..], 0, msg);
        return ParseError{
            kind: kind,
            details_buf: buf,
            details_len: written,
        };
    }

    /// Construct a formatted `invalid logging spec '<part>'` error.
    static fn invalidSpec(kind: ParseErrorKind, part: string): ParseError {
        let buf: [256]u8 = [0; 256];
        let pos = efltCopyBytes(buf[0..], 0, "invalid logging spec '");
        pos = efltCopyBytes(buf[0..], pos, part);
        pos = efltCopyByte(buf[0..], pos, '\'');
        return ParseError{
            kind: kind,
            details_buf: buf,
            details_len: pos,
        };
    }

    /// Construct a formatted `invalid logging spec '<spec>' (too many '/'s)` error.
    static fn tooManySlashes(spec: string): ParseError {
        let buf: [256]u8 = [0; 256];
        let pos = efltCopyBytes(buf[0..], 0, "invalid logging spec '");
        pos = efltCopyBytes(buf[0..], pos, spec);
        pos = efltCopyBytes(buf[0..], pos, "' (too many '/'s)");
        return ParseError{
            kind: ParseErrorKind.TooManySlashes,
            details_buf: buf,
            details_len: pos,
        };
    }

    /// Construct a formatted `invalid regex filter - <err>` error.
    static fn invalidRegex(err: RegexCompileError): ParseError {
        let buf: [256]u8 = [0; 256];
        let pos = efltCopyBytes(buf[0..], 0, "invalid regex filter - ");
        pos = efltCopyBytes(buf[0..], pos, regexErrorStr(err));
        return ParseError{
            kind: ParseErrorKind.InvalidRegex,
            details_buf: buf,
            details_len: pos,
        };
    }

    /// Return the raw detail bytes slice (without the `"error parsing logger filter: "` prefix).
    fn detailBytes(): []const u8 {
        return _.details_buf[0.._.details_len];
    }

    /// Return the length of the detail message.
    fn detailLen(): usize {
        return _.details_len;
    }
}

impl Display for ParseError {
    pub fn fmtDisplay(out: []u8): usize {
        let pos = efltCopyBytes(out, 0, "error parsing logger filter: ");
        pos = efltCopyBytes(out, pos, _.details_buf[0.._.details_len]);
        return pos;
    }
}

@cfg(FEATURE_STD)
impl ErrorTrait for ParseError {
    pub fn description(): string {
        switch (_.kind) {
            ParseErrorKind.TooManySlashes => return "invalid logging spec (too many '/'s)",
            ParseErrorKind.InvalidSpec => return "invalid logging spec",
            ParseErrorKind.InvalidLevel => return "invalid logging level",
            ParseErrorKind.InvalidRegex => return "invalid regex filter",
            ParseErrorKind.TooManyDirectives => return "too many logging directives",
        }
    }
}

/// Output of `parseSpec`, collecting all parsed directives, optional message
/// `FilterOp`, and any non-fatal parse errors (`env_filter::parser::ParseResult`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseResult {
    directives: [64]Directive,
    directive_count: usize,
    filter_val: FilterOp?,
    errors: [16]ParseError,
    error_count: usize,

    /// Construct an empty `ParseResult`.
    static fn empty(): ParseResult {
        let dirs: [64]Directive = undefined;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            dirs[i] = Directive.global(LevelFilter.Off);
        }
        let errs: [16]ParseError = undefined;
        let j: usize = 0;
        while (j < 16) : (j += 1) {
            errs[j] = ParseError.new(ParseErrorKind.InvalidSpec, "");
        }
        return ParseResult{
            directives: dirs,
            directive_count: 0,
            filter_val: null,
            errors: errs,
            error_count: 0,
        };
    }

    /// Append a directive to this `ParseResult`.
    fn addDirective(*_, directive: Directive) {
        if (_.directive_count < MAX_DIRECTIVES) {
            _.directives[_.directive_count] = directive;
            _.directive_count += 1;
        } else {
            _.addError(ParseError.new(ParseErrorKind.TooManyDirectives, "directive capacity exceeded"));
        }
    }

    /// Set the optional message `FilterOp`.
    fn setFilter(*_, op: FilterOp) {
        _.filter_val = op;
    }

    /// Record a parse error.
    fn addError(*_, err: ParseError) {
        if (_.error_count < MAX_PARSE_ERRORS) {
            _.errors[_.error_count] = err;
            _.error_count += 1;
        }
    }

    /// Return the number of parsed directives.
    fn directiveCount(): usize {
        return _.directive_count;
    }

    /// Return the directive at `idx`, or `null` if out of bounds.
    fn getDirective(idx: usize): Directive? {
        if (idx >= _.directive_count) {
            return null;
        }
        return _.directives[idx];
    }

    /// Return the optional parsed `FilterOp`.
    fn filter(): FilterOp? {
        return _.filter_val;
    }

    /// Return the number of collected parse errors.
    fn errorCount(): usize {
        return _.error_count;
    }

    /// Return the error at `idx`, or `null` if out of bounds.
    fn getError(idx: usize): ParseError? {
        if (idx >= _.error_count) {
            return null;
        }
        return _.errors[idx];
    }

    /// Return `true` if no errors were recorded.
    fn isOk(): bool {
        return _.error_count == 0;
    }

    /// Return the first recorded `ParseError`, or `null` if parsing succeeded without errors.
    ///
    /// Mirrors Rust `ParseResult::ok(self)` error extraction.
    fn firstError(): ParseError? {
        if (_.error_count > 0) {
            return _.errors[0];
        }
        return null;
    }
}

impl Default for ParseResult {
    pub fn defaultVal(): ParseResult {
        return ParseResult.empty();
    }
}

/// Parse a logging specification string (e.g. `crate1,crate2::mod3,crate3::x=error/foo`)
/// and return a `ParseResult` containing directives, optional message `FilterOp`, and errors.
///
/// Direct 1:1 port of Rust `env_filter::parser::parse_spec`.
pub fn parseSpec(spec: string): ParseResult {
    let result = ParseResult.empty();

    // Split on '/' into (mods, filter, extra)
    let mods: string = spec;
    let filter_str: string? = null;

    if (first_slash := findByte(spec, '/', 0)) {
        mods = spec[0..first_slash];
        const after_first = spec[(first_slash + 1)..spec.len];
        if (_ := findByte(after_first, '/', 0)) {
            result.addError(ParseError.tooManySlashes(spec));
            return result;
        }
        filter_str = after_first;
    }

    // Parse comma-separated module directives
    let pos: usize = 0;
    while (pos <= mods.len) {
        let end: usize = pos;
        while (end < mods.len && mods[end] != ',') {
            end += 1;
        }
        const s = trim(mods[pos..end]);
        if (s.len > 0) {
            if (eq0 := findByte(s, '=', 0)) {
                const part0 = s[0..eq0];
                const rest = s[(eq0 + 1)..s.len];
                if (_ := findByte(rest, '=', 0)) {
                    // Multiple '=' characters in a single directive
                    result.addError(ParseError.invalidSpec(ParseErrorKind.InvalidSpec, s));
                } else {
                    const part1 = trim(rest);
                    if (part1.len == 0) {
                        // e.g. "crate2=" -> LevelFilter::max()
                        result.addDirective(Directive.new(part0, levelFilterMax()));
                    } else {
                        if (lvl := parseLevelFilter(part1)) {
                            result.addDirective(Directive.new(part0, lvl));
                        } else {
                            result.addError(ParseError.invalidSpec(ParseErrorKind.InvalidLevel, part1));
                        }
                    }
                }
            } else {
                // Single argument without '=': level string means global fallback,
                // otherwise treat as module name at LevelFilter::max().
                if (lvl := parseLevelFilter(s)) {
                    result.addDirective(Directive.global(lvl));
                } else {
                    result.addDirective(Directive.new(s, levelFilterMax()));
                }
            }
        }
        if (end >= mods.len) {
            break;
        }
        pos = end + 1;
    }

    // Compile optional '/filter' message matcher
    if (fstr := filter_str) {
        const op_res = FilterOp.new(fstr);
        if (op_res.ok) {
            result.setFilter(op_res.value);
        } else {
            if (err := op_res.err) {
                result.addError(ParseError.invalidRegex(err));
            }
        }
    }

    return result;
}

// ============================================================================
// filter.rs — Builder & Filter (1:1 port of env_filter::Builder & Filter)
// ============================================================================

/// A log filter (`env_filter::Filter`).
///
/// This struct can be used to determine whether or not a log record
/// should be written to the output. Use the `Builder` type to parse
/// and construct a `Filter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Filter {
    directives: [64]Directive,
    directive_count: usize,
    filter_op: FilterOp?,

    /// Construct a `Filter` directly from a directive slice and optional `FilterOp`.
    static fn fromParts(dirs: []const Directive, op: FilterOp?): Filter {
        let arr: [64]Directive = undefined;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            arr[i] = Directive.global(LevelFilter.Off);
        }
        let n: usize = 0;
        while (n < dirs.len && n < 64) : (n += 1) {
            arr[n] = dirs[n];
        }
        return Filter{
            directives: arr,
            directive_count: n,
            filter_op: op,
        };
    }

    /// Returns the maximum `LevelFilter` that this filter instance is
    /// configured to output (`Filter::filter`).
    ///
    /// Returns `LevelFilter.Off` if the filter has no directives.
    fn filter(): LevelFilter {
        let max_lf: LevelFilter = LevelFilter.Off;
        let max_rank: u8 = 0;
        let i: usize = 0;
        while (i < _.directive_count) : (i += 1) {
            const r = levelFilterRank(_.directives[i].level);
            if (r > max_rank) {
                max_rank = r;
                max_lf = _.directives[i].level;
            }
        }
        return max_lf;
    }

    /// Determines if a log message with the specified metadata would be logged
    /// (`Filter::enabled`).
    fn enabled(metadata: Metadata): bool {
        return directivesEnabled(_.directives[0.._.directive_count], metadata.level(), metadata.target());
    }

    /// Checks if this record matches the configured filter (`Filter::matches`).
    ///
    /// Returns `false` if the record's metadata is not enabled, or if a
    /// message `FilterOp` is configured and does not match `record.args()`.
    fn matches(record: Record): bool {
        if (!_.enabled(record.metadata())) {
            return false;
        }
        if (op := _.filter_op) {
            if (!op.isMatch(record.args())) {
                return false;
            }
        }
        return true;
    }

    /// Convenience helper to check `(level, target)` directly without constructing `Metadata`.
    fn enabledTarget(level: Level, target: string): bool {
        return directivesEnabled(_.directives[0.._.directive_count], level, target);
    }

    /// Convenience helper to check `(level, target, args)` directly without constructing `Record`.
    fn matchesArgs(level: Level, target: string, args: string): bool {
        if (!_.enabledTarget(level, target)) {
            return false;
        }
        if (op := _.filter_op) {
            if (!op.isMatch(args)) {
                return false;
            }
        }
        return true;
    }

    /// Return the number of active directives in this `Filter`.
    fn directiveCount(): usize {
        return _.directive_count;
    }

    /// Return the directive at `idx`, or `null` if out of bounds.
    fn getDirective(idx: usize): Directive? {
        if (idx >= _.directive_count) {
            return null;
        }
        return _.directives[idx];
    }

    /// Return the optional message `FilterOp`.
    fn messageFilter(): FilterOp? {
        return _.filter_op;
    }
}

impl Default for Filter {
    pub fn defaultVal(): Filter {
        let b = Builder.new();
        return b.build();
    }
}

impl DebugFmt for Filter {
    pub fn fmtDebug(out: []u8): usize {
        let pos = efltCopyBytes(out, 0, "Filter { filter: ");
        if (op := _.filter_op) {
            pos = efltCopyBytes(out, pos, "Some(\"");
            pos = efltCopyBytes(out, pos, op.pattern());
            pos = efltCopyBytes(out, pos, "\")");
        } else {
            pos = efltCopyBytes(out, pos, "None");
        }
        pos = efltCopyBytes(out, pos, ", directives: [");
        let i: usize = 0;
        while (i < _.directive_count) : (i += 1) {
            if (i > 0) {
                pos = efltCopyBytes(out, pos, ", ");
            }
            let tmp: [128]u8 = [0; 128];
            const n = _.directives[i].fmtDebug(tmp[0..]);
            pos = efltCopyBytes(out, pos, tmp[0..n]);
        }
        pos = efltCopyBytes(out, pos, "] }");
        return pos;
    }
}

/// A builder for a log filter (`env_filter::Builder`).
///
/// It can be used to parse a set of directives from a string or add module/level
/// rules programmatically before building a `Filter` instance.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Builder {
    directives: [64]Directive,
    directive_count: usize,
    filter_op: FilterOp?,
    built: bool,
    ignored_error_count: usize,

    /// Initializes the filter builder with defaults (`Builder::new`).
    static fn new(): Builder {
        let dirs: [64]Directive = undefined;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            dirs[i] = Directive.global(LevelFilter.Off);
        }
        return Builder{
            directives: dirs,
            directive_count: 0,
            filter_op: null,
            built: false,
            ignored_error_count: 0,
        };
    }

    /// Initializes the filter builder from an optional environment variable value
    /// (`Builder::from_env` companion for zero-alloc / custom env lookup).
    @cfg(FEATURE_STD)
    static fn fromEnvValue(env_val: string?): Builder {
        let builder = Builder.new();
        if (s := env_val) {
            builder.parse(s);
        }
        return builder;
    }

    /// Insert the directive, replacing any existing directive with the same name.
    fn insertDirective(*_, directive: Directive) {
        let i: usize = 0;
        while (i < _.directive_count) : (i += 1) {
            if (_.directives[i].sameName(directive.name)) {
                _.directives[i] = directive;
                return;
            }
        }
        if (_.directive_count < MAX_DIRECTIVES) {
            _.directives[_.directive_count] = directive;
            _.directive_count += 1;
        }
    }

    /// Adds a directive to the filter for a specific module (`Builder::filter_module`).
    fn filterModule(*_, module: string, level: LevelFilter) {
        _.filter(module, level);
    }

    /// Adds a directive to the filter for all modules (`Builder::filter_level`).
    fn filterLevel(*_, level: LevelFilter) {
        _.filter(null, level);
    }

    /// Adds a directive to the filter (`Builder::filter`).
    ///
    /// The given module (if any) will log at most the specified level provided.
    /// If no module is provided (`null`), the filter will apply to all log messages.
    fn filter(*_, module: string?, level: LevelFilter) {
        _.insertDirective(Directive.new(module, level));
    }

    /// Parses the directives string, ignoring invalid entries (`Builder::parse`).
    ///
    /// Any parse errors encountered are counted in `ignoredErrorCount()`.
    @cfg(FEATURE_STD)
    fn parse(*_, filters: string) {
        const res = parseSpec(filters);
        _.ignored_error_count += res.errorCount();
        _.filter_op = res.filter();
        let i: usize = 0;
        while (i < res.directiveCount()) : (i += 1) {
            if (d := res.getDirective(i)) {
                _.insertDirective(d);
            }
        }
    }

    /// Parses the directive string, returning a `ParseError` if the given directive
    /// string is invalid (`Builder::try_parse`).
    ///
    /// Returns `null` on success.
    fn tryParse(*_, filters: string): ParseError? {
        const res = parseSpec(filters);
        if (err := res.firstError()) {
            return err;
        }
        _.filter_op = res.filter();
        let i: usize = 0;
        while (i < res.directiveCount()) : (i += 1) {
            if (d := res.getDirective(i)) {
                _.insertDirective(d);
            }
        }
        return null;
    }

    /// Build a log `Filter` (`Builder::build`).
    ///
    /// If no directives have been added, adds the default global `LevelFilter.Error`
    /// directive. Directives are sorted by ascending `name.len` for longest-prefix lookup.
    fn build(*_): Filter {
        _.built = true;

        let dirs: [64]Directive = undefined;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            dirs[i] = Directive.global(LevelFilter.Off);
        }

        let count: usize = 0;
        if (_.directive_count == 0) {
            dirs[0] = Directive.global(LevelFilter.Error);
            count = 1;
        } else {
            let k: usize = 0;
            while (k < _.directive_count) : (k += 1) {
                dirs[k] = _.directives[k];
            }
            count = _.directive_count;
            sortDirectivesAsc(dirs[0..count]);
            _.directive_count = 0;
        }

        const op = _.filter_op;
        _.filter_op = null;

        return Filter{
            directives: dirs,
            directive_count: count,
            filter_op: op,
        };
    }

    /// Return `true` if `build()` has already been called on this builder.
    fn isBuilt(): bool {
        return _.built;
    }

    /// Return the number of pending directives currently buffered in the builder.
    fn directiveCount(): usize {
        return _.directive_count;
    }

    /// Return the number of invalid spec entries ignored by `parse()`.
    fn ignoredErrorCount(): usize {
        return _.ignored_error_count;
    }
}

impl Default for Builder {
    pub fn defaultVal(): Builder {
        return Builder.new();
    }
}

impl DebugFmt for Builder {
    pub fn fmtDebug(out: []u8): usize {
        if (_.built) {
            return efltCopyBytes(out, 0, "Filter { built: true }");
        }
        let pos = efltCopyBytes(out, 0, "Filter { filter: ");
        if (op := _.filter_op) {
            pos = efltCopyBytes(out, pos, "Some(\"");
            pos = efltCopyBytes(out, pos, op.pattern());
            pos = efltCopyBytes(out, pos, "\")");
        } else {
            pos = efltCopyBytes(out, pos, "None");
        }
        pos = efltCopyBytes(out, pos, ", directives_count: ");
        pos = efltWriteU32(out, pos, _.directive_count as u32);
        pos = efltCopyBytes(out, pos, " }");
        return pos;
    }
}

// ============================================================================
// filtered_log.rs — FilteredLog<T> & Built-in Log Sinks
// ============================================================================

/// A no-op `Log` sink that discards all records while tracking flush counts.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NullLogger {
    /// Total number of `logRecord` calls received.
    pub logged_count: usize,
    /// Total number of `logFlush` calls received.
    pub flush_count: usize,

    /// Construct a new `NullLogger`.
    static fn new(): NullLogger {
        return NullLogger{
            logged_count: 0,
            flush_count: 0,
        };
    }
}

impl Default for NullLogger {
    pub fn defaultVal(): NullLogger {
        return NullLogger.new();
    }
}

impl Log for NullLogger {
    pub fn logEnabled(metadata: Metadata): bool {
        * = metadata;
        return true;
    }

    pub fn logRecord(*_, record: Record) {
        * = record;
        _.logged_count += 1;
    }

    pub fn logFlush(*_) {
        _.flush_count += 1;
    }
}

/// An in-memory `Log` sink that captures up to `MAX_LOG_RECORDS` matching records.
///
/// Useful for testing `FilteredLog` pipelines without heap allocation or I/O.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RecordingLogger {
    records: [64]Record,
    count: usize,
    flush_count: usize,
    min_level: LevelFilter,

    /// Construct a `RecordingLogger` accepting all levels up to `LevelFilter.Trace`.
    static fn new(): RecordingLogger {
        let recs: [64]Record = undefined;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            recs[i] = Record.new(Level.Info, "", "");
        }
        return RecordingLogger{
            records: recs,
            count: 0,
            flush_count: 0,
            min_level: LevelFilter.Trace,
        };
    }

    /// Construct a `RecordingLogger` with an inner `LevelFilter` cap.
    static fn withMaxLevel(max_level: LevelFilter): RecordingLogger {
        let r = RecordingLogger.new();
        r.min_level = max_level;
        return r;
    }

    /// Return the number of recorded log entries.
    fn recordCount(): usize {
        return _.count;
    }

    /// Return the recorded entry at `idx`, or `null` if out of bounds.
    fn getRecord(idx: usize): Record? {
        if (idx >= _.count) {
            return null;
        }
        return _.records[idx];
    }

    /// Return the number of `logFlush` calls received.
    fn flushCount(): usize {
        return _.flush_count;
    }

    /// Clear all recorded entries.
    fn clear(*_) {
        _.count = 0;
    }
}

impl Default for RecordingLogger {
    pub fn defaultVal(): RecordingLogger {
        return RecordingLogger.new();
    }
}

impl Log for RecordingLogger {
    pub fn logEnabled(metadata: Metadata): bool {
        return levelAllowedByFilter(metadata.level(), _.min_level);
    }

    pub fn logRecord(*_, record: Record) {
        if (_.count < MAX_LOG_RECORDS) {
            _.records[_.count] = record;
            _.count += 1;
        }
    }

    pub fn logFlush(*_) {
        _.flush_count += 1;
    }
}

/// Decorate a `Log` implementation with record `Filter`ing (`env_filter::FilteredLog<T>`).
///
/// Records that match the filter will be forwarded to the wrapped log.
/// Other records will be ignored.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FilteredLog<T> {
    /// Wrapped inner logger sink.
    pub log: T,
    /// Log record filter.
    pub filter: Filter,

    /// Create a new filtered log (`FilteredLog::new`).
    static fn new(log: T, filter: Filter): FilteredLog<T> {
        return FilteredLog<T>{
            log: log,
            filter: filter,
        };
    }

    /// Determines if a log message with the specified metadata would be logged.
    ///
    /// Returns `true` only if both the filter and the wrapped log return `true`.
    fn enabled(metadata: Metadata): bool {
        return _.filter.enabled(metadata) && _.log.logEnabled(metadata);
    }

    /// Forwards the record to the wrapped log only if it matches the filter.
    fn dispatch(*_, record: Record) {
        if (_.filter.matches(record)) {
            _.log.logRecord(record);
        }
    }

    /// Forwards flush directly to the wrapped log.
    fn flush(*_) {
        _.log.logFlush();
    }
}

// ============================================================================
// High-Level Utility Helpers
// ============================================================================

/// Build a `Filter` directly from a `RUST_LOG` spec string using `Builder.tryParse`.
///
/// Returns `null` if the specification contains any syntax or regex errors.
pub fn tryBuildFilter(spec: string): Filter? {
    let b = Builder.new();
    if (_ := b.tryParse(spec)) {
        return null;
    }
    return b.build();
}

/// Build a `Filter` from a `RUST_LOG` spec string, ignoring invalid entries
/// (mirrors `Builder::new().parse(spec).build()`).
@cfg(FEATURE_STD)
pub fn buildFilterLossy(spec: string): Filter {
    let b = Builder.new();
    b.parse(spec);
    return b.build();
}

/// Convert a `Filter` into a legacy `EnvFilter` (up to 32 directives).
pub fn filterToEnvFilter(f: Filter): EnvFilter {
    let ef = EnvFilter.empty();
    let i: usize = 0;
    while (i < f.directiveCount()) : (i += 1) {
        if (d := f.getDirective(i)) {
            let tgt: string = "";
            if (n := d.name) {
                tgt = n;
            }
            * = ef.addDirective(tgt, filterToLogLevel(d.level));
        }
    }
    return ef;
}

/// Format a `Filter` back into a canonical comma-separated `RUST_LOG` string.
pub fn formatFilterSpec(f: Filter, out: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < f.directiveCount()) : (i += 1) {
        if (d := f.getDirective(i)) {
            if (i > 0) {
                pos = efltCopyByte(out, pos, ',');
            }
            if (name := d.name) {
                pos = efltCopyBytes(out, pos, name);
                pos = efltCopyByte(out, pos, '=');
            }
            pos = efltCopyBytes(out, pos, levelFilterAsStr(d.level));
        }
    }
    if (op := f.messageFilter()) {
        pos = efltCopyByte(out, pos, '/');
        pos = efltCopyBytes(out, pos, op.pattern());
    }
    return pos;
}
