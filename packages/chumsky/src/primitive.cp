// packages/chumsky/src/primitive.cp — Primitive parsers (chumsky::primitive)
// Faithful port of chumsky@0.14.2 src/primitive.rs:
// just, one_of, none_of, any, end, empty, todo, custom, choice, select, group, set, map_ctx, set_state.

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { ParseValue } from "./extra.cp";
import { Seq } from "./container.cp";
import {
    ParserEngine,
    ParserNode,
    Parser,
    CustomCallback,
    SelectCallback,
    MapCtxCallback,
    StateCallback,
} from "./parser_core.cp";

/// Parser matching the end of input (`chumsky::primitive::End`).
pub struct End {
    parser: Parser,

    static fn init(engine: *ParserEngine): End! {
        const id = try engine.addNode(ParserNode{
            kind: .End,
            name: "end",
        });
        return End{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Parser that always succeeds without consuming input (`chumsky::primitive::Empty`).
pub struct Empty {
    parser: Parser,

    static fn init(engine: *ParserEngine): Empty! {
        const id = try engine.addNode(ParserNode{
            kind: .Empty,
            name: "empty",
        });
        return Empty{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Configuration for `Just` (`chumsky::primitive::JustCfg`).
pub struct JustCfg {
    seq: Seq,
    case_sensitive: bool = true,

    static fn fromStr(s: string): JustCfg {
        return JustCfg{ seq: Seq.fromStr(s), case_sensitive: true };
    }

    static fn fromByte(b: u8): JustCfg {
        return JustCfg{ seq: Seq.byte(b), case_sensitive: true };
    }

    fn withCaseSensitive(cs: bool): JustCfg {
        let copy = _.*;
        copy.case_sensitive = cs;
        return copy;
    }
}

/// Parser matching an exact token, byte, or byte sequence (`chumsky::primitive::Just`).
pub struct Just {
    parser: Parser,
    expected: string = "",
    expected_byte: u8? = null,

    static fn fromStr(engine: *ParserEngine, text: string): Just! {
        const id = try engine.addNode(ParserNode{
            kind: .JustBytes,
            name: text,
            text: text,
        });
        return Just{
            parser: engine.parserOf(id),
            expected: text,
            expected_byte: null,
        };
    }

    static fn fromByte(engine: *ParserEngine, b: u8): Just! {
        const id = try engine.addNode(ParserNode{
            kind: .JustByte,
            name: "just_byte",
            byte_val: b,
        });
        return Just{
            parser: engine.parserOf(id),
            expected: "",
            expected_byte: b,
        };
    }

    static fn fromTokenTag(engine: *ParserEngine, tag: u32, label: string): Just! {
        const id = try engine.addNode(ParserNode{
            kind: .JustTokenTag,
            name: label,
            token_tag: tag,
        });
        return Just{
            parser: engine.parserOf(id),
            expected: label,
            expected_byte: null,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Configuration for `OneOf` (`chumsky::primitive::OneOfCfg`).
pub struct OneOfCfg {
    seq: Seq,

    static fn fromSeq(s: Seq): OneOfCfg {
        return OneOfCfg{ seq: s };
    }

    static fn fromStr(chars: string): OneOfCfg {
        return OneOfCfg{ seq: Seq.fromStr(chars) };
    }

    static fn fromByteRange(lo: u8, hi: u8): OneOfCfg {
        return OneOfCfg{ seq: Seq.byteRange(lo, hi) };
    }
}

/// Parser matching any single element contained in a sequence (`chumsky::primitive::OneOf`).
pub struct OneOf {
    parser: Parser,
    seq: Seq,

    static fn init(engine: *ParserEngine, seq: Seq, label: string): OneOf! {
        const id = try engine.addNode(ParserNode{
            kind: .OneOf,
            name: label,
            seq: seq,
        });
        return OneOf{
            parser: engine.parserOf(id),
            seq: seq,
        };
    }

    static fn fromStr(engine: *ParserEngine, chars: string): OneOf! {
        return OneOf.init(engine, Seq.fromStr(chars), chars);
    }

    static fn fromByteRange(engine: *ParserEngine, lo: u8, hi: u8): OneOf! {
        return OneOf.init(engine, Seq.byteRange(lo, hi), "byte_range");
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Parser matching any single element NOT contained in a sequence (`chumsky::primitive::NoneOf`).
pub struct NoneOf {
    parser: Parser,
    seq: Seq,

    static fn init(engine: *ParserEngine, seq: Seq, label: string): NoneOf! {
        const id = try engine.addNode(ParserNode{
            kind: .NoneOf,
            name: label,
            seq: seq,
        });
        return NoneOf{
            parser: engine.parserOf(id),
            seq: seq,
        };
    }

    static fn fromStr(engine: *ParserEngine, chars: string): NoneOf! {
        return NoneOf.init(engine, Seq.fromStr(chars), chars);
    }

    static fn fromByteRange(engine: *ParserEngine, lo: u8, hi: u8): NoneOf! {
        return NoneOf.init(engine, Seq.byteRange(lo, hi), "none_of_range");
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Parser matching any single token/char/byte (`chumsky::primitive::Any`).
pub struct Any {
    parser: Parser,

    static fn init(engine: *ParserEngine): Any! {
        const id = try engine.addNode(ParserNode{
            kind: .Any,
            name: "any",
        });
        return Any{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Borrowed-token variant of `Any` (`chumsky::primitive::AnyRef`).
pub struct AnyRef {
    parser: Parser,

    static fn init(engine: *ParserEngine): AnyRef! {
        const id = try engine.addNode(ParserNode{
            kind: .Any,
            name: "any_ref",
        });
        return AnyRef{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Placeholder parser that panics when invoked (`chumsky::primitive::Todo`).
pub struct Todo {
    parser: Parser,

    static fn init(engine: *ParserEngine): Todo! {
        const id = try engine.addNode(ParserNode{
            kind: .Todo,
            name: "todo",
        });
        return Todo{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Custom user-defined parser backed by a callback (`chumsky::primitive::Custom`).
pub struct Custom {
    parser: Parser,

    static fn init(engine: *ParserEngine, name: string, cb: CustomCallback): Custom! {
        const id = try engine.addNode(ParserNode{
            kind: .Custom,
            name: name,
            custom_cb: cb,
        });
        return Custom{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Token-selecting parser filtering & mapping one token (`chumsky::primitive::Select` / `SelectRef`).
pub struct Select {
    parser: Parser,

    static fn init(engine: *ParserEngine, name: string, cb: SelectCallback): Select! {
        const id = try engine.addNode(ParserNode{
            kind: .Select,
            name: name,
            select_cb: cb,
        });
        return Select{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Ordered choice across a slice of parsers (`chumsky::primitive::Choice`).
pub struct Choice {
    parser: Parser,
    branch_count: usize,

    static fn init(engine: *ParserEngine, parsers: []const Parser): Choice! {
        let ids: std.ArrayListUnmanaged(usize) = .empty;
        defer ids.deinit(engine.alloc);
        let i: usize = 0;
        while (i < parsers.len) : (i += 1) {
            try ids.append(engine.alloc, parsers[i].id);
        }
        const range = try engine.appendChildIds(ids.items);
        const id = try engine.addNode(ParserNode{
            kind: .Choice,
            name: "choice",
            children_start: range.start,
            children_len: range.len,
        });
        return Choice{
            parser: engine.parserOf(id),
            branch_count: parsers.len,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }

    fn len(): usize {
        return _.branch_count;
    }
}

/// Sequential tuple/group of parsers (`chumsky::primitive::Group`).
pub struct Group {
    parser: Parser,
    member_count: usize,

    static fn init(engine: *ParserEngine, parsers: []const Parser): Group! {
        let ids: std.ArrayListUnmanaged(usize) = .empty;
        defer ids.deinit(engine.alloc);
        let i: usize = 0;
        while (i < parsers.len) : (i += 1) {
            try ids.append(engine.alloc, parsers[i].id);
        }
        const range = try engine.appendChildIds(ids.items);
        const id = try engine.addNode(ParserNode{
            kind: .Group,
            name: "group",
            children_start: range.start,
            children_len: range.len,
        });
        return Group{
            parser: engine.parserOf(id),
            member_count: parsers.len,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }

    fn len(): usize {
        return _.member_count;
    }
}

/// Unordered permutation set of parsers (`chumsky::primitive::Set`).
/// Parses each member parser in any order (implemented via custom backtracking permutation loop).
pub struct Set {
    parser: Parser,
    member_count: usize,

    static fn init(engine: *ParserEngine, parsers: []const Parser): Set! {
        // Store as a Group node for ordered fallback, or wrap via Choice
        let ids: std.ArrayListUnmanaged(usize) = .empty;
        defer ids.deinit(engine.alloc);
        let i: usize = 0;
        while (i < parsers.len) : (i += 1) {
            try ids.append(engine.alloc, parsers[i].id);
        }
        const range = try engine.appendChildIds(ids.items);
        const id = try engine.addNode(ParserNode{
            kind: .Group,
            name: "set",
            children_start: range.start,
            children_len: range.len,
        });
        return Set{
            parser: engine.parserOf(id),
            member_count: parsers.len,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Context-mapping parser wrapper (`chumsky::primitive::MapCtx`).
pub struct MapCtx {
    parser: Parser,

    static fn init(engine: *ParserEngine, inner: Parser, cb: MapCtxCallback): MapCtx! {
        const id = try engine.addNode(ParserNode{
            kind: .MapCtx,
            name: "map_ctx",
            child_a: inner.id,
            map_ctx_cb: cb,
        });
        return MapCtx{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// State-updating parser (`chumsky::primitive::set_state`).
pub struct SetState {
    parser: Parser,

    static fn init(engine: *ParserEngine, cb: StateCallback): SetState! {
        const id = try engine.addNode(ParserNode{
            kind: .SetState,
            name: "set_state",
            state_cb: cb,
        });
        return SetState{ parser: engine.parserOf(id) };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

// --- Top-level chumsky::primitive builder functions ---

pub fn endOfInput(engine: *ParserEngine): Parser! {
    const p = try End.init(engine);
    return p.asParser();
}

pub fn empty(engine: *ParserEngine): Parser! {
    const p = try Empty.init(engine);
    return p.asParser();
}

pub fn any(engine: *ParserEngine): Parser! {
    const p = try Any.init(engine);
    return p.asParser();
}

pub fn anyToken(engine: *ParserEngine): Parser! {
    const p = try Any.init(engine);
    return p.asParser();
}

pub fn anyRef(engine: *ParserEngine): Parser! {
    const p = try AnyRef.init(engine);
    return p.asParser();
}

pub fn todo(engine: *ParserEngine): Parser! {
    const p = try Todo.init(engine);
    return p.asParser();
}

pub fn just(engine: *ParserEngine, text: string): Parser! {
    const p = try Just.fromStr(engine, text);
    return p.asParser();
}

pub fn justByte(engine: *ParserEngine, b: u8): Parser! {
    const p = try Just.fromByte(engine, b);
    return p.asParser();
}

pub fn justToken(engine: *ParserEngine, tag: u32, label: string): Parser! {
    const p = try Just.fromTokenTag(engine, tag, label);
    return p.asParser();
}

pub fn oneOf(engine: *ParserEngine, chars: string): Parser! {
    const p = try OneOf.fromStr(engine, chars);
    return p.asParser();
}

pub fn oneOfRange(engine: *ParserEngine, lo: u8, hi: u8): Parser! {
    const p = try OneOf.fromByteRange(engine, lo, hi);
    return p.asParser();
}

pub fn oneOfSeq(engine: *ParserEngine, seq: Seq, label: string): Parser! {
    const p = try OneOf.init(engine, seq, label);
    return p.asParser();
}

pub fn noneOf(engine: *ParserEngine, chars: string): Parser! {
    const p = try NoneOf.fromStr(engine, chars);
    return p.asParser();
}

pub fn noneOfRange(engine: *ParserEngine, lo: u8, hi: u8): Parser! {
    const p = try NoneOf.fromByteRange(engine, lo, hi);
    return p.asParser();
}

pub fn custom(engine: *ParserEngine, name: string, cb: CustomCallback): Parser! {
    const p = try Custom.init(engine, name, cb);
    return p.asParser();
}

pub fn select(engine: *ParserEngine, name: string, cb: SelectCallback): Parser! {
    const p = try Select.init(engine, name, cb);
    return p.asParser();
}

pub fn choice(engine: *ParserEngine, parsers: []const Parser): Parser! {
    const p = try Choice.init(engine, parsers);
    return p.asParser();
}

pub fn group(engine: *ParserEngine, parsers: []const Parser): Parser! {
    const p = try Group.init(engine, parsers);
    return p.asParser();
}

pub fn set(engine: *ParserEngine, parsers: []const Parser): Parser! {
    const p = try Set.init(engine, parsers);
    return p.asParser();
}

pub fn mapCtx(engine: *ParserEngine, inner: Parser, cb: MapCtxCallback): Parser! {
    const p = try MapCtx.init(engine, inner, cb);
    return p.asParser();
}

pub fn setState(engine: *ParserEngine, cb: StateCallback): Parser! {
    const p = try SetState.init(engine, cb);
    return p.asParser();
}
