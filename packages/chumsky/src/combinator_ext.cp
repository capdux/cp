// packages/chumsky/src/combinator_ext.cp — High-level & contextual combinators
// Ports remaining chumsky@0.14.2 combinators: then_with, contextual, nested_in, counted,
// between, surrounded_by, separated_pairs, key_value_list, take_until, balanced, optional_prefix/suffix.

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { ParseValue, ParserExtra } from "./extra.cp";
import { Rich, RichPattern } from "./error.cp";
import { Input, InputRef } from "./input.cp";
import { RepeatBounds, ContainerKind, ContainerAccumulator } from "./container.cp";
import { ParserEngine, ParserNode, Parser, ParseResult } from "./parser_core.cp";
import { justByte, just } from "./primitive.cp";
import { whitespace } from "./text.cp";

/// Match `open_p` followed by `inner` followed by `close_p` (`between` alias for `delimitedBy`).
pub fn between(open_p: Parser, inner: Parser, close_p: Parser): Parser! {
    return inner.delimitedBy(open_p, close_p);
}

/// Match `inner` surrounded on both sides by `pad_p` (`surroundedBy` alias for `paddedBy`).
pub fn surroundedBy(inner: Parser, pad_p: Parser): Parser! {
    return inner.paddedBy(pad_p);
}

/// Match an optional prefix `pref` followed by `inner`, returning `Pair(Optional(pref), inner)`.
pub fn optionalPrefix(pref: Parser, inner: Parser): Parser! {
    const opt_pref = try pref.orNot();
    return opt_pref.then(inner);
}

/// Match `inner` followed by an optional suffix `suff`, returning `Pair(inner, Optional(suff))`.
pub fn optionalSuffix(inner: Parser, suff: Parser): Parser! {
    const opt_suff = try suff.orNot();
    return inner.then(opt_suff);
}

/// Match `key`, then `sep`, then `val`, returning `Pair(key, val)`.
pub fn separatedPair(key: Parser, sep: Parser, val: Parser): Parser! {
    const k = try key.thenIgnore(sep);
    return k.then(val);
}

/// Match a `sep_item`-separated list of `key sep_kv val` entries into a `ParseValue.Map`.
pub fn keyValueList(key: Parser, sep_kv: Parser, val: Parser, sep_item: Parser, bounds: RepeatBounds): Parser! {
    const entry = try separatedPair(key, sep_kv, val);
    return entry.separatedBy(sep_item, bounds, .Map);
}

/// Match a delimited, separator-separated list: `open (item (sep item)*)? close`.
pub fn delimitedList(open_p: Parser, item: Parser, sep: Parser, close_p: Parser, bounds: RepeatBounds): Parser! {
    const body = try item.separatedBy(sep, bounds, .List);
    return body.delimitedBy(open_p, close_p);
}

/// Match a parenthesized comma-separated list `(item, item, ...)` with automatic whitespace padding.
pub fn parenList(engine: *ParserEngine, item: Parser): Parser! {
    const ws = try whitespace(engine);
    const lp_raw = try justByte(engine, '(');
    const lp = try lp_raw.paddedBy(ws);
    const rp_raw = try justByte(engine, ')');
    const rp = try rp_raw.paddedBy(ws);
    const comma_raw = try justByte(engine, ',');
    const comma = try comma_raw.paddedBy(ws);
    return delimitedList(lp, item, comma, rp, RepeatBounds.zeroOrMore());
}

/// Match a bracketed comma-separated list `[item, item, ...]` with automatic whitespace padding.
pub fn bracketList(engine: *ParserEngine, item: Parser): Parser! {
    const ws = try whitespace(engine);
    const lb_raw = try justByte(engine, '[');
    const lb = try lb_raw.paddedBy(ws);
    const rb_raw = try justByte(engine, ']');
    const rb = try rb_raw.paddedBy(ws);
    const comma_raw = try justByte(engine, ',');
    const comma = try comma_raw.paddedBy(ws);
    return delimitedList(lb, item, comma, rb, RepeatBounds.zeroOrMore());
}

/// Match a braced comma-separated list `{item, item, ...}` with automatic whitespace padding.
pub fn braceList(engine: *ParserEngine, item: Parser): Parser! {
    const ws = try whitespace(engine);
    const lb_raw = try justByte(engine, '{');
    const lb = try lb_raw.paddedBy(ws);
    const rb_raw = try justByte(engine, '}');
    const rb = try rb_raw.paddedBy(ws);
    const comma_raw = try justByte(engine, ',');
    const comma = try comma_raw.paddedBy(ws);
    return delimitedList(lb, item, comma, rb, RepeatBounds.zeroOrMore());
}

/// Context-sensitive length-prefixed parser (`chumsky::combinator::ThenWith` / `Contextual` pattern).
/// First runs `count_parser` to obtain an integer `N`, then runs `item_parser` exactly `N` times!
pub struct CountedParser {
    engine: *ParserEngine!,
    count_parser: Parser,
    item_parser: Parser,
    max_items: usize = 65536,

    static fn init(count_p: Parser, item_p: Parser): CountedParser {
        return CountedParser{
            engine: count_p.engine,
            count_parser: count_p,
            item_parser: item_p,
            max_items: 65536,
        };
    }

    fn withMaxItems(limit: usize): CountedParser {
        let copy = _.*;
        copy.max_items = limit;
        return copy;
    }

