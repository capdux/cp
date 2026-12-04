// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Configurable builders for `Regex`, `RegexSet`, `BytesRegex`, and `BytesRegexSet`.
// 1:1 port of `src/builders.rs`.

import { RegexError, RegexResult } from "./error.cp";
import {
    CompiledProgram,
    SyntaxConfig,
    MetaConfig,
    MatchKind,
    WhichCaptures,
    MAX_SET_PATTERNS,
    compileProgram,
} from "./engine.cp";
import { Regex } from "./regex_str.cp";
import { BytesRegex } from "./regex_bytes.cp";
import { RegexSet } from "./regexset_str.cp";
import { BytesRegexSet } from "./regexset_bytes.cp";

const FEATURE_UNICODE: bool = true;
const FEATURE_PERF: bool = true;

/// Internal builder encapsulating all configuration for `Regex`, `BytesRegex`,
/// `RegexSet`, and `BytesRegexSet`.
///
/// Mirrors private `struct Builder` in Rust `regex/src/builders.rs`.
@[Clone, Debug]
struct Builder {
    pats: [64]string,
    pat_len: usize,
    metac: MetaConfig,
    syntaxc: SyntaxConfig,
    overflow: bool,

    static fn defaultBuilder(): Builder {
        return Builder {
            pats: [""; 64],
            pat_len: 0,
            metac: MetaConfig.defaultConfig(),
            syntaxc: SyntaxConfig.defaultConfig(),
            overflow: false,
        };
    }

    static fn newOne(pattern: string): Builder {
        let b = Builder.defaultBuilder();
        b.pats[0] = pattern;
        b.pat_len = 1;
        return b;
    }

    static fn newMany(patterns: []const string): Builder {
        let b = Builder.defaultBuilder();
        if (patterns.len > MAX_SET_PATTERNS) {
            b.overflow = true;
            return b;
        }
        let i: usize = 0;
        while (i < patterns.len) {
            b.pats[i] = patterns[i];
            i = i + 1;
        }
        b.pat_len = patterns.len;
        return b;
    }

    fn buildOneString(): RegexResult<Regex> {
        let mc = _.metac;
        mc.match_kind = MatchKind.LeftmostFirst;
        mc.utf8_empty = true;
        let sc = _.syntaxc;
        sc.utf8 = true;
        let compiled = compileProgram(_.pats[0], sc, mc);
        if (!compiled.ok) {
            return RegexResult<Regex> {
                ok: false,
                value: Regex.fromProgram(CompiledProgram.emptyProgram()),
                err: compiled.err,
            };
        }
        return RegexResult<Regex> {
            ok: true,
            value: Regex.fromProgram(compiled.value),
            err: RegexError.syntax(""),
        };
    }

    fn buildOneBytes(): RegexResult<BytesRegex> {
        let mc = _.metac;
        mc.match_kind = MatchKind.LeftmostFirst;
        mc.utf8_empty = false;
        let sc = _.syntaxc;
        sc.utf8 = false;
        let compiled = compileProgram(_.pats[0], sc, mc);
        if (!compiled.ok) {
            return RegexResult<BytesRegex> {
                ok: false,
                value: BytesRegex.fromProgram(CompiledProgram.emptyProgram()),
                err: compiled.err,
            };
        }
        return RegexResult<BytesRegex> {
            ok: true,
            value: BytesRegex.fromProgram(compiled.value),
            err: RegexError.syntax(""),
        };
    }

    fn buildManyString(): RegexResult<RegexSet> {
        if (_.overflow) {
            return RegexResult<RegexSet> {
                ok: false,
                value: RegexSet.empty(),
                err: RegexError.compiledTooBig(MAX_SET_PATTERNS),
            };
        }
        let mc = _.metac;
        mc.match_kind = MatchKind.All;
        mc.utf8_empty = true;
        mc.which_captures = WhichCaptures.None;
        let sc = _.syntaxc;
        sc.utf8 = true;
        return RegexSet.newWithConfig(_.pats[0.._.pat_len], sc, mc);
    }

