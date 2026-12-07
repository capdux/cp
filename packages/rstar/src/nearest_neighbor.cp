// Best-first branch-and-bound nearest-neighbor & k-NN search
// mirroring `rstar/src/algorithm/nearest_neighbor.rs`.

const std = @import("std");
import { Point2 } from "./point.cp";
import { AABB2 } from "./aabb.cp";
import { NodePool2, NULL_NODE } from "./node.cp";

/// Nearest-neighbor result pairing an object `T` with its squared Euclidean distance to the query point.
pub struct NearestResult2<T> {
    pub object: T,
    pub distance2: f64,
}

/// Discriminator for entries in the best-first branch-and-bound priority queue.
pub enum HeapEntryKind {
    Node,
    Item,
}

/// Priority-queue entry ordered by minimum squared distance `dist2`.
pub struct NnHeapEntry2<T> {
    pub kind: HeapEntryKind,
    pub dist2: f64,
    pub node_id: usize,
    pub item: T?,
}

/// Lightweight binary min-heap for `NnHeapEntry2<T>` ordered by `dist2` ascending.
pub struct NnMinHeap2<T> {
    data: std.ArrayList(NnHeapEntry2<T>),

    pub static fn init(): NnMinHeap2<T> {
        return NnMinHeap2<T> { data: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.data.deinit(allocator);
    }

    pub fn len(): usize {
        return _.data.items.len;
    }

    pub fn isEmpty(): bool {
        return _.data.items.len == 0;
    }

    pub fn push(*_, allocator: std.mem.Allocator, entry: NnHeapEntry2<T>): !void {
        try _.data.append(allocator, entry);
        let idx = _.data.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.data.items[idx].dist2 < _.data.items[parent].dist2) {
                const tmp = _.data.items[idx];
                _.data.items[idx] = _.data.items[parent];
                _.data.items[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    pub fn pop(*_): NnHeapEntry2<T>? {
        if (_.data.items.len == 0) return null;
        const top = _.data.items[0];
        const last = _.data.pop().?;
        if (_.data.items.len > 0) {
            _.data.items[0] = last;
            let idx: usize = 0;
            const n = _.data.items.len;
            while (true) {
                const left = idx * 2 + 1;
                const right = idx * 2 + 2;
                let smallest = idx;
                if (left < n and _.data.items[left].dist2 < _.data.items[smallest].dist2) {
                    smallest = left;
                }
                if (right < n and _.data.items[right].dist2 < _.data.items[smallest].dist2) {
                    smallest = right;
                }
                if (smallest != idx) {
                    const tmp = _.data.items[idx];
                    _.data.items[idx] = _.data.items[smallest];
                    _.data.items[smallest] = tmp;
                    idx = smallest;
                } else {
                    break;
                }
            }
        }
        return top;
    }
}

/// Incremental lazy nearest-neighbor iterator yielding objects in exact ascending order of
/// squared distance from `query_point`. Mirrors `rstar::NearestNeighborIterator`.
pub struct NearestNeighborIter2<T> {
    pool: *const NodePool2<T>,
    allocator: std.mem.Allocator,
    query_point: Point2,
    heap: NnMinHeap2<T>,

    pub static fn init(
        allocator: std.mem.Allocator,
        pool: *const NodePool2<T>,
        root_id: usize,
        query_point: Point2,
    ): !NearestNeighborIter2<T> {
        let heap = NnMinHeap2(T).init();
        errdefer heap.deinit(allocator);
        if (root_id != NULL_NODE and pool.nodes.items[root_id].entryCount() > 0) {
            const d2 = pool.nodes.items[root_id].envelope.distance2(query_point);
            try heap.push(allocator, NnHeapEntry2<T> {
                kind: .Node,
                dist2: d2,
                node_id: root_id,
                item: null,
            });
        }
        return NearestNeighborIter2<T> {
            pool: pool,
            allocator: allocator,
            query_point: query_point,
            heap: heap,
        };
    }

    pub fn deinit(*_) {
        _.heap.deinit(_.allocator);
    }

    /// Returns the next closest object paired with its squared distance, or `null` when exhausted.
    pub fn next(*_): !NearestResult2<T>? {
        while (entry := _.heap.pop()) {
            if (entry.kind == .Item) {
                return NearestResult2<T> {
                    object: entry.item.?,
                    distance2: entry.dist2,
                };
            }
            const node = &_.pool.nodes.items[entry.node_id];
            if (node.isLeaf()) {
                for (obj of node.items.items) {
                    const d2 = obj.distance2(_.query_point);
                    try _.heap.push(_.allocator, NnHeapEntry2<T> {
                        kind: .Item,
                        dist2: d2,
                        node_id: 0,
                        item: obj,
                    });
                }
            } else {
                for (cid of node.children.items) {
                    const d2 = _.pool.nodes.items[cid].envelope.distance2(_.query_point);
                    try _.heap.push(_.allocator, NnHeapEntry2<T> {
                        kind: .Node,
                        dist2: d2,
                        node_id: cid,
                        item: null,
                    });
                }
            }
        }
        return null;
    }
}

/// Depth-first branch-and-bound single nearest-neighbor query (zero heap allocation!).
pub fn nearestNeighborDfs2(
    comptime T: type,
    pool: *const NodePool2<T>,
    node_id: usize,
    query_point: Point2,
    best_obj: *(T?),
    best_dist2: *f64,
) {
    const node = &pool.nodes.items[node_id];
    if (node.envelope.distance2(query_point) >= best_dist2.*) {
        return;
    }
    if (node.isLeaf()) {
        for (obj of node.items.items) {
            const d2 = obj.distance2(query_point);
            if (d2 < best_dist2.*) {
                best_dist2.* = d2;
                best_obj.* = obj;
            }
        }
        return;
    }

    // Visit children in order of increasing minimum distance to maximize pruning
    const n = node.children.items.len;
    let order_ids: [64]usize = undefined;
    let order_d2: [64]f64 = undefined;
    const count = if (n > 64) @as(usize, 64) else n;
    for (i of 0..count) {
        const cid = node.children.items[i];
        order_ids[i] = cid;
        order_d2[i] = pool.nodes.items[cid].envelope.distance2(query_point);
    }
    // Insertion sort children by dist2
    let i: usize = 1;
    while (i < count) {
        const ki = order_ids[i];
        const kd = order_d2[i];
        let j = i;
        while (j > 0 and order_d2[j - 1] > kd) {
            order_ids[j] = order_ids[j - 1];
            order_d2[j] = order_d2[j - 1];
            j -= 1;
        }
        order_ids[j] = ki;
        order_d2[j] = kd;
        i += 1;
    }
    for (k of 0..count) {
        if (order_d2[k] < best_dist2.*) {
            nearestNeighborDfs2(T, pool, order_ids[k], query_point, best_obj, best_dist2);
        }
    }
    // Handle any remaining children if fanout > 64
    for (k of count..n) {
        const cid = node.children.items[k];
        if (pool.nodes.items[cid].envelope.distance2(query_point) < best_dist2.*) {
            nearestNeighborDfs2(T, pool, cid, query_point, best_obj, best_dist2);
        }
    }
}

/// Finds the `k` nearest neighbors to `query_point` sorted by ascending squared distance.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn kNearestNeighbors2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool2<T>,
    root_id: usize,
    query_point: Point2,
    k: usize,
): ![]NearestResult2<T> {
    let results: std.ArrayList(NearestResult2<T>) = .empty;
    errdefer results.deinit(allocator);
    if (k == 0 or root_id == NULL_NODE) {
        return try results.toOwnedSlice(allocator);
    }
    let it = try NearestNeighborIter2(T).init(allocator, pool, root_id, query_point);
    defer it.deinit();
    while (results.items.len < k) {
        if (res := try it.next()) {
            try results.append(allocator, res);
        } else {
            break;
        }
    }
    return try results.toOwnedSlice(allocator);
}
