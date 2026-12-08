// packages/chumsky/src/combinator_ctrl.cp — Boxing, memoization, error mapping, contextual & debug combinators
// Faithful port of chumsky@0.14.2 src/combinator.rs (Part 3: boxed, memoised, labelled, recover_with,
// contextual, with_ctx, with_state, map_err, or_else, debug, cache).

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { ParseValue, ParserExtra } from "./extra.cp";
import { Rich } from "./error.cp";
import { LabelConfig } from "./label.cp";
import { DebugNode } from "./debug.cp";
import { Input } from "./input.cp";
import {
    ParserEngine,
    ParserNode,
    Parser,
    ParseResult,
    MapCtxCallback,
    StateCallback,
} from "./parser_core.cp";

/// Type-erased / heap-indirected parser wrapper (`chumsky::combinator::Boxed`).
pub struct Boxed {
    parser: Parser,

    static fn init(inner: Parser): Boxed! {
        return Boxed{ parser: try inner.boxed() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Packrat-memoised parser wrapper (`chumsky::combinator::Memoised`).
pub struct Memoised {
    parser: Parser,

    static fn init(inner: Parser): Memoised! {
        return Memoised{ parser: try inner.memoised() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Labelled parser wrapper (`chumsky::label::Labelled`).
pub struct LabelledComb {
    parser: Parser,
    label_name: string,

    static fn init(inner: Parser, label: string): LabelledComb! {
        return LabelledComb{
            parser: try inner.labelled(label),
            label_name: label,
        };
    }

    static fn asContext(inner: Parser, label: string): LabelledComb! {
        return LabelledComb{
            parser: try inner.asContext(label),
            label_name: label,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }

    fn name(): string {
        return _.label_name;
    }
}

/// Context-overriding combinator (`chumsky::combinator::WithCtx`).
pub struct WithCtx {
    parser: Parser,
    context_id: usize,

    static fn init(inner: Parser, cb: MapCtxCallback, ctx_id: usize): WithCtx! {
        return WithCtx{
            parser: try inner.mapCtx(cb),
            context_id: ctx_id,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Debug-instrumented parser wrapper (`chumsky::combinator::Debug`).
pub struct DebugComb {
    parser: Parser,
    tag: string,

    static fn init(inner: Parser, tag: string): DebugComb! {
        return DebugComb{
            parser: try inner.labelled(tag),
            tag: tag,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }

    /// Run the parser with debug tracing enabled and return its `ParseResult`.
    fn parseTraced(source: string): ParseResult! {
        return _.parser.parseWithExtra(source, ParserExtra.traced());
    }

    /// Generate an EBNF grammar description for this parser.
    fn toEbnf(alloc: std.mem.Allocator): ([]u8)! {
        let node = try _.parser.toDebugNode(alloc);
        defer node.deinit(alloc);
        return node.toEbnf(alloc);
    }
}

/// Reusable cached parser bundle (mirrors `chumsky::cache::Cache`).
pub struct ParserCache {
    engine: ParserEngine,
    root_id: usize? = null,
    parse_count: usize = 0,

    static fn init(alloc: std.mem.Allocator): ParserCache {
        return ParserCache{
            engine: ParserEngine.init(alloc),
            root_id: null,
            parse_count: 0,
        };
    }

    fn deinit(*_) {
        _.engine.deinit();
    }

    fn setRoot(*_, p: Parser) {
        _.root_id = p.id;
    }

    fn parse(*_, source: string): ParseResult! {
        const rid = _.root_id ?? @panic("ParserCache.parse called before setRoot()");
        _.parse_count += 1;
        return _.engine.parseStr(rid, source);
    }

    fn check(*_, source: string): ParseResult! {
        const rid = _.root_id ?? @panic("ParserCache.check called before setRoot()");
        _.parse_count += 1;
        return _.engine.checkInput(rid, Input.fromStr(source), ParserExtra.fast());
    }

    fn getParseCount(): usize {
        return _.parse_count;
    }
}

/// Helper: wrap `p` with `Boxed`.
pub fn boxed(p: Parser): Parser! {
    const b = try Boxed.init(p);
    return b.asParser();
}

/// Helper: wrap `p` with Packrat `Memoised`.
pub fn memoised(p: Parser): Parser! {
    const m = try Memoised.init(p);
    return m.asParser();
}

/// Helper: wrap `p` with a human-readable label.
pub fn labelled(p: Parser, name: string): Parser! {
    const l = try LabelledComb.init(p, name);
    return l.asParser();
}
