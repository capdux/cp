// Cytoscape 2D Spatial Index: Uniform Spatial Hash Grid and Bounding Volume Hierarchy (BVH / R-Tree)
// Enables O(log N) viewport culling, box selection, k-nearest-neighbor queries, and ray-element intersection.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Point, BoundingBox, sqdist, EPSILON } from "./math.cp";
import { hashGridCell } from "./hash.cp";
import { IndexedKey, sortIndexedKeysAsc, absF64 } from "./util.cp";

pub struct SpatialEntry {
    pub id: usize,
    pub box: BoundingBox,
}

pub struct SpatialQueryResult {
    pub ids: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub static fn init(): SpatialQueryResult {
        return SpatialQueryResult{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.ids.deinit();
    }

    pub fn len(): usize {
        return _.ids.items.len;
    }

    pub fn contains(id: usize): bool {
        for (x of _.ids.items) {
            if (x == id) return true;
        }
        return false;
    }
}

/// BVH / R-Tree internal or leaf node for 2D bounding boxes.
pub const NO_BVH_NODE: usize = std.math.maxInt(usize);

pub struct BvhNode {
    pub bounds: BoundingBox = BoundingBox.empty(),
    pub left: usize = NO_BVH_NODE,
    pub right: usize = NO_BVH_NODE,
    pub start: usize = 0,
    pub count: usize = 0,
    pub isLeaf: bool = true,
}

/// 2D Bounding Volume Hierarchy (BVH) supporting fast bulk build, box intersection, point query, and kNN.
pub struct SpatialBvh {
    pub entries: ManagedVec<SpatialEntry> = ManagedVec<SpatialEntry>.init(std.heap.page_allocator),
    pub nodes: ManagedVec<BvhNode> = ManagedVec<BvhNode>.init(std.heap.page_allocator),
    pub rootIdx: usize = NO_BVH_NODE,
    pub maxLeafSize: usize = 8,

