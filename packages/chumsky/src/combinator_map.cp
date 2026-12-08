// packages/chumsky/src/combinator_map.cp — Value-transforming, slicing, filtering, validating & folding combinators
// Faithful port of chumsky@0.14.2 src/combinator.rs (Part 1: map, map_with, try_map, to, ignored,
// filter, validate, slice, to_slice, spanned, foldl, foldr, unwrapped).

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { ParseValue } from "./extra.cp";
import { MapExtra, Emitter } from "./input.cp";
import {
    ParserEngine,
    ParserNode,
    Parser,
    OptParseValue,
    MapCallback,
    MapWithCallback,
    TryMapCallback,
    FilterCallback,
    ValidateCallback,
    FoldCallback,
} from "./parser_core.cp";

/// Map combinator transforming a parser's output (`chumsky::combinator::Map`).
pub struct Map {
    parser: Parser,

    static fn init(inner: Parser, cb: MapCallback): Map! {
        return Map{ parser: try inner.map(cb) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Context-aware map combinator receiving `MapExtra` (`chumsky::combinator::MapWith`).
pub struct MapWith {
    parser: Parser,

    static fn init(inner: Parser, cb: MapWithCallback): MapWith! {
        return MapWith{ parser: try inner.mapWith(cb) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Fallible map combinator converting errors into parse failures (`chumsky::combinator::TryMap`).
pub struct TryMap {
    parser: Parser,

    static fn init(inner: Parser, cb: TryMapCallback): TryMap! {
        return TryMap{ parser: try inner.tryMap(cb) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Constant-replacement combinator (`chumsky::combinator::To`).
pub struct To {
    parser: Parser,

    static fn init(inner: Parser, val: ParseValue): To! {
        return To{ parser: try inner.to(val) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Output-discarding combinator executing inner parser in zero-alloc `Check` mode (`chumsky::combinator::Ignored`).
pub struct Ignored {
    parser: Parser,

    static fn init(inner: Parser): Ignored! {
        return Ignored{ parser: try inner.ignored() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Predicate-filtering combinator (`chumsky::combinator::Filter`).
pub struct Filter {
    parser: Parser,

    static fn init(inner: Parser, cb: FilterCallback): Filter! {
        return Filter{ parser: try inner.filter(cb) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Post-parse validation combinator that can emit non-fatal errors via `Emitter` (`chumsky::combinator::Validate`).
pub struct Validate {
    parser: Parser,

    static fn init(inner: Parser, cb: ValidateCallback): Validate! {
        return Validate{ parser: try inner.validate(cb) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Combinator returning the matched input slice instead of the inner output (`chumsky::combinator::ToSlice`).
pub struct ToSlice {
    parser: Parser,

    static fn init(inner: Parser): ToSlice! {
        return ToSlice{ parser: try inner.slice() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Combinator returning `(output, slice)` pair (`chumsky::combinator::Slice`).
pub struct SlicePair {
    parser: Parser,

    static fn init(inner: Parser): SlicePair! {
        return SlicePair{ parser: try inner.toSlice() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Combinator wrapping output in `ParseValue.Spanned` (`chumsky::combinator::Spanned`).
pub struct SpannedComb {
    parser: Parser,

    static fn init(inner: Parser): SpannedComb! {
        return SpannedComb{ parser: try inner.spanned() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Left-associative fold combinator (`chumsky::combinator::Foldl`).
pub struct Foldl {
    parser: Parser,

    static fn init(init_p: Parser, rhs_p: Parser, cb: FoldCallback): Foldl! {
        return Foldl{ parser: try init_p.foldl(rhs_p, cb) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Right-associative fold combinator (`chumsky::combinator::Foldr`).
pub struct Foldr {
    parser: Parser,

    static fn init(lhs_p: Parser, base_p: Parser, cb: FoldCallback): Foldr! {
        return Foldr{ parser: try base_p.foldr(lhs_p, cb) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

// --- Built-in reusable mapping callbacks for common parsing tasks ---

/// Parse a `ParseValue.Str` / `OwnedStr` as base-10 `i64`.
pub fn mapParseI64(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! anyerror {
    let tmp = val;
    defer tmp.deinit(alloc);
    if (s := tmp.asStr()) {
        const parsed = std.fmt.parseInt(i64, s, 10) catch 0;
        return .Int(parsed);
    }
    return .Int(0);
}

/// Parse a `ParseValue.Str` / `OwnedStr` as base-10 `u64`.
pub fn mapParseU64(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! anyerror {
    let tmp = val;
    defer tmp.deinit(alloc);
    if (s := tmp.asStr()) {
        const parsed = std.fmt.parseInt(u64, s, 10) catch 0;
        return .UInt(parsed);
    }
    return .UInt(0);
}

/// Parse a `ParseValue.Str` / `OwnedStr` as `f64`.
pub fn mapParseF64(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! anyerror {
    let tmp = val;
    defer tmp.deinit(alloc);
    if (s := tmp.asStr()) {
        const parsed = std.fmt.parseFloat(f64, s) catch 0.0;
        return .Float(parsed);
    }
    return .Float(0.0);
}

/// Fallible base-10 `i64` parser callback for `tryMap`.
pub fn tryMapParseI64(alloc: std.mem.Allocator, val: ParseValue, span: SimpleSpan): OptParseValue ! anyerror {
    * = span;
    let tmp = val;
    defer tmp.deinit(alloc);
    if (s := tmp.asStr()) {
        const parsed = std.fmt.parseInt(i64, s, 10) catch return OptParseValue.none();
        return OptParseValue.some(.Int(parsed));
    }
    return OptParseValue.none();
}

/// Return the length of a string/bytes/list `ParseValue` as `ParseValue.UInt`.
pub fn mapValueLen(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! anyerror {
    let tmp = val;
    defer tmp.deinit(alloc);
    return switch (tmp) {
        .Str s => .UInt(u64(s.len)),
        .OwnedStr s => .UInt(u64(s.len)),
        .Bytes b => .UInt(u64(b.len)),
        .List items => .UInt(u64(items.len)),
        .Map entries => .UInt(u64(entries.len)),
        else => .UInt(0),
    };
}

/// Negate an integer or float `ParseValue`.
pub fn mapNegateNum(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! anyerror {
    let tmp = val;
    defer tmp.deinit(alloc);
    return switch (tmp) {
        .Int v => .Int(-v),
        .Float v => .Float(-v),
        else => .Int(0),
    };
}

/// Flatten a `ParseValue.Pair(a, b)` into a 2-element `ParseValue.List`.
pub fn mapPairToList(alloc: std.mem.Allocator, val: ParseValue): ParseValue ! anyerror {
    let tmp = val;
    defer tmp.deinit(alloc);
    if (a := tmp.pairFirst()) {
        if (b := tmp.pairSecond()) {
            const c1 = try a.clone(alloc);
            const c2 = try b.clone(alloc);
            const arr: [2]ParseValue = [c1, c2];
            return ParseValue.makeList(alloc, arr[0..2]);
        }
    }
    return ParseValue.makeList(alloc, []);
}

/// Fold callback summing two integer `ParseValue` items.
pub fn foldAddInt(alloc: std.mem.Allocator, lhs: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let b = rhs;
    defer a.deinit(alloc);
    defer b.deinit(alloc);
    const av = a.asInt() ?? 0;
    const bv = b.asInt() ?? 0;
    return .Int(av + bv);
}

/// Fold callback subtracting `rhs` from `lhs`.
pub fn foldSubInt(alloc: std.mem.Allocator, lhs: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let b = rhs;
    defer a.deinit(alloc);
    defer b.deinit(alloc);
    const av = a.asInt() ?? 0;
    const bv = b.asInt() ?? 0;
    return .Int(av - bv);
}

/// Fold callback multiplying two integer `ParseValue` items.
pub fn foldMulInt(alloc: std.mem.Allocator, lhs: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let b = rhs;
    defer a.deinit(alloc);
    defer b.deinit(alloc);
    const av = a.asInt() ?? 0;
    const bv = b.asInt() ?? 0;
    return .Int(av * bv);
}