    fn buildManyBytes(): RegexResult<BytesRegexSet> {
        if (_.overflow) {
            return RegexResult<BytesRegexSet> {
                ok: false,
                value: BytesRegexSet.empty(),
                err: RegexError.compiledTooBig(MAX_SET_PATTERNS),
            };
        }
        let mc = _.metac;
        mc.match_kind = MatchKind.All;
        mc.utf8_empty = false;
        mc.which_captures = WhichCaptures.None;
        let sc = _.syntaxc;
        sc.utf8 = false;
        return BytesRegexSet.newWithConfig(_.pats[0.._.pat_len], sc, mc);
    }

    fn unicode(*_, yes: bool) {
        _.syntaxc.unicode = yes;
    }

    fn caseInsensitive(*_, yes: bool) {
        _.syntaxc.case_insensitive = yes;
    }

    fn multiLine(*_, yes: bool) {
        _.syntaxc.multi_line = yes;
    }

    fn dotMatchesNewLine(*_, yes: bool) {
        _.syntaxc.dot_matches_new_line = yes;
    }

    fn crlf(*_, yes: bool) {
        _.syntaxc.crlf = yes;
    }

    fn lineTerminator(*_, byte: u8) {
        _.metac.line_terminator = byte;
        _.syntaxc.line_terminator = byte;
    }

    fn swapGreed(*_, yes: bool) {
        _.syntaxc.swap_greed = yes;
    }

    fn ignoreWhitespace(*_, yes: bool) {
        _.syntaxc.ignore_whitespace = yes;
    }

    fn octal(*_, yes: bool) {
        _.syntaxc.octal = yes;
    }

    fn sizeLimit(*_, bytes: usize) {
        _.metac.nfa_size_limit = bytes;
    }

    fn dfaSizeLimit(*_, bytes: usize) {
        _.metac.hybrid_cache_capacity = bytes;
    }

    fn nestLimit(*_, limit: u32) {
        _.syntaxc.nest_limit = limit;
    }
}

// ============================================================================
// String Builders (`regex::RegexBuilder` & `regex::RegexSetBuilder`)
// ============================================================================

/// A configurable builder for a [`Regex`].
///
/// A builder can be used to configure how the regex is built, for example,
/// by setting the default flags (which can be overridden in the expression
/// itself) or setting various limits.
///
/// Mirrors Rust `regex::RegexBuilder`.
@[Clone, Debug]
pub struct RegexBuilder {
    inner: Builder,

    /// Create a new regular expression builder with the given pattern.
    ///
    /// By default, the pattern is parsed with Unicode enabled, case sensitivity
    /// enabled, single-line mode, and default size/nest limits.
    pub static fn new(pattern: string): RegexBuilder {
        return RegexBuilder { inner: Builder.newOne(pattern) };
    }

    /// Consume the builder and compile the regular expression.
    ///
    /// Note that calling `build` will not fail if the pattern is valid and
    /// within the configured size and nesting limits.
    pub fn build(): RegexResult<Regex> {
        return _.inner.buildOneString();
    }

    /// This configures Unicode mode for the entire pattern (`u` flag).
    ///
    /// This is enabled by default.
    @cfg(FEATURE_UNICODE)
    pub fn unicode(*_, yes: bool): *RegexBuilder {
        _.inner.unicode(yes);
        return _;
    }

    /// This configures case-insensitive matching for the entire pattern (`i` flag).
    ///
    /// This is disabled by default.
    pub fn caseInsensitive(*_, yes: bool): *RegexBuilder {
        _.inner.caseInsensitive(yes);
        return _;
    }

    /// This configures multi-line mode for the entire pattern (`m` flag).
    ///
    /// When enabled, `^` and `$` match the beginning and end of each line.
    /// This is disabled by default.
    pub fn multiLine(*_, yes: bool): *RegexBuilder {
        _.inner.multiLine(yes);
        return _;
    }

