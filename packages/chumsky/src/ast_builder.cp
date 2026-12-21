// packages/chumsky/src/ast_builder.cp — Grammar static analyzer, cycle/left-recursion detector & Spanned AST arena
// Validates ParserEngine graphs (undefined recursive slots, direct left-recursion, reachability) and provides typed AST builders.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { SimpleSpan } from "./span.cp";
import { ParseValue } from "./extra.cp";
import { ParserEngine, ParserNode, ParserKind } from "./parser_core.cp";

/// Diagnostic issue detected during static grammar analysis of a `ParserEngine`.
pub enum GrammarIssueKind {
    UndefinedRecursiveSlot,
    InvalidChildNodeId,
    PotentialLeftRecursion,
    EmptyChoice,
    UnreachableNode,
}

/// Single static grammar validation finding.
pub struct GrammarIssue {
    kind: GrammarIssueKind,
    node_id: usize,
    message: string,

    static fn init(kind: GrammarIssueKind, node_id: usize, msg: string): GrammarIssue {
        return GrammarIssue{
            kind: kind,
            node_id: node_id,
            message: msg,
        };
    }
}

/// Aggregate statistics and validation report for a `ParserEngine` grammar graph.
pub struct GrammarReport {
    total_nodes: usize = 0,
    reachable_nodes: usize = 0,
    recursive_slots: usize = 0,
    memoised_nodes: usize = 0,
    pratt_nodes: usize = 0,
    recovery_nodes: usize = 0,
    issues: std.ArrayListUnmanaged(GrammarIssue) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.issues.deinit(alloc);
    }

    fn isValid(): bool {
        let i: usize = 0;
        while (i < _.issues.items.len) : (i += 1) {
            const k = _.issues.items[i].kind;
            if (k == .UndefinedRecursiveSlot || k == .InvalidChildNodeId || k == .EmptyChoice) {
                return false;
            }
        }
        return true;
    }

    fn issueCount(): usize {
        return _.issues.items.len;
    }
}

/// Static analyzer for `ParserEngine` combinator graphs.
pub struct GrammarAnalyzer {
    /// Analyze `engine` starting from `root_id`, checking slot definitions, child bounds,
    /// reachability, and direct left-recursion hazards.
    static fn analyze(alloc: std.mem.Allocator, engine: ParserEngine, root_id: usize): GrammarReport! {
        let rep = GrammarReport{
            total_nodes: engine.nodes.items.len,
            recursive_slots: engine.recursive_targets.items.len,
        };
        errdefer rep.deinit(alloc);

        // 1. Check all recursive slots are defined
        let s: usize = 0;
        while (s < engine.recursive_targets.items.len) : (s += 1) {
            if (engine.recursive_targets.items[s] == null) {
                try rep.issues.append(alloc, GrammarIssue.init(.UndefinedRecursiveSlot, s, "recursive slot was never bound with define()"));
            }
        }

        // 2. Count node categories & check empty choices
        let n: usize = 0;
        while (n < engine.nodes.items.len) : (n += 1) {
            const node = engine.nodes.items[n];
            if (node.kind == .Memoised) rep.memoised_nodes += 1;
            if (node.kind == .Pratt) rep.pratt_nodes += 1;
            if (node.kind == .RecoverWith) rep.recovery_nodes += 1;
            if (node.kind == .Choice && node.children_len == 0) {
                try rep.issues.append(alloc, GrammarIssue.init(.EmptyChoice, n, "choice() has zero branches"));
            }
        }

        // 3. BFS reachability from root_id
        if (root_id < engine.nodes.items.len) {
            let visited = try unsafe { alloc.alloc(bool, engine.nodes.items.len) };
            defer { unsafe { alloc.free(visited); } }
            let vi: usize = 0;
            while (vi < visited.len) : (vi += 1) visited[vi] = false;

            let queue = ManagedVec<usize>.init(alloc);
            try queue.push(root_id);
            visited[root_id] = true;

            let q_idx: usize = 0;
            while (q_idx < queue.items.len) : (q_idx += 1) {
                const cur = queue.items[q_idx];
                rep.reachable_nodes += 1;
                const node = engine.nodes.items[cur];
                try pushNeighbor(alloc, engine, node, *queue, visited);
            }

            // 4. Detect direct left-recursion on recursive slots
            let slot: usize = 0;
            while (slot < engine.recursive_targets.items.len) : (slot += 1) {
                if (target := engine.recursive_targets.items[slot]) {
                    if (hasDirectLeftRecursion(engine, target, slot, 0)) {
                        try rep.issues.append(alloc, GrammarIssue.init(.PotentialLeftRecursion, target, "direct left-recursion detected on recursive slot"));
                    }
                }
            }
        } else {
            try rep.issues.append(alloc, GrammarIssue.init(.InvalidChildNodeId, root_id, "root parser ID out of bounds"));
        }

        return rep;
    }
}

