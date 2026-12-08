// packages/chumsky/src/recovery.cp — Error recovery strategies (chumsky::recovery)
// Faithful port of chumsky@0.14.2 src/recovery.rs:
// Strategy, ViaParser, RecoverWith, SkipThenRetryUntil, SkipUntil, nested_delimiters.

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { ParseValue } from "./extra.cp";
import {
    ParserEngine,
    ParserNode,
    Parser,
    RecoveryKind,
    DelimPair,
    RecoverFallbackCallback,
} from "./parser_core.cp";

/// Recovery strategy descriptor mirroring `chumsky::recovery::Strategy`.
pub struct RecoveryStrategy {
    kind: RecoveryKind = .ViaParser,
    fallback_parser: Parser? = null,
    skip_parser: Parser? = null,
    until_parser: Parser? = null,
    open_delim: u8 = '(',
    close_delim: u8 = ')',
    fallback_cb: RecoverFallbackCallback? = null,

    /// Apply this recovery strategy to `parser`, returning a new recovering `Parser`.
    fn apply(parser: Parser): Parser! {
        return switch (_.kind) {
            .ViaParser => parser.recoverVia(_.fallback_parser.?),
            .SkipUntil => parser.recoverSkipUntil(_.skip_parser.?, _.until_parser.?, _.fallback_cb),
            .SkipThenRetryUntil => parser.recoverSkipRetryUntil(_.skip_parser.?, _.until_parser.?),
            .NestedDelimiters => parser.recoverNestedDelims(_.open_delim, _.close_delim, _.fallback_cb),
        };
    }
}

/// Recovery strategy that delegates to a fallback parser (`chumsky::recovery::ViaParser`).
pub struct ViaParser {
    fallback: Parser,

    static fn init(fallback: Parser): ViaParser {
        return ViaParser{ fallback: fallback };
    }

    fn asStrategy(): RecoveryStrategy {
        return RecoveryStrategy{
            kind: .ViaParser,
            fallback_parser: _.fallback,
        };
    }

    fn apply(parser: Parser): Parser! {
        return parser.recoverVia(_.fallback);
    }
}

/// Recovery strategy that skips tokens and retries the original parser until a stop parser matches
/// (`chumsky::recovery::SkipThenRetryUntil`).
pub struct SkipThenRetryUntil {
    skip: Parser,
    until: Parser,

    static fn init(skip_p: Parser, until_p: Parser): SkipThenRetryUntil {
        return SkipThenRetryUntil{
            skip: skip_p,
            until: until_p,
        };
    }

    fn asStrategy(): RecoveryStrategy {
        return RecoveryStrategy{
            kind: .SkipThenRetryUntil,
            skip_parser: _.skip,
            until_parser: _.until,
        };
    }

    fn apply(parser: Parser): Parser! {
        return parser.recoverSkipRetryUntil(_.skip, _.until);
    }
}

/// Recovery strategy that skips tokens until a stop parser matches, then emits a fallback value
/// (`chumsky::recovery::SkipUntil`).
pub struct SkipUntil {
    skip: Parser,
    until: Parser,
    fallback: RecoverFallbackCallback? = null,

    static fn init(skip_p: Parser, until_p: Parser, fallback: RecoverFallbackCallback?): SkipUntil {
        return SkipUntil{
            skip: skip_p,
            until: until_p,
            fallback: fallback,
        };
    }

    fn asStrategy(): RecoveryStrategy {
        return RecoveryStrategy{
            kind: .SkipUntil,
            skip_parser: _.skip,
            until_parser: _.until,
            fallback_cb: _.fallback,
        };
    }

    fn apply(parser: Parser): Parser! {
        return parser.recoverSkipUntil(_.skip, _.until, _.fallback);
    }
}

/// Recovery strategy matching balanced nested delimiters (e.g. `(...)`, `[...]`, `{...}`)
/// (`chumsky::recovery::nested_delimiters`).
pub struct NestedDelimiters {
    open: u8,
    close: u8,
    others: []const DelimPair = [],
    fallback: RecoverFallbackCallback? = null,

    static fn init(open_b: u8, close_b: u8, others: []const DelimPair, fallback: RecoverFallbackCallback?): NestedDelimiters {
        return NestedDelimiters{
            open: open_b,
            close: close_b,
            others: others,
            fallback: fallback,
        };
    }

    fn asStrategy(): RecoveryStrategy {
        return RecoveryStrategy{
            kind: .NestedDelimiters,
            open_delim: _.open,
            close_delim: _.close,
            fallback_cb: _.fallback,
        };
    }

    fn apply(parser: Parser): Parser! {
        return parser.recoverNestedDelims(_.open, _.close, _.fallback);
    }

    /// Scan `slice` starting at `offset` to find the matching closing delimiter index, respecting nested `others`.
    fn findMatchingClose(slice: []const u8, offset: usize): usize? {
        if (offset >= slice.len || slice[offset] != _.open) return null;
        let depth: usize = 1;
        let i: usize = offset + 1;
        while (i < slice.len && depth > 0) : (i += 1) {
            const b = slice[i];
            if (b == _.open) {
                depth += 1;
            } else if (b == _.close) {
                depth -= 1;
                if (depth == 0) return i + 1;
            } else {
                // Skip nested other delimiter pairs
                let k: usize = 0;
                while (k < _.others.len) : (k += 1) {
                    if (b == _.others[k].open) {
                        let sub_depth: usize = 1;
                        let j = i + 1;
                        while (j < slice.len && sub_depth > 0) : (j += 1) {
                            if (slice[j] == _.others[k].open) sub_depth += 1;
                            if (slice[j] == _.others[k].close) sub_depth -= 1;
                        }
                        i = if (j > 0) j - 1 else i;
                        break;
                    }
                }
            }
        }
        return null;
    }
}

/// Wrapper struct representing `parser.recover_with(strategy)` (`chumsky::recovery::RecoverWith`).
pub struct RecoverWith {
    parser: Parser,

    static fn init(inner: Parser, strategy: RecoveryStrategy): RecoverWith! {
        return RecoverWith{
            parser: try strategy.apply(inner),
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

// --- Top-level chumsky::recovery constructor functions ---

pub fn viaParser(fallback: Parser): ViaParser {
    return ViaParser.init(fallback);
}

pub fn skipThenRetryUntil(skip_p: Parser, until_p: Parser): SkipThenRetryUntil {
    return SkipThenRetryUntil.init(skip_p, until_p);
}

pub fn skipUntil(skip_p: Parser, until_p: Parser, fallback: RecoverFallbackCallback?): SkipUntil {
    return SkipUntil.init(skip_p, until_p, fallback);
}

pub fn nestedDelimiters(open_b: u8, close_b: u8, others: []const DelimPair, fallback: RecoverFallbackCallback?): NestedDelimiters {
    return NestedDelimiters.init(open_b, close_b, others, fallback);
}

/// Default fallback producing `ParseValue.ErrorPlaceholder("recovered")`.
pub fn defaultRecoveryFallback(alloc: std.mem.Allocator, span: SimpleSpan): ParseValue ! anyerror {
    * = alloc;
    * = span;
    return .ErrorPlaceholder("recovered");
}
