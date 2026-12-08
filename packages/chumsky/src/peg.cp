// packages/chumsky/src/peg.cp — Grammar NULLABLE / FIRST-set analysis & Packrat left-recursion tables
// Computes nullable flags, byte FIRST sets, and dispatch tables over ParserEngine combinator graphs.

const std = @import("std");
import { ByteSet } from "./combinator_match.cp";
import { ParserEngine, ParserNode, ParserKind } from "./parser_core.cp";

/// Per-node static prediction info: whether the node can match empty input (`nullable`)
/// and the set of ASCII leading bytes that can start a match (`first_bytes`).
pub struct NodePrediction {
    nullable: bool = false,
    first_bytes: ByteSet = ByteSet{},
    can_match_eoi: bool = false,
    is_deterministic: bool = true,
}

/// Grammar-wide LL(1) / PEG prediction table computed via fixed-point iteration over a `ParserEngine`.
pub struct PredictionTable {
    entries: std.ArrayListUnmanaged(NodePrediction) = .empty,
    iterations: usize = 0,

    static fn init(): PredictionTable {
        return PredictionTable{};
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    /// Compute `nullable` and `FIRST` byte sets for every node in `engine` via fixed-point iteration.
    static fn compute(alloc: std.mem.Allocator, engine: ParserEngine): PredictionTable! {
        let table = PredictionTable{};
        errdefer table.deinit(alloc);

        const n = engine.nodes.items.len;
        try table.entries.ensureTotalCapacity(alloc, n);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            try table.entries.append(alloc, initNodePrediction(engine.nodes.items[i]));
        }

        // Fixed-point propagation up to 64 iterations
        let iter: usize = 0;
        while (iter < 64) : (iter += 1) {
            let changed = false;
            let idx: usize = 0;
            while (idx < n) : (idx += 1) {
                const node = engine.nodes.items[idx];
                const next_p = stepNodePrediction(engine, node, table.entries.items);
                const cur = table.entries.items[idx];
                if (next_p.nullable != cur.nullable || !next_p.first_bytes.eq(cur.first_bytes) || next_p.can_match_eoi != cur.can_match_eoi) {
                    table.entries.items[idx] = next_p;
                    changed = true;
                }
            }
            table.iterations = iter + 1;
            if (!changed) break;
        }

        // Check choice determinism (disjoint FIRST sets)
        let ci: usize = 0;
        while (ci < n) : (ci += 1) {
            const node = engine.nodes.items[ci];
            if (node.kind == .Choice && node.children_len > 1) {
                let seen = ByteSet.empty();
                let det = true;
                let k: usize = 0;
                while (k < node.children_len) : (k += 1) {
                    const cid = engine.child_ids.items[node.children_start + k];
                    if (cid < n) {
                        const cf = table.entries.items[cid].first_bytes;
                        if (!seen.intersectWith(cf).isEmpty()) {
                            det = false;
                            break;
                        }
                        seen.unionInPlace(cf);
                    }
                }
                table.entries.items[ci].is_deterministic = det;
            }
        }

        return table;
    }

    fn get(node_id: usize): NodePrediction? {
        if (node_id >= _.entries.items.len) return null;
        return _.entries.items[node_id];
    }

    fn isNullable(node_id: usize): bool {
        if (p := _.get(node_id)) return p.nullable;
        return false;
    }

    fn firstBytes(node_id: usize): ByteSet {
        if (p := _.get(node_id)) return p.first_bytes;
        return ByteSet.empty();
    }

    /// Fast-path check: can `node_id` possibly succeed if the next input byte is `b`?
    fn canStartWith(node_id: usize, b: u8): bool {
        if (p := _.get(node_id)) {
            return p.nullable || p.first_bytes.contains(b);
        }
        return true;
    }

    fn len(): usize {
        return _.entries.items.len;
    }
}

