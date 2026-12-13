// packages/onig/src/flags.cp — RegexOptions, SearchOptions, SyntaxOperator, SyntaxBehavior, Error, and metadata utilities
// Ported 1:1 from crates.io/onig@6.5.3 (src/flags.rs & src/utils.rs)

import { Vec } from "cap:collections";

/// Regex parsing and compilation option flags (mirrors `onig::RegexOptions`).
pub const REGEX_OPTION_NONE: u32 = 0;
pub const REGEX_OPTION_IGNORECASE: u32 = 1 << 0;
pub const REGEX_OPTION_EXTEND: u32 = 1 << 1;
pub const REGEX_OPTION_MULTILINE: u32 = 1 << 2;
pub const REGEX_OPTION_SINGLELINE: u32 = 1 << 3;
pub const REGEX_OPTION_FIND_LONGEST: u32 = 1 << 4;
pub const REGEX_OPTION_FIND_NOT_EMPTY: u32 = 1 << 5;
pub const REGEX_OPTION_NEGATE_SINGLELINE: u32 = 1 << 6;
pub const REGEX_OPTION_DONT_CAPTURE_GROUP: u32 = 1 << 7;
pub const REGEX_OPTION_CAPTURE_GROUP: u32 = 1 << 8;

/// Bitflag wrapper for regex compile options.
pub struct RegexOptions {
    pub bits: u32;

    pub static fn empty(): RegexOptions {
        return RegexOptions { bits: REGEX_OPTION_NONE };
    }

    pub static fn fromBits(bits: u32): RegexOptions {
        return RegexOptions { bits: bits };
    }

    pub fn contains(flag: u32): bool {
        return (_.bits & flag) == flag;
    }

    pub fn with(flag: u32): RegexOptions {
        return RegexOptions { bits: _.bits | flag };
    }

    pub fn without(flag: u32): RegexOptions {
        return RegexOptions { bits: _.bits & ~flag };
    }

    pub fn isIgnoreCase(): bool {
        return _.contains(REGEX_OPTION_IGNORECASE);
    }

    pub fn isMultiline(): bool {
        return _.contains(REGEX_OPTION_MULTILINE);
    }

    pub fn isSingleline(): bool {
        return _.contains(REGEX_OPTION_SINGLELINE);
    }

    pub fn isExtend(): bool {
        return _.contains(REGEX_OPTION_EXTEND);
    }

    pub fn isFindNotEmpty(): bool {
        return _.contains(REGEX_OPTION_FIND_NOT_EMPTY);
    }
}

/// Regex search/match evaluation option flags (mirrors `onig::SearchOptions`).
pub const SEARCH_OPTION_NONE: u32 = 0;
pub const SEARCH_OPTION_NOTBOL: u32 = 1 << 9;
pub const SEARCH_OPTION_NOTEOL: u32 = 1 << 10;
pub const SEARCH_OPTION_WHOLE_STRING: u32 = 1 << 11;

/// Bitflag wrapper for regex search/match options.
pub struct SearchOptions {
    pub bits: u32;

    pub static fn empty(): SearchOptions {
        return SearchOptions { bits: SEARCH_OPTION_NONE };
    }

    pub static fn fromBits(bits: u32): SearchOptions {
        return SearchOptions { bits: bits };
    }

    pub fn contains(flag: u32): bool {
        return (_.bits & flag) == flag;
    }

    pub fn with(flag: u32): SearchOptions {
        return SearchOptions { bits: _.bits | flag };
    }

    pub fn isNotBol(): bool {
        return _.contains(SEARCH_OPTION_NOTBOL);
    }

    pub fn isNotEol(): bool {
        return _.contains(SEARCH_OPTION_NOTEOL);
    }

    pub fn isWholeString(): bool {
        return _.contains(SEARCH_OPTION_WHOLE_STRING);
    }
}

