// Cytoscape Link Prediction & Node Similarity Metrics:
// Common Neighbors, Jaccard, Adamic-Adar, Resource Allocation, Preferential Attachment,
// Salton Cosine, Sorensen Index, Hub Promoted/Depressed Index, and Top-K Link Recommender
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";

pub enum LinkPredictionMetric {
    CommonNeighbors,
    Jaccard,
    AdamicAdar,
    ResourceAllocation,
    PreferentialAttachment,
    SaltonCosine,
    Sorensen,
    HubPromoted,
    HubDepressed,
}

pub struct LinkCandidate {
    pub uIdx: usize,
    pub vIdx: usize,
    pub score: f64,
}

fn collectNeighbors(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, u: usize): !Collection {
    let nbrs = Collection.empty();
    errdefer nbrs.deinit(allocator);
    if (u >= store.elements.items.len || store.elements.items[u].removed) return nbrs;
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
        const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
        if (v != NO_ELEM && scope.contains(v)) {
            * = try nbrs.addIndex(allocator, v);
        }
    }
    return nbrs;
}

/// Compute link prediction similarity score between two nodes `uIdx` and `vIdx`.
pub fn linkPredictionScore(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    uIdx: usize,
    vIdx: usize,
    metric: LinkPredictionMetric,
): !f64 {
    let nu = try collectNeighbors(allocator, store, scope, uIdx);
    defer nu.deinit(allocator);
    let nv = try collectNeighbors(allocator, store, scope, vIdx);
    defer nv.deinit(allocator);

    const du = @as(f64, @floatFromInt(nu.len()));
    const dv = @as(f64, @floatFromInt(nv.len()));

    if (metric == LinkPredictionMetric.PreferentialAttachment) {
        return du * dv;
    }

    let common = try nu.intersection(allocator, &nv);
    defer common.deinit(allocator);
    const cn = @as(f64, @floatFromInt(common.len()));

    switch (metric) {
        LinkPredictionMetric.CommonNeighbors => return cn,
        LinkPredictionMetric.Jaccard => {
            const uni = du + dv - cn;
            return if (uni > 0.0) cn / uni else 0.0;
        },
        LinkPredictionMetric.AdamicAdar => {
            let sum: f64 = 0.0;
            for (w of common.ids.items) {
                const dw = store.nodeDegree(w, false);
                if (dw > 1) {
                    sum += 1.0 / @log(@as(f64, @floatFromInt(dw)));
                }
            }
            return sum;
        },
        LinkPredictionMetric.ResourceAllocation => {
            let sum: f64 = 0.0;
            for (w of common.ids.items) {
                const dw = store.nodeDegree(w, false);
                if (dw > 0) {
                    sum += 1.0 / @as(f64, @floatFromInt(dw));
                }
            }
            return sum;
        },
        LinkPredictionMetric.SaltonCosine => {
            const denom = @sqrt(du * dv);
            return if (denom > 0.0) cn / denom else 0.0;
        },
        LinkPredictionMetric.Sorensen => {
            const denom = du + dv;
            return if (denom > 0.0) (2.0 * cn) / denom else 0.0;
        },
        LinkPredictionMetric.HubPromoted => {
            const denom = @min(du, dv);
            return if (denom > 0.0) cn / denom else 0.0;
        },
        LinkPredictionMetric.HubDepressed => {
            const denom = @max(du, dv);
            return if (denom > 0.0) cn / denom else 0.0;
        },
        LinkPredictionMetric.PreferentialAttachment => return du * dv,
    }
}

/// Rank top-K predicted missing edges across all non-adjacent node pairs in `scope`.
pub fn predictTopLinks(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    metric: LinkPredictionMetric,
    topK: usize,
): !std.ArrayListUnmanaged(LinkCandidate) {
    let candidates = std.ArrayListUnmanaged(LinkCandidate).empty;
    errdefer candidates.deinit(allocator);

    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.append(allocator, idx);
        }
    }

    let i: usize = 0;
    while (i < nodes.items.len) {
        const u = nodes.items[i];
        let nu = try collectNeighbors(allocator, store, scope, u);
        defer nu.deinit(allocator);

        let j = i + 1;
        while (j < nodes.items.len) {
            const v = nodes.items[j];
            if (!nu.contains(v)) {
                const score = try linkPredictionScore(allocator, store, scope, u, v, metric);
                if (score > 0.0) {
                    try candidates.append(allocator, LinkCandidate{ uIdx: u, vIdx: v, score: score });
                }
            }
            j += 1;
        }
        i += 1;
    }

    // Sort descending by score
    i = 1;
    while (i < candidates.items.len) {
        const cur = candidates.items[i];
        let j = i;
        while (j > 0 && candidates.items[j - 1].score < cur.score) {
            candidates.items[j] = candidates.items[j - 1];
            j -= 1;
        }
        candidates.items[j] = cur;
        i += 1;
    }

    if (candidates.items.len > topK) {
        candidates.shrinkRetainingCapacity(topK);
    }
    return candidates;
}