    pub static fn init(maxLeafSize: usize): SpatialBvh {
        return SpatialBvh{
            maxLeafSize: if (maxLeafSize >= 2) maxLeafSize else 8,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
        _.nodes.deinit();
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.nodes.clearRetainingCapacity();
        _.rootIdx = NO_BVH_NODE;
    }

    pub fn addEntry(*_, allocator: std.mem.Allocator, id: usize, box: BoundingBox): !void {
        if (box.isEmpty()) return;
        if (_.entries.capacity() == 0 && _.entries.length() == 0) _.entries.alloc = allocator;
        try _.entries.push(SpatialEntry{ id: id, box: box });
    }

    pub fn build(*_, allocator: std.mem.Allocator): !void {
        _.nodes.clearRetainingCapacity();
        if (_.nodes.capacity() == 0 && _.nodes.length() == 0) _.nodes.alloc = allocator;
        _.rootIdx = NO_BVH_NODE;
        if (_.entries.items.len == 0) return;
        _.rootIdx = try _.buildRecursive(allocator, 0, _.entries.items.len);
    }

    fn buildRecursive(*_, allocator: std.mem.Allocator, start: usize, end: usize): !usize {
        let bounds = BoundingBox.empty();
        let centroidBounds = BoundingBox.empty();
        let i = start;
        while (i < end) {
            bounds.includeBox(_.entries.items[i].box);
            const c = _.entries.items[i].box.center();
            centroidBounds.includePoint(c.x, c.y);
            i += 1;
        }

        const count = end - start;
        const nodeIdx = _.nodes.items.len;
        if (_.nodes.capacity() == 0 && _.nodes.length() == 0) _.nodes.alloc = allocator;
        try _.nodes.push(BvhNode{
            bounds: bounds,
            left: NO_BVH_NODE,
            right: NO_BVH_NODE,
            start: start,
            count: count,
            isLeaf: true,
        });

        if (count <= _.maxLeafSize) {
            return nodeIdx;
        }

        // Split along longest centroid extent axis
        const splitX = centroidBounds.w >= centroidBounds.h;
        const splitVal = if (splitX)
            (centroidBounds.x1 + centroidBounds.x2) * 0.5
        else
            (centroidBounds.y1 + centroidBounds.y2) * 0.5;

        // Partition entries[start..end] around splitVal
        let mid = start;
        i = start;
        while (i < end) {
            const c = _.entries.items[i].box.center();
            const coord = if (splitX) c.x else c.y;
            if (coord < splitVal) {
                const tmp = _.entries.items[mid];
                _.entries.items[mid] = _.entries.items[i];
                _.entries.items[i] = tmp;
                mid += 1;
            }
            i += 1;
        }

        // Degenerate split fallback: split evenly in half
        if (mid == start || mid == end) {
            mid = start + count / 2;
        }

        const leftIdx = try _.buildRecursive(allocator, start, mid);
        const rightIdx = try _.buildRecursive(allocator, mid, end);
        _.nodes.items[nodeIdx].left = leftIdx;
        _.nodes.items[nodeIdx].right = rightIdx;
        _.nodes.items[nodeIdx].isLeaf = false;
        return nodeIdx;
    }

    /// Query all entry IDs whose bounding box intersects `queryBox`.
    pub fn queryBox(allocator: std.mem.Allocator, qbox: BoundingBox): !SpatialQueryResult {
        let res = SpatialQueryResult{ ids: ManagedVec<usize>.init(allocator) };
        errdefer res.deinit(allocator);
        if (_.rootIdx == NO_BVH_NODE || qbox.isEmpty()) return res;

        let stack = ManagedVec<usize>.init(allocator);
        try stack.push(_.rootIdx);

        while (stack.items.len > 0) {
            const nIdx = stack.pop() orelse break;
            const node = &_.nodes.items[nIdx];
            if (!node.bounds.intersects(qbox)) continue;

            if (node.isLeaf) {
                let i = node.start;
                const end = node.start + node.count;
                while (i < end) {
                    if (_.entries.items[i].box.intersects(qbox)) {
                        try res.ids.push(_.entries.items[i].id);
                    }
                    i += 1;
                }
            } else {
                if (node.left != NO_BVH_NODE) try stack.push(node.left);
                if (node.right != NO_BVH_NODE) try stack.push(node.right);
            }
        }
        return res;
    }

    /// Query all entry IDs whose bounding box contains point `(x, y)`.
    pub fn queryPoint(allocator: std.mem.Allocator, x: f64, y: f64): !SpatialQueryResult {
        return try _.queryBox(allocator, BoundingBox.fromCoords(x, y, x, y));
    }

    /// Query all entry IDs within `radius` of `center`.
    pub fn queryRadius(allocator: std.mem.Allocator, center: Point, radius: f64): !SpatialQueryResult {
        const qBox = BoundingBox.fromCenter(center.x, center.y, radius * 2.0, radius * 2.0);
        let candidates = try _.queryBox(allocator, qBox);
        defer candidates.deinit(allocator);

        let out = SpatialQueryResult{ ids: ManagedVec<usize>.init(allocator) };
        errdefer out.deinit(allocator);
        const rSq = radius * radius;
        for (id of candidates.ids.items) {
            // Find entry bounding box distance
            for (e of _.entries.items) {
                if (e.id == id) {
                    if (boxPointSqDist(e.box, center) <= rSq) {
                        try out.ids.push(id);
                    }
                    break;
                }
            }
        }
        return out;
    }

    /// Find up to `k` nearest entry IDs to `target` ordered by distance to bounding box.
    pub fn queryKNearest(allocator: std.mem.Allocator, target: Point, k: usize): !ManagedVec<IndexedKey> {
        let out = ManagedVec<IndexedKey>.init(allocator);
        errdefer out.deinit();
        if (k == 0 || _.entries.items.len == 0) return out;

        let all = try unsafe { allocator.alloc(IndexedKey, _.entries.items.len) };
        defer { unsafe { allocator.free(all); } }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            all[i] = IndexedKey{
                index: _.entries.items[i].id,
                key: @sqrt(boxPointSqDist(_.entries.items[i].box, target)),
            };
            i += 1;
        }
        sortIndexedKeysAsc(all);

        const take = @min(k, all.len);
        i = 0;
        while (i < take) {
            try out.push(all[i]);
            i += 1;
        }
        return out;
    }

