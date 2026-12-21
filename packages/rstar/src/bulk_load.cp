// OMT / STR top-down bulk loading algorithm mirroring `rstar/src/algorithm/bulk_load/`.

const std = @import("std");
import { AABB2 } from "./aabb.cp";
import { RTreeParams } from "./params.cp";
import { NodePool2, NULL_NODE } from "./node.cp";

/// Computes the target number of child groups for a node at a given subtree size `n`
/// and fanout `max_size`, mirroring `ClusterGroupIterator` partitioning logic.
pub fn computeClusterCount(n: usize, max_size: usize): usize {
    if (n <= max_size) return 1;
    // Compute tree height h such that max_size^h >= n
    let cap: usize = max_size;
    while (cap * max_size < n) {
        cap *= max_size;
    }
    // Number of child subtrees needed at this level
    return (n + cap - 1) / cap;
}

/// Computes the slice boundary `(start, end)` for cluster `idx` out of `num_clusters`
/// evenly dividing `n` elements.
pub struct ClusterSlice {
    pub start: usize,
    pub end: usize,
}

pub fn clusterSliceBounds(n: usize, num_clusters: usize, idx: usize): ClusterSlice {
    const base = n / num_clusters;
    const rem = n % num_clusters;
    const start = idx * base + (if (idx < rem) idx else rem);
    const len = base + (if (idx < rem) @as(usize, 1) else @as(usize, 0));
    return ClusterSlice { start: start, end: start + len };
}

/// Helper struct pairing an object with its precomputed envelope center for fast OMT sorting.
pub struct BulkItem2<T> {
    pub obj: T,
    pub cx: f64,
    pub cy: f64,
}

fn lessByX(comptime T: type): *const fn (void, BulkItem2<T>, BulkItem2<T>) bool {
    const S = struct {
        static fn cmp(_: void, a: BulkItem2<T>, b: BulkItem2<T>): bool {
            return a.cx < b.cx;
        }
    };
    return &S.cmp;
}

fn lessByY(comptime T: type): *const fn (void, BulkItem2<T>, BulkItem2<T>) bool {
    const S = struct {
        static fn cmp(_: void, a: BulkItem2<T>, b: BulkItem2<T>): bool {
            return a.cy < b.cy;
        }
    };
    return &S.cmp;
}

/// Recursively builds a tightly packed 2D R*-tree subtree from `items` using
/// Sort-Tile-Recursive / OMT partitioning along alternating axes (`depth % 2`).
pub fn buildBulkSubtree2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    items: []BulkItem2<T>,
    params: RTreeParams,
    axis: usize,
): !usize {
    if (items.len <= params.max_size) {
        const leaf_id = try pool.allocNode(allocator, .Leaf);
        for (bi of items) {
            try pool.nodes.items[leaf_id].items.append(allocator, bi.obj);
        }
        pool.recomputeEnvelope(leaf_id);
        return leaf_id;
    }

    const num_clusters = computeClusterCount(items.len, params.max_size);

    // Sort items along the current axis (X for axis==0, Y for axis==1)
    if (axis == 0) {
        std.mem.sort(BulkItem2(T), items, {}, lessByX(T).*);
    } else {
        std.mem.sort(BulkItem2(T), items, {}, lessByY(T).*);
    }

    const parent_id = try pool.allocNode(allocator, .Parent);
    const next_axis: usize = 1 - axis;

    for (c of 0..num_clusters) {
        const bounds = clusterSliceBounds(items.len, num_clusters, c);
        if (bounds.start >= bounds.end) continue;
        const child_id = try buildBulkSubtree2(
            T,
            allocator,
            pool,
            items[bounds.start..bounds.end],
            params,
            next_axis,
        );
        try pool.nodes.items[parent_id].children.append(allocator, child_id);
    }

    pool.recomputeEnvelope(parent_id);
    return parent_id;
}

/// Bulk-loads a slice of 2D spatial objects `T` into `pool` in `O(n log n)` time,
/// returning the root `NodeId` (or `NULL_NODE` if `objects` is empty).
pub fn bulkLoadSequential2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    objects: []const T,
    params: RTreeParams,
): !usize {
    if (objects.len == 0) {
        return NULL_NODE;
    }
    let work = try unsafe { allocator.alloc(BulkItem2(T), objects.len) };
    defer { unsafe { allocator.free(work); } }

    for (i of 0..objects.len) {
        const c = objects[i].envelope().center();
        work[i] = BulkItem2<T> {
            obj: objects[i],
            cx: c.x,
            cy: c.y,
        };
    }

    return try buildBulkSubtree2(T, allocator, pool, work, params, 0);
}