fn pushNeighbor(
    alloc: std.mem.Allocator,
    engine: ParserEngine,
    node: ParserNode,
    queue: *std.ArrayListUnmanaged(usize),
    visited: []bool,
)! {
    const total = engine.nodes.items.len;
    switch (node.kind) {
        .Map, .MapWith, .TryMap, .To, .Ignored, .Filter, .Validate, .Slice, .ToSlice, .Spanned,
        .OrNot, .Not, .Rewind, .Labelled, .Boxed, .Memoised, .MapCtx, .Repeated => {
            if (node.child_a < total && !visited[node.child_a]) {
                visited[node.child_a] = true;
                try queue.append(alloc, node.child_a);
            }
        },
        .Then, .ThenIgnore, .IgnoreThen, .PaddedBy, .SeparatedBy, .Or, .AndIs, .Foldl, .Foldr => {
            if (node.child_a < total && !visited[node.child_a]) {
                visited[node.child_a] = true;
                try queue.append(alloc, node.child_a);
            }
            if (node.child_b < total && !visited[node.child_b]) {
                visited[node.child_b] = true;
                try queue.append(alloc, node.child_b);
            }
        },
        .DelimitedBy, .RecoverWith => {
            if (node.child_a < total && !visited[node.child_a]) {
                visited[node.child_a] = true;
                try queue.append(alloc, node.child_a);
            }
            if (node.child_b < total && !visited[node.child_b]) {
                visited[node.child_b] = true;
                try queue.append(alloc, node.child_b);
            }
            if (node.child_c < total && !visited[node.child_c]) {
                visited[node.child_c] = true;
                try queue.append(alloc, node.child_c);
            }
        },
        .Choice, .Group => {
            let i: usize = 0;
            while (i < node.children_len) : (i += 1) {
                const cid = engine.child_ids.items[node.children_start + i];
                if (cid < total && !visited[cid]) {
                    visited[cid] = true;
                    try queue.append(alloc, cid);
                }
            }
        },
        .RecursiveRef => {
            if (node.recursive_slot < engine.recursive_targets.items.len) {
                if (target := engine.recursive_targets.items[node.recursive_slot]) {
                    if (target < total && !visited[target]) {
                        visited[target] = true;
                        try queue.append(alloc, target);
                    }
                }
            }
        },
        .Pratt => {
            if (node.child_a < total && !visited[node.child_a]) {
                visited[node.child_a] = true;
                try queue.append(alloc, node.child_a);
            }
            let i: usize = 0;
            while (i < node.pratt_ops_len) : (i += 1) {
                const op_id = engine.pratt_ops.items[node.pratt_ops_start + i].op_parser_id;
                if (op_id < total && !visited[op_id]) {
                    visited[op_id] = true;
                    try queue.append(alloc, op_id);
                }
            }
        },
        else => {},
    }
}

fn hasDirectLeftRecursion(engine: ParserEngine, node_id: usize, target_slot: usize, depth: usize): bool {
    if (depth > 32 || node_id >= engine.nodes.items.len) return false;
    const node = engine.nodes.items[node_id];
    return switch (node.kind) {
        .RecursiveRef => node.recursive_slot == target_slot,
        .Then, .ThenIgnore, .IgnoreThen, .Map, .MapWith, .TryMap, .To, .Ignored,
        .Filter, .Validate, .Slice, .ToSlice, .Spanned, .Labelled, .Boxed, .Memoised,
        .OrNot, .Repeated, .SeparatedBy, .Foldl => hasDirectLeftRecursion(engine, node.child_a, target_slot, depth + 1),
        .Or => hasDirectLeftRecursion(engine, node.child_a, target_slot, depth + 1) ||
            hasDirectLeftRecursion(engine, node.child_b, target_slot, depth + 1),
        .Choice => {
            let i: usize = 0;
            while (i < node.children_len) : (i += 1) {
                const cid = engine.child_ids.items[node.children_start + i];
                if (hasDirectLeftRecursion(engine, cid, target_slot, depth + 1)) return true;
            }
            return false;
        },
        else => false,
    };
}

