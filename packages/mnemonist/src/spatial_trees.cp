// Mnemonist 0.40.8 — BKTree, KDTree & VPTree
// Migrated from bk-tree.js, kd-tree.js, vp-tree.js.
// Metric and spatial search trees for discrete string metrics, K-D Euclidean
// spaces, and arbitrary continuous metric spaces.

const std = @import("std");
import { levenshteinDistance, euclideanDistance } from "./utils.cp";

// ============================================================================
// 1. BKTree (bk-tree.js) — Burkhard-Keller Discrete Metric Tree
// ============================================================================

const SP_NONE: usize = std.math.maxInt(usize);

/// Discrete distance function type for BKTree (e.g., Levenshtein distance).
pub type DiscreteMetricFn = fn([]const u8, []const u8) usize;

/// Child edge in a BKTree node keyed by discrete integer distance.
pub struct BKChildEdge {
    distance: usize,
    child: usize,
}

/// Internal node of arena-backed BKTree.
pub struct BKNode {
    item: []const u8,
    children: std.ArrayListUnmanaged(BKChildEdge) = .empty,
}

/// Search match returned by `BKTree.search` or `BKTree.nearest`.
pub struct BKMatch {
    item: []const u8,
    distance: usize,
}

/// Burkhard-Keller (BK) Tree for fast approximate search under any discrete
/// metric satisfying the triangle inequality (defaults to Levenshtein distance).
pub struct BKTree {
    nodes: std.ArrayListUnmanaged(BKNode) = .empty,
    metric: DiscreteMetricFn = levenshteinDistance,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty BKTree with optional custom discrete metric (default: Levenshtein).
    pub static fn init(allocator: std.mem.Allocator, metric: DiscreteMetricFn = levenshteinDistance): BKTree {
        return BKTree{
            nodes: .empty,
            metric: metric,
            allocator: allocator,
        };
    }

