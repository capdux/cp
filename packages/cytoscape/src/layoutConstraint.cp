// Cytoscape Constraint-Based Layout Solver (WebCola-style Separation, Alignment, Boundary, and Overlap Removal)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox } from "./math.cp";
import { absF64, clampF64 } from "./util.cp";

pub enum ConstraintAxis {
    X,
    Y,
}

/// Separation constraint: `pos[left].axis + gap <= pos[right].axis` (or `==` if `equality` is true).
pub struct SeparationConstraint {
    pub axis: ConstraintAxis,
    pub leftIdx: usize,
    pub rightIdx: usize,
    pub gap: f64 = 40.0,
    pub equality: bool = false,
}

/// Alignment constraint: all `nodeIndices` share the same coordinate on `axis`.
pub struct AlignmentConstraint {
    pub axis: ConstraintAxis,
    pub nodeIndices: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nodeIndices.deinit();
    }
}

pub struct ConstraintSystem {
    pub separations: ManagedVec<SeparationConstraint> = ManagedVec<SeparationConstraint>.init(std.heap.page_allocator),
    pub alignments: ManagedVec<AlignmentConstraint> = ManagedVec<AlignmentConstraint>.init(std.heap.page_allocator),
    hasSepAlloc: bool = false,
    hasAlignAlloc: bool = false,
    pub boundaryBox: BoundingBox? = null,

