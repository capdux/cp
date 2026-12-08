// packages/chumsky/src/combinator_iter.cp — IterParser protocol, streaming iteration combinators, and reducers
// Faithful port of chumsky@0.14.2 IterParser trait & iterator combinators from src/lib.rs & src/combinator.rs.

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { ParseValue, ParserExtra } from "./extra.cp";
import { Input, InputRef, Cursor, Checkpoint } from "./input.cp";
import { RepeatBounds, ContainerKind, ContainerAccumulator } from "./container.cp";
import {
    ParserEngine,
    Parser,
    ParseResult,
    MapCallback,
    FilterCallback,
    FoldCallback,
} from "./parser_core.cp";

/// Outcome of a single step of an `IterParser`.
pub enum IterStepKind {
    /// Produced one item and advanced the input cursor.
    Item,
    /// Reached end of iteration cleanly (no more matching items).
    Done,
    /// Encountered a fatal error (e.g. minimum bound not met).
    Error,
}

/// Single step result yielded by `IterParser.nextStep()`.
pub struct IterStep {
    kind: IterStepKind = .Done,
    value: ParseValue = .Unit,
    span: SimpleSpan = SimpleSpan{},

    static fn item(val: ParseValue, span: SimpleSpan): IterStep {
        return IterStep{
            kind: .Item,
            value: val,
            span: span,
        };
    }

    static fn done(): IterStep {
        return IterStep{
            kind: .Done,
            value: .Unit,
            span: SimpleSpan{},
        };
    }

    static fn failed(): IterStep {
        return IterStep{
            kind: .Error,
            value: .Unit,
            span: SimpleSpan{},
        };
    }

    fn isItem(): bool {
        return _.kind == .Item;
    }

    fn isDone(): bool {
        return _.kind == .Done;
    }

    fn isError(): bool {
        return _.kind == .Error;
    }
}

/// Configuration for `IterParser` bounds, separators, and post-processing hooks.
pub struct IterParserConfig {
    bounds: RepeatBounds = RepeatBounds{},
    separator: Parser? = null,
    terminator: Parser? = null,
    map_cb: MapCallback? = null,
    filter_cb: FilterCallback? = null,
    skip_first: usize = 0,
    take_limit: usize? = null,
    dedup_consecutive: bool = false,

    static fn defaultConfig(): IterParserConfig {
        return IterParserConfig{
            bounds: RepeatBounds.zeroOrMore(),
        };
    }

    fn withBounds(b: RepeatBounds): IterParserConfig {
        let copy = _.*;
        copy.bounds = b;
        return copy;
    }

    fn withAtLeast(n: usize): IterParserConfig {
        let copy = _.*;
        copy.bounds = copy.bounds.withAtLeast(n);
        return copy;
    }

    fn withAtMost(n: usize): IterParserConfig {
        let copy = _.*;
        copy.bounds = copy.bounds.withAtMost(n);
        return copy;
    }

    fn withExactly(n: usize): IterParserConfig {
        let copy = _.*;
        copy.bounds = copy.bounds.withExactly(n);
        return copy;
    }

    fn withSeparator(sep: Parser): IterParserConfig {
        let copy = _.*;
        copy.separator = sep;
        return copy;
    }

    fn withTerminator(term: Parser): IterParserConfig {
        let copy = _.*;
        copy.terminator = term;
        return copy;
    }

    fn withMap(cb: MapCallback): IterParserConfig {
        let copy = _.*;
        copy.map_cb = cb;
        return copy;
    }

    fn withFilter(cb: FilterCallback): IterParserConfig {
        let copy = _.*;
        copy.filter_cb = cb;
        return copy;
    }

    fn withSkip(n: usize): IterParserConfig {
        let copy = _.*;
        copy.skip_first = n;
        return copy;
    }

    fn withTake(n: usize): IterParserConfig {
        let copy = _.*;
        copy.take_limit = n;
        return copy;
    }

    fn withDedup(enable: bool): IterParserConfig {
        let copy = _.*;
        copy.dedup_consecutive = enable;
        return copy;
    }
}

