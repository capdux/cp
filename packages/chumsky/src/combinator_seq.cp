// packages/chumsky/src/combinator_seq.cp — Sequencing, delimiting, repetition, separation & lookahead combinators
// Faithful port of chumsky@0.14.2 src/combinator.rs (Part 2: then, then_ignore, ignore_then,
// delimited_by, padded_by, separated_by, repeated, or, or_not, and_is, not, rewind).

const std = @import("std");
import { ParseValue } from "./extra.cp";
import { RepeatBounds, ContainerKind } from "./container.cp";
import { ParserEngine, ParserNode, Parser } from "./parser_core.cp";

/// Sequential pair combinator (`chumsky::combinator::Then`).
pub struct Then {
    parser: Parser,

    static fn init(first: Parser, second: Parser): Then! {
        return Then{ parser: try first.then(second) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Sequence keeping the first output and ignoring the second (`chumsky::combinator::ThenIgnore`).
pub struct ThenIgnore {
    parser: Parser,

    static fn init(first: Parser, ignored_second: Parser): ThenIgnore! {
        return ThenIgnore{ parser: try first.thenIgnore(ignored_second) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Sequence ignoring the first output and keeping the second (`chumsky::combinator::IgnoreThen`).
pub struct IgnoreThen {
    parser: Parser,

    static fn init(ignored_first: Parser, second: Parser): IgnoreThen! {
        return IgnoreThen{ parser: try ignored_first.ignoreThen(second) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Delimited parser matching `open inner close` (`chumsky::combinator::DelimitedBy`).
pub struct DelimitedBy {
    parser: Parser,

    static fn init(inner: Parser, open_p: Parser, close_p: Parser): DelimitedBy! {
        return DelimitedBy{ parser: try inner.delimitedBy(open_p, close_p) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Padded parser matching `pad inner pad` (`chumsky::combinator::PaddedBy`).
pub struct PaddedBy {
    parser: Parser,

    static fn init(inner: Parser, pad_p: Parser): PaddedBy! {
        return PaddedBy{ parser: try inner.paddedBy(pad_p) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Fluent builder for `Repeated` combinator mirroring `chumsky::combinator::Repeated`.
pub struct Repeated {
    inner: Parser,
    bounds: RepeatBounds = RepeatBounds{},
    container: ContainerKind = .List,

    static fn init(inner: Parser): Repeated {
        return Repeated{
            inner: inner,
            bounds: RepeatBounds.zeroOrMore(),
            container: .List,
        };
    }

    fn atLeast(n: usize): Repeated {
        return Repeated{ inner: _.inner, bounds: _.bounds.withAtLeast(n), container: _.container };
    }

    fn atMost(n: usize): Repeated {
        return Repeated{ inner: _.inner, bounds: _.bounds.withAtMost(n), container: _.container };
    }

    fn exactly(n: usize): Repeated {
        return Repeated{ inner: _.inner, bounds: _.bounds.withExactly(n), container: _.container };
    }

    fn collect(kind: ContainerKind): Repeated {
        return Repeated{ inner: _.inner, bounds: _.bounds, container: kind };
    }

    fn collectList(): Parser! {
        return _.inner.repeated(_.bounds, .List);
    }

    fn collectString(): Parser! {
        return _.inner.repeated(_.bounds, .String);
    }

    fn collectCount(): Parser! {
        return _.inner.repeated(_.bounds, .Count);
    }

    fn collectSet(): Parser! {
        return _.inner.repeated(_.bounds, .Set);
    }

    fn collectMap(): Parser! {
        return _.inner.repeated(_.bounds, .Map);
    }

    fn discard(): Parser! {
        return _.inner.repeated(_.bounds, .Discard);
    }

    fn build(): Parser! {
        return _.inner.repeated(_.bounds, _.container);
    }
}

/// Fluent builder for `SeparatedBy` combinator mirroring `chumsky::combinator::SeparatedBy`.
pub struct SeparatedBy {
    inner: Parser,
    separator: Parser,
    bounds: RepeatBounds = RepeatBounds{},
    container: ContainerKind = .List,

    static fn init(inner: Parser, sep: Parser): SeparatedBy {
        return SeparatedBy{
            inner: inner,
            separator: sep,
            bounds: RepeatBounds.zeroOrMore(),
            container: .List,
        };
    }

    fn atLeast(n: usize): SeparatedBy {
        return SeparatedBy{ inner: _.inner, separator: _.separator, bounds: _.bounds.withAtLeast(n), container: _.container };
    }

    fn atMost(n: usize): SeparatedBy {
        return SeparatedBy{ inner: _.inner, separator: _.separator, bounds: _.bounds.withAtMost(n), container: _.container };
    }

    fn exactly(n: usize): SeparatedBy {
        return SeparatedBy{ inner: _.inner, separator: _.separator, bounds: _.bounds.withExactly(n), container: _.container };
    }

    fn allowLeading(): SeparatedBy {
        return SeparatedBy{ inner: _.inner, separator: _.separator, bounds: _.bounds.withAllowLeading(true), container: _.container };
    }

    fn allowTrailing(): SeparatedBy {
        return SeparatedBy{ inner: _.inner, separator: _.separator, bounds: _.bounds.withAllowTrailing(true), container: _.container };
    }

    fn collect(kind: ContainerKind): SeparatedBy {
        return SeparatedBy{ inner: _.inner, separator: _.separator, bounds: _.bounds, container: kind };
    }

    fn collectList(): Parser! {
        return _.inner.separatedBy(_.separator, _.bounds, .List);
    }

    fn collectString(): Parser! {
        return _.inner.separatedBy(_.separator, _.bounds, .String);
    }

    fn collectMap(): Parser! {
        return _.inner.separatedBy(_.separator, _.bounds, .Map);
    }

    fn build(): Parser! {
        return _.inner.separatedBy(_.separator, _.bounds, _.container);
    }
}

/// Alternation combinator (`chumsky::combinator::Or`).
pub struct Or {
    parser: Parser,

    static fn init(first: Parser, second: Parser): Or! {
        return Or{ parser: try first.orElse(second) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Optional combinator (`chumsky::combinator::OrNot`).
pub struct OrNot {
    parser: Parser,

    static fn init(inner: Parser): OrNot! {
        return OrNot{ parser: try inner.orNot() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Positive lookahead intersection combinator (`chumsky::combinator::AndIs`).
pub struct AndIs {
    parser: Parser,

    static fn init(first: Parser, constraint: Parser): AndIs! {
        return AndIs{ parser: try first.andIs(constraint) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Negative lookahead combinator (`chumsky::combinator::Not`).
pub struct Not {
    parser: Parser,

    static fn init(inner: Parser): Not! {
        return Not{ parser: try inner.notParser() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Non-consuming lookahead combinator (`chumsky::combinator::Rewind`).
pub struct Rewind {
    parser: Parser,

    static fn init(inner: Parser): Rewind! {
        return Rewind{ parser: try inner.rewind() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Convenience builder for `Repeated`.
pub fn repeated(inner: Parser): Repeated {
    return Repeated.init(inner);
}

/// Convenience builder for `SeparatedBy`.
pub fn separatedBy(inner: Parser, sep: Parser): SeparatedBy {
    return SeparatedBy.init(inner, sep);
}