    /// Query all entry IDs intersected by a finite 2D ray/segment from `p0` to `p1`.
    pub fn queryRaySegment(allocator: std.mem.Allocator, p0: Point, p1: Point): !SpatialQueryResult {
        let res = SpatialQueryResult{ ids: ManagedVec<usize>.init(allocator) };
        errdefer res.deinit(allocator);
        if (_.rootIdx == NO_BVH_NODE) return res;

        let stack = ManagedVec<usize>.init(allocator);
        try stack.push(_.rootIdx);

        while (stack.items.len > 0) {
            const nIdx = stack.pop() orelse break;
            const node = &_.nodes.items[nIdx];
            if (!segmentIntersectsBox(p0, p1, node.bounds)) continue;

            if (node.isLeaf) {
                let i = node.start;
                const end = node.start + node.count;
                while (i < end) {
                    if (segmentIntersectsBox(p0, p1, _.entries.items[i].box)) {
                        try res.ids.push(_.entries.items[i].id);
                    }
                    i += 1;
                }
            } else {
                if (node.left != NO_BVH_NODE) try stack.push(node.left);
                if (node.right != NO_BVH_NODE) try stack.push(node.right);
            }
        }
        return res;
    }

    /// Return tree depth and node statistics for diagnostics.
    pub fn stats(): BvhStats {
        let st = BvhStats{
            totalEntries: _.entries.items.len,
            totalNodes: _.nodes.items.len,
        };
        for (n of _.nodes.items) {
            if (n.isLeaf) st.leafNodes += 1 else st.internalNodes += 1;
        }
        if (_.rootIdx != NO_BVH_NODE) {
            st.maxDepth = _.computeDepth(_.rootIdx);
        }
        return st;
    }

    fn computeDepth(nodeIdx: usize): usize {
        if (nodeIdx == NO_BVH_NODE || nodeIdx >= _.nodes.items.len) return 0;
        const node = &_.nodes.items[nodeIdx];
        if (node.isLeaf) return 1;
        const dl = _.computeDepth(node.left);
        const dr = _.computeDepth(node.right);
        return 1 + @max(dl, dr);
    }
}

pub struct BvhStats {
    pub totalEntries: usize = 0,
    pub totalNodes: usize = 0,
    pub leafNodes: usize = 0,
    pub internalNodes: usize = 0,
    pub maxDepth: usize = 0,
}

/// Squared Euclidean distance from point `p` to axis-aligned bounding box `bb` (0 if inside).
pub fn boxPointSqDist(bb: BoundingBox, p: Point): f64 {
    let dx: f64 = 0.0;
    if (p.x < bb.x1) {
        dx = bb.x1 - p.x;
    } else if (p.x > bb.x2) {
        dx = p.x - bb.x2;
    }
    let dy: f64 = 0.0;
    if (p.y < bb.y1) {
        dy = bb.y1 - p.y;
    } else if (p.y > bb.y2) {
        dy = p.y - bb.y2;
    }
    return dx * dx + dy * dy;
}

/// Slab-method segment-AABB intersection test.
pub fn segmentIntersectsBox(p0: Point, p1: Point, bb: BoundingBox): bool {
    if (bb.isEmpty()) return false;
    let tmin: f64 = 0.0;
    let tmax: f64 = 1.0;
    const dx = p1.x - p0.x;
    const dy = p1.y - p0.y;

    if (absF64(dx) <= EPSILON) {
        if (p0.x < bb.x1 || p0.x > bb.x2) return false;
    } else {
        let tx1 = (bb.x1 - p0.x) / dx;
        let tx2 = (bb.x2 - p0.x) / dx;
        if (tx1 > tx2) {
            const tmp = tx1;
            tx1 = tx2;
            tx2 = tmp;
        }
        if (tx1 > tmin) tmin = tx1;
        if (tx2 < tmax) tmax = tx2;
        if (tmin > tmax) return false;
    }

    if (absF64(dy) <= EPSILON) {
        if (p0.y < bb.y1 || p0.y > bb.y2) return false;
    } else {
        let ty1 = (bb.y1 - p0.y) / dy;
        let ty2 = (bb.y2 - p0.y) / dy;
        if (ty1 > ty2) {
            const tmp = ty1;
            ty1 = ty2;
            ty2 = tmp;
        }
        if (ty1 > tmin) tmin = ty1;
        if (ty2 < tmax) tmax = ty2;
        if (tmin > tmax) return false;
    }

    return true;
}

// ---------------------------------------------------------------------------
// 2D Uniform Spatial Hash Grid (fast O(1) cell lookup for dynamic physics / hit testing)
// ---------------------------------------------------------------------------

pub struct GridBucket {
    pub cellHash: u64,
    pub cx: i32,
    pub cy: i32,
    pub ids: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.ids.deinit();
    }
}

