// Cytoscape Random Layout: uniformly distributes nodes within bounding box using deterministic PRNG
// Ported from cytoscape/src/extensions/layout/random.mjs
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { Rng } from "./util.cp";
import { LayoutRunStats, LayoutBounds, collectLayoutNodes, applyPositions, updateCompoundParentCenters } from "./layoutBase.cp";

pub struct RandomLayoutOptions {
    pub bounds: LayoutBounds = LayoutBounds{ x1: 0.0, y1: 0.0, w: 800.0, h: 600.0 },
    pub padding: f64 = 30.0,
    pub seed: u64 = 1337,
}

pub fn runRandomLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: RandomLayoutOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, true);
    defer nodes.deinit(allocator);

    let positions = try unsafe { allocator.alloc(Point, nodes.items.len) };
    defer { unsafe { allocator.free(positions); } }

    let rng = Rng.init(opts.seed);
    const minX = opts.bounds.x1 + opts.padding;
    const maxX = @max(opts.bounds.x2() - opts.padding, minX + 1.0);
    const minY = opts.bounds.y1 + opts.padding;
    const maxY = @max(opts.bounds.y2() - opts.padding, minY + 1.0);

    let i: usize = 0;
    while (i < nodes.items.len) {
        positions[i] = Point{
            x: rng.nextRangeF64(minX, maxX),
            y: rng.nextRangeF64(minY, maxY),
        };
        i += 1;
    }

    const stats = applyPositions(store, nodes.items, positions);
    updateCompoundParentCenters(store, scope);
    return stats;
}