    /// Create a BKTree populated from a slice of strings.
    pub static fn fromSlice(
        allocator: std.mem.Allocator,
        items: []const []const u8,
        metric: DiscreteMetricFn = levenshteinDistance,
    ): BKTree! {
        let tree = BKTree.init(allocator, metric);
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            try tree.add(items[i]);
        }
        return tree;
    }

    /// Free all node child arrays and arena.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].children.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
    }

    /// Number of items indexed in the tree.
    pub fn size(): usize {
        return _.nodes.items.len;
    }

    /// Returns true if the tree is empty.
    pub fn isEmpty(): bool {
        return _.nodes.items.len == 0;
    }

    /// Add `item` into the BKTree (ignores exact duplicates at distance 0).
    pub fn add(*_, item: []const u8)! {
        if (_.nodes.items.len == 0) {
            try _.nodes.append(_.allocator, BKNode{
                item: item,
                children: .empty,
            });
            return;
        }

        let cur: usize = 0;
        while (true) {
            const dist = _.metric(item, _.nodes.items[cur].item);
            if (dist == 0) return; // exact duplicate

            let found_child: usize? = null;
            const edges = _.nodes.items[cur].children.items;
            let i: usize = 0;
            while (i < edges.len) : (i += 1) {
                if (edges[i].distance == dist) {
                    found_child = edges[i].child;
                    break;
                }
            }

            if (nxt := found_child) {
                cur = nxt;
            } else {
                const new_idx = _.nodes.items.len;
                try _.nodes.append(_.allocator, BKNode{
                    item: item,
                    children: .empty,
                });
                try _.nodes.items[cur].children.append(_.allocator, BKChildEdge{
                    distance: dist,
                    child: new_idx,
                });
                return;
            }
        }
    }

    /// Search for all indexed items within `max_distance` of `query`.
    /// Results are sorted ascending by distance.
    pub fn search(allocator: std.mem.Allocator, query: []const u8, max_distance: usize): ([]BKMatch)! {
        let out: std.ArrayListUnmanaged(BKMatch) = .empty;
        if (_.nodes.items.len == 0) return try out.toOwnedSlice(allocator);

        let stack: std.ArrayListUnmanaged(usize) = .empty;
        defer stack.deinit(allocator);
        try stack.append(allocator, 0);

        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            const node = _.nodes.items[cur];
            const dist = _.metric(query, node.item);

            if (dist <= max_distance) {
                try out.append(allocator, BKMatch{
                    item: node.item,
                    distance: dist,
                });
            }

            const lo = if (dist > max_distance) dist - max_distance else 0;
            const hi = dist + max_distance;
            const edges = node.children.items;
            let i: usize = 0;
            while (i < edges.len) : (i += 1) {
                if (edges[i].distance >= lo && edges[i].distance <= hi) {
                    try stack.append(allocator, edges[i].child);
                }
            }
        }

        // Sort matches ascending by distance
        let res = try out.toOwnedSlice(allocator);
        let i: usize = 1;
        while (i < res.len) : (i += 1) {
            const key = res[i];
            let j = i;
            while (j > 0 && res[j - 1].distance > key.distance) : (j -= 1) {
                res[j] = res[j - 1];
            }
            res[j] = key;
        }
        return res;
    }

    /// Find the single nearest item to `query`, or null if tree is empty.
    pub fn nearest(allocator: std.mem.Allocator, query: []const u8): BKMatch?! {
        if (_.nodes.items.len == 0) return null;
        let best_dist: usize = std.math.maxInt(usize);
        let best_item: []const u8 = "";

        let stack: std.ArrayListUnmanaged(usize) = .empty;
        defer stack.deinit(allocator);
        try stack.append(allocator, 0);

        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            const node = _.nodes.items[cur];
            const dist = _.metric(query, node.item);
            if (dist < best_dist) {
                best_dist = dist;
                best_item = node.item;
                if (best_dist == 0) break;
            }
            const lo = if (dist > best_dist) dist - best_dist else 0;
            const hi = if (best_dist == std.math.maxInt(usize)) std.math.maxInt(usize) else dist + best_dist;
            const edges = node.children.items;
            let i: usize = 0;
            while (i < edges.len) : (i += 1) {
                if (edges[i].distance >= lo && edges[i].distance <= hi) {
                    try stack.append(allocator, edges[i].child);
                }
            }
        }

        return BKMatch{ item: best_item, distance: best_dist };
    }

    /// Clear all nodes retaining arena capacity.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].children.deinit(_.allocator);
        }
        _.nodes.clearRetainingCapacity();
    }
}

// ============================================================================
// 2. KDTree<V> (kd-tree.js) — K-Dimensional Spatial Partitioning Tree
// ============================================================================

/// A labeled K-dimensional point entry for KDTree<V>.
pub struct KDPoint<V> {
    coords: []const f64,
    value: V,
}

/// Nearest-neighbor query match returned by KDTree<V>.
pub struct KDMatch<V> {
    value: V,
    coords: []const f64,
    distance: f64,
}

/// Internal node of KDTree<V>.
pub struct KDNode<V> {
    point: KDPoint<V>,
    axis: usize = 0,
    left: usize = SP_NONE,
    right: usize = SP_NONE,
}

/// Sort a slice of `KDPoint<V>` ascending along coordinate `axis`.
fn sortKDPointsByAxis(comptime V: type, slice: []KDPoint<V>, axis: usize) {
    const n = slice.len;
    if (n <= 1) return;
    let gap: usize = n >> 1;
    while (gap > 0) : (gap >>= 1) {
        let i: usize = gap;
        while (i < n) : (i += 1) {
            const tmp = slice[i];
            let j = i;
            while (j >= gap && slice[j - gap].coords[axis] > tmp.coords[axis]) : (j -= gap) {
                slice[j] = slice[j - gap];
            }
            slice[j] = tmp;
        }
    }
}