// ============================================================================
// Typed Spanned AST Arena (compact index-based AST for parsers built with chumsky)
// ============================================================================

/// Kind of node in a generic `AstArena`.
pub enum AstKind {
    LiteralInt,
    LiteralFloat,
    LiteralStr,
    LiteralBool,
    Null,
    Ident,
    UnaryOp,
    BinaryOp,
    Call,
    List,
    Object,
    Field,
    Block,
    ErrorNode,
}

/// Compact index-based AST node carrying its `SimpleSpan` and child index range.
pub struct AstNode {
    kind: AstKind = .Null,
    span: SimpleSpan = SimpleSpan{},
    text: string = "",
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,
    children_start: usize = 0,
    children_len: usize = 0,
}

/// Contiguous arena storing AST nodes parsed by `chumsky` with O(1) bulk deallocation.
pub struct AstArena {
    nodes: std.ArrayListUnmanaged(AstNode) = .empty,
    child_indices: std.ArrayListUnmanaged(usize) = .empty,

    static fn init(): AstArena {
        return AstArena{};
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.nodes.deinit(alloc);
        _.child_indices.deinit(alloc);
    }

    fn addInt(*_, alloc: std.mem.Allocator, val: i64, span: SimpleSpan): usize! {
        const id = _.nodes.items.len;
        try _.nodes.append(alloc, AstNode{ kind: .LiteralInt, int_val: val, span: span });
        return id;
    }

    fn addFloat(*_, alloc: std.mem.Allocator, val: f64, span: SimpleSpan): usize! {
        const id = _.nodes.items.len;
        try _.nodes.append(alloc, AstNode{ kind: .LiteralFloat, float_val: val, span: span });
        return id;
    }

    fn addStr(*_, alloc: std.mem.Allocator, text: string, span: SimpleSpan): usize! {
        const id = _.nodes.items.len;
        try _.nodes.append(alloc, AstNode{ kind: .LiteralStr, text: text, span: span });
        return id;
    }

    fn addIdent(*_, alloc: std.mem.Allocator, name: string, span: SimpleSpan): usize! {
        const id = _.nodes.items.len;
        try _.nodes.append(alloc, AstNode{ kind: .Ident, text: name, span: span });
        return id;
    }

    fn addBinary(*_, alloc: std.mem.Allocator, op: string, lhs: usize, rhs: usize, span: SimpleSpan): usize! {
        const start = _.child_indices.items.len;
        try _.child_indices.append(alloc, lhs);
        try _.child_indices.append(alloc, rhs);
        const id = _.nodes.items.len;
        try _.nodes.append(alloc, AstNode{
            kind: .BinaryOp,
            text: op,
            span: span,
            children_start: start,
            children_len: 2,
        });
        return id;
    }

    fn addList(*_, alloc: std.mem.Allocator, children: []const usize, span: SimpleSpan): usize! {
        const start = _.child_indices.items.len;
        try _.child_indices.appendSlice(alloc, children);
        const id = _.nodes.items.len;
        try _.nodes.append(alloc, AstNode{
            kind: .List,
            span: span,
            children_start: start,
            children_len: children.len,
        });
        return id;
    }

    fn get(id: usize): AstNode? {
        if (id >= _.nodes.items.len) return null;
        return _.nodes.items[id];
    }

    fn childrenOf(id: usize): []const usize {
        if (id >= _.nodes.items.len) return [];
        const n = _.nodes.items[id];
        return _.child_indices.items[n.children_start .. n.children_start + n.children_len];
    }

    fn len(): usize {
        return _.nodes.items.len;
    }
}