fn initNodePrediction(node: ParserNode): NodePrediction {
    return switch (node.kind) {
        .Empty, .SetState => NodePrediction{ nullable: true, first_bytes: ByteSet.empty(), can_match_eoi: true },
        .End => NodePrediction{ nullable: true, first_bytes: ByteSet.empty(), can_match_eoi: true },
        .Any => NodePrediction{ nullable: false, first_bytes: ByteSet.full() },
        .JustByte => {
            let s = ByteSet.empty();
            s.insert(node.byte_val);
            return NodePrediction{ nullable: false, first_bytes: s };
        },
        .JustBytes => {
            if (node.text.len == 0) {
                return NodePrediction{ nullable: true, first_bytes: ByteSet.empty(), can_match_eoi: true };
            }
            let s = ByteSet.empty();
            s.insert(node.text[0]);
            return NodePrediction{ nullable: false, first_bytes: s };
        },
        .OneOf => {
            let s = ByteSet.empty();
            let b: u16 = 0;
            while (b < 256) : (b += 1) {
                if (node.seq.containsByte(b as u8)) s.insert(b as u8);
            }
            return NodePrediction{ nullable: false, first_bytes: s };
        },
        .NoneOf => {
            let s = ByteSet.empty();
            let b: u16 = 0;
            while (b < 256) : (b += 1) {
                if (!node.seq.containsByte(b as u8)) s.insert(b as u8);
            }
            return NodePrediction{ nullable: false, first_bytes: s };
        },
        .Whitespace => NodePrediction{ nullable: true, first_bytes: ByteSet.asciiWhitespace(), can_match_eoi: true },
        .InlineWhitespace => NodePrediction{ nullable: true, first_bytes: ByteSet.inlineWhitespace(), can_match_eoi: true },
        .Newline => NodePrediction{ nullable: false, first_bytes: ByteSet.fromBytes("\r\n") },
        .AsciiIdent => NodePrediction{ nullable: false, first_bytes: ByteSet.asciiIdentStart() },
        .UnicodeIdent => NodePrediction{ nullable: false, first_bytes: ByteSet.asciiIdentStart().unionWith(ByteSet.fromRange(0x80, 0xF4)) },
        .Keyword => {
            if (node.text.len == 0) return NodePrediction{ nullable: true };
            let s = ByteSet.empty();
            s.insert(node.text[0]);
            return NodePrediction{ nullable: false, first_bytes: s };
        },
        .Digits => NodePrediction{
            nullable: node.bounds.min == 0,
            first_bytes: if (node.radix <= 10) ByteSet.asciiDigits() else ByteSet.asciiAlnum(),
            can_match_eoi: node.bounds.min == 0,
        },
        .IntLiteral => NodePrediction{ nullable: false, first_bytes: ByteSet.asciiDigits() },
        .SemanticIndent => NodePrediction{
            nullable: node.min_indent == 0,
            first_bytes: ByteSet.inlineWhitespace(),
            can_match_eoi: node.min_indent == 0,
        },
        .BinaryNumber => NodePrediction{ nullable: false, first_bytes: ByteSet.full() },
        .RegexMatch, .Custom, .Select, .JustTokenTag => NodePrediction{ nullable: true, first_bytes: ByteSet.full(), can_match_eoi: true },
        else => NodePrediction{},
    };
}

