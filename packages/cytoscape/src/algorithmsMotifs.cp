// Cytoscape Network Motifs & Structural Statistics:
// Directed Reciprocity, Global Transitivity, Degree Assortativity (Newman),
// Rich-Club Coefficient, and Directed Triad Census (all 16 MAN triad classes)
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { absF64 } from "./util.cp";

fn hasDirectedEdge(store: *const GraphStore, scope: *const Collection, u: usize, v: usize): bool {
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx)) continue;
        if (edge.sourceIdx == u && edge.targetIdx == v) return true;
    }
    return false;
}

/// Directed edge reciprocity: fraction of directed edges (u -> v) whose reverse (v -> u) also exists.
pub fn directedReciprocity(store: *const GraphStore, scope: *const Collection): f64 {
    let total: usize = 0;
    let mutual: usize = 0;
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        total += 1;
        if (hasDirectedEdge(store, scope, e.targetIdx, e.sourceIdx)) mutual += 1;
    }
    if (total == 0) return 0.0;
    return @as(f64, @floatFromInt(mutual)) / @as(f64, @floatFromInt(total));
}

/// Newman's degree assortativity coefficient r in [-1, 1] (Pearson correlation of endpoint degrees).
pub fn degreeAssortativity(store: *const GraphStore, scope: *const Collection): f64 {
    let sumProd: f64 = 0.0;
    let sumHalf: f64 = 0.0;
    let sumHalfSq: f64 = 0.0;
    let m: f64 = 0.0;

    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const j = @as(f64, @floatFromInt(store.nodeDegree(e.sourceIdx, false)));
        const k = @as(f64, @floatFromInt(store.nodeDegree(e.targetIdx, false)));
        sumProd += j * k;
        sumHalf += 0.5 * (j + k);
        sumHalfSq += 0.5 * (j * j + k * k);
        m += 1.0;
    }
    if (m <= 0.0) return 0.0;
    const invM = 1.0 / m;
    const meanHalf = invM * sumHalf;
    const num = invM * sumProd - meanHalf * meanHalf;
    const den = invM * sumHalfSq - meanHalf * meanHalf;
    if (absF64(den) < 1e-12) return 0.0;
    return num / den;
}

/// Rich-club coefficient phi(k): density among nodes with degree > k.
pub fn richClubCoefficient(store: *const GraphStore, scope: *const Collection, minDegreeExclusive: usize): f64 {
    let richNodes: usize = 0;
    let richEdges: usize = 0;

    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isNode()) {
            if (store.nodeDegree(idx, false) > minDegreeExclusive) richNodes += 1;
        } else if (!elem.isLoop() && elem.sourceIdx != NO_ELEM && elem.targetIdx != NO_ELEM) {
            if (store.nodeDegree(elem.sourceIdx, false) > minDegreeExclusive &&
                store.nodeDegree(elem.targetIdx, false) > minDegreeExclusive) {
                richEdges += 1;
            }
        }
    }
    if (richNodes < 2) return 0.0;
    return (2.0 * @as(f64, @floatFromInt(richEdges))) / @as(f64, @floatFromInt(richNodes * (richNodes - 1)));
}

/// Directed Triad Census counts for the 16 Davis-Leinhardt MAN isomorphism classes.
pub struct TriadCensus {
    pub c003: usize = 0,  // empty triad
    pub c012: usize = 0,  // single directed edge
    pub c102: usize = 0,  // single mutual edge
    pub c021D: usize = 0, // out-star (A->B, A->C)
    pub c021U: usize = 0, // in-star (B->A, C->A)
    pub c021C: usize = 0, // directed path (A->B->C)
    pub c111D: usize = 0,
    pub c111U: usize = 0,
    pub c030T: usize = 0, // feed-forward loop (transitive triad)
    pub c030C: usize = 0, // 3-cycle (A->B->C->A)
    pub c201: usize = 0,
    pub c120D: usize = 0,
    pub c120U: usize = 0,
    pub c120C: usize = 0,
    pub c210: usize = 0,
    pub c300: usize = 0,  // complete mutual clique

