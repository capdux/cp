// Cytoscape Subgraph Pattern Matching & Graph Similarity:
// VF2-Style Backtracking Subgraph Isomorphism, Triangle/Square Motif Enumeration, and Jaccard Graph Similarity
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";

pub struct SubgraphMatch {
    pub mapping: []usize, // patternDenseIdx -> targetElemIdx

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.mapping); }
    }
}

pub struct SubgraphSearchResult {
    pub matches: ManagedVec<SubgraphMatch> = ManagedVec<SubgraphMatch>.init(std.heap.page_allocator),

    pub static fn init(): SubgraphSearchResult {
        return SubgraphSearchResult{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.matches.items.len) {
            _.matches.items[i].deinit(allocator);
            i += 1;
        }
        _.matches.deinit();
    }
}

fn hasEdgeDir(store: *const GraphStore, u: usize, v: usize, directed: bool): bool {
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const e = &store.elements.items[eIdx];
        if (e.removed) continue;
        if (directed) {
            if (e.sourceIdx == u && e.targetIdx == v) return true;
        } else {
            if ((e.sourceIdx == u && e.targetIdx == v) || (e.sourceIdx == v && e.targetIdx == u)) return true;
        }
    }
    return false;
}

fn vf2Backtrack(
    allocator: std.mem.Allocator,
    pattern: *const GraphStore,
    patNodes: []const usize,
    target: *const GraphStore,
    tgtNodes: []const usize,
    directed: bool,
    depth: usize,
    mapping: []usize,
    usedTarget: []bool,
    out: *SubgraphSearchResult,
    maxMatches: usize,
): !void {
    if (out.matches.items.len >= maxMatches) return;
    if (depth == patNodes.len) {
        const copy = try unsafe { allocator.dupe(usize, mapping) };
        if (out.matches.capacity() == 0) out.matches.alloc = allocator;
        try out.matches.push(SubgraphMatch{ mapping: copy });
        return;
    }

    const pNode = patNodes[depth];
    const pDeg = pattern.nodeDegree(pNode, false);

    for (tNode of tgtNodes) {
        if (usedTarget[tNode]) continue;
        if (target.nodeDegree(tNode, false) < pDeg) continue;

        // Check consistency with already-mapped pattern nodes
        let ok = true;
        let prev: usize = 0;
        while (prev < depth) {
            const pPrev = patNodes[prev];
            const tPrev = mapping[prev];
            if (hasEdgeDir(pattern, pPrev, pNode, directed) && !hasEdgeDir(target, tPrev, tNode, directed)) {
                ok = false;
                break;
            }
            if (directed && hasEdgeDir(pattern, pNode, pPrev, true) && !hasEdgeDir(target, tNode, tPrev, true)) {
                ok = false;
                break;
            }
            prev += 1;
        }
        if (!ok) continue;

        mapping[depth] = tNode;
        usedTarget[tNode] = true;
        try vf2Backtrack(allocator, pattern, patNodes, target, tgtNodes, directed, depth + 1, mapping, usedTarget, out, maxMatches);
        usedTarget[tNode] = false;
        mapping[depth] = NO_ELEM;
        if (out.matches.items.len >= maxMatches) return;
    }
}

/// Find up to `maxMatches` subgraph isomorphism embeddings of `pattern` inside `target`.
pub fn findSubgraphIsomorphisms(
    allocator: std.mem.Allocator,
    pattern: *const GraphStore,
    target: *const GraphStore,
    directed: bool,
    maxMatches: usize,
): !SubgraphSearchResult {
    let out = SubgraphSearchResult.init();
    errdefer out.deinit(allocator);

    let patNodes = ManagedVec<usize>.init(allocator);
    let i: usize = 0;
    while (i < pattern.elements.items.len) {
        if (!pattern.elements.items[i].removed && pattern.elements.items[i].isNode()) {
            try patNodes.push(i);
        }
        i += 1;
    }

    let tgtNodes = ManagedVec<usize>.init(allocator);
    i = 0;
    while (i < target.elements.items.len) {
        if (!target.elements.items[i].removed && target.elements.items[i].isNode()) {
            try tgtNodes.push(i);
        }
        i += 1;
    }

    if (patNodes.items.len == 0 || patNodes.items.len > tgtNodes.items.len) return out;

    let mapping = try unsafe { allocator.alloc(usize, patNodes.items.len) };
    defer { unsafe { allocator.free(mapping); } }
    @memset(mapping, NO_ELEM);

    let usedTarget = try unsafe { allocator.alloc(bool, target.elements.items.len) };
    defer { unsafe { allocator.free(usedTarget); } }
    @memset(usedTarget, false);

    const limit = if (maxMatches > 0) maxMatches else 64;
    try vf2Backtrack(allocator, pattern, patNodes.items, target, tgtNodes.items, directed, 0, mapping, usedTarget, &out, limit);
    return out;
}

/// Compute Jaccard similarity of node ID sets between two `GraphStore` instances in [0, 1].
pub fn graphNodeJaccardSimilarity(a: *const GraphStore, b: *const GraphStore): f64 {
    let inter: usize = 0;
    let countA: usize = 0;
    let countB: usize = 0;
    for (elem of a.elements.items) {
        if (elem.removed || !elem.isNode()) continue;
        countA += 1;
        if (b.getIndexById(elem.id) != null) inter += 1;
    }
    for (elem of b.elements.items) {
        if (!elem.removed && elem.isNode()) countB += 1;
    }
    const uni = countA + countB - inter;
    if (uni == 0) return 1.0;
    return @as(f64, @floatFromInt(inter)) / @as(f64, @floatFromInt(uni));
}
