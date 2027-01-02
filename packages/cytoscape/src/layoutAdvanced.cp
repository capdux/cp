// Cytoscape Advanced Layout Algorithms & Utilities:
// Barnes-Hut QuadTree (O(N log N) force approximation), Fruchterman-Reingold Layout,
// Disconnected Component Bin Packing, and Post-Layout Overlap Removal
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { components as findComponents } from "./collectionTraversing.cp";
import { Point, BoundingBox } from "./math.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";
import { Rng, absF64 } from "./util.cp";

// ---------------------------------------------------------------------------
// 1. Barnes-Hut 2D QuadTree for O(N log N) N-Body Repulsion
// ---------------------------------------------------------------------------

pub const NO_QUAD: usize = std.math.maxInt(usize);

pub struct QuadNode {
    pub x1: f64 = 0.0,
    pub y1: f64 = 0.0,
    pub x2: f64 = 0.0,
    pub y2: f64 = 0.0,
    pub mass: f64 = 0.0,
    pub comX: f64 = 0.0,
    pub comY: f64 = 0.0,
    pub bodyIdx: usize = NO_QUAD,
    pub isLeaf: bool = true,
    pub children: [4]usize = .{ NO_QUAD, NO_QUAD, NO_QUAD, NO_QUAD },
}

pub struct BarnesHutQuadTree {
    pub nodes: ManagedVec<QuadNode> = ManagedVec<QuadNode>.init(std.heap.page_allocator),
    hasAlloc: bool = false,
    pub rootIdx: usize = NO_QUAD,
    pub theta: f64 = 0.8,

