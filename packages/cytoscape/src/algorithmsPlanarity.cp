// Cytoscape Planarity Checks, Crossing Detection, and Geometric Embedding Quality Metrics
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox, checkSegmentsIntersect, dist, angleBetween, PI, distToSegment } from "./math.cp";
import { absF64 } from "./util.cp";

pub struct PlanarityCheckResult {
    pub satisfiesEulerBound: bool = true,
    pub satisfiesTriangleFreeBound: bool = true,
    pub hasK5Subgraph: bool = false,
    pub isLikelyPlanar: bool = true,
    pub nodeCount: usize = 0,
    pub simpleEdgeCount: usize = 0,
}

fn hasUndirectedEdge(store: *const GraphStore, scope: *const Collection, u: usize, v: usize): bool {
    if (u == v) return false;
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const e = &store.elements.items[eIdx];
        if (e.removed || !scope.contains(eIdx)) continue;
        if ((e.sourceIdx == u && e.targetIdx == v) || (e.sourceIdx == v && e.targetIdx == u)) return true;
    }
    return false;
}

/// Evaluate Euler planarity bounds and K5 subgraph detection on `scope`.
pub fn checkPlanarityBounds(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !PlanarityCheckResult {
    let res = PlanarityCheckResult{};
    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) {
            try nodes.append(allocator, idx);
        } else if (!store.elements.items[idx].isLoop()) {
            res.simpleEdgeCount += 1;
        }
    }
    const v = nodes.items.len;
    res.nodeCount = v;

    if (v >= 3) {
        res.satisfiesEulerBound = res.simpleEdgeCount <= 3 * v - 6;
    }

    // Check for any triangle; if triangle-free and v >= 3, planar graphs satisfy |E| <= 2|V| - 4
    let hasTriangle = false;
    let i: usize = 0;
    while (i < v && !hasTriangle) {
        let j = i + 1;
        while (j < v && !hasTriangle) {
            if (hasUndirectedEdge(store, scope, nodes.items[i], nodes.items[j])) {
                let k = j + 1;
                while (k < v) {
                    if (hasUndirectedEdge(store, scope, nodes.items[i], nodes.items[k]) &&
                        hasUndirectedEdge(store, scope, nodes.items[j], nodes.items[k])) {
                        hasTriangle = true;
                        break;
                    }
                    k += 1;
                }
            }
            j += 1;
        }
        i += 1;
    }
    if (!hasTriangle && v >= 3) {
        res.satisfiesTriangleFreeBound = res.simpleEdgeCount <= 2 * v - 4;
    }

    // Direct K5 clique check for small/medium graphs
    if (v >= 5 && v <= 40) {
        let a: usize = 0;
        while (a < v && !res.hasK5Subgraph) {
            if (store.nodeDegree(nodes.items[a], false) >= 4) {
                let b = a + 1;
                while (b < v && !res.hasK5Subgraph) {
                    if (hasUndirectedEdge(store, scope, nodes.items[a], nodes.items[b])) {
                        let c = b + 1;
                        while (c < v && !res.hasK5Subgraph) {
                            if (hasUndirectedEdge(store, scope, nodes.items[a], nodes.items[c]) &&
                                hasUndirectedEdge(store, scope, nodes.items[b], nodes.items[c])) {
                                let d = c + 1;
                                while (d < v && !res.hasK5Subgraph) {
                                    if (hasUndirectedEdge(store, scope, nodes.items[a], nodes.items[d]) &&
                                        hasUndirectedEdge(store, scope, nodes.items[b], nodes.items[d]) &&
                                        hasUndirectedEdge(store, scope, nodes.items[c], nodes.items[d])) {
                                        let e = d + 1;
                                        while (e < v) {
                                            if (hasUndirectedEdge(store, scope, nodes.items[a], nodes.items[e]) &&
                                                hasUndirectedEdge(store, scope, nodes.items[b], nodes.items[e]) &&
                                                hasUndirectedEdge(store, scope, nodes.items[c], nodes.items[e]) &&
                                                hasUndirectedEdge(store, scope, nodes.items[d], nodes.items[e])) {
                                                res.hasK5Subgraph = true;
                                                break;
                                            }
                                            e += 1;
                                        }
                                    }
                                    d += 1;
                                }
                            }
                            c += 1;
                        }
                    }
                    b += 1;
                }
            }
            a += 1;
        }
    }

    res.isLikelyPlanar = res.satisfiesEulerBound && res.satisfiesTriangleFreeBound && !res.hasK5Subgraph;
    return res;
}

