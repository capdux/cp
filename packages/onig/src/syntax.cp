// packages/onig/src/syntax.cp — Regex syntax presets and metacharacter tables
// Ported 1:1 from crates.io/onig@6.5.3 (src/syntax.rs)

import {
    RegexOptions,
    REGEX_OPTION_NONE,
    REGEX_OPTION_SINGLELINE,
    SYNTAX_OPERATOR_DOT_ANYCHAR,
    SYNTAX_OPERATOR_ASTERISK_ZERO_INF,
    SYNTAX_OPERATOR_PLUS_ONE_INF,
    SYNTAX_OPERATOR_QMARK_ZERO_ONE,
    SYNTAX_OPERATOR_BRACE_INTERVAL,
    SYNTAX_OPERATOR_ESC_BRACE_INTERVAL,
    SYNTAX_OPERATOR_VBAR_ALT,
    SYNTAX_OPERATOR_ESC_VBAR_ALT,
    SYNTAX_OPERATOR_LPAREN_SUBEXP,
    SYNTAX_OPERATOR_ESC_LPAREN_SUBEXP,
    SYNTAX_OPERATOR_ESC_AZ_BUF_ANCHOR,
    SYNTAX_OPERATOR_BRACKET_CC,
    SYNTAX_OPERATOR_ESC_W_WORD,
    SYNTAX_OPERATOR_ESC_B_WORD_BOUND,
    SYNTAX_OPERATOR_ESC_D_DIGIT,
    SYNTAX_OPERATOR_ESC_S_WHITE_SPACE,
    SYNTAX_OPERATOR_LINE_ANCHOR,
    SYNTAX_OPERATOR_QMARK_NON_GREEDY,
    SYNTAX_OPERATOR_QMARK_GROUP_EFFECT,
    SYNTAX_OPERATOR_QMARK_LT_NAMED_GROUP,
    SYNTAX_OPERATOR_QMARK_CAPITAL_P_NAME,
    SYNTAX_BEHAVIOR_CONTEXT_INDEP_ANCHORS,
    SYNTAX_BEHAVIOR_BACKSLASH_ESCAPE_IN_CC,
    SYNTAX_BEHAVIOR_ALLOW_MULTIPLEX_DEFINITION_NAME,
} from "./flags.cp";

/// Metacharacter configuration for a `Syntax` (mirrors `onig::MetaChar`).
pub enum MetaChar {
    Escape,
    AnyChar,
    AnyTime,
    ZeroOrOneTime,
    OneOrMoreTime,
    AnyCharAnyTime,
}

/// Regex syntax preset defining supported operators, behaviors, and default options
/// (mirrors `onig::Syntax`).
pub struct Syntax {
    pub name: string;
    pub operators: u64;
    pub behavior: u32;
    pub default_options: RegexOptions;
    pub escape_char: u8;
    pub anychar_char: u8;
    pub anytime_char: u8;
    pub zero_or_one_char: u8;
    pub one_or_more_char: u8;

    /// Standard Oniguruma syntax (default for `Regex.new`).
    pub static fn oniguruma(): Syntax {
        const ops = SYNTAX_OPERATOR_DOT_ANYCHAR
            | SYNTAX_OPERATOR_ASTERISK_ZERO_INF
            | SYNTAX_OPERATOR_PLUS_ONE_INF
            | SYNTAX_OPERATOR_QMARK_ZERO_ONE
            | SYNTAX_OPERATOR_BRACE_INTERVAL
            | SYNTAX_OPERATOR_VBAR_ALT
            | SYNTAX_OPERATOR_LPAREN_SUBEXP
            | SYNTAX_OPERATOR_ESC_AZ_BUF_ANCHOR
            | SYNTAX_OPERATOR_BRACKET_CC
            | SYNTAX_OPERATOR_ESC_W_WORD
            | SYNTAX_OPERATOR_ESC_B_WORD_BOUND
            | SYNTAX_OPERATOR_ESC_D_DIGIT
            | SYNTAX_OPERATOR_ESC_S_WHITE_SPACE
            | SYNTAX_OPERATOR_LINE_ANCHOR
            | SYNTAX_OPERATOR_QMARK_NON_GREEDY
            | SYNTAX_OPERATOR_QMARK_GROUP_EFFECT
            | SYNTAX_OPERATOR_QMARK_LT_NAMED_GROUP
            | SYNTAX_OPERATOR_QMARK_CAPITAL_P_NAME;
        const beh = SYNTAX_BEHAVIOR_CONTEXT_INDEP_ANCHORS
            | SYNTAX_BEHAVIOR_BACKSLASH_ESCAPE_IN_CC
            | SYNTAX_BEHAVIOR_ALLOW_MULTIPLEX_DEFINITION_NAME;
        return Syntax {
            name: "Oniguruma",
            operators: ops,
            behavior: beh,
            default_options: RegexOptions.fromBits(REGEX_OPTION_NONE),
            escape_char: 92, // '\\'
            anychar_char: 46, // '.'
            anytime_char: 42, // '*'
            zero_or_one_char: 63, // '?'
            one_or_more_char: 43, // '+'
        };
    }

