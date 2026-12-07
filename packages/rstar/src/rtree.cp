// Core 2D R*-tree (`RTree2<T>`) mirroring `rstar/src/rtree.rs`.

const std = @import("std");
import { Point2 } from "./point.cp";
import { AABB2 } from "./aabb.cp";
import { RTreeParams, InsertionStrategy } from "./params.cp";
import { NodePool2, NULL_NODE } from "./node.cp";
import {
    chooseSubtree2,
    splitLeafNode2,
    splitParentNode2,
    extractFarthestLeafItems2,
} from "./rstar_algo.cp";
import {
    removeAtPointRecursive2,
    removeByEnvelopeRecursive2,
    drainIntersectingRecursive2,
} from "./removal.cp";
import {
    NearestResult2,
    NearestNeighborIter2,
    nearestNeighborDfs2,
    kNearestNeighbors2,
} from "./nearest_neighbor.cp";
import { bulkLoadSequential2 } from "./bulk_load.cp";
import {
    IntersectionPair,
    collectIntersectionsWithOtherTree2,
    collectInEnvelope2,
    collectIntersectingEnvelope2,
    collectWithinDistance2,
    collectAtPoint2,
    collectAll2,
} from "./intersection_iter.cp";

/// 2D R*-tree spatial index storing objects of type `T`.
///
/// Any type `T` implementing:
/// - `envelope(): AABB2`
/// - `distance2(Point2): f64`
/// - `containsPoint(Point2): bool`
/// can be stored directly in `RTree2<T>` (e.g. `PointObject2`, `Line2`, `Rectangle2`,
/// `PointWithData<D>`, `GeomWithData<G, D>`, `CachedEnvelope<G>`, `ObjectRef2`).
pub struct RTree2<T> {
    pub pool: NodePool2<T>,
    pub root_id: usize,
    pub count: usize,
    pub params: RTreeParams,
    allocator: std.mem.Allocator,

    /// Creates an empty 2D R*-tree with default R*-tree parameters (`min=3, max=6, reinsert=2`).
    pub static fn init(allocator: std.mem.Allocator): RTree2<T> {
        return RTree2<T>.initWithParams(allocator, RTreeParams.defaultParams());
    }

    /// Creates an empty 2D R*-tree with custom `RTreeParams`.
    pub static fn initWithParams(allocator: std.mem.Allocator, params: RTreeParams): RTree2<T> {
        return RTree2<T> {
            pool: NodePool2(T).init(),
            root_id: NULL_NODE,
            count: 0,
            params: params.sanitized(),
            allocator: allocator,
        };
    }

    /// Constructs a tightly packed 2D R*-tree from a slice of objects in `O(n log n)` time
    /// using OMT/STR bulk loading (`rstar::RTree::bulk_load`).
    pub static fn bulkLoad(allocator: std.mem.Allocator, objects: []const T): !RTree2<T> {
        return try RTree2<T>.bulkLoadWithParams(allocator, objects, RTreeParams.defaultParams());
    }

    /// Constructs a bulk-loaded 2D R*-tree with custom `RTreeParams`.
    pub static fn bulkLoadWithParams(
        allocator: std.mem.Allocator,
        objects: []const T,
        params: RTreeParams,
    ): !RTree2<T> {
        let tree = RTree2<T>.initWithParams(allocator, params);
        errdefer tree.deinit();
        if (objects.len > 0) {
            tree.root_id = try bulkLoadSequential2(T, allocator, &tree.pool, objects, tree.params);
            tree.count = objects.len;
        }
        return tree;
    }

    /// Frees all memory owned by this R*-tree.
    pub fn deinit(*_) {
        _.pool.deinit(_.allocator);
        _.root_id = NULL_NODE;
        _.count = 0;
    }

    /// Returns the number of spatial objects stored in the tree.
    pub fn size(): usize {
        return _.count;
    }

    /// Returns true if the tree contains no objects.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the bounding envelope of the entire tree, or `null` if empty.
    pub fn rootEnvelope(): AABB2? {
        if (_.root_id == NULL_NODE or _.count == 0) return null;
        return _.pool.nodes.items[_.root_id].envelope;
    }

    /// Clears all elements from the tree while retaining pool allocations.
    pub fn clear(*_) {
        _.pool.clear();
        _.root_id = NULL_NODE;
        _.count = 0;
    }

