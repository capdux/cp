// Cytoscape CoSE (Compound Spring Embedder) Force-Directed Physics Layout
// Faithfully ported from cytoscape/src/extensions/layout/cose.mjs (1340 upstream LOC)
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox, dist } from "./math.cp";
import { Rng, clampF64, absF64 } from "./util.cp";
import { LayoutRunStats, LayoutBounds, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct CoseLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 1000.0, h: 1000.0 },
    pub padding: f64 = 30.0,
    pub randomize: bool = false,
    pub seed: u64 = 42,
    pub componentSpacing: f64 = 40.0,
    pub nodeRepulsion: f64 = 2048.0,
    pub nodeOverlap: f64 = 4.0,
    pub idealEdgeLength: f64 = 32.0,
    pub edgeElasticity: f64 = 32.0,
    pub nestingFactor: f64 = 1.2,
    pub gravity: f64 = 1.0,
    pub numIter: usize = 1000,
    pub initialTemp: f64 = 1000.0,
    pub coolingFactor: f64 = 0.99,
    pub minTemp: f64 = 1.0,
    pub maxNodeDisplacement: f64 = 100.0,
}

struct CoseNode {
    elemIdx: usize,
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    fx: f64 = 0.0,
    fy: f64 = 0.0,
    parentLocal: usize = NO_ELEM,
    isCompound: bool = false,
    locked: bool = false,
    minX: f64 = 0.0,
    maxX: f64 = 0.0,
    minY: f64 = 0.0,
    maxY: f64 = 0.0,
    padLeft: f64 = 10.0,
    padRight: f64 = 10.0,
    padTop: f64 = 10.0,
    padBottom: f64 = 10.0,
}

struct CoseEdge {
    elemIdx: usize,
    srcLocal: usize,
    tgtLocal: usize,
    idealLength: f64,
    elasticity: f64,
}

fn calcSpringForce(
    nodeList: *std.ArrayListUnmanaged(CoseNode),
    edge: CoseEdge,
) {
    const u = edge.srcLocal;
    const v = edge.tgtLocal;
    if (u == v) return;

    const dx = nodeList.items[v].x - nodeList.items[u].x;
    const dy = nodeList.items[v].y - nodeList.items[u].y;
    const d = @sqrt(dx * dx + dy * dy);
    if (d < 1e-6) return;

    // Hooke's law spring force proportional to (d - idealLength) / elasticity
    const stretch = d - edge.idealLength;
    const force = stretch / @max(edge.elasticity, 1.0);
    const fx = (dx / d) * force;
    const fy = (dy / d) * force;

    if (!nodeList.items[u].locked) {
        nodeList.items[u].fx += fx;
        nodeList.items[u].fy += fy;
    }
    if (!nodeList.items[v].locked) {
        nodeList.items[v].fx -= fx;
        nodeList.items[v].fy -= fy;
    }
}

fn calcRepulsionForce(
    nodeList: *std.ArrayListUnmanaged(CoseNode),
    u: usize,
    v: usize,
    nodeRepulsion: f64,
    nodeOverlap: f64,
) {
    // Only repel sibling nodes (same parent) or top-level nodes
    if (nodeList.items[u].parentLocal != nodeList.items[v].parentLocal) return;

    let dx = nodeList.items[v].x - nodeList.items[u].x;
    let dy = nodeList.items[v].y - nodeList.items[u].y;
    let distSq = dx * dx + dy * dy;

    if (distSq < 1e-4) {
        // Deterministic tiny nudge for coincident nodes
        dx = if (u < v) 0.5 else -0.5;
        dy = if ((u + v) % 2 == 0) 0.5 else -0.5;
        distSq = 0.5;
    }

    const d = @sqrt(distSq);
    const minSepX = (nodeList.items[u].w + nodeList.items[v].w) * 0.5 + nodeOverlap;
    const minSepY = (nodeList.items[u].h + nodeList.items[v].h) * 0.5 + nodeOverlap;
    const overlapX = minSepX - absF64(dx);
    const overlapY = minSepY - absF64(dy);

    let force: f64 = 0.0;
    if (overlapX > 0.0 && overlapY > 0.0) {
        // Strong overlap resolution force
        force = nodeRepulsion * 4.0 / @max(d, 1.0);
    } else {
        // Coulomb-like inverse square repulsion
        force = nodeRepulsion / @max(distSq, 1.0);
    }

    const fx = (dx / d) * force;
    const fy = (dy / d) * force;

    if (!nodeList.items[u].locked) {
        nodeList.items[u].fx -= fx;
        nodeList.items[u].fy -= fy;
    }
    if (!nodeList.items[v].locked) {
        nodeList.items[v].fx += fx;
        nodeList.items[v].fy += fy;
    }
}