/// Static K-Dimensional Tree for fast Euclidean nearest-neighbor, K-NN,
/// hyper-rectangle range search, and radius search.
pub struct KDTree<V> {
    nodes: std.ArrayListUnmanaged(KDNode<V>) = .empty,
    root: usize = SP_NONE,
    dims: usize = 0,
    count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Build a balanced KDTree from a slice of `KDPoint<V>` with dimensionality `dims`.
    pub static fn init(allocator: std.mem.Allocator, points: []const KDPoint<V>, dims: usize): KDTree<V>! {
        let tree = KDTree<V>{
            nodes: .empty,
            root: SP_NONE,
            dims: dims,
            count: points.len,
            allocator: allocator,
        };
        if (points.len == 0 || dims == 0) return tree;

        let work = try allocator.alloc(KDPoint(V), points.len);
        defer allocator.free(work);
        @memcpy(work, points);

        tree.root = try tree.buildRecursive(work, 0);
        return tree;
    }

    fn buildRecursive(*_, slice: []KDPoint<V>, depth: usize): usize! {
        if (slice.len == 0) return SP_NONE;
        const axis = depth % _.dims;
        sortKDPointsByAxis(V, slice, axis);
        const mid = slice.len >> 1;

        const node_idx = _.nodes.items.len;
        try _.nodes.append(_.allocator, KDNode<V>{
            point: slice[mid],
            axis: axis,
            left: SP_NONE,
            right: SP_NONE,
        });

        const left_idx = if (mid > 0) try _.buildRecursive(slice[0..mid], depth + 1) else SP_NONE;
        const right_idx = if (mid + 1 < slice.len) try _.buildRecursive(slice[mid + 1 ..], depth + 1) else SP_NONE;
        _.nodes.items[node_idx].left = left_idx;
        _.nodes.items[node_idx].right = right_idx;
        return node_idx;
    }

