// Cytoscape Compound Force Relaxation & Layout Keyframe Transition Interpolator
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox } from "./math.cp";
import { EasingSpec, easePoint } from "./easings.cp";
import { GraphSnapshot } from "./coreTransactions.cp";
import { updateCompoundParentCenters } from "./layoutBase.cp";
import { clampF64 } from "./util.cp";

pub struct CompoundRelaxOptions {
    pub iterations: usize = 40,
    pub padding: f64 = 16.0,
    pub pullStrength: f64 = 0.08,
    pub siblingRepulsion: f64 = 400.0,
}

/// Gently relax leaf positions inside compound parents so siblings don't overlap while staying compact inside their parent.
pub fn relaxCompoundLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: CompoundRelaxOptions,
): !usize {
    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed &&
            store.elements.items[idx].isNode() && !store.elements.items[idx].isParent()) {
            try nodes.push(idx);
        }
    }

    const n = nodes.items.len;
    if (n <= 1) return 0;

    let disp = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(disp); } }

    let iter: usize = 0;
    while (iter < opts.iterations) {
        @memset(disp, Point.zero());

        let i: usize = 0;
        while (i < n) {
            const ui = nodes.items[i];
            const nu = &store.elements.items[ui];
            let j = i + 1;
            while (j < n) {
                const vj = nodes.items[j];
                const nv = &store.elements.items[vj];
                const dx = nv.position.x - nu.position.x;
                const dy = nv.position.y - nu.position.y;
                const d = @sqrt(dx * dx + dy * dy + 1e-4);
                const minDist = (nu.width + nv.width) * 0.5 + opts.padding;
                if (d < minDist) {
                    const push = (minDist - d) * 0.5;
                    const fx = (dx / d) * push;
                    const fy = (dy / d) * push;
                    if (!nu.locked) {
                        disp[i].x -= fx;
                        disp[i].y -= fy;
                    }
                    if (!nv.locked) {
                        disp[j].x += fx;
                        disp[j].y += fy;
                    }
                } else if (nu.parentIdx != NO_ELEM && nu.parentIdx == nv.parentIdx) {
                    // Mild cohesion between children sharing the same compound parent
                    const pull = (d - minDist) * opts.pullStrength * 0.1;
                    const fx = (dx / d) * pull;
                    const fy = (dy / d) * pull;
                    if (!nu.locked) {
                        disp[i].x += fx;
                        disp[i].y += fy;
                    }
                    if (!nv.locked) {
                        disp[j].x -= fx;
                        disp[j].y -= fy;
                    }
                }
                j += 1;
            }
            i += 1;
        }

        i = 0;
        while (i < n) {
            const ui = nodes.items[i];
            if (!store.elements.items[ui].locked) {
                store.elements.items[ui].position.x += clampF64(disp[i].x, -25.0, 25.0);
                store.elements.items[ui].position.y += clampF64(disp[i].y, -25.0, 25.0);
            }
            i += 1;
        }
        iter += 1;
    }

    updateCompoundParentCenters(store, scope);
    return iter;
}

/// Interpolate a `GraphStore` smoothly between two `GraphSnapshot` layouts using any Cytoscape `EasingSpec`.
pub fn applyLayoutTransition(
    store: *GraphStore,
    fromSnap: *const GraphSnapshot,
    toSnap: *const GraphSnapshot,
    progress: f64,
    easing: EasingSpec,
) {
    const count = @min(fromSnap.entries.items.len, toSnap.entries.items.len);
    let i: usize = 0;
    while (i < count) {
        const a = fromSnap.entries.items[i];
        const b = toSnap.entries.items[i];
        if (a.elemIdx == b.elemIdx && a.elemIdx < store.elements.items.len && !store.elements.items[a.elemIdx].locked) {
            store.elements.items[a.elemIdx].position = easePoint(a.position, b.position, progress, easing);
        }
        i += 1;
    }
}
