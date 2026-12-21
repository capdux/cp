// R*-tree element removal & underflow condensation mirroring `rstar/src/algorithm/removal.rs`.

const std = @import("std");
import { Point2 } from "./point.cp";
import { AABB2 } from "./aabb.cp";
import { RTreeParams } from "./params.cp";
import { NodePool2, NULL_NODE } from "./node.cp";

/// Outcome of recursive removal from a subtree.
pub struct RemovalResult2<T> {
    pub removed: T?,
    pub underflowed: bool,
}

/// Collects all leaf items under subtree `node_id` into `out` and frees the subtree nodes.
pub fn collectAndFreeSubtree2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    node_id: usize,
    out: *std.ArrayList(T),
): !void {
    if (pool.nodes.items[node_id].isLeaf()) {
        for (item of pool.nodes.items[node_id].items.items) {
            try out.append(allocator, item);
        }
    } else {
        const children = try unsafe { allocator.dupe(usize, pool.nodes.items[node_id].children.items) };
        defer { unsafe { allocator.free(children); } }
        for (cid of children) {
            try collectAndFreeSubtree2(T, allocator, pool, cid, out);
        }
    }
    try pool.freeNode(allocator, node_id);
}

/// Recursively searches for and removes the first object containing `point`.
/// Any underflowing non-root child subtrees have their items collected into `orphans`
/// for top-level reinsertion.
pub fn removeAtPointRecursive2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    node_id: usize,
    point: Point2,
    params: RTreeParams,
    is_root: bool,
    orphans: *std.ArrayList(T),
): !RemovalResult2<T> {
    if (!pool.nodes.items[node_id].envelope.containsPoint(point)) {
        return RemovalResult2<T> { removed: null, underflowed: false };
    }

    if (pool.nodes.items[node_id].isLeaf()) {
        const items = pool.nodes.items[node_id].items.items;
        for (i of 0..items.len) {
            if (items[i].containsPoint(point)) {
                const removed = pool.nodes.items[node_id].items.swapRemove(i);
                pool.recomputeEnvelope(node_id);
                const underflow = !is_root and pool.nodes.items[node_id].items.items.len < params.min_size;
                return RemovalResult2<T> { removed: removed, underflowed: underflow };
            }
        }
        return RemovalResult2<T> { removed: null, underflowed: false };
    }

    // Internal node: try each intersecting child
    let child_idx: usize = 0;
    while (child_idx < pool.nodes.items[node_id].children.items.len) {
        const cid = pool.nodes.items[node_id].children.items[child_idx];
        const res = try removeAtPointRecursive2(T, allocator, pool, cid, point, params, false, orphans);
        if (res.removed != null) {
            if (res.underflowed) {
                * = pool.nodes.items[node_id].children.swapRemove(child_idx);
                try collectAndFreeSubtree2(T, allocator, pool, cid, orphans);
            }
            pool.recomputeEnvelope(node_id);
            const underflow = !is_root and pool.nodes.items[node_id].children.items.len < params.min_size;
            return RemovalResult2<T> { removed: res.removed, underflowed: underflow };
        }
        child_idx += 1;
    }

    return RemovalResult2<T> { removed: null, underflowed: false };
}

/// Recursively searches for and removes the first object whose envelope equals `target_env`
/// and satisfies `match_fn(item, ctx)`.
pub fn removeByEnvelopeRecursive2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    node_id: usize,
    target_env: AABB2,
    params: RTreeParams,
    is_root: bool,
    orphans: *std.ArrayList(T),
): !RemovalResult2<T> {
    if (!pool.nodes.items[node_id].envelope.intersects(target_env)) {
        return RemovalResult2<T> { removed: null, underflowed: false };
    }

    if (pool.nodes.items[node_id].isLeaf()) {
        const items = pool.nodes.items[node_id].items.items;
        for (i of 0..items.len) {
            if (items[i].envelope().eql(target_env)) {
                const removed = pool.nodes.items[node_id].items.swapRemove(i);
                pool.recomputeEnvelope(node_id);
                const underflow = !is_root and pool.nodes.items[node_id].items.items.len < params.min_size;
                return RemovalResult2<T> { removed: removed, underflowed: underflow };
            }
        }
        return RemovalResult2<T> { removed: null, underflowed: false };
    }

    let child_idx: usize = 0;
    while (child_idx < pool.nodes.items[node_id].children.items.len) {
        const cid = pool.nodes.items[node_id].children.items[child_idx];
        const res = try removeByEnvelopeRecursive2(T, allocator, pool, cid, target_env, params, false, orphans);
        if (res.removed != null) {
            if (res.underflowed) {
                * = pool.nodes.items[node_id].children.swapRemove(child_idx);
                try collectAndFreeSubtree2(T, allocator, pool, cid, orphans);
            }
            pool.recomputeEnvelope(node_id);
            const underflow = !is_root and pool.nodes.items[node_id].children.items.len < params.min_size;
            return RemovalResult2<T> { removed: res.removed, underflowed: underflow };
        }
        child_idx += 1;
    }

    return RemovalResult2<T> { removed: null, underflowed: false };
}

/// Removes all leaf objects intersecting `target_env`, appending them to `drained_out` and
/// collecting orphaned entries from underflowing nodes into `orphans`.
pub fn drainIntersectingRecursive2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    node_id: usize,
    target_env: AABB2,
    params: RTreeParams,
    is_root: bool,
    drained_out: *std.ArrayList(T),
    orphans: *std.ArrayList(T),
): !bool {
    if (!pool.nodes.items[node_id].envelope.intersects(target_env)) {
        return false;
    }

    if (pool.nodes.items[node_id].isLeaf()) {
        let i: usize = 0;
        while (i < pool.nodes.items[node_id].items.items.len) {
            if (pool.nodes.items[node_id].items.items[i].envelope().intersects(target_env)) {
                const item = pool.nodes.items[node_id].items.swapRemove(i);
                try drained_out.append(allocator, item);
            } else {
                i += 1;
            }
        }
        pool.recomputeEnvelope(node_id);
        return !is_root and pool.nodes.items[node_id].items.items.len < params.min_size;
    }

    let child_idx: usize = 0;
    while (child_idx < pool.nodes.items[node_id].children.items.len) {
        const cid = pool.nodes.items[node_id].children.items[child_idx];
        const underflow = try drainIntersectingRecursive2(
            T,
            allocator,
            pool,
            cid,
            target_env,
            params,
            false,
            drained_out,
            orphans,
        );
        if (underflow) {
            * = pool.nodes.items[node_id].children.swapRemove(child_idx);
            try collectAndFreeSubtree2(T, allocator, pool, cid, orphans);
        } else {
            child_idx += 1;
        }
    }
    pool.recomputeEnvelope(node_id);
    return !is_root and pool.nodes.items[node_id].children.items.len < params.min_size;
}