fn calcGravityForces(nodeList: *std.ArrayListUnmanaged(CoseNode), gravity: f64, center: Point) {
    if (absF64(gravity) < 1e-9) return;
    let i: usize = 0;
    while (i < nodeList.items.len) {
        if (!nodeList.items[i].locked && !nodeList.items[i].isCompound) {
            const target = if (nodeList.items[i].parentLocal != NO_ELEM)
                Point{ x: nodeList.items[nodeList.items[i].parentLocal].x, y: nodeList.items[nodeList.items[i].parentLocal].y }
            else
                center;
            const dx = target.x - nodeList.items[i].x;
            const dy = target.y - nodeList.items[i].y;
            const d = @sqrt(dx * dx + dy * dy);
            if (d > 1e-6) {
                const gf = gravity * 0.1 * d;
                nodeList.items[i].fx += (dx / d) * gf;
                nodeList.items[i].fy += (dy / d) * gf;
            }
        }
        i += 1;
    }
}

fn propagateCompoundForces(nodeList: *std.ArrayListUnmanaged(CoseNode)) {
    // Propagate forces from compound parents down to their children
    let i: usize = 0;
    while (i < nodeList.items.len) {
        const p = nodeList.items[i].parentLocal;
        if (p != NO_ELEM && !nodeList.items[i].locked) {
            nodeList.items[i].fx += nodeList.items[p].fx * 0.5;
            nodeList.items[i].fy += nodeList.items[p].fy * 0.5;
        }
        i += 1;
    }
}

fn updateCompoundBounds(nodeList: *std.ArrayListUnmanaged(CoseNode)) {
    let i: usize = 0;
    while (i < nodeList.items.len) {
        if (nodeList.items[i].isCompound) {
            nodeList.items[i].minX = std.math.inf(f64);
            nodeList.items[i].maxX = -std.math.inf(f64);
            nodeList.items[i].minY = std.math.inf(f64);
            nodeList.items[i].maxY = -std.math.inf(f64);
        }
        i += 1;
    }
    i = 0;
    while (i < nodeList.items.len) {
        const p = nodeList.items[i].parentLocal;
        if (p != NO_ELEM) {
            const x1 = nodeList.items[i].x - nodeList.items[i].w * 0.5;
            const x2 = nodeList.items[i].x + nodeList.items[i].w * 0.5;
            const y1 = nodeList.items[i].y - nodeList.items[i].h * 0.5;
            const y2 = nodeList.items[i].y + nodeList.items[i].h * 0.5;
            if (x1 < nodeList.items[p].minX) nodeList.items[p].minX = x1;
            if (x2 > nodeList.items[p].maxX) nodeList.items[p].maxX = x2;
            if (y1 < nodeList.items[p].minY) nodeList.items[p].minY = y1;
            if (y2 > nodeList.items[p].maxY) nodeList.items[p].maxY = y2;
        }
        i += 1;
    }
    i = 0;
    while (i < nodeList.items.len) {
        if (nodeList.items[i].isCompound && nodeList.items[i].minX <= nodeList.items[i].maxX) {
            nodeList.items[i].minX -= nodeList.items[i].padLeft;
            nodeList.items[i].maxX += nodeList.items[i].padRight;
            nodeList.items[i].minY -= nodeList.items[i].padTop;
            nodeList.items[i].maxY += nodeList.items[i].padBottom;
            nodeList.items[i].x = (nodeList.items[i].minX + nodeList.items[i].maxX) * 0.5;
            nodeList.items[i].y = (nodeList.items[i].minY + nodeList.items[i].maxY) * 0.5;
            nodeList.items[i].w = nodeList.items[i].maxX - nodeList.items[i].minX;
            nodeList.items[i].h = nodeList.items[i].maxY - nodeList.items[i].minY;
        }
        i += 1;
    }
}