    pub fn totalTriads(): usize {
        return _.c003 + _.c012 + _.c102 + _.c021D + _.c021U + _.c021C +
            _.c111D + _.c111U + _.c030T + _.c030C + _.c201 +
            _.c120D + _.c120U + _.c120C + _.c210 + _.c300;
    }
}

/// Compute exact 16-class directed triad census over `scope`.
pub fn directedTriadCensus(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !TriadCensus {
    let census = TriadCensus{};
    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.append(allocator, idx);
        }
    }
    const n = nodes.items.len;
    if (n < 3) return census;

    let i: usize = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            let k = j + 1;
            while (k < n) {
                const a = nodes.items[i];
                const b = nodes.items[j];
                const c = nodes.items[k];

                const ab = hasDirectedEdge(store, scope, a, b);
                const ba = hasDirectedEdge(store, scope, b, a);
                const bc = hasDirectedEdge(store, scope, b, c);
                const cb = hasDirectedEdge(store, scope, c, b);
                const ac = hasDirectedEdge(store, scope, a, c);
                const ca = hasDirectedEdge(store, scope, c, a);

                const m1: usize = if (ab && ba) 1 else 0;
                const m2: usize = if (bc && cb) 1 else 0;
                const m3: usize = if (ac && ca) 1 else 0;
                const mutual = m1 + m2 + m3;

                const a1: usize = if (ab != ba) 1 else 0;
                const a2: usize = if (bc != cb) 1 else 0;
                const a3: usize = if (ac != ca) 1 else 0;
                const asym = a1 + a2 + a3;

                const outA: usize = (if (ab) @as(usize, 1) else 0) + (if (ac) @as(usize, 1) else 0);
                const outB: usize = (if (ba) @as(usize, 1) else 0) + (if (bc) @as(usize, 1) else 0);
                const outC: usize = (if (ca) @as(usize, 1) else 0) + (if (cb) @as(usize, 1) else 0);

                const inA: usize = (if (ba) @as(usize, 1) else 0) + (if (ca) @as(usize, 1) else 0);
                const inB: usize = (if (ab) @as(usize, 1) else 0) + (if (cb) @as(usize, 1) else 0);
                const inC: usize = (if (ac) @as(usize, 1) else 0) + (if (bc) @as(usize, 1) else 0);

                if (mutual == 0 && asym == 0) {
                    census.c003 += 1;
                } else if (mutual == 0 && asym == 1) {
                    census.c012 += 1;
                } else if (mutual == 1 && asym == 0) {
                    census.c102 += 1;
                } else if (mutual == 0 && asym == 2) {
                    if (outA == 2 || outB == 2 || outC == 2) census.c021D += 1
                    else if (inA == 2 || inB == 2 || inC == 2) census.c021U += 1
                    else census.c021C += 1;
                } else if (mutual == 1 && asym == 1) {
                    if (inA == 2 || inB == 2 || inC == 2) census.c111D += 1
                    else census.c111U += 1;
                } else if (mutual == 0 && asym == 3) {
                    if (outA == 1 && outB == 1 && outC == 1) census.c030C += 1
                    else census.c030T += 1;
                } else if (mutual == 2 && asym == 0) {
                    census.c201 += 1;
                } else if (mutual == 1 && asym == 2) {
                    if (outA == 2 && inA == 0 || outB == 2 && inB == 0 || outC == 2 && inC == 0) census.c120D += 1
                    else if (inA == 2 && outA == 0 || inB == 2 && outB == 0 || inC == 2 && outC == 0) census.c120U += 1
                    else census.c120C += 1;
                } else if (mutual == 2 && asym == 1) {
                    census.c210 += 1;
                } else {
                    census.c300 += 1;
                }
                k += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return census;
}