    /// Default syntax alias (Oniguruma).
    pub static fn defaultSyntax(): Syntax {
        return Syntax.oniguruma();
    }

    /// Literal plain-text syntax with no metacharacters (`Syntax::asis()`).
    pub static fn asis(): Syntax {
        return Syntax {
            name: "ASIS",
            operators: 0,
            behavior: 0,
            default_options: RegexOptions.fromBits(REGEX_OPTION_NONE),
            escape_char: 0,
            anychar_char: 0,
            anytime_char: 0,
            zero_or_one_char: 0,
            one_or_more_char: 0,
        };
    }

    /// POSIX Basic Regular Expression syntax (`Syntax::posix_basic()`).
    pub static fn posixBasic(): Syntax {
        const ops = SYNTAX_OPERATOR_DOT_ANYCHAR
            | SYNTAX_OPERATOR_ASTERISK_ZERO_INF
            | SYNTAX_OPERATOR_ESC_BRACE_INTERVAL
            | SYNTAX_OPERATOR_ESC_LPAREN_SUBEXP
            | SYNTAX_OPERATOR_BRACKET_CC
            | SYNTAX_OPERATOR_LINE_ANCHOR;
        return Syntax {
            name: "POSIX Basic",
            operators: ops,
            behavior: 0,
            default_options: RegexOptions.fromBits(REGEX_OPTION_SINGLELINE),
            escape_char: 92,
            anychar_char: 46,
            anytime_char: 42,
            zero_or_one_char: 63,
            one_or_more_char: 43,
        };
    }

    /// POSIX Extended Regular Expression syntax (`Syntax::posix_extended()`).
    pub static fn posixExtended(): Syntax {
        const ops = SYNTAX_OPERATOR_DOT_ANYCHAR
            | SYNTAX_OPERATOR_ASTERISK_ZERO_INF
            | SYNTAX_OPERATOR_PLUS_ONE_INF
            | SYNTAX_OPERATOR_QMARK_ZERO_ONE
            | SYNTAX_OPERATOR_BRACE_INTERVAL
            | SYNTAX_OPERATOR_VBAR_ALT
            | SYNTAX_OPERATOR_LPAREN_SUBEXP
            | SYNTAX_OPERATOR_BRACKET_CC
            | SYNTAX_OPERATOR_LINE_ANCHOR;
        return Syntax {
            name: "POSIX Extended",
            operators: ops,
            behavior: SYNTAX_BEHAVIOR_CONTEXT_INDEP_ANCHORS,
            default_options: RegexOptions.fromBits(REGEX_OPTION_SINGLELINE),
            escape_char: 92,
            anychar_char: 46,
            anytime_char: 42,
            zero_or_one_char: 63,
            one_or_more_char: 43,
        };
    }

    /// Perl syntax (`Syntax::perl()`).
    pub static fn perl(): Syntax {
        let s = Syntax.oniguruma();
        s.name = "Perl";
        s.default_options = RegexOptions.fromBits(REGEX_OPTION_SINGLELINE);
        return s;
    }

    /// Perl + Named Group syntax (`Syntax::perl_ng()`).
    pub static fn perlNg(): Syntax {
        let s = Syntax.perl();
        s.name = "Perl_NG";
        return s;
    }

    /// Java regex syntax (`Syntax::java()`).
    pub static fn java(): Syntax {
        let s = Syntax.oniguruma();
        s.name = "Java";
        s.default_options = RegexOptions.fromBits(REGEX_OPTION_SINGLELINE);
        return s;
    }

    /// Ruby regex syntax (`Syntax::ruby()`).
    pub static fn ruby(): Syntax {
        let s = Syntax.oniguruma();
        s.name = "Ruby";
        return s;
    }

    /// Emacs regex syntax (`Syntax::emacs()`).
    pub static fn emacs(): Syntax {
        let s = Syntax.posixBasic();
        s.name = "Emacs";
        s.operators = s.operators | SYNTAX_OPERATOR_ESC_VBAR_ALT | SYNTAX_OPERATOR_PLUS_ONE_INF | SYNTAX_OPERATOR_QMARK_ZERO_ONE;
        return s;
    }

    /// GNU grep regex syntax (`Syntax::grep()`).
    pub static fn grep(): Syntax {
        let s = Syntax.posixBasic();
        s.name = "Grep";
        s.operators = s.operators | SYNTAX_OPERATOR_ESC_VBAR_ALT;
        return s;
    }

    /// GNU regex syntax (`Syntax::gnu_regex()`).
    pub static fn gnuRegex(): Syntax {
        let s = Syntax.oniguruma();
        s.name = "GNU regex";
        return s;
    }

    pub fn hasOperator(op: u64): bool {
        return (_.operators & op) == op;
    }

    pub fn hasBehavior(beh: u32): bool {
        return (_.behavior & beh) == beh;
    }

    pub fn enableOperator(*_, op: u64) {
        _.operators = _.operators | op;
    }

    pub fn disableOperator(*_, op: u64) {
        _.operators = _.operators & ~op;
    }

    pub fn isLiteralAsis(): bool {
        return _.operators == 0;
    }
}