    pub static fn init(theta: f64): BarnesHutQuadTree {
        return BarnesHutQuadTree{ theta: if (theta > 0.0) theta else 0.8 };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nodes.deinit();
    }

    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.rootIdx = NO_QUAD;
    }

    pub fn build(*_, allocator: std.mem.Allocator, positions: []const Point): !void {
        if (!_.hasAlloc) {
            _.nodes.alloc = allocator;
            _.hasAlloc = true;
        }
        _.clear();
        if (positions.len == 0) return;

        let bb = BoundingBox.empty();
        for (p of positions) {
            bb.includePoint(p.x, p.y);
        }
        const span = @max(@max(bb.w, bb.h), 10.0) + 2.0;
        const c = bb.center();
        const half = span * 0.5;

        _.rootIdx = 0;
        try _.nodes.push(QuadNode{
            x1: c.x - half,
            y1: c.y - half,
            x2: c.x + half,
            y2: c.y + half,
        });

        let i: usize = 0;
        while (i < positions.len) {
            try _.insertBody(allocator, 0, i, positions[i], positions, 0);
            i += 1;
        }
    }

    static fn quadrantOf(node: QuadNode, p: Point): usize {
        const mx = (node.x1 + node.x2) * 0.5;
        const my = (node.y1 + node.y2) * 0.5;
        const right: usize = if (p.x >= mx) 1 else 0;
        const bottom: usize = if (p.y >= my) 2 else 0;
        return right + bottom;
    }

    fn ensureChild(*_, allocator: std.mem.Allocator, nodeIdx: usize, quad: usize): !usize {
        * = allocator;
        if (_.nodes.items[nodeIdx].children[quad] != NO_QUAD) {
            return _.nodes.items[nodeIdx].children[quad];
        }
        const n = _.nodes.items[nodeIdx];
        const mx = (n.x1 + n.x2) * 0.5;
        const my = (n.y1 + n.y2) * 0.5;
        const cx1 = if ((quad & 1) != 0) mx else n.x1;
        const cx2 = if ((quad & 1) != 0) n.x2 else mx;
        const cy1 = if ((quad & 2) != 0) my else n.y1;
        const cy2 = if ((quad & 2) != 0) n.y2 else my;
        const childIdx = _.nodes.items.len;
        try _.nodes.push(QuadNode{ x1: cx1, y1: cy1, x2: cx2, y2: cy2 });
        _.nodes.items[nodeIdx].children[quad] = childIdx;
        return childIdx;
    }

    fn insertBody(*_, allocator: std.mem.Allocator, nodeIdx: usize, bodyIdx: usize, p: Point, allPos: []const Point, depth: usize): !void {
        if (depth > 24) {
            // Coincident bodies fallback: accumulate mass
            const oldM = _.nodes.items[nodeIdx].mass;
            const newM = oldM + 1.0;
            _.nodes.items[nodeIdx].comX = (_.nodes.items[nodeIdx].comX * oldM + p.x) / newM;
            _.nodes.items[nodeIdx].comY = (_.nodes.items[nodeIdx].comY * oldM + p.y) / newM;
            _.nodes.items[nodeIdx].mass = newM;
            return;
        }

        if (_.nodes.items[nodeIdx].mass == 0.0 && _.nodes.items[nodeIdx].isLeaf) {
            _.nodes.items[nodeIdx].mass = 1.0;
            _.nodes.items[nodeIdx].comX = p.x;
            _.nodes.items[nodeIdx].comY = p.y;
            _.nodes.items[nodeIdx].bodyIdx = bodyIdx;
            return;
        }

        if (_.nodes.items[nodeIdx].isLeaf) {
            const existing = _.nodes.items[nodeIdx].bodyIdx;
            _.nodes.items[nodeIdx].isLeaf = false;
            _.nodes.items[nodeIdx].bodyIdx = NO_QUAD;
            if (existing != NO_QUAD) {
                const ep = allPos[existing];
                const eq = BarnesHutQuadTree.quadrantOf(_.nodes.items[nodeIdx], ep);
                const ec = try _.ensureChild(allocator, nodeIdx, eq);
                try _.insertBody(allocator, ec, existing, ep, allPos, depth + 1);
            }
        }

        // Update center of mass
        const oldM = _.nodes.items[nodeIdx].mass;
        const newM = oldM + 1.0;
        _.nodes.items[nodeIdx].comX = (_.nodes.items[nodeIdx].comX * oldM + p.x) / newM;
        _.nodes.items[nodeIdx].comY = (_.nodes.items[nodeIdx].comY * oldM + p.y) / newM;
        _.nodes.items[nodeIdx].mass = newM;

        const q = BarnesHutQuadTree.quadrantOf(_.nodes.items[nodeIdx], p);
        const child = try _.ensureChild(allocator, nodeIdx, q);
        try _.insertBody(allocator, child, bodyIdx, p, allPos, depth + 1);
    }

    /// Accumulate repulsive force on `bodyIdx` at `p` with repulsion constant `kRep`.
    pub fn computeRepulsion(bodyIdx: usize, p: Point, kRep: f64): Point {
        if (_.rootIdx == NO_QUAD) return Point.zero();
        return _.evalNode(_.rootIdx, bodyIdx, p, kRep);
    }

    fn evalNode(nodeIdx: usize, bodyIdx: usize, p: Point, kRep: f64): Point {
        const node = _.nodes.items[nodeIdx];
        if (node.mass <= 0.0) return Point.zero();
        if (node.isLeaf && node.bodyIdx == bodyIdx) return Point.zero();

        const dx = p.x - node.comX;
        const dy = p.y - node.comY;
        const distSq = dx * dx + dy * dy + 1.0;
        const d = @sqrt(distSq);
        const width = node.x2 - node.x1;

        if (node.isLeaf || (width / d) < _.theta) {
            const f = (kRep * node.mass) / distSq;
            return Point{ x: (dx / d) * f, y: (dy / d) * f };
        }

        let fx: f64 = 0.0;
        let fy: f64 = 0.0;
        for (cIdx of node.children) {
            if (cIdx != NO_QUAD) {
                const cf = _.evalNode(cIdx, bodyIdx, p, kRep);
                fx += cf.x;
                fy += cf.y;
            }
        }
        return Point{ x: fx, y: fy };
    }
}

// ---------------------------------------------------------------------------
// 2. Fruchterman-Reingold Force-Directed Layout (Barnes-Hut Accelerated)
// ---------------------------------------------------------------------------

pub struct FruchtermanReingoldOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub iterations: usize = 250,
    pub gravity: f64 = 0.05,
    pub seed: u64 = 99,
    pub useBarnesHut: bool = true,
}