/// Syntax operator bitflags (mirrors `onig::SyntaxOperator`).
pub const SYNTAX_OPERATOR_DOT_ANYCHAR: u64 = 1 << 0;
pub const SYNTAX_OPERATOR_ASTERISK_ZERO_INF: u64 = 1 << 1;
pub const SYNTAX_OPERATOR_PLUS_ONE_INF: u64 = 1 << 2;
pub const SYNTAX_OPERATOR_QMARK_ZERO_ONE: u64 = 1 << 3;
pub const SYNTAX_OPERATOR_BRACE_INTERVAL: u64 = 1 << 4;
pub const SYNTAX_OPERATOR_ESC_BRACE_INTERVAL: u64 = 1 << 5;
pub const SYNTAX_OPERATOR_VBAR_ALT: u64 = 1 << 6;
pub const SYNTAX_OPERATOR_ESC_VBAR_ALT: u64 = 1 << 7;
pub const SYNTAX_OPERATOR_LPAREN_SUBEXP: u64 = 1 << 8;
pub const SYNTAX_OPERATOR_ESC_LPAREN_SUBEXP: u64 = 1 << 9;
pub const SYNTAX_OPERATOR_ESC_AZ_BUF_ANCHOR: u64 = 1 << 10;
pub const SYNTAX_OPERATOR_ESC_CAPITAL_G_BEGIN_ANCHOR: u64 = 1 << 11;
pub const SYNTAX_OPERATOR_DECIMAL_BACKREF: u64 = 1 << 12;
pub const SYNTAX_OPERATOR_BRACKET_CC: u64 = 1 << 13;
pub const SYNTAX_OPERATOR_ESC_W_WORD: u64 = 1 << 14;
pub const SYNTAX_OPERATOR_ESC_B_WORD_BOUND: u64 = 1 << 15;
pub const SYNTAX_OPERATOR_ESC_D_DIGIT: u64 = 1 << 16;
pub const SYNTAX_OPERATOR_ESC_S_WHITE_SPACE: u64 = 1 << 17;
pub const SYNTAX_OPERATOR_LINE_ANCHOR: u64 = 1 << 18;
pub const SYNTAX_OPERATOR_QMARK_NON_GREEDY: u64 = 1 << 19;
pub const SYNTAX_OPERATOR_QMARK_GROUP_EFFECT: u64 = 1 << 20;
pub const SYNTAX_OPERATOR_QMARK_LT_NAMED_GROUP: u64 = 1 << 21;
pub const SYNTAX_OPERATOR_QMARK_CAPITAL_P_NAME: u64 = 1 << 22;

/// Syntax behavior bitflags (mirrors `onig::SyntaxBehavior`).
pub const SYNTAX_BEHAVIOR_CONTEXT_INDEP_ANCHORS: u32 = 1 << 0;
pub const SYNTAX_BEHAVIOR_CONTEXT_INDEP_REPEAT_OPS: u32 = 1 << 1;
pub const SYNTAX_BEHAVIOR_ALLOW_EMPTY_RANGE_IN_CC: u32 = 1 << 2;
pub const SYNTAX_BEHAVIOR_ALLOW_DOUBLE_RANGE_OP_IN_CC: u32 = 1 << 3;
pub const SYNTAX_BEHAVIOR_BACKSLASH_ESCAPE_IN_CC: u32 = 1 << 4;
pub const SYNTAX_BEHAVIOR_ALLOW_INTERVAL_LOW_ABBREV: u32 = 1 << 5;
pub const SYNTAX_BEHAVIOR_DIFFERENT_LEN_ALT_LOOK_BEHIND: u32 = 1 << 6;
pub const SYNTAX_BEHAVIOR_CAPTURE_ONLY_NAMED_GROUP: u32 = 1 << 7;
pub const SYNTAX_BEHAVIOR_ALLOW_MULTIPLEX_DEFINITION_NAME: u32 = 1 << 8;

/// Capture tree traversal order (mirrors `onig::TraverseCallbackAt`).
pub enum TraverseCallbackAt {
    CallbackAtFirst,
    CallbackAtLast,
    CallbackAtBoth,
}

/// Oniguruma compilation / execution error codes (mirrors `onig::Error`).
pub enum OnigErrorCode {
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
    InvalidUtf8,
}

/// Structured Oniguruma error type (mirrors `onig::Error`).
pub struct OnigError {
    pub code: OnigErrorCode;
    pub code_num: i32;
    pub description: string;

    pub static fn create(code: OnigErrorCode, code_num: i32, desc: string): OnigError {
        return OnigError {
            code: code,
            code_num: code_num,
            description: desc,
        };
    }

    pub fn errorCode(): i32 {
        return _.code_num;
    }

    pub fn message(): string {
        return _.description;
    }
}

/// Returns the bundled Oniguruma-compatible engine version string (mirrors `onig::version()`).
pub fn version(): string {
    return "6.9.9-cp";
}

/// Returns the copyright string (mirrors `onig::copyright()`).
pub fn copyright(): string {
    return "Oniguruma pure-CP port (MIT License, based on rust-onig 6.5.3)";
}

/// User-defined Unicode property range `[start, end]` inclusive.
pub struct CodePointRange {
    pub start: u32;
    pub end: u32;
}

/// Registered custom Unicode property entry (mirrors `define_user_property`).
pub struct UserProperty {
    pub name: string;
    pub ranges: Vec<CodePointRange>;

    pub static fn create(name: string, ranges: []const CodePointRange): UserProperty {
        let v = Vec<CodePointRange>.withCapacity(ranges.len);
        let i: usize = 0;
        while (i < ranges.len) {
            v.push(ranges[i]);
            i += 1;
        }
        return UserProperty { name: name, ranges: v };
    }

    pub fn deinit(*_) {
        _.ranges.deinit();
    }

    pub fn contains(cp: u32): bool {
        let i: usize = 0;
        while (i < _.ranges.len) {
            if (r := _.ranges.get(i)) {
                if (cp >= r.start && cp <= r.end) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }
}