    /// Inserts a spatial object into the R*-tree, performing Beckmann et al. forced reinsertion
    /// and margin/overlap-minimizing splits as needed.
    pub fn insert(*_, object: T): !void {
        let reinsert_queue: std.ArrayList(T) = .empty;
        defer reinsert_queue.deinit(_.allocator);

        try _.insertOne(object, true, &reinsert_queue);
        _.count += 1;

        // Reinsert any entries evicted during forced reinsertion (with reinsertion disabled to guarantee termination)
        while (evicted := reinsert_queue.pop()) {
            try _.insertOne(evicted, false, &reinsert_queue);
        }
    }

    fn insertOne(*_, object: T, allow_reinsert: bool, reinsert_queue: *std.ArrayList(T)): !void {
        if (_.root_id == NULL_NODE) {
            _.root_id = try _.pool.allocNode(_.allocator, .Leaf);
        }

        // Descend from root to target leaf, recording ancestor path
        let path: [64]usize = undefined;
        let path_len: usize = 0;
        let cur = _.root_id;
        const obj_env = object.envelope();

        while (!_.pool.nodes.items[cur].isLeaf()) {
            std.debug.assert(path_len < 64);
            path[path_len] = cur;
            path_len += 1;
            cur = chooseSubtree2(T, &_.pool, cur, obj_env);
        }

        // Insert into leaf
        try _.pool.nodes.items[cur].items.append(_.allocator, object);
        _.pool.nodes.items[cur].envelope.merge(obj_env);

        // Handle leaf overflow
        let new_sibling: usize = NULL_NODE;
        if (_.pool.nodes.items[cur].items.items.len > _.params.max_size) {
            if (allow_reinsert and
                _.params.strategy == .RStar and
                _.params.reinsertion_count > 0 and
                cur != _.root_id)
            {
                try extractFarthestLeafItems2(
                    T,
                    _.allocator,
                    &_.pool,
                    cur,
                    _.params.reinsertion_count,
                    reinsert_queue,
                );
            } else {
                new_sibling = try splitLeafNode2(T, _.allocator, &_.pool, cur, _.params);
            }
        }

        // Propagate splits and envelope updates upward along path
        let depth_idx = path_len;
        while (depth_idx > 0) {
            depth_idx -= 1;
            const parent_id = path[depth_idx];
            if (new_sibling != NULL_NODE) {
                try _.pool.nodes.items[parent_id].children.append(_.allocator, new_sibling);
                if (_.pool.nodes.items[parent_id].children.items.len > _.params.max_size) {
                    new_sibling = try splitParentNode2(T, _.allocator, &_.pool, parent_id, _.params);
                } else {
                    _.pool.recomputeEnvelope(parent_id);
                    new_sibling = NULL_NODE;
                }
            } else {
                _.pool.recomputeEnvelope(parent_id);
            }
        }

        // If root itself split, grow tree height by 1
        if (new_sibling != NULL_NODE) {
            const new_root = try _.pool.allocNode(_.allocator, .Parent);
            try _.pool.nodes.items[new_root].children.append(_.allocator, _.root_id);
            try _.pool.nodes.items[new_root].children.append(_.allocator, new_sibling);
            _.pool.recomputeEnvelope(new_root);
            _.root_id = new_root;
        }
    }

    fn condenseRootAndReinsertOrphans(*_, orphans: *std.ArrayList(T)): !void {
        // Collapse root if it is a parent with 0 or 1 child
        while (_.root_id != NULL_NODE and !_.pool.nodes.items[_.root_id].isLeaf()) {
            const n_children = _.pool.nodes.items[_.root_id].children.items.len;
            if (n_children == 0) {
                const old_root = _.root_id;
                _.root_id = NULL_NODE;
                try _.pool.freeNode(_.allocator, old_root);
                break;
            } else if (n_children == 1) {
                const old_root = _.root_id;
                const only_child = _.pool.nodes.items[old_root].children.items[0];
                _.root_id = only_child;
                try _.pool.freeNode(_.allocator, old_root);
            } else {
                break;
            }
        }
        if (_.root_id != NULL_NODE and _.pool.nodes.items[_.root_id].isLeaf() and
            _.pool.nodes.items[_.root_id].items.items.len == 0)
        {
            const old_root = _.root_id;
            _.root_id = NULL_NODE;
            try _.pool.freeNode(_.allocator, old_root);
        }

        // Reinsert all orphaned items from underflowing subtrees
        let dummy_reinsert: std.ArrayList(T) = .empty;
        defer dummy_reinsert.deinit(_.allocator);
        while (orphan := orphans.pop()) {
            try _.insertOne(orphan, false, &dummy_reinsert);
        }
    }