/// Stateful pull-based iterator parser mirroring `chumsky::IterParser`.
/// Allows lazy item-by-item parsing, custom folding, counting, partitioning, and exact-length collection.
pub struct IterParser {
    engine: *ParserEngine!,
    item_parser: Parser,
    config: IterParserConfig = IterParserConfig{},

    static fn init(item_parser: Parser): IterParser {
        return IterParser{
            engine: item_parser.engine,
            item_parser: item_parser,
            config: IterParserConfig.defaultConfig(),
        };
    }

    static fn withConfig(item_parser: Parser, cfg: IterParserConfig): IterParser {
        return IterParser{
            engine: item_parser.engine,
            item_parser: item_parser,
            config: cfg,
        };
    }

    fn atLeast(n: usize): IterParser {
        let copy = _.*;
        copy.config = copy.config.withAtLeast(n);
        return copy;
    }

    fn atMost(n: usize): IterParser {
        let copy = _.*;
        copy.config = copy.config.withAtMost(n);
        return copy;
    }

    fn exactly(n: usize): IterParser {
        let copy = _.*;
        copy.config = copy.config.withExactly(n);
        return copy;
    }

    fn separatedBy(sep: Parser): IterParser {
        let copy = _.*;
        copy.config = copy.config.withSeparator(sep);
        return copy;
    }

    fn until(term: Parser): IterParser {
        let copy = _.*;
        copy.config = copy.config.withTerminator(term);
        return copy;
    }

    fn mapEach(cb: MapCallback): IterParser {
        let copy = _.*;
        copy.config = copy.config.withMap(cb);
        return copy;
    }

    fn filterEach(cb: FilterCallback): IterParser {
        let copy = _.*;
        copy.config = copy.config.withFilter(cb);
        return copy;
    }

    fn skipItems(n: usize): IterParser {
        let copy = _.*;
        copy.config = copy.config.withSkip(n);
        return copy;
    }

    fn takeItems(n: usize): IterParser {
        let copy = _.*;
        copy.config = copy.config.withTake(n);
        return copy;
    }

    fn dedup(): IterParser {
        let copy = _.*;
        copy.config = copy.config.withDedup(true);
        return copy;
    }

    /// Execute the iterator parser over `inp` and collect into `kind` (`ContainerKind`).
    fn collectFromInput(inp: *InputRef, kind: ContainerKind): ParseValue?! {
        const start_cp = try inp.save();
        let acc = ContainerAccumulator.init(kind);
        errdefer acc.deinit(inp.alloc);
        let raw_count: usize = 0;
        let emitted_count: usize = 0;
        let prev_val: ParseValue? = null;
        defer {
            if (*pv := prev_val) pv.deinit(inp.alloc);
        }

        if (_.config.bounds.allow_leading) {
            if (sep := _.config.separator) {
                const lcp = try inp.save();
                if (lv := try unsafe { _.engine.evalNode(sep.id, inp) }) {
                    let tl = lv;
                    tl.deinit(inp.alloc);
                } else {
                    try inp.rewind(lcp);
                }
            }
        }

        while (!_.config.bounds.hasReachedMax(raw_count)) {
            if (lim := _.config.take_limit) {
                if (emitted_count >= lim) break;
            }
            // Check terminator before next item
            if (term := _.config.terminator) {
                const tcp = try inp.save();
                if (tv := try unsafe { _.engine.evalNode(term.id, inp) }) {
                    let tt = tv;
                    tt.deinit(inp.alloc);
                    try inp.rewind(tcp);
                    break;
                }
                try inp.rewind(tcp);
            }
            // Parse separator if raw_count > 0
            if (raw_count > 0) {
                if (sep := _.config.separator) {
                    const scp = try inp.save();
                    if (sv := try unsafe { _.engine.evalNode(sep.id, inp) }) {
                        let ts = sv;
                        ts.deinit(inp.alloc);
                    } else {
                        try inp.rewind(scp);
                        break;
                    }
                }
            }

            const icp = try inp.save();
            const before = inp.offset();
            const item_opt = try unsafe { _.engine.evalNode(_.item_parser.id, inp) };
            if (raw_item := item_opt) {
                raw_count += 1;
                let item = raw_item;
                if (mcb := _.config.map_cb) {
                    item = try mcb(inp.alloc, item);
                }
                let keep = true;
                if (raw_count <= _.config.skip_first) {
                    keep = false;
                }
                if (keep) {
                    if (fcb := _.config.filter_cb) {
                        if (!fcb(item)) keep = false;
                    }
                }
                if (keep && _.config.dedup_consecutive) {
                    if (pv := prev_val) {
                        if (pv.eq(item)) keep = false;
                    }
                }
                if (keep) {
                    if (_.config.dedup_consecutive) {
                        if (*pv := prev_val) pv.deinit(inp.alloc);
                        prev_val = try item.clone(inp.alloc);
                    }
                    try acc.push(inp.alloc, item);
                    emitted_count += 1;
                } else {
                    item.deinit(inp.alloc);
                }
                if (inp.offset() == before && _.config.bounds.max == null && raw_count >= _.config.bounds.min) {
                    break;
                }
            } else {
                try inp.rewind(icp);
                break;
            }
        }

        if (raw_count > 0 && _.config.bounds.allow_trailing) {
            if (sep := _.config.separator) {
                const trcp = try inp.save();
                if (tv := try unsafe { _.engine.evalNode(sep.id, inp) }) {
                    let tt = tv;
                    tt.deinit(inp.alloc);
                } else {
                    try inp.rewind(trcp);
                }
            }
        }

        if (!_.config.bounds.satisfiesMin(raw_count)) {
            acc.deinit(inp.alloc);
            try inp.rewind(start_cp);
            return null;
        }
        return try acc.finish(inp.alloc);
    }