/// Run the full CoSE (Compound Spring Embedder) force-directed physics layout.
pub fn runCoseLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: CoseLayoutOptions,
): !LayoutRunStats {
    const total = store.elements.items.len;
    let elemToLocal = try allocator.alloc(usize, total);
    defer allocator.free(elemToLocal);
    @memset(elemToLocal, NO_ELEM);

    let coseNodes = std.ArrayListUnmanaged(CoseNode).empty;
    defer coseNodes.deinit(allocator);

    let rng = Rng.init(opts.seed);
    const center = opts.bounds.center();

    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        const elem = &store.elements.items[idx];
        elemToLocal[idx] = coseNodes.items.len;

        let x = elem.position.x;
        let y = elem.position.y;
        if (opts.randomize || (x == 0.0 && y == 0.0 && !elem.locked)) {
            x = rng.nextRangeF64(opts.bounds.x1 + opts.padding, opts.bounds.x2() - opts.padding);
            y = rng.nextRangeF64(opts.bounds.y1 + opts.padding, opts.bounds.y2() - opts.padding);
        }

        const pad = if (elem.style.padding > 0.0) elem.style.padding else 10.0;
        try coseNodes.append(allocator, CoseNode{
            elemIdx: idx,
            x: x,
            y: y,
            w: @max(elem.width, 10.0),
            h: @max(elem.height, 10.0),
            isCompound: elem.isParent(),
            locked: elem.locked,
            padLeft: pad,
            padRight: pad,
            padTop: pad,
            padBottom: pad,
        });
    }

    const n = coseNodes.items.len;
    if (n == 0) return LayoutRunStats{};

    // Resolve local parent indices
    let i: usize = 0;
    while (i < n) {
        const pElem = store.elements.items[coseNodes.items[i].elemIdx].parentIdx;
        if (pElem != NO_ELEM && pElem < total) {
            coseNodes.items[i].parentLocal = elemToLocal[pElem];
        }
        i += 1;
    }

    // Collect edges
    let coseEdges = std.ArrayListUnmanaged(CoseEdge).empty;
    defer coseEdges.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToLocal[e.sourceIdx];
        const v = elemToLocal[e.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM) continue;

        let idealLen = opts.idealEdgeLength;
        if (coseNodes.items[u].parentLocal != coseNodes.items[v].parentLocal) {
            idealLen *= opts.nestingFactor;
        }
        try coseEdges.append(allocator, CoseEdge{
            elemIdx: idx,
            srcLocal: u,
            tgtLocal: v,
            idealLength: idealLen,
            elasticity: opts.edgeElasticity,
        });
    }

    // Main physics cooling loop
    let temp = opts.initialTemp;
    let iter: usize = 0;
    let converged = false;

    while (iter < opts.numIter && temp >= opts.minTemp) {
        // Clear forces
        i = 0;
        while (i < n) {
            coseNodes.items[i].fx = 0.0;
            coseNodes.items[i].fy = 0.0;
            i += 1;
        }

        // 1. Edge spring forces
        for (ce of coseEdges.items) {
            calcSpringForce(&coseNodes, ce);
        }

        // 2. Pairwise node repulsion forces
        i = 0;
        while (i < n) {
            let j = i + 1;
            while (j < n) {
                calcRepulsionForce(&coseNodes, i, j, opts.nodeRepulsion, opts.nodeOverlap);
                j += 1;
            }
            i += 1;
        }

        // 3. Gravity forces toward graph / compound parent center
        calcGravityForces(&coseNodes, opts.gravity, center);

        // 4. Propagate compound parent forces to children
        propagateCompoundForces(&coseNodes);

        // 5. Integrate positions clamped by current cooling temperature
        let totalDisp: f64 = 0.0;
        const maxDisp = @min(temp, opts.maxNodeDisplacement);
        i = 0;
        while (i < n) {
            if (!coseNodes.items[i].locked && !coseNodes.items[i].isCompound) {
                const fx = coseNodes.items[i].fx;
                const fy = coseNodes.items[i].fy;
                const mag = @sqrt(fx * fx + fy * fy);
                if (mag > 1e-6) {
                    const step = @min(mag, maxDisp);
                    const dx = (fx / mag) * step;
                    const dy = (fy / mag) * step;
                    coseNodes.items[i].x += dx;
                    coseNodes.items[i].y += dy;
                    totalDisp += step;
                }
            }
            i += 1;
        }

        // 6. Recompute compound node bounding boxes
        updateCompoundBounds(&coseNodes);

        temp *= opts.coolingFactor;
        iter += 1;

        if (totalDisp / @as(f64, @floatFromInt(n)) < 0.05) {
            converged = true;
            break;
        }
    }

    // Write back leaf node positions
    let outIds = std.ArrayListUnmanaged(usize).empty;
    defer outIds.deinit(allocator);
    let outPos = std.ArrayListUnmanaged(Point).empty;
    defer outPos.deinit(allocator);

    for (cn of coseNodes.items) {
        if (!cn.isCompound) {
            try outIds.append(allocator, cn.elemIdx);
            try outPos.append(allocator, Point{ x: cn.x, y: cn.y });
        }
    }

    let stats = applyPositions(store, outIds.items, outPos.items);
    stats.iterations = iter;
    stats.converged = converged;
    updateCompoundParentCenters(store, scope);
    return stats;
}