    /// Free the node arena.
    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.root = SP_NONE;
        _.count = 0;
    }

    /// Number of points indexed.
    pub fn size(): usize {
        return _.count;
    }

    /// Number of spatial dimensions K.
    pub fn dimensions(): usize {
        return _.dims;
    }

    /// Squared Euclidean distance between `a` and `b` over `_.dims`.
    fn distSq(a: []const f64, b: []const f64): f64 {
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < _.dims) : (i += 1) {
            const d = a[i] - b[i];
            sum += d * d;
        }
        return sum;
    }

    fn nearestRecursive(
        node_idx: usize,
        query: []const f64,
        best_idx: *usize,
        best_dist_sq: *f64,
    ) {
        if (node_idx == SP_NONE) return;
        const node = _.nodes.items[node_idx];
        const d2 = _.distSq(query, node.point.coords);
        if (d2 < best_dist_sq.*) {
            best_dist_sq.* = d2;
            best_idx.* = node_idx;
        }

        const axis = node.axis;
        const diff = query[axis] - node.point.coords[axis];
        const first = if (diff <= 0.0) node.left else node.right;
        const second = if (diff <= 0.0) node.right else node.left;

        _.nearestRecursive(first, query, best_idx, best_dist_sq);
        if (diff * diff < best_dist_sq.*) {
            _.nearestRecursive(second, query, best_idx, best_dist_sq);
        }
    }

    /// Find the single nearest neighbor to `query` in O(log N) average time.
    pub fn nearestNeighbor(query: []const f64): KDMatch<V>? {
        if (_.root == SP_NONE || query.len < _.dims) return null;
        let best_idx: usize = _.root;
        let best_dist_sq: f64 = std.math.inf(f64);
        _.nearestRecursive(_.root, query, *best_idx, *best_dist_sq);
        const node = _.nodes.items[best_idx];
        return KDMatch<V>{
            value: node.point.value,
            coords: node.point.coords,
            distance: @sqrt(best_dist_sq),
        };
    }

    fn knnRecursive(
        allocator: std.mem.Allocator,
        node_idx: usize,
        query: []const f64,
        k: usize,
        results: *std.ArrayListUnmanaged(KDMatch<V>),
    )! {
        if (node_idx == SP_NONE) return;
        const node = _.nodes.items[node_idx];
        const d2 = _.distSq(query, node.point.coords);
        const dist = @sqrt(d2);

        // Insert into sorted results list capped at `k`
        if (results.items.len < k || dist < results.items[results.items.len - 1].distance) {
            const m_entry = KDMatch<V>{
                value: node.point.value,
                coords: node.point.coords,
                distance: dist,
            };
            if (results.items.len < k) {
                try results.append(allocator, m_entry);
            } else {
                results.items[results.items.len - 1] = m_entry;
            }
            // Bubble into sorted ascending order
            let idx = results.items.len - 1;
            while (idx > 0 && results.items[idx - 1].distance > results.items[idx].distance) : (idx -= 1) {
                const tmp = results.items[idx - 1];
                results.items[idx - 1] = results.items[idx];
                results.items[idx] = tmp;
            }
        }

        const axis = node.axis;
        const diff = query[axis] - node.point.coords[axis];
        const first = if (diff <= 0.0) node.left else node.right;
        const second = if (diff <= 0.0) node.right else node.left;

        try _.knnRecursive(allocator, first, query, k, results);

        const worst_d = if (results.items.len < k) std.math.inf(f64) else results.items[results.items.len - 1].distance;
        if (@abs(diff) <= worst_d) {
            try _.knnRecursive(allocator, second, query, k, results);
        }
    }

    /// Find the `k` nearest neighbors to `query`, sorted ascending by Euclidean distance.
    pub fn kNearestNeighbors(allocator: std.mem.Allocator, k: usize, query: []const f64): ([]KDMatch<V>)! {
        let results: std.ArrayListUnmanaged(KDMatch<V>) = .empty;
        if (_.root == SP_NONE || k == 0 || query.len < _.dims) {
            return try results.toOwnedSlice(allocator);
        }
        try _.knnRecursive(allocator, _.root, query, k, *results);
        return try results.toOwnedSlice(allocator);
    }

    fn radiusRecursive(
        allocator: std.mem.Allocator,
        node_idx: usize,
        query: []const f64,
        radius: f64,
        radius_sq: f64,
        out: *std.ArrayListUnmanaged(KDMatch<V>),
    )! {
        if (node_idx == SP_NONE) return;
        const node = _.nodes.items[node_idx];
        const d2 = _.distSq(query, node.point.coords);
        if (d2 <= radius_sq) {
            try out.append(allocator, KDMatch<V>{
                value: node.point.value,
                coords: node.point.coords,
                distance: @sqrt(d2),
            });
        }
        const axis = node.axis;
        const diff = query[axis] - node.point.coords[axis];
        if (diff - radius <= 0.0) {
            try _.radiusRecursive(allocator, node.left, query, radius, radius_sq, out);
        }
        if (diff + radius >= 0.0) {
            try _.radiusRecursive(allocator, node.right, query, radius, radius_sq, out);
        }
    }

    /// Find all points within Euclidean `radius` of `query`.
    pub fn radiusSearch(allocator: std.mem.Allocator, query: []const f64, radius: f64): ([]KDMatch<V>)! {
        let out: std.ArrayListUnmanaged(KDMatch<V>) = .empty;
        if (_.root == SP_NONE || radius < 0.0 || query.len < _.dims) {
            return try out.toOwnedSlice(allocator);
        }
        try _.radiusRecursive(allocator, _.root, query, radius, radius * radius, *out);
        return try out.toOwnedSlice(allocator);
    }

    fn rangeRecursive(
        allocator: std.mem.Allocator,
        node_idx: usize,
        min_bounds: []const f64,
        max_bounds: []const f64,
        out: *std.ArrayListUnmanaged(KDPoint<V>),
    )! {
        if (node_idx == SP_NONE) return;
        const node = _.nodes.items[node_idx];
        let inside: bool = true;
        let d: usize = 0;
        while (d < _.dims) : (d += 1) {
            const c = node.point.coords[d];
            if (c < min_bounds[d] || c > max_bounds[d]) {
                inside = false;
                break;
            }
        }
        if (inside) {
            try out.append(allocator, node.point);
        }
        const axis = node.axis;
        const coord = node.point.coords[axis];
        if (min_bounds[axis] <= coord) {
            try _.rangeRecursive(allocator, node.left, min_bounds, max_bounds, out);
        }
        if (max_bounds[axis] >= coord) {
            try _.rangeRecursive(allocator, node.right, min_bounds, max_bounds, out);
        }
    }

    /// Find all points inside the axis-aligned bounding box `[min_bounds, max_bounds]`.
    pub fn rangeSearch(
        allocator: std.mem.Allocator,
        min_bounds: []const f64,
        max_bounds: []const f64,
    ): ([]KDPoint<V>)! {
        let out: std.ArrayListUnmanaged(KDPoint<V>) = .empty;
        if (_.root == SP_NONE || min_bounds.len < _.dims || max_bounds.len < _.dims) {
            return try out.toOwnedSlice(allocator);
        }
        try _.rangeRecursive(allocator, _.root, min_bounds, max_bounds, *out);
        return try out.toOwnedSlice(allocator);
    }
}