fn stepNodePrediction(engine: ParserEngine, node: ParserNode, cur: []const NodePrediction): NodePrediction {
    const n = cur.len;
    return switch (node.kind) {
        .Map, .MapWith, .TryMap, .To, .Ignored, .Filter, .Validate, .Slice, .ToSlice,
        .Spanned, .Labelled, .Boxed, .Memoised, .MapCtx, .Rewind, .Pratt => {
            if (node.child_a < n) return cur[node.child_a];
            return NodePrediction{};
        },
        .OrNot => {
            let p = if (node.child_a < n) cur[node.child_a] else NodePrediction{};
            p.nullable = true;
            p.can_match_eoi = true;
            return p;
        },
        .Not => NodePrediction{ nullable: true, first_bytes: ByteSet.full(), can_match_eoi: true },
        .Repeated, .SeparatedBy => {
            let p = if (node.child_a < n) cur[node.child_a] else NodePrediction{};
            if (node.bounds.min == 0) {
                p.nullable = true;
                p.can_match_eoi = true;
            }
            return p;
        },
        .Then, .ThenIgnore, .IgnoreThen, .Foldl => {
            const a = if (node.child_a < n) cur[node.child_a] else NodePrediction{};
            const b = if (node.child_b < n) cur[node.child_b] else NodePrediction{};
            return NodePrediction{
                nullable: a.nullable && b.nullable,
                first_bytes: if (a.nullable) a.first_bytes.unionWith(b.first_bytes) else a.first_bytes,
                can_match_eoi: a.can_match_eoi && b.can_match_eoi,
            };
        },
        .DelimitedBy => {
            const open_p = if (node.child_b < n) cur[node.child_b] else NodePrediction{};
            const inner_p = if (node.child_a < n) cur[node.child_a] else NodePrediction{};
            const close_p = if (node.child_c < n) cur[node.child_c] else NodePrediction{};
            let fb = open_p.first_bytes;
            if (open_p.nullable) fb.unionInPlace(inner_p.first_bytes);
            if (open_p.nullable && inner_p.nullable) fb.unionInPlace(close_p.first_bytes);
            return NodePrediction{
                nullable: open_p.nullable && inner_p.nullable && close_p.nullable,
                first_bytes: fb,
                can_match_eoi: open_p.can_match_eoi && inner_p.can_match_eoi && close_p.can_match_eoi,
            };
        },
        .PaddedBy => {
            const pad_p = if (node.child_b < n) cur[node.child_b] else NodePrediction{};
            const inner_p = if (node.child_a < n) cur[node.child_a] else NodePrediction{};
            return NodePrediction{
                nullable: pad_p.nullable && inner_p.nullable,
                first_bytes: if (pad_p.nullable) pad_p.first_bytes.unionWith(inner_p.first_bytes) else pad_p.first_bytes,
                can_match_eoi: pad_p.can_match_eoi && inner_p.can_match_eoi,
            };
        },
        .Or => {
            const a = if (node.child_a < n) cur[node.child_a] else NodePrediction{};
            const b = if (node.child_b < n) cur[node.child_b] else NodePrediction{};
            return NodePrediction{
                nullable: a.nullable || b.nullable,
                first_bytes: a.first_bytes.unionWith(b.first_bytes),
                can_match_eoi: a.can_match_eoi || b.can_match_eoi,
            };
        },
        .AndIs => {
            const a = if (node.child_a < n) cur[node.child_a] else NodePrediction{};
            const b = if (node.child_b < n) cur[node.child_b] else NodePrediction{};
            return NodePrediction{
                nullable: a.nullable && b.nullable,
                first_bytes: a.first_bytes.intersectWith(b.first_bytes),
                can_match_eoi: a.can_match_eoi && b.can_match_eoi,
            };
        },
        .Choice => {
            let res = NodePrediction{};
            let k: usize = 0;
            while (k < node.children_len) : (k += 1) {
                const cid = engine.child_ids.items[node.children_start + k];
                if (cid < n) {
                    const cp = cur[cid];
                    res.nullable = res.nullable || cp.nullable;
                    res.can_match_eoi = res.can_match_eoi || cp.can_match_eoi;
                    res.first_bytes.unionInPlace(cp.first_bytes);
                }
            }
            return res;
        },
        .Group => {
            let res = NodePrediction{ nullable: true, first_bytes: ByteSet.empty(), can_match_eoi: true };
            let k: usize = 0;
            while (k < node.children_len) : (k += 1) {
                const cid = engine.child_ids.items[node.children_start + k];
                if (cid < n) {
                    const cp = cur[cid];
                    if (res.nullable) {
                        res.first_bytes.unionInPlace(cp.first_bytes);
                    }
                    res.nullable = res.nullable && cp.nullable;
                    res.can_match_eoi = res.can_match_eoi && cp.can_match_eoi;
                }
            }
            return res;
        },
        .RecursiveRef => {
            if (node.recursive_slot < engine.recursive_targets.items.len) {
                if (target := engine.recursive_targets.items[node.recursive_slot]) {
                    if (target < n) return cur[target];
                }
            }
            return NodePrediction{};
        },
        .RecoverWith => {
            if (node.child_a < n) return cur[node.child_a];
            return NodePrediction{};
        },
        else => initNodePrediction(node),
    };
}
