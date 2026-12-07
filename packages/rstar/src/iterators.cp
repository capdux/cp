// Lazy stateful stack-based spatial iterators mirroring `rstar/src/algorithm/iterators.rs`:
// `RTreeIter2<T>`, `LocateInEnvelopeIter2<T>`, `LocateIntersectingIter2<T>`,
// `LocateWithinDistanceIter2<T>`, `LocateAtPointIter2<T>`.

const std = @import("std");
import { Point2 } from "./point.cp";
import { AABB2 } from "./aabb.cp";
import { NodePool2, NULL_NODE } from "./node.cp";

/// Internal traversal stack frame for lazy R*-tree iterators (zero heap allocation up to depth 64).
struct IterFrame {
    node_id: usize,
    child_idx: usize,
}

/// Lazy iterator yielding every object stored in an `RTree2<T>` without allocating an intermediate slice.
pub struct RTreeIter2<T> {
    pool: *const NodePool2<T>,
    stack: [64]IterFrame,
    depth: usize,

    pub static fn init(pool: *const NodePool2<T>, root_id: usize): RTreeIter2<T> {
        let it = RTreeIter2<T> {
            pool: pool,
            stack: undefined,
            depth: 0,
        };
        if (root_id != NULL_NODE and pool.nodes.items[root_id].entryCount() > 0) {
            it.stack[0] = IterFrame { node_id: root_id, child_idx: 0 };
            it.depth = 1;
        }
        return it;
    }

    /// Returns the next object in depth-first order, or `null` when exhausted.
    pub fn next(*_): T? {
        while (_.depth > 0) {
            let top = &_.stack[_.depth - 1];
            const node = &_.pool.nodes.items[top.node_id];
            if (node.isLeaf()) {
                if (top.child_idx < node.items.items.len) {
                    const item = node.items.items[top.child_idx];
                    top.child_idx += 1;
                    return item;
                }
                _.depth -= 1;
            } else {
                if (top.child_idx < node.children.items.len) {
                    const cid = node.children.items[top.child_idx];
                    top.child_idx += 1;
                    std.debug.assert(_.depth < 64);
                    _.stack[_.depth] = IterFrame { node_id: cid, child_idx: 0 };
                    _.depth += 1;
                } else {
                    _.depth -= 1;
                }
            }
        }
        return null;
    }

    /// Consumes the remaining iterator and returns the count of yielded objects.
    pub fn count(*_): usize {
        let n: usize = 0;
        while (item := _.next()) {
            * = item;
            n += 1;
        }
        return n;
    }
}

/// Lazy iterator yielding all objects whose envelopes are completely contained within `target`.
pub struct LocateInEnvelopeIter2<T> {
    pool: *const NodePool2<T>,
    target: AABB2,
    stack: [64]IterFrame,
    depth: usize,

    pub static fn init(pool: *const NodePool2<T>, root_id: usize, target: AABB2): LocateInEnvelopeIter2<T> {
        let it = LocateInEnvelopeIter2<T> {
            pool: pool,
            target: target,
            stack: undefined,
            depth: 0,
        };
        if (root_id != NULL_NODE and pool.nodes.items[root_id].envelope.intersects(target)) {
            it.stack[0] = IterFrame { node_id: root_id, child_idx: 0 };
            it.depth = 1;
        }
        return it;
    }

    pub fn next(*_): T? {
        while (_.depth > 0) {
            let top = &_.stack[_.depth - 1];
            const node = &_.pool.nodes.items[top.node_id];
            if (node.isLeaf()) {
                while (top.child_idx < node.items.items.len) {
                    const item = node.items.items[top.child_idx];
                    top.child_idx += 1;
                    if (_.target.containsEnvelope(item.envelope())) {
                        return item;
                    }
                }
                _.depth -= 1;
            } else {
                let pushed = false;
                while (top.child_idx < node.children.items.len) {
                    const cid = node.children.items[top.child_idx];
                    top.child_idx += 1;
                    if (_.pool.nodes.items[cid].envelope.intersects(_.target)) {
                        std.debug.assert(_.depth < 64);
                        _.stack[_.depth] = IterFrame { node_id: cid, child_idx: 0 };
                        _.depth += 1;
                        pushed = true;
                        break;
                    }
                }
                if (!pushed) _.depth -= 1;
            }
        }
        return null;
    }
}

/// Lazy iterator yielding all objects whose envelopes intersect `target`.
pub struct LocateIntersectingIter2<T> {
    pool: *const NodePool2<T>,
    target: AABB2,
    stack: [64]IterFrame,
    depth: usize,

    pub static fn init(pool: *const NodePool2<T>, root_id: usize, target: AABB2): LocateIntersectingIter2<T> {
        let it = LocateIntersectingIter2<T> {
            pool: pool,
            target: target,
            stack: undefined,
            depth: 0,
        };
        if (root_id != NULL_NODE and pool.nodes.items[root_id].envelope.intersects(target)) {
            it.stack[0] = IterFrame { node_id: root_id, child_idx: 0 };
            it.depth = 1;
        }
        return it;
    }

