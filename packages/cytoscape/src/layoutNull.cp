// Cytoscape Null Layout: places all nodes at the origin (0, 0)
// Ported from cytoscape/src/extensions/layout/null.mjs
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { LayoutRunStats, collectLayoutNodes, applyPositions } from "./layoutBase.cp";

pub struct NullLayoutOptions {
    pub origin: Point = Point.zero(),
}

pub fn runNullLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    opts: NullLayoutOptions,
): !LayoutRunStats {
    let nodes = try collectLayoutNodes(allocator, store, scope, false);
    defer nodes.deinit(allocator);

    let positions = try unsafe { allocator.alloc(Point, nodes.items.len) };
    defer { unsafe { allocator.free(positions); } }
    @memset(positions, opts.origin);

    return applyPositions(store, nodes.items, positions);
}
