// 3D OMT/STR bulk loading & 3D spatial range/distance query helpers for `RTree3<T>`.

const std = @import("std");
import { Point3 } from "./point.cp";
import { AABB3 } from "./aabb.cp";
import { RTreeParams } from "./params.cp";
import { NodePool3, NULL_NODE } from "./node.cp";
import { computeClusterCount, clusterSliceBounds } from "./bulk_load.cp";

/// Helper struct pairing a 3D object with its precomputed envelope center for OMT sorting.
pub struct BulkItem3<T> {
    pub obj: T,
    pub cx: f64,
    pub cy: f64,
    pub cz: f64,
}

fn lessByX3(comptime T: type): *const fn (void, BulkItem3<T>, BulkItem3<T>) bool {
    const S = struct {
        fn cmp(_: void, a: BulkItem3<T>, b: BulkItem3<T>): bool {
            return a.cx < b.cx;
        }
    };
    return &S.cmp;
}

fn lessByY3(comptime T: type): *const fn (void, BulkItem3<T>, BulkItem3<T>) bool {
    const S = struct {
        fn cmp(_: void, a: BulkItem3<T>, b: BulkItem3<T>): bool {
            return a.cy < b.cy;
        }
    };
    return &S.cmp;
}

fn lessByZ3(comptime T: type): *const fn (void, BulkItem3<T>, BulkItem3<T>) bool {
    const S = struct {
        fn cmp(_: void, a: BulkItem3<T>, b: BulkItem3<T>): bool {
            return a.cz < b.cz;
        }
    };
    return &S.cmp;
}

/// Recursively builds a tightly packed 3D R*-tree subtree along cycling axes (X -> Y -> Z).
pub fn buildBulkSubtree3(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool3<T>,
    items: []BulkItem3<T>,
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
    if (axis == 0) {
        std.mem.sort(BulkItem3(T), items, {}, lessByX3(T));
    } else if (axis == 1) {
        std.mem.sort(BulkItem3(T), items, {}, lessByY3(T));
    } else {
        std.mem.sort(BulkItem3(T), items, {}, lessByZ3(T));
    }

    const parent_id = try pool.allocNode(allocator, .Parent);
    const next_axis: usize = (axis + 1) % 3;

    for (c of 0..num_clusters) {
        const bounds = clusterSliceBounds(items.len, num_clusters, c);
        if (bounds.start >= bounds.end) continue;
        const child_id = try buildBulkSubtree3(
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

/// Bulk-loads a slice of 3D objects `T` into `pool` in `O(n log n)` time, returning root `NodeId`.
pub fn bulkLoadSequential3(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool3<T>,
    objects: []const T,
    params: RTreeParams,
): !usize {
    if (objects.len == 0) return NULL_NODE;
    let work = try allocator.alloc(BulkItem3(T), objects.len);
    defer allocator.free(work);
    for (i of 0..objects.len) {
        const c = objects[i].envelope().center();
        work[i] = BulkItem3<T> {
            obj: objects[i],
            cx: c.x,
            cy: c.y,
            cz: c.z,
        };
    }
    return try buildBulkSubtree3(T, allocator, pool, work, params, 0);
}

/// Collects all 3D objects whose envelopes are completely contained within `envelope`.
pub fn collectInEnvelope3(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool3<T>,
    root_id: usize,
    envelope: AABB3,
): ![]T {
    let out: std.ArrayList(T) = .empty;
    errdefer out.deinit(allocator);
    if (root_id == NULL_NODE) return try out.toOwnedSlice(allocator);
    let stack: std.ArrayList(usize) = .empty;
    defer stack.deinit(allocator);
    try stack.append(allocator, root_id);
    while (nid := stack.pop()) {
        const node = &pool.nodes.items[nid];
        if (!node.envelope.intersects(envelope)) continue;
        if (node.isLeaf()) {
            for (item of node.items.items) {
                if (envelope.containsEnvelope(item.envelope())) {
                    try out.append(allocator, item);
                }
            }
        } else {
            for (cid of node.children.items) {
                if (pool.nodes.items[cid].envelope.intersects(envelope)) {
                    try stack.append(allocator, cid);
                }
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Collects all 3D objects within squared Euclidean distance `max_dist2` of `center`.
pub fn collectWithinDistance3(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool3<T>,
    root_id: usize,
    center: Point3,
    max_dist2: f64,
): ![]T {
    let out: std.ArrayList(T) = .empty;
    errdefer out.deinit(allocator);
    if (root_id == NULL_NODE) return try out.toOwnedSlice(allocator);
    let stack: std.ArrayList(usize) = .empty;
    defer stack.deinit(allocator);
    try stack.append(allocator, root_id);
    while (nid := stack.pop()) {
        const node = &pool.nodes.items[nid];
        if (node.envelope.distance2(center) > max_dist2) continue;
        if (node.isLeaf()) {
            for (item of node.items.items) {
                if (item.distance2(center) <= max_dist2) {
                    try out.append(allocator, item);
                }
            }
        } else {
            for (cid of node.children.items) {
                if (pool.nodes.items[cid].envelope.distance2(center) <= max_dist2) {
                    try stack.append(allocator, cid);
                }
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// 3D nearest-neighbor result pairing an object `T` with its squared Euclidean distance.
pub struct NearestResult3<T> {
    pub object: T,
    pub distance2: f64,
}