    /// Removes and returns the first object containing `point`, or `null` if none exists.
    pub fn removeAtPoint(*_, point: Point2): !T? {
        if (_.root_id == NULL_NODE) return null;
        let orphans: std.ArrayList(T) = .empty;
        defer orphans.deinit(_.allocator);
        const res = try removeAtPointRecursive2(
            T,
            _.allocator,
            &_.pool,
            _.root_id,
            point,
            _.params,
            true,
            &orphans,
        );
        if (res.removed != null) {
            _.count -= 1;
            try _.condenseRootAndReinsertOrphans(&orphans);
        }
        return res.removed;
    }

    /// Removes and returns the first object whose envelope equals `target_env`, or `null`.
    pub fn removeByEnvelope(*_, target_env: AABB2): !T? {
        if (_.root_id == NULL_NODE) return null;
        let orphans: std.ArrayList(T) = .empty;
        defer orphans.deinit(_.allocator);
        const res = try removeByEnvelopeRecursive2(
            T,
            _.allocator,
            &_.pool,
            _.root_id,
            target_env,
            _.params,
            true,
            &orphans,
        );
        if (res.removed != null) {
            _.count -= 1;
            try _.condenseRootAndReinsertOrphans(&orphans);
        }
        return res.removed;
    }

    /// Removes and returns all objects whose envelopes intersect `target_env`.
    /// Caller owns the returned slice and must free it with `allocator.free(...)`.
    pub fn drainInEnvelopeIntersecting(*_, allocator: std.mem.Allocator, target_env: AABB2): ![]T {
        let drained: std.ArrayList(T) = .empty;
        errdefer drained.deinit(allocator);
        if (_.root_id == NULL_NODE) return try drained.toOwnedSlice(allocator);

        let orphans: std.ArrayList(T) = .empty;
        defer orphans.deinit(_.allocator);

        * = try drainIntersectingRecursive2(
            T,
            _.allocator,
            &_.pool,
            _.root_id,
            target_env,
            _.params,
            true,
            &drained,
            &orphans,
        );
        _.count -= drained.items.len;
        try _.condenseRootAndReinsertOrphans(&orphans);
        return try drained.toOwnedSlice(allocator);
    }

    /// Returns the first object containing `point`, or `null` if none exists.
    pub fn locateAtPoint(point: Point2): T? {
        if (_.root_id == NULL_NODE) return null;
        return _.locateAtPointInNode(_.root_id, point);
    }

    fn locateAtPointInNode(node_id: usize, point: Point2): T? {
        const node = &_.pool.nodes.items[node_id];
        if (!node.envelope.containsPoint(point)) return null;
        if (node.isLeaf()) {
            for (item of node.items.items) {
                if (item.containsPoint(point)) return item;
            }
            return null;
        }
        for (cid of node.children.items) {
            if (found := _.locateAtPointInNode(cid, point)) {
                return found;
            }
        }
        return null;
    }

    /// Returns all objects containing `point`. Caller owns returned slice.
    pub fn locateAllAtPoint(allocator: std.mem.Allocator, point: Point2): ![]T {
        return try collectAtPoint2(T, allocator, &_.pool, _.root_id, point);
    }

    /// Returns all objects whose envelopes are completely contained within `envelope`.
    pub fn locateInEnvelope(allocator: std.mem.Allocator, envelope: AABB2): ![]T {
        return try collectInEnvelope2(T, allocator, &_.pool, _.root_id, envelope);
    }

    /// Returns all objects whose envelopes intersect `envelope`.
    pub fn locateInEnvelopeIntersecting(allocator: std.mem.Allocator, envelope: AABB2): ![]T {
        return try collectIntersectingEnvelope2(T, allocator, &_.pool, _.root_id, envelope);
    }