    /// Collect all items from a UTF-8 string source into `kind`.
    fn collectStr(alloc: std.mem.Allocator, source: string, kind: ContainerKind): ParseValue?! {
        let inp = InputRef.init(alloc, Input.fromStr(source), ParserExtra.defaultExtra());
        defer inp.deinit();
        return _.collectFromInput(*inp, kind);
    }

    /// Count how many items match in `source`.
    fn countStr(alloc: std.mem.Allocator, source: string): usize! {
        const res = try _.collectStr(alloc, source, .Count);
        if (v := res) {
            return usize(v.asUInt() ?? 0);
        }
        return 0;
    }

    /// Fold all matched items from `source` left-to-right starting from `initial`.
    fn foldStr(alloc: std.mem.Allocator, source: string, initial: ParseValue, cb: fn (std.mem.Allocator, ParseValue, ParseValue) ParseValue ! anyerror): ParseValue?! {
        const list_opt = try _.collectStr(alloc, source, .List);
        if (list_val := list_opt) {
            let tmp_list = list_val;
            defer tmp_list.deinit(alloc);
            let acc = initial;
            if (items := tmp_list.asList()) {
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    const cloned = try items[i].clone(alloc);
                    acc = try cb(alloc, acc, cloned);
                }
            }
            return acc;
        }
        let init_mut = initial;
        init_mut.deinit(alloc);
        return null;
    }

    /// Return the `n`-th matched item (0-indexed) from `source`, or `null`.
    fn nthStr(alloc: std.mem.Allocator, source: string, index: usize): ParseValue?! {
        const list_opt = try _.collectStr(alloc, source, .List);
        if (list_val := list_opt) {
            let tmp_list = list_val;
            defer tmp_list.deinit(alloc);
            if (items := tmp_list.asList()) {
                if (index < items.len) {
                    return try items[index].clone(alloc);
                }
            }
        }
        return null;
    }

    /// Return the first matched item satisfying `pred` in `source`, or `null`.
    fn findStr(alloc: std.mem.Allocator, source: string, pred: fn (ParseValue) bool): ParseValue?! {
        const list_opt = try _.collectStr(alloc, source, .List);
        if (list_val := list_opt) {
            let tmp_list = list_val;
            defer tmp_list.deinit(alloc);
            if (items := tmp_list.asList()) {
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (pred(items[i])) {
                        return try items[i].clone(alloc);
                    }
                }
            }
        }
        return null;
    }

    /// Return true if every matched item in `source` satisfies `pred`.
    fn allStr(alloc: std.mem.Allocator, source: string, pred: fn (ParseValue) bool): bool! {
        const list_opt = try _.collectStr(alloc, source, .List);
        if (list_val := list_opt) {
            let tmp_list = list_val;
            defer tmp_list.deinit(alloc);
            if (items := tmp_list.asList()) {
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (!pred(items[i])) return false;
                }
                return true;
            }
        }
        return false;
    }

    /// Return true if any matched item in `source` satisfies `pred`.
    fn anyStr(alloc: std.mem.Allocator, source: string, pred: fn (ParseValue) bool): bool! {
        const list_opt = try _.collectStr(alloc, source, .List);
        if (list_val := list_opt) {
            let tmp_list = list_val;
            defer tmp_list.deinit(alloc);
            if (items := tmp_list.asList()) {
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (pred(items[i])) return true;
                }
            }
        }
        return false;
    }

    /// Partition matched items from `source` into `(matching, non_matching)` lists.
    fn partitionStr(alloc: std.mem.Allocator, source: string, pred: fn (ParseValue) bool): PartitionResult! {
        let yes: std.ArrayListUnmanaged(ParseValue) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < yes.items.len) : (k += 1) yes.items[k].deinit(alloc);
            yes.deinit(alloc);
        }
        let no: std.ArrayListUnmanaged(ParseValue) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < no.items.len) : (k += 1) no.items[k].deinit(alloc);
            no.deinit(alloc);
        }
        const list_opt = try _.collectStr(alloc, source, .List);
        if (list_val := list_opt) {
            let tmp_list = list_val;
            defer tmp_list.deinit(alloc);
            if (items := tmp_list.asList()) {
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    const cloned = try items[i].clone(alloc);
                    if (pred(cloned)) {
                        try yes.append(alloc, cloned);
                    } else {
                        try no.append(alloc, cloned);
                    }
                }
            }
        }
        return PartitionResult{
            matched: yes,
            unmatched: no,
        };
    }

    /// Enumerate matched items as `(index, value)` pairs.
    fn enumerateStr(alloc: std.mem.Allocator, source: string): ParseValue?! {
        const list_opt = try _.collectStr(alloc, source, .List);
        if (list_val := list_opt) {
            let tmp_list = list_val;
            defer tmp_list.deinit(alloc);
            if (items := tmp_list.asList()) {
                let out: std.ArrayListUnmanaged(ParseValue) = .empty;
                errdefer {
                    let k: usize = 0;
                    while (k < out.items.len) : (k += 1) out.items[k].deinit(alloc);
                    out.deinit(alloc);
                }
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    const cloned = try items[i].clone(alloc);
                    const pair = try ParseValue.makePair(alloc, .UInt(u64(i)), cloned);
                    try out.append(alloc, pair);
                }
                return .List(try out.toOwnedSlice(alloc));
            }
        }
        return null;
    }

    /// Convert this `IterParser` back into a standard composable `Parser` node.
    fn intoParser(kind: ContainerKind): Parser! {
        if (sep := _.config.separator) {
            return _.item_parser.separatedBy(sep, _.config.bounds, kind);
        }
        return _.item_parser.repeated(_.config.bounds, kind);
    }
}

/// Result of `IterParser.partitionStr`.
pub struct PartitionResult {
    matched: std.ArrayListUnmanaged(ParseValue) = .empty,
    unmatched: std.ArrayListUnmanaged(ParseValue) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.matched.items.len) : (i += 1) {
            _.matched.items[i].deinit(alloc);
        }
        _.matched.deinit(alloc);
        let j: usize = 0;
        while (j < _.unmatched.items.len) : (j += 1) {
            _.unmatched.items[j].deinit(alloc);
        }
        _.unmatched.deinit(alloc);
    }

    fn matchedCount(): usize {
        return _.matched.items.len;
    }

    fn unmatchedCount(): usize {
        return _.unmatched.items.len;
    }
}

/// Convenience constructor for `IterParser`.
pub fn iterParser(item_parser: Parser): IterParser {
    return IterParser.init(item_parser);
}