pub struct SpatialHashGrid {
    pub cellSize: f64 = 64.0,
    pub buckets: ManagedVec<GridBucket> = ManagedVec<GridBucket>.init(std.heap.page_allocator),

    pub static fn init(cellSize: f64): SpatialHashGrid {
        return SpatialHashGrid{
            cellSize: if (cellSize > 1.0) cellSize else 64.0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            _.buckets.items[i].deinit(allocator);
            i += 1;
        }
        _.buckets.deinit();
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            _.buckets.items[i].deinit(allocator);
            i += 1;
        }
        _.buckets.clearRetainingCapacity();
    }

    pub fn cellCoord(val: f64): i32 {
        return @as(i32, @intFromFloat(@floor(val / _.cellSize)));
    }

    fn findOrCreateBucket(*_, allocator: std.mem.Allocator, cx: i32, cy: i32): !usize {
        const h = hashGridCell(cx, cy);
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            if (_.buckets.items[i].cellHash == h && _.buckets.items[i].cx == cx && _.buckets.items[i].cy == cy) {
                return i;
            }
            i += 1;
        }
        if (_.buckets.capacity() == 0 && _.buckets.length() == 0) _.buckets.alloc = allocator;
        const idx = _.buckets.items.len;
        try _.buckets.push(GridBucket{
            cellHash: h,
            cx: cx,
            cy: cy,
            ids: ManagedVec<usize>.init(allocator),
        });
        return idx;
    }

    pub fn insertBox(*_, allocator: std.mem.Allocator, id: usize, bb: BoundingBox): !void {
        if (bb.isEmpty()) return;
        const minCx = _.cellCoord(bb.x1);
        const maxCx = _.cellCoord(bb.x2);
        const minCy = _.cellCoord(bb.y1);
        const maxCy = _.cellCoord(bb.y2);

        let cy = minCy;
        while (cy <= maxCy) {
            let cx = minCx;
            while (cx <= maxCx) {
                const bIdx = try _.findOrCreateBucket(allocator, cx, cy);
                try _.buckets.items[bIdx].ids.push(id);
                cx += 1;
            }
            cy += 1;
        }
    }

    pub fn queryBox(allocator: std.mem.Allocator, bb: BoundingBox): !SpatialQueryResult {
        let res = SpatialQueryResult{ ids: ManagedVec<usize>.init(allocator) };
        errdefer res.deinit(allocator);
        if (bb.isEmpty()) return res;

        const minCx = _.cellCoord(bb.x1);
        const maxCx = _.cellCoord(bb.x2);
        const minCy = _.cellCoord(bb.y1);
        const maxCy = _.cellCoord(bb.y2);

        let cy = minCy;
        while (cy <= maxCy) {
            let cx = minCx;
            while (cx <= maxCx) {
                const h = hashGridCell(cx, cy);
                for (b of _.buckets.items) {
                    if (b.cellHash == h && b.cx == cx && b.cy == cy) {
                        for (id of b.ids.items) {
                            if (!res.contains(id)) {
                                try res.ids.push(id);
                            }
                        }
                        break;
                    }
                }
                cx += 1;
            }
            cy += 1;
        }
        return res;
    }
}