    /// This configures dot-matches-new-line mode for the entire pattern (`s` flag).
    ///
    /// When enabled, `.` will match `\n` (and any line terminator).
    /// This is disabled by default.
    pub fn dotMatchesNewLine(*_, yes: bool): *RegexBuilder {
        _.inner.dotMatchesNewLine(yes);
        return _;
    }

    /// This configures CRLF mode for the entire pattern (`R` flag).
    ///
    /// When enabled alongside multi-line mode, `\r\n` is treated as a line
    /// terminator for `^` and `$`. This is disabled by default.
    pub fn crlf(*_, yes: bool): *RegexBuilder {
        _.inner.crlf(yes);
        return _;
    }

    /// Configures the line terminator byte used by multi-line anchors and `.`.
    ///
    /// By default, this is `\n` (`0x0A`).
    pub fn lineTerminator(*_, byte: u8): *RegexBuilder {
        _.inner.lineTerminator(byte);
        return _;
    }

    /// This configures swap-greed mode for the entire pattern (`U` flag).
    ///
    /// When enabled, `*` becomes lazy and `*?` becomes greedy.
    /// This is disabled by default.
    pub fn swapGreed(*_, yes: bool): *RegexBuilder {
        _.inner.swapGreed(yes);
        return _;
    }

    /// This configures ignore-whitespace (verbose) mode for the entire pattern (`x` flag).
    ///
    /// When enabled, unescaped whitespace is ignored and `#` starts a comment
    /// to the end of the line. This is disabled by default.
    pub fn ignoreWhitespace(*_, yes: bool): *RegexBuilder {
        _.inner.ignoreWhitespace(yes);
        return _;
    }

    /// This configures octal escape support for the entire pattern.
    ///
    /// This is disabled by default.
    pub fn octal(*_, yes: bool): *RegexBuilder {
        _.inner.octal(yes);
        return _;
    }

    /// Set the approximate size limit of the compiled regular expression in bytes.
    ///
    /// Defaults to 10 MiB.
    pub fn sizeLimit(*_, bytes: usize): *RegexBuilder {
        _.inner.sizeLimit(bytes);
        return _;
    }

    /// Set the approximate size of the cache used by the DFA in bytes.
    ///
    /// Defaults to 2 MiB.
    @cfg(FEATURE_PERF)
    pub fn dfaSizeLimit(*_, bytes: usize): *RegexBuilder {
        _.inner.dfaSizeLimit(bytes);
        return _;
    }

    /// Set the nesting limit for this parser.
    ///
    /// Defaults to 250.
    pub fn nestLimit(*_, limit: u32): *RegexBuilder {
        _.inner.nestLimit(limit);
        return _;
    }
}

/// A configurable builder for a [`RegexSet`].
///
/// Mirrors Rust `regex::RegexSetBuilder`.
@[Clone, Debug]
pub struct RegexSetBuilder {
    inner: Builder,

    /// Create a new regular expression set builder with the given patterns.
    pub static fn new(patterns: []const string): RegexSetBuilder {
        return RegexSetBuilder { inner: Builder.newMany(patterns) };
    }

    /// Consume the builder and compile the regular expression set.
    pub fn build(): RegexResult<RegexSet> {
        return _.inner.buildManyString();
    }

    /// Configures Unicode mode (`u` flag) for all patterns in the set.
    @cfg(FEATURE_UNICODE)
    pub fn unicode(*_, yes: bool): *RegexSetBuilder {
        _.inner.unicode(yes);
        return _;
    }

    /// Configures case-insensitive mode (`i` flag) for all patterns in the set.
    pub fn caseInsensitive(*_, yes: bool): *RegexSetBuilder {
        _.inner.caseInsensitive(yes);
        return _;
    }

    /// Configures multi-line mode (`m` flag) for all patterns in the set.
    pub fn multiLine(*_, yes: bool): *RegexSetBuilder {
        _.inner.multiLine(yes);
        return _;
    }

    /// Configures dot-matches-new-line mode (`s` flag) for all patterns in the set.
    pub fn dotMatchesNewLine(*_, yes: bool): *RegexSetBuilder {
        _.inner.dotMatchesNewLine(yes);
        return _;
    }