    pub fn next(*_): T? {
        while (_.depth > 0) {
            let top = &_.stack[_.depth - 1];
            const node = &_.pool.nodes.items[top.node_id];
            if (node.isLeaf()) {
                while (top.child_idx < node.items.items.len) {
                    const item = node.items.items[top.child_idx];
                    top.child_idx += 1;
                    if (_.target.intersects(item.envelope())) {
                        return item;
                    }
                }
                _.depth -= 1;
            } else {
                let pushed = false;
                while (top.child_idx < node.children.items.len) {
                    const cid = node.children.items[top.child_idx];
                    top.child_idx += 1;
                    if (_.pool.nodes.items[cid].envelope.intersects(_.target)) {
                        std.debug.assert(_.depth < 64);
                        _.stack[_.depth] = IterFrame { node_id: cid, child_idx: 0 };
                        _.depth += 1;
                        pushed = true;
                        break;
                    }
                }
                if (!pushed) _.depth -= 1;
            }
        }
        return null;
    }
}

/// Lazy iterator yielding all objects within squared Euclidean distance `max_dist2` of `center`.
pub struct LocateWithinDistanceIter2<T> {
    pool: *const NodePool2<T>,
    center: Point2,
    max_dist2: f64,
    stack: [64]IterFrame,
    depth: usize,

    pub static fn init(
        pool: *const NodePool2<T>,
        root_id: usize,
        center: Point2,
        max_dist2: f64,
    ): LocateWithinDistanceIter2<T> {
        let it = LocateWithinDistanceIter2<T> {
            pool: pool,
            center: center,
            max_dist2: max_dist2,
            stack: undefined,
            depth: 0,
        };
        if (root_id != NULL_NODE and pool.nodes.items[root_id].envelope.distance2(center) <= max_dist2) {
            it.stack[0] = IterFrame { node_id: root_id, child_idx: 0 };
            it.depth = 1;
        }
        return it;
    }

    pub fn next(*_): T? {
        while (_.depth > 0) {
            let top = &_.stack[_.depth - 1];
            const node = &_.pool.nodes.items[top.node_id];
            if (node.isLeaf()) {
                while (top.child_idx < node.items.items.len) {
                    const item = node.items.items[top.child_idx];
                    top.child_idx += 1;
                    if (item.distance2(_.center) <= _.max_dist2) {
                        return item;
                    }
                }
                _.depth -= 1;
            } else {
                let pushed = false;
                while (top.child_idx < node.children.items.len) {
                    const cid = node.children.items[top.child_idx];
                    top.child_idx += 1;
                    if (_.pool.nodes.items[cid].envelope.distance2(_.center) <= _.max_dist2) {
                        std.debug.assert(_.depth < 64);
                        _.stack[_.depth] = IterFrame { node_id: cid, child_idx: 0 };
                        _.depth += 1;
                        pushed = true;
                        break;
                    }
                }
                if (!pushed) _.depth -= 1;
            }
        }
        return null;
    }
}

/// Lazy iterator yielding all objects containing the exact query point `point`.
pub struct LocateAtPointIter2<T> {
    pool: *const NodePool2<T>,
    point: Point2,
    stack: [64]IterFrame,
    depth: usize,

    pub static fn init(pool: *const NodePool2<T>, root_id: usize, point: Point2): LocateAtPointIter2<T> {
        let it = LocateAtPointIter2<T> {
            pool: pool,
            point: point,
            stack: undefined,
            depth: 0,
        };
        if (root_id != NULL_NODE and pool.nodes.items[root_id].envelope.containsPoint(point)) {
            it.stack[0] = IterFrame { node_id: root_id, child_idx: 0 };
            it.depth = 1;
        }
        return it;
    }

    pub fn next(*_): T? {
        while (_.depth > 0) {
            let top = &_.stack[_.depth - 1];
            const node = &_.pool.nodes.items[top.node_id];
            if (node.isLeaf()) {
                while (top.child_idx < node.items.items.len) {
                    const item = node.items.items[top.child_idx];
                    top.child_idx += 1;
                    if (item.containsPoint(_.point)) {
                        return item;
                    }
                }
                _.depth -= 1;
            } else {
                let pushed = false;
                while (top.child_idx < node.children.items.len) {
                    const cid = node.children.items[top.child_idx];
                    top.child_idx += 1;
                    if (_.pool.nodes.items[cid].envelope.containsPoint(_.point)) {
                        std.debug.assert(_.depth < 64);
                        _.stack[_.depth] = IterFrame { node_id: cid, child_idx: 0 };
                        _.depth += 1;
                        pushed = true;
                        break;
                    }
                }
                if (!pushed) _.depth -= 1;
            }
        }
        return null;
    }
}