    /// Returns all objects within squared Euclidean distance `max_dist2` of `center`.
    pub fn locateWithinDistance(allocator: std.mem.Allocator, center: Point2, max_dist2: f64): ![]T {
        return try collectWithinDistance2(T, allocator, &_.pool, _.root_id, center, max_dist2);
    }

    /// Returns all objects stored in the tree. Caller owns returned slice.
    pub fn toSlice(allocator: std.mem.Allocator): ![]T {
        return try collectAll2(T, allocator, &_.pool, _.root_id);
    }

    /// Returns the single nearest neighbor to `query_point` (zero heap allocation), or `null` if empty.
    pub fn nearestNeighbor(query_point: Point2): T? {
        if (_.root_id == NULL_NODE or _.count == 0) return null;
        let best_obj: T? = null;
        let best_dist2: f64 = std.math.inf(f64);
        nearestNeighborDfs2(T, &_.pool, _.root_id, query_point, &best_obj, &best_dist2);
        return best_obj;
    }

    /// Returns the single nearest neighbor paired with its squared distance, or `null` if empty.
    pub fn nearestNeighborWithDist2(query_point: Point2): NearestResult2<T>? {
        if (_.root_id == NULL_NODE or _.count == 0) return null;
        let best_obj: T? = null;
        let best_dist2: f64 = std.math.inf(f64);
        nearestNeighborDfs2(T, &_.pool, _.root_id, query_point, &best_obj, &best_dist2);
        if (obj := best_obj) {
            return NearestResult2<T> { object: obj, distance2: best_dist2 };
        }
        return null;
    }

    /// Returns the `k` nearest neighbors to `query_point` sorted by ascending squared distance.
    pub fn nearestNeighbors(allocator: std.mem.Allocator, query_point: Point2, k: usize): ![]NearestResult2<T> {
        return try kNearestNeighbors2(T, allocator, &_.pool, _.root_id, query_point, k);
    }

    /// Returns a lazy incremental nearest-neighbor iterator yielding objects by ascending distance.
    pub fn nearestNeighborIter(allocator: std.mem.Allocator, query_point: Point2): !NearestNeighborIter2<T> {
        return try NearestNeighborIter2(T).init(allocator, &_.pool, _.root_id, query_point);
    }

    /// Finds, removes, and returns the nearest neighbor to `query_point`, or `null` if empty.
    pub fn popNearestNeighbor(*_, query_point: Point2): !T? {
        if (nn := _.nearestNeighbor(query_point)) {
            return try _.removeByEnvelope(nn.envelope());
        }
        return null;
    }

    /// Performs a dual-tree spatial join, returning all pairs `(a, b)` with intersecting envelopes.
    pub fn intersectionCandidatesWithOtherTree(
        comptime U: type,
        allocator: std.mem.Allocator,
        other: *const RTree2<U>,
    ): ![]IntersectionPair<T, U> {
        return try collectIntersectionsWithOtherTree2(
            T,
            U,
            allocator,
            &_.pool,
            _.root_id,
            &other.pool,
            other.root_id,
        );
    }

    /// Returns the height/depth of the tree (`0` if empty, `1` if root is a leaf).
    pub fn depth(): usize {
        if (_.root_id == NULL_NODE) return 0;
        let d: usize = 1;
        let cur = _.root_id;
        while (!_.pool.nodes.items[cur].isLeaf()) {
            cur = _.pool.nodes.items[cur].children.items[0];
            d += 1;
        }
        return d;
    }

    /// Verifies structural R*-tree invariants (envelope containment & exact element count).
    pub fn validateInvariants(): bool {
        if (_.root_id == NULL_NODE) return _.count == 0;
        let total: usize = 0;
        if (!_.validateSubtree(_.root_id, &total)) return false;
        return total == _.count;
    }

    fn validateSubtree(node_id: usize, total_out: *usize): bool {
        const node = &_.pool.nodes.items[node_id];
        if (node.isLeaf()) {
            for (item of node.items.items) {
                if (!node.envelope.containsEnvelope(item.envelope())) return false;
                total_out.* += 1;
            }
            return true;
        }
        for (cid of node.children.items) {
            if (!node.envelope.containsEnvelope(_.pool.nodes.items[cid].envelope)) return false;
            if (!_.validateSubtree(cid, total_out)) return false;
        }
        return true;
    }
}