    /// Configures CRLF mode (`R` flag) for all patterns in the set.
    pub fn crlf(*_, yes: bool): *RegexSetBuilder {
        _.inner.crlf(yes);
        return _;
    }

    /// Configures the line terminator byte for all patterns in the set.
    pub fn lineTerminator(*_, byte: u8): *RegexSetBuilder {
        _.inner.lineTerminator(byte);
        return _;
    }

    /// Configures swap-greed mode (`U` flag) for all patterns in the set.
    pub fn swapGreed(*_, yes: bool): *RegexSetBuilder {
        _.inner.swapGreed(yes);
        return _;
    }

    /// Configures ignore-whitespace mode (`x` flag) for all patterns in the set.
    pub fn ignoreWhitespace(*_, yes: bool): *RegexSetBuilder {
        _.inner.ignoreWhitespace(yes);
        return _;
    }

    /// Configures octal escape support for all patterns in the set.
    pub fn octal(*_, yes: bool): *RegexSetBuilder {
        _.inner.octal(yes);
        return _;
    }

    /// Sets the approximate size limit of the compiled regex set in bytes.
    pub fn sizeLimit(*_, bytes: usize): *RegexSetBuilder {
        _.inner.sizeLimit(bytes);
        return _;
    }

    /// Sets the approximate size of the DFA cache in bytes.
    @cfg(FEATURE_PERF)
    pub fn dfaSizeLimit(*_, bytes: usize): *RegexSetBuilder {
        _.inner.dfaSizeLimit(bytes);
        return _;
    }

    /// Sets the parser nesting limit.
    pub fn nestLimit(*_, limit: u32): *RegexSetBuilder {
        _.inner.nestLimit(limit);
        return _;
    }
}

// ============================================================================
// Bytes Builders (`regex::bytes::RegexBuilder` & `regex::bytes::RegexSetBuilder`)
// ============================================================================

/// A configurable builder for a [`BytesRegex`].
///
/// Mirrors Rust `regex::bytes::RegexBuilder`.
@[Clone, Debug]
pub struct BytesRegexBuilder {
    inner: Builder,

    /// Create a new bytes regular expression builder with the given pattern.
    pub static fn new(pattern: string): BytesRegexBuilder {
        return BytesRegexBuilder { inner: Builder.newOne(pattern) };
    }

    /// Consume the builder and compile the bytes regular expression.
    pub fn build(): RegexResult<BytesRegex> {
        return _.inner.buildOneBytes();
    }

    /// Configures Unicode mode (`u` flag) for the entire pattern.
    @cfg(FEATURE_UNICODE)
    pub fn unicode(*_, yes: bool): *BytesRegexBuilder {
        _.inner.unicode(yes);
        return _;
    }

    /// Configures case-insensitive mode (`i` flag) for the entire pattern.
    pub fn caseInsensitive(*_, yes: bool): *BytesRegexBuilder {
        _.inner.caseInsensitive(yes);
        return _;
    }

    /// Configures multi-line mode (`m` flag) for the entire pattern.
    pub fn multiLine(*_, yes: bool): *BytesRegexBuilder {
        _.inner.multiLine(yes);
        return _;
    }

    /// Configures dot-matches-new-line mode (`s` flag) for the entire pattern.
    pub fn dotMatchesNewLine(*_, yes: bool): *BytesRegexBuilder {
        _.inner.dotMatchesNewLine(yes);
        return _;
    }

    /// Configures CRLF mode (`R` flag) for the entire pattern.
    pub fn crlf(*_, yes: bool): *BytesRegexBuilder {
        _.inner.crlf(yes);
        return _;
    }

    /// Configures the line terminator byte for the entire pattern.
    pub fn lineTerminator(*_, byte: u8): *BytesRegexBuilder {
        _.inner.lineTerminator(byte);
        return _;
    }

    /// Configures swap-greed mode (`U` flag) for the entire pattern.
    pub fn swapGreed(*_, yes: bool): *BytesRegexBuilder {
        _.inner.swapGreed(yes);
        return _;
    }