pub fn runFruchtermanReingoldLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: FruchtermanReingoldOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    const n = nodes.items.len;
    if (n == 0) return LayoutRunStats{};

    const total = store.elements.items.len;
    let elemToLocal = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(elemToLocal); } }
    @memset(elemToLocal, NO_ELEM);

    let positions = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(positions); } }
    let forces = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(forces); } }

    let rng = Rng.init(opts.seed);
    let i: usize = 0;
    while (i < n) {
        elemToLocal[nodes.items[i]] = i;
        positions[i] = Point{
            x: rng.nextRangeF64(opts.bounds.x1, opts.bounds.x2()),
            y: rng.nextRangeF64(opts.bounds.y1, opts.bounds.y2()),
        };
        i += 1;
    }

    const area = @max(opts.bounds.w * opts.bounds.h, 1000.0);
    const k = @sqrt(area / @as(f64, @floatFromInt(n)));
    const kSq = k * k;
    const center = opts.bounds.center();

    let qt = BarnesHutQuadTree.init(0.8);
    defer qt.deinit(allocator);

    let temp = @min(opts.bounds.w, opts.bounds.h) * 0.2;
    const cool = temp / @as(f64, @floatFromInt(@max(opts.iterations, @as(usize, 1))));

    let iter: usize = 0;
    while (iter < opts.iterations) {
        @memset(forces, Point.zero());

        if (opts.useBarnesHut && n > 12) {
            try qt.build(allocator, positions);
            i = 0;
            while (i < n) {
                const rf = qt.computeRepulsion(i, positions[i], kSq);
                forces[i].x += rf.x;
                forces[i].y += rf.y;
                i += 1;
            }
        } else {
            i = 0;
            while (i < n) {
                let j = i + 1;
                while (j < n) {
                    const dx = positions[i].x - positions[j].x;
                    const dy = positions[i].y - positions[j].y;
                    const d = @sqrt(dx * dx + dy * dy + 1.0);
                    const f = kSq / d;
                    const fx = (dx / d) * f;
                    const fy = (dy / d) * f;
                    forces[i].x += fx;
                    forces[i].y += fy;
                    forces[j].x -= fx;
                    forces[j].y -= fy;
                    j += 1;
                }
                i += 1;
            }
        }

        // Edge attraction
        for (idx of scope.ids.items) {
            if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
            const e = &store.elements.items[idx];
            if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
            const u = elemToLocal[e.sourceIdx];
            const v = elemToLocal[e.targetIdx];
            if (u == NO_ELEM || v == NO_ELEM) continue;
            const dx = positions[v].x - positions[u].x;
            const dy = positions[v].y - positions[u].y;
            const d = @sqrt(dx * dx + dy * dy + 1e-6);
            const f = (d * d) / k;
            const fx = (dx / d) * f;
            const fy = (dy / d) * f;
            forces[u].x += fx;
            forces[u].y += fy;
            forces[v].x -= fx;
            forces[v].y -= fy;
        }

        // Gravity & integration
        i = 0;
        while (i < n) {
            forces[i].x += (center.x - positions[i].x) * opts.gravity;
            forces[i].y += (center.y - positions[i].y) * opts.gravity;
            const mag = @sqrt(forces[i].x * forces[i].x + forces[i].y * forces[i].y);
            if (mag > 1e-6) {
                const step = @min(mag, temp);
                positions[i].x += (forces[i].x / mag) * step;
                positions[i].y += (forces[i].y / mag) * step;
            }
            i += 1;
        }

        temp = @max(temp - cool, 0.5);
        iter += 1;
    }

    let stats = applyPositions(store, nodes.items, positions);
    stats.iterations = iter;
    updateCompoundParentCenters(store, scope);
    return stats;
}

// ---------------------------------------------------------------------------
// 3. Disconnected Component Shelf Packing (cleanly arranges multiple components)
// ---------------------------------------------------------------------------

pub fn packDisconnectedComponents(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    spacing: f64,
    maxRowWidth: f64,
): !usize {
    let comps = try findComponents(allocator, store, scope);
    defer {
        let k: usize = 0;
        while (k < comps.items.len) {
            comps.items[k].deinit(allocator);
            k += 1;
        }
        comps.deinit(allocator);
    }

    if (comps.items.len <= 1) return comps.items.len;

    let cursorX: f64 = 0.0;
    let cursorY: f64 = 0.0;
    let rowH: f64 = 0.0;

    for (comp of comps.items) {
        let bb = BoundingBox.empty();
        for (idx of comp.ids.items) {
            if (store.elements.items[idx].isNode()) {
                bb.includeBox(store.elementBoundingBox(idx));
            }
        }
        if (bb.isEmpty()) continue;

        if (cursorX > 0.0 && cursorX + bb.w > maxRowWidth) {
            cursorX = 0.0;
            cursorY += rowH + spacing;
            rowH = 0.0;
        }

        const dx = cursorX - bb.x1;
        const dy = cursorY - bb.y1;
        for (idx of comp.ids.items) {
            if (store.elements.items[idx].isNode() && !store.elements.items[idx].locked) {
                store.elements.items[idx].position.x += dx;
                store.elements.items[idx].position.y += dy;
            }
        }

        cursorX += bb.w + spacing;
        if (bb.h > rowH) rowH = bb.h;
    }
    return comps.items.len;
}