// ============================================================================
// 3. VPTree<T> (vp-tree.js) — Vantage-Point Metric Tree
// ============================================================================

/// Match returned by `VPTree<T>` queries.
pub struct VPMatch<T> {
    item: T,
    distance: f64,
}

/// Internal node of `VPTree<T>`.
pub struct VPNode<T> {
    item: T,
    threshold: f64 = 0.0,
    left: usize = SP_NONE,  // items with dist <= threshold
    right: usize = SP_NONE, // items with dist > threshold
}

/// Item paired with its distance to a vantage point during construction.
struct VPDistItem<T> {
    item: T,
    dist: f64,
}

/// Vantage-Point Tree for fast K-NN and radius queries in ANY continuous metric
/// space satisfying the triangle inequality.
pub struct VPTree<T> {
    nodes: std.ArrayListUnmanaged(VPNode<T>) = .empty,
    root: usize = SP_NONE,
    count: usize = 0,
    distance_fn: fn(T, T) f64,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Build a VPTree from `items` under metric `distance_fn`.
    pub static fn init(
        allocator: std.mem.Allocator,
        items: []const T,
        distance_fn: fn(T, T) f64,
    ): VPTree<T>! {
        let tree = VPTree<T>{
            nodes: .empty,
            root: SP_NONE,
            count: items.len,
            distance_fn: distance_fn,
            allocator: allocator,
        };
        if (items.len == 0) return tree;

        let work = try allocator.alloc(T, items.len);
        defer allocator.free(work);
        @memcpy(work, items);

        tree.root = try tree.buildRecursive(work);
        return tree;
    }

    fn buildRecursive(*_, slice: []T): usize! {
        if (slice.len == 0) return SP_NONE;
        const vp = slice[0];
        const node_idx = _.nodes.items.len;
        try _.nodes.append(_.allocator, VPNode<T>{
            item: vp,
            threshold: 0.0,
            left: SP_NONE,
            right: SP_NONE,
        });
        if (slice.len == 1) return node_idx;

        let rest = slice[1..];
        let dists = try _.allocator.alloc(VPDistItem(T), rest.len);
        defer _.allocator.free(dists);
        let i: usize = 0;
        while (i < rest.len) : (i += 1) {
            dists[i] = VPDistItem<T>{
                item: rest[i],
                dist: _.distance_fn(vp, rest[i]),
            };
        }

        // Shell sort by distance to vantage point
        let gap: usize = dists.len >> 1;
        while (gap > 0) : (gap >>= 1) {
            let a: usize = gap;
            while (a < dists.len) : (a += 1) {
                const tmp = dists[a];
                let b = a;
                while (b >= gap && dists[b - gap].dist > tmp.dist) : (b -= gap) {
                    dists[b] = dists[b - gap];
                }
                dists[b] = tmp;
            }
        }

        const median = dists.len >> 1;
        const threshold = dists[median].dist;
        _.nodes.items[node_idx].threshold = threshold;

        i = 0;
        while (i < rest.len) : (i += 1) {
            rest[i] = dists[i].item;
        }

        const left_idx = try _.buildRecursive(rest[0..median]);
        const right_idx = try _.buildRecursive(rest[median..]);
        _.nodes.items[node_idx].left = left_idx;
        _.nodes.items[node_idx].right = right_idx;
        return node_idx;
    }