    /// Configures ignore-whitespace mode (`x` flag) for the entire pattern.
    pub fn ignoreWhitespace(*_, yes: bool): *BytesRegexBuilder {
        _.inner.ignoreWhitespace(yes);
        return _;
    }

    /// Configures octal escape support for the entire pattern.
    pub fn octal(*_, yes: bool): *BytesRegexBuilder {
        _.inner.octal(yes);
        return _;
    }

    /// Sets the approximate size limit of the compiled bytes regex in bytes.
    pub fn sizeLimit(*_, bytes: usize): *BytesRegexBuilder {
        _.inner.sizeLimit(bytes);
        return _;
    }

    /// Sets the approximate size of the DFA cache in bytes.
    @cfg(FEATURE_PERF)
    pub fn dfaSizeLimit(*_, bytes: usize): *BytesRegexBuilder {
        _.inner.dfaSizeLimit(bytes);
        return _;
    }

    /// Sets the parser nesting limit.
    pub fn nestLimit(*_, limit: u32): *BytesRegexBuilder {
        _.inner.nestLimit(limit);
        return _;
    }
}

/// A configurable builder for a [`BytesRegexSet`].
///
/// Mirrors Rust `regex::bytes::RegexSetBuilder`.
@[Clone, Debug]
pub struct BytesRegexSetBuilder {
    inner: Builder,

    /// Create a new bytes regular expression set builder with the given patterns.
    pub static fn new(patterns: []const string): BytesRegexSetBuilder {
        return BytesRegexSetBuilder { inner: Builder.newMany(patterns) };
    }

    /// Consume the builder and compile the bytes regular expression set.
    pub fn build(): RegexResult<BytesRegexSet> {
        return _.inner.buildManyBytes();
    }

    /// Configures Unicode mode (`u` flag) for all patterns in the set.
    @cfg(FEATURE_UNICODE)
    pub fn unicode(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.unicode(yes);
        return _;
    }

    /// Configures case-insensitive mode (`i` flag) for all patterns in the set.
    pub fn caseInsensitive(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.caseInsensitive(yes);
        return _;
    }

    /// Configures multi-line mode (`m` flag) for all patterns in the set.
    pub fn multiLine(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.multiLine(yes);
        return _;
    }

    /// Configures dot-matches-new-line mode (`s` flag) for all patterns in the set.
    pub fn dotMatchesNewLine(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.dotMatchesNewLine(yes);
        return _;
    }

    /// Configures CRLF mode (`R` flag) for all patterns in the set.
    pub fn crlf(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.crlf(yes);
        return _;
    }

    /// Configures the line terminator byte for all patterns in the set.
    pub fn lineTerminator(*_, byte: u8): *BytesRegexSetBuilder {
        _.inner.lineTerminator(byte);
        return _;
    }

    /// Configures swap-greed mode (`U` flag) for all patterns in the set.
    pub fn swapGreed(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.swapGreed(yes);
        return _;
    }

    /// Configures ignore-whitespace mode (`x` flag) for all patterns in the set.
    pub fn ignoreWhitespace(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.ignoreWhitespace(yes);
        return _;
    }

    /// Configures octal escape support for all patterns in the set.
    pub fn octal(*_, yes: bool): *BytesRegexSetBuilder {
        _.inner.octal(yes);
        return _;
    }

    /// Sets the approximate size limit of the compiled bytes regex set in bytes.
    pub fn sizeLimit(*_, bytes: usize): *BytesRegexSetBuilder {
        _.inner.sizeLimit(bytes);
        return _;
    }

    /// Sets the approximate size of the DFA cache in bytes.
    @cfg(FEATURE_PERF)
    pub fn dfaSizeLimit(*_, bytes: usize): *BytesRegexSetBuilder {
        _.inner.dfaSizeLimit(bytes);
        return _;
    }

    /// Sets the parser nesting limit.
    pub fn nestLimit(*_, limit: u32): *BytesRegexSetBuilder {
        _.inner.nestLimit(limit);
        return _;
    }
}