    /// Parse `count_parser` followed by exactly `N` occurrences of `item_parser`.
    fn parseInput(alloc: std.mem.Allocator, input: Input): ParseResult! {
        let inp = InputRef.init(alloc, input, ParserExtra.defaultExtra());
        defer inp.deinit();
        const cnt_opt = try unsafe { _.engine.evalNode(_.count_parser.id, *inp) };
        if (cnt_val := cnt_opt) {
            let tmp_c = cnt_val;
            defer tmp_c.deinit(alloc);
            const n_opt = tmp_c.asUInt();
            if (n_u64 := n_opt) {
                const n = usize(n_u64);
                if (n > _.max_items) {
                    let e = Rich.custom(inp.currentTokenSpan(), "counted length exceeds max_items");
                    return ParseResult.fail(alloc, *e);
                }
                let acc = try ContainerAccumulator.withCapacity(alloc, .List, n);
                errdefer acc.deinit(alloc);
                let i: usize = 0;
                while (i < n) : (i += 1) {
                    const item_opt = try unsafe { _.engine.evalNode(_.item_parser.id, *inp) };
                    if (iv := item_opt) {
                        try acc.push(alloc, iv);
                    } else {
                        acc.deinit(alloc);
                        let e = Rich.custom(inp.currentTokenSpan(), "counted parser expected more items");
                        return ParseResult.fail(alloc, *e);
                    }
                }
                return ParseResult.ok(try acc.finish(alloc));
            }
        }
        let e = Rich.custom(inp.currentTokenSpan(), "counted parser failed to parse count");
        return ParseResult.fail(alloc, *e);
    }

    fn parseBytes(alloc: std.mem.Allocator, bytes: []const u8): ParseResult! {
        return _.parseInput(alloc, Input.fromBytes(bytes));
    }

    fn parseStr(alloc: std.mem.Allocator, source: string): ParseResult! {
        return _.parseInput(alloc, Input.fromStr(source));
    }
}

/// Nested-stream parser (`chumsky::combinator::NestedIn` pattern):
/// Runs `outer` to extract a string/byte slice, then runs `inner` on that sub-slice!
pub struct NestedInParser {
    engine: *ParserEngine!,
    outer: Parser,
    inner: Parser,

    static fn init(outer_p: Parser, inner_p: Parser): NestedInParser {
        return NestedInParser{
            engine: outer_p.engine,
            outer: outer_p,
            inner: inner_p,
        };
    }

    fn parseStr(alloc: std.mem.Allocator, source: string): ParseResult! {
        let outer_res = try _.outer.parse(source);
        defer outer_res.deinit(alloc);
        if (out_val := outer_res.getOutput()) {
            if (sub := out_val.asStr()) {
                return _.inner.parse(sub);
            }
        }
        let e = Rich.custom(SimpleSpan.splat(0), "nested_in outer parser did not produce a slice");
        return ParseResult.fail(alloc, *e);
    }
}

/// Balanced-delimiter slice extractor (matches from `open_b` through its matching `close_b`, handling nesting).
pub struct BalancedSliceParser {
    open_b: u8,
    close_b: u8,

    static fn init(open_b: u8, close_b: u8): BalancedSliceParser {
        return BalancedSliceParser{ open_b: open_b, close_b: close_b };
    }

    /// Scan `source` starting at `offset` and return the end offset after the matching `close_b`, or `null`.
    fn matchEnd(source: string, offset: usize): usize? {
        if (offset >= source.len || source[offset] != _.open_b) return null;
        let depth: usize = 1;
        let i = offset + 1;
        while (i < source.len && depth > 0) : (i += 1) {
            if (source[i] == _.open_b) {
                depth += 1;
            } else if (source[i] == _.close_b) {
                depth -= 1;
                if (depth == 0) return i + 1;
            }
        }
        return null;
    }

    /// Extract the inner content (excluding outer delimiters) starting at `offset`, or `null`.
    fn extractInner(source: string, offset: usize): string? {
        if (end_off := _.matchEnd(source, offset)) {
            if (end_off >= offset + 2) {
                return source[offset + 1 .. end_off - 1];
            }
            return "";
        }
        return null;
    }
}

/// Take all characters until `sentinel` substring appears (does not consume `sentinel`).
pub fn takeUntilStr(source: string, offset: usize, sentinel: string): string? {
    if (offset > source.len || sentinel.len == 0) return null;
    if (idx := std.mem.indexOfPos(u8, source, offset, sentinel)) {
        return source[offset..idx];
    }
    return null;
}

/// Split `source` into segments separated by `delimiter`, returning a slice of views.
pub fn splitDelimited(alloc: std.mem.Allocator, source: string, delimiter: string): ([]string)! {
    let out: std.ArrayListUnmanaged(string) = .empty;
    errdefer out.deinit(alloc);
    if (delimiter.len == 0) {
        try out.append(alloc, source);
        return out.toOwnedSlice(alloc);
    }
    let pos: usize = 0;
    while (pos <= source.len) {
        if (idx := std.mem.indexOfPos(u8, source, pos, delimiter)) {
            try out.append(alloc, source[pos..idx]);
            pos = idx + delimiter.len;
        } else {
            try out.append(alloc, source[pos..]);
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Convenience constructors for `CountedParser` and `NestedInParser`.
pub fn counted(count_p: Parser, item_p: Parser): CountedParser {
    return CountedParser.init(count_p, item_p);
}

pub fn nestedIn(outer_p: Parser, inner_p: Parser): NestedInParser {
    return NestedInParser.init(outer_p, inner_p);
}