    /// Free the node arena.
    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.root = SP_NONE;
        _.count = 0;
    }

    /// Number of items indexed.
    pub fn size(): usize {
        return _.count;
    }

    fn knnRecursive(
        allocator: std.mem.Allocator,
        node_idx: usize,
        query: T,
        k: usize,
        tau: *f64,
        results: *std.ArrayListUnmanaged(VPMatch<T>),
    )! {
        if (node_idx == SP_NONE) return;
        const node = _.nodes.items[node_idx];
        const dist = _.distance_fn(query, node.item);

        if (dist < tau.*) {
            const m = VPMatch<T>{ item: node.item, distance: dist };
            if (results.items.len < k) {
                try results.append(allocator, m);
            } else {
                results.items[results.items.len - 1] = m;
            }
            let idx = results.items.len - 1;
            while (idx > 0 && results.items[idx - 1].distance > results.items[idx].distance) : (idx -= 1) {
                const tmp = results.items[idx - 1];
                results.items[idx - 1] = results.items[idx];
                results.items[idx] = tmp;
            }
            if (results.items.len == k) {
                tau.* = results.items[k - 1].distance;
            }
        }

        if (node.left == SP_NONE && node.right == SP_NONE) return;

        if (dist < node.threshold) {
            if (dist - tau.* <= node.threshold) {
                try _.knnRecursive(allocator, node.left, query, k, tau, results);
            }
            if (dist + tau.* >= node.threshold) {
                try _.knnRecursive(allocator, node.right, query, k, tau, results);
            }
        } else {
            if (dist + tau.* >= node.threshold) {
                try _.knnRecursive(allocator, node.right, query, k, tau, results);
            }
            if (dist - tau.* <= node.threshold) {
                try _.knnRecursive(allocator, node.left, query, k, tau, results);
            }
        }
    }

    /// Find the `k` nearest neighbors to `query`, sorted ascending by distance.
    pub fn nearestNeighbors(allocator: std.mem.Allocator, k: usize, query: T): ([]VPMatch<T>)! {
        let results: std.ArrayListUnmanaged(VPMatch<T>) = .empty;
        if (_.root == SP_NONE || k == 0) return try results.toOwnedSlice(allocator);
        let tau: f64 = std.math.inf(f64);
        try _.knnRecursive(allocator, _.root, query, k, *tau, *results);
        return try results.toOwnedSlice(allocator);
    }

    fn radiusRecursive(
        allocator: std.mem.Allocator,
        node_idx: usize,
        query: T,
        radius: f64,
        out: *std.ArrayListUnmanaged(VPMatch<T>),
    )! {
        if (node_idx == SP_NONE) return;
        const node = _.nodes.items[node_idx];
        const dist = _.distance_fn(query, node.item);
        if (dist <= radius) {
            try out.append(allocator, VPMatch<T>{ item: node.item, distance: dist });
        }
        if (dist - radius <= node.threshold) {
            try _.radiusRecursive(allocator, node.left, query, radius, out);
        }
        if (dist + radius >= node.threshold) {
            try _.radiusRecursive(allocator, node.right, query, radius, out);
        }
    }

    /// Find all items within `radius` of `query`.
    pub fn neighborsWithinRadius(allocator: std.mem.Allocator, radius: f64, query: T): ([]VPMatch<T>)! {
        let out: std.ArrayListUnmanaged(VPMatch<T>) = .empty;
        if (_.root == SP_NONE || radius < 0.0) return try out.toOwnedSlice(allocator);
        try _.radiusRecursive(allocator, _.root, query, radius, *out);
        return try out.toOwnedSlice(allocator);
    }
}
