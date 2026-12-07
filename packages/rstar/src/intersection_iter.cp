// Dual-tree spatial join (`IntersectionPair`, `intersectionCandidatesWithOtherTree`)
// and query collection helpers mirroring `rstar/src/algorithm/intersection_iterator.rs` & `iterators.rs`.

const std = @import("std");
import { Point2 } from "./point.cp";
import { AABB2 } from "./aabb.cp";
import { NodePool2, NULL_NODE } from "./node.cp";

/// Pair of objects from two trees (or the same tree) whose bounding envelopes intersect.
pub struct IntersectionPair<T, U> {
    pub first: T,
    pub second: U,
}

/// Internal stack frame for dual-tree traversal.
struct DualFrame {
    a_id: usize,
    b_id: usize,
}

/// Finds all pairs `(a, b)` where `a` is in `pool_a`, `b` is in `pool_b`, and
/// `a.envelope().intersects(b.envelope())`. Mirrors `RTree::intersection_candidates_with_other_tree`.
pub fn collectIntersectionsWithOtherTree2(
    comptime T: type,
    comptime U: type,
    allocator: std.mem.Allocator,
    pool_a: *const NodePool2<T>,
    root_a: usize,
    pool_b: *const NodePool2<U>,
    root_b: usize,
): ![]IntersectionPair<T, U> {
    let out: std.ArrayList(IntersectionPair<T, U>) = .empty;
    errdefer out.deinit(allocator);

    if (root_a == NULL_NODE or root_b == NULL_NODE) {
        return try out.toOwnedSlice(allocator);
    }
    if (!pool_a.nodes.items[root_a].envelope.intersects(pool_b.nodes.items[root_b].envelope)) {
        return try out.toOwnedSlice(allocator);
    }

    let stack: std.ArrayList(DualFrame) = .empty;
    defer stack.deinit(allocator);
    try stack.append(allocator, DualFrame { a_id: root_a, b_id: root_b });

    while (frame := stack.pop()) {
        const na = &pool_a.nodes.items[frame.a_id];
        const nb = &pool_b.nodes.items[frame.b_id];
        if (!na.envelope.intersects(nb.envelope)) continue;

        if (na.isLeaf() and nb.isLeaf()) {
            for (item_a of na.items.items) {
                const env_a = item_a.envelope();
                for (item_b of nb.items.items) {
                    if (env_a.intersects(item_b.envelope())) {
                        try out.append(allocator, IntersectionPair<T, U> {
                            first: item_a,
                            second: item_b,
                        });
                    }
                }
            }
        } else if (na.isLeaf()) {
            for (cb of nb.children.items) {
                if (na.envelope.intersects(pool_b.nodes.items[cb].envelope)) {
                    try stack.append(allocator, DualFrame { a_id: frame.a_id, b_id: cb });
                }
            }
        } else if (nb.isLeaf()) {
            for (ca of na.children.items) {
                if (pool_a.nodes.items[ca].envelope.intersects(nb.envelope)) {
                    try stack.append(allocator, DualFrame { a_id: ca, b_id: frame.b_id });
                }
            }
        } else {
            // Descend into the node with larger envelope area first (classic R-tree join heuristic)
            if (na.envelope.area() >= nb.envelope.area()) {
                for (ca of na.children.items) {
                    if (pool_a.nodes.items[ca].envelope.intersects(nb.envelope)) {
                        try stack.append(allocator, DualFrame { a_id: ca, b_id: frame.b_id });
                    }
                }
            } else {
                for (cb of nb.children.items) {
                    if (na.envelope.intersects(pool_b.nodes.items[cb].envelope)) {
                        try stack.append(allocator, DualFrame { a_id: frame.a_id, b_id: cb });
                    }
                }
            }
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Collects all objects in `pool` whose envelopes are completely contained within `envelope`.
pub fn collectInEnvelope2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool2<T>,
    root_id: usize,
    envelope: AABB2,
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

/// Collects all objects in `pool` whose envelopes intersect `envelope`.
pub fn collectIntersectingEnvelope2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool2<T>,
    root_id: usize,
    envelope: AABB2,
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
                if (envelope.intersects(item.envelope())) {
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

/// Collects all objects in `pool` within squared distance `max_dist2` of `center`.
pub fn collectWithinDistance2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool2<T>,
    root_id: usize,
    center: Point2,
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

/// Collects all objects in `pool` containing exact point `point`.
pub fn collectAtPoint2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool2<T>,
    root_id: usize,
    point: Point2,
): ![]T {
    let out: std.ArrayList(T) = .empty;
    errdefer out.deinit(allocator);
    if (root_id == NULL_NODE) return try out.toOwnedSlice(allocator);

    let stack: std.ArrayList(usize) = .empty;
    defer stack.deinit(allocator);
    try stack.append(allocator, root_id);

    while (nid := stack.pop()) {
        const node = &pool.nodes.items[nid];
        if (!node.envelope.containsPoint(point)) continue;
        if (node.isLeaf()) {
            for (item of node.items.items) {
                if (item.containsPoint(point)) {
                    try out.append(allocator, item);
                }
            }
        } else {
            for (cid of node.children.items) {
                if (pool.nodes.items[cid].envelope.containsPoint(point)) {
                    try stack.append(allocator, cid);
                }
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Collects every object stored in `pool` into a freshly allocated slice.
pub fn collectAll2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *const NodePool2<T>,
    root_id: usize,
): ![]T {
    let out: std.ArrayList(T) = .empty;
    errdefer out.deinit(allocator);
    if (root_id == NULL_NODE) return try out.toOwnedSlice(allocator);

    let stack: std.ArrayList(usize) = .empty;
    defer stack.deinit(allocator);
    try stack.append(allocator, root_id);

    while (nid := stack.pop()) {
        const node = &pool.nodes.items[nid];
        if (node.isLeaf()) {
            for (item of node.items.items) {
                try out.append(allocator, item);
            }
        } else {
            for (cid of node.children.items) {
                try stack.append(allocator, cid);
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}