/// Comprehensive 2D layout aesthetic quality metrics (crossings, edge length uniformity, overlaps, aspect ratio).
pub struct LayoutQualityReport {
    pub edgeCrossings: usize = 0,
    pub nodeOverlaps: usize = 0,
    pub nodeEdgeOverlaps: usize = 0,
    pub meanEdgeLength: f64 = 0.0,
    pub edgeLengthStdDev: f64 = 0.0,
    pub minNodeSeparation: f64 = 0.0,
    pub boundingBoxAspectRatio: f64 = 1.0,
    pub minCrossingAngleRad: f64 = PI * 0.5,
}

pub fn evaluateLayoutQuality(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !LayoutQualityReport {
    let report = LayoutQualityReport{};
    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);
    let edges = std.ArrayListUnmanaged(usize).empty;
    defer edges.deinit(allocator);

    let bb = BoundingBox.empty();
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isNode() && !elem.isParent()) {
            try nodes.append(allocator, idx);
            bb.includeBox(elem.nodeBoundingBox());
        } else if (elem.isEdge() && !elem.isLoop() && elem.sourceIdx != NO_ELEM && elem.targetIdx != NO_ELEM) {
            try edges.append(allocator, idx);
        }
    }

    if (!bb.isEmpty() && bb.h > 1e-6 && bb.w > 1e-6) {
        report.boundingBoxAspectRatio = @max(bb.w / bb.h, bb.h / bb.w);
    }

    // Node-node overlaps & minimum separation
    let minSep: f64 = std.math.inf(f64);
    let i: usize = 0;
    while (i < nodes.items.len) {
        const na = &store.elements.items[nodes.items[i]];
        const bba = na.nodeBoundingBox();
        let j = i + 1;
        while (j < nodes.items.len) {
            const nb = &store.elements.items[nodes.items[j]];
            if (bba.intersects(nb.nodeBoundingBox())) {
                report.nodeOverlaps += 1;
            }
            const d = na.position.distTo(nb.position);
            if (d < minSep) minSep = d;
            j += 1;
        }
        i += 1;
    }
    report.minNodeSeparation = if (std.math.isInf(minSep)) 0.0 else minSep;

    // Edge lengths
    let lengths = try allocator.alloc(f64, edges.items.len);
    defer allocator.free(lengths);
    let sumLen: f64 = 0.0;
    i = 0;
    while (i < edges.items.len) {
        const e = &store.elements.items[edges.items[i]];
        const sp = store.elements.items[e.sourceIdx].position;
        const tp = store.elements.items[e.targetIdx].position;
        const l = sp.distTo(tp);
        lengths[i] = l;
        sumLen += l;
        i += 1;
    }
    if (edges.items.len > 0) {
        report.meanEdgeLength = sumLen / @as(f64, @floatFromInt(edges.items.len));
        let varSum: f64 = 0.0;
        for (l of lengths) {
            const diff = l - report.meanEdgeLength;
            varSum += diff * diff;
        }
        report.edgeLengthStdDev = @sqrt(varSum / @as(f64, @floatFromInt(edges.items.len)));
    }

    // Edge-edge crossings & minimum crossing angle
    i = 0;
    while (i < edges.items.len) {
        const ea = &store.elements.items[edges.items[i]];
        const p1 = store.elements.items[ea.sourceIdx].position;
        const p2 = store.elements.items[ea.targetIdx].position;
        let j = i + 1;
        while (j < edges.items.len) {
            const eb = &store.elements.items[edges.items[j]];
            // Skip adjacent edges sharing an endpoint
            if (ea.sourceIdx != eb.sourceIdx && ea.sourceIdx != eb.targetIdx &&
                ea.targetIdx != eb.sourceIdx && ea.targetIdx != eb.targetIdx) {
                const p3 = store.elements.items[eb.sourceIdx].position;
                const p4 = store.elements.items[eb.targetIdx].position;
                if (checkSegmentsIntersect(p1, p2, p3, p4)) {
                    report.edgeCrossings += 1;
                    const a1 = angleBetween(p1.x, p1.y, p2.x, p2.y);
                    const a2 = angleBetween(p3.x, p3.y, p4.x, p4.y);
                    let diff = absF64(a1 - a2);
                    while (diff > PI) diff -= PI;
                    if (diff > PI * 0.5) diff = PI - diff;
                    if (diff < report.minCrossingAngleRad) report.minCrossingAngleRad = diff;
                }
            }
            j += 1;
        }
        i += 1;
    }

    // Node-edge overlaps (non-endpoint node center within half node width of edge segment)
    for (eIdx of edges.items) {
        const e = &store.elements.items[eIdx];
        const sp = store.elements.items[e.sourceIdx].position;
        const tp = store.elements.items[e.targetIdx].position;
        for (nIdx of nodes.items) {
            if (nIdx == e.sourceIdx || nIdx == e.targetIdx) continue;
            const node = &store.elements.items[nIdx];
            const r = @min(node.width, node.height) * 0.5;
            if (distToSegment(node.position, sp, tp) < r) {
                report.nodeEdgeOverlaps += 1;
            }
        }
    }

    return report;
}