    pub static fn init(): ConstraintSystem {
        return ConstraintSystem{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.separations.deinit();
        let i: usize = 0;
        while (i < _.alignments.items.len) {
            _.alignments.items[i].deinit(allocator);
            i += 1;
        }
        _.alignments.deinit();
    }

    pub fn addSeparation(*_, allocator: std.mem.Allocator, axis: ConstraintAxis, leftIdx: usize, rightIdx: usize, gap: f64, equality: bool): !void {
        if (!_.hasSepAlloc) {
            _.separations.alloc = allocator;
            _.hasSepAlloc = true;
        }
        try _.separations.push(SeparationConstraint{
            axis: axis,
            leftIdx: leftIdx,
            rightIdx: rightIdx,
            gap: gap,
            equality: equality,
        });
    }

    pub fn addAlignment(*_, allocator: std.mem.Allocator, axis: ConstraintAxis, indices: []const usize): !void {
        if (!_.hasAlignAlloc) {
            _.alignments.alloc = allocator;
            _.hasAlignAlloc = true;
        }
        try _.alignments.push(AlignmentConstraint{
            axis: axis,
            nodeIndices: ManagedVec<usize>.init(allocator),
        });
        try _.alignments.items[_.alignments.items.len - 1].nodeIndices.appendSlice(indices);
    }

    /// Iteratively project node positions onto all separation, alignment, and boundary constraints.
    /// Returns the maximum residual violation after `maxIterations`.
    pub fn solve(store: *GraphStore, maxIterations: usize, tol: f64): f64 {
        let maxViol: f64 = 0.0;
        let iter: usize = 0;
        while (iter < maxIterations) {
            maxViol = 0.0;

            // 1. Alignment constraints (project to mean coordinate)
            for (al of _.alignments.items) {
                if (al.nodeIndices.items.len < 2) continue;
                let sum: f64 = 0.0;
                let cnt: f64 = 0.0;
                for (idx of al.nodeIndices.items) {
                    if (idx < store.elements.items.len && !store.elements.items[idx].removed) {
                        const val = if (al.axis == ConstraintAxis.X) store.elements.items[idx].position.x else store.elements.items[idx].position.y;
                        sum += val;
                        cnt += 1.0;
                    }
                }
                if (cnt <= 0.0) continue;
                const mean = sum / cnt;
                for (idx of al.nodeIndices.items) {
                    if (idx < store.elements.items.len && !store.elements.items[idx].removed && !store.elements.items[idx].locked) {
                        if (al.axis == ConstraintAxis.X) {
                            const v = absF64(store.elements.items[idx].position.x - mean);
                            if (v > maxViol) maxViol = v;
                            store.elements.items[idx].position.x = mean;
                        } else {
                            const v = absF64(store.elements.items[idx].position.y - mean);
                            if (v > maxViol) maxViol = v;
                            store.elements.items[idx].position.y = mean;
                        }
                    }
                }
            }

            // 2. Separation inequality/equality constraints
            for (sc of _.separations.items) {
                if (sc.leftIdx >= store.elements.items.len || sc.rightIdx >= store.elements.items.len) continue;
                const lLocked = store.elements.items[sc.leftIdx].locked;
                const rLocked = store.elements.items[sc.rightIdx].locked;
                if (lLocked && rLocked) continue;

                const lVal = if (sc.axis == ConstraintAxis.X) store.elements.items[sc.leftIdx].position.x else store.elements.items[sc.leftIdx].position.y;
                const rVal = if (sc.axis == ConstraintAxis.X) store.elements.items[sc.rightIdx].position.x else store.elements.items[sc.rightIdx].position.y;
                const diff = (lVal + sc.gap) - rVal;

                const violated = if (sc.equality) absF64(diff) > tol else diff > 0.0;
                if (violated) {
                    const viol = absF64(diff);
                    if (viol > maxViol) maxViol = viol;
                    const shiftL = if (lLocked) 0.0 else if (rLocked) -diff else -0.5 * diff;
                    const shiftR = if (rLocked) 0.0 else if (lLocked) diff else 0.5 * diff;
                    if (sc.axis == ConstraintAxis.X) {
                        store.elements.items[sc.leftIdx].position.x += shiftL;
                        store.elements.items[sc.rightIdx].position.x += shiftR;
                    } else {
                        store.elements.items[sc.leftIdx].position.y += shiftL;
                        store.elements.items[sc.rightIdx].position.y += shiftR;
                    }
                }
            }

            // 3. Optional containment bounding box
            if (bb := _.boundaryBox) {
                if (!bb.isEmpty()) {
                    let i: usize = 0;
                    while (i < store.elements.items.len) {
                        const elem = &store.elements.items[i];
                        if (!elem.removed && elem.isNode() && !elem.locked && !elem.isParent()) {
                            const hw = elem.width * 0.5;
                            const hh = elem.height * 0.5;
                            const nx = clampF64(elem.position.x, bb.x1 + hw, @max(bb.x2 - hw, bb.x1 + hw));
                            const ny = clampF64(elem.position.y, bb.y1 + hh, @max(bb.y2 - hh, bb.y1 + hh));
                            const dv = @max(absF64(nx - elem.position.x), absF64(ny - elem.position.y));
                            if (dv > maxViol) maxViol = dv;
                            store.elements.items[i].position.x = nx;
                            store.elements.items[i].position.y = ny;
                        }
                        i += 1;
                    }
                }
            }

            if (maxViol <= tol) break;
            iter += 1;
        }
        return maxViol;
    }
}

/// Iteratively separate all overlapping rectangular node bounding boxes in `scope` with `padding`.
pub fn removeNodeOverlaps(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    padding: f64,
    maxIterations: usize,
): !usize {
    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed &&
            store.elements.items[idx].isNode() && !store.elements.items[idx].isParent()) {
            try nodes.push(idx);
        }
    }

    let iter: usize = 0;
    while (iter < maxIterations) {
        let hadOverlap = false;
        let i: usize = 0;
        while (i < nodes.items.len) {
            let j = i + 1;
            while (j < nodes.items.len) {
                const u = nodes.items[i];
                const v = nodes.items[j];
                const nu = &store.elements.items[u];
                const nv = &store.elements.items[v];
                const dx = nv.position.x - nu.position.x;
                const dy = nv.position.y - nu.position.y;
                const reqX = (nu.width + nv.width) * 0.5 + padding;
                const reqY = (nu.height + nv.height) * 0.5 + padding;
                const penX = reqX - absF64(dx);
                const penY = reqY - absF64(dy);

                if (penX > 0.0 && penY > 0.0) {
                    hadOverlap = true;
                    if (penX <= penY) {
                        const dir: f64 = if (dx >= 0.0) 1.0 else -1.0;
                        const half = 0.5 * penX + 0.5;
                        if (!nu.locked) store.elements.items[u].position.x -= dir * half;
                        if (!nv.locked) store.elements.items[v].position.x += dir * half;
                    } else {
                        const dir: f64 = if (dy >= 0.0) 1.0 else -1.0;
                        const half = 0.5 * penY + 0.5;
                        if (!nu.locked) store.elements.items[u].position.y -= dir * half;
                        if (!nv.locked) store.elements.items[v].position.y += dir * half;
                    }
                }
                j += 1;
            }
            i += 1;
        }
        iter += 1;
        if (!hadOverlap) break;
    }
    return iter;
}
