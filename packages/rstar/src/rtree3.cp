// 3D R*-tree (`RTree3<T>`) supporting 3D spatial indexing, range queries, and nearest neighbor search.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Point3 } from "./point.cp";
import { AABB3 } from "./aabb.cp";
import { RTreeParams } from "./params.cp";
import { NodePool3, NULL_NODE } from "./node.cp";

/// Entry descriptor for 3D R*-tree split axis/index selection.
pub struct SplitEntry3 {
    pub index: usize,
    pub env: AABB3,
    pub sort_key: f64,
    pub tie_key: f64,
}

fn sortSplitEntries3(entries: *[]SplitEntry3) {
    let i: usize = 1;
    while (i < entries.len) {
        const key = entries[i];
        let j: usize = i;
        while (j > 0 and (entries[j - 1].sort_key > key.sort_key or
            (entries[j - 1].sort_key == key.sort_key and entries[j - 1].tie_key > key.tie_key)))
        {
            entries[j] = entries[j - 1];
            j -= 1;
        }
        entries[j] = key;
        i += 1;
    }
}

fn mergedEnvelope3(entries: []const SplitEntry3, start: usize, end: usize): AABB3 {
    let box = AABB3.newEmpty();
    for (i of start..end) {
        box.merge(entries[i].env);
    }
    return box;
}

/// Computes the R*-tree split across 3 axes (X, Y, Z) minimizing margin sum then overlap/volume.
pub fn computeRStarSplit3(entries: []const SplitEntry3, work_ptr: *[]SplitEntry3, min_size: usize): usize {
    const n = entries.len;
    const max_split = n - min_size;

    let best_axis: usize = 0;
    let best_margin_sum: f64 = std.math.inf(f64);
    for (axis of 0..3) {
        let margin_sum: f64 = 0.0;
        for (by_upper of 0..2) {
            for (k of 0..n) {
                let item = entries[k];
                if (by_upper == 0) {
                    item.sort_key = entries[k].env.lower.nth(@intCast(axis));
                    item.tie_key = entries[k].env.upper.nth(@intCast(axis));
                } else {
                    item.sort_key = entries[k].env.upper.nth(@intCast(axis));
                    item.tie_key = entries[k].env.lower.nth(@intCast(axis));
                }
                work_ptr[k] = item;
            }
            sortSplitEntries3(work_ptr);
            let s = min_size;
            while (s <= max_split) {
                margin_sum += mergedEnvelope3(work_ptr[0..n], 0, s).margin() +
                    mergedEnvelope3(work_ptr[0..n], s, n).margin();
                s += 1;
            }
        }
        if (margin_sum < best_margin_sum) {
            best_margin_sum = margin_sum;
            best_axis = @intCast(axis);
        }
    }

    let best_by_upper: bool = false;
    let best_split: usize = min_size;
    let best_overlap: f64 = std.math.inf(f64);
    let best_vol: f64 = std.math.inf(f64);
    for (by_upper of 0..2) {
        for (k of 0..n) {
            let item = entries[k];
            if (by_upper == 0) {
                item.sort_key = entries[k].env.lower.nth(best_axis);
                item.tie_key = entries[k].env.upper.nth(best_axis);
            } else {
                item.sort_key = entries[k].env.upper.nth(best_axis);
                item.tie_key = entries[k].env.lower.nth(best_axis);
            }
            work_ptr[k] = item;
        }
        sortSplitEntries3(work_ptr);
        let s = min_size;
        while (s <= max_split) {
            const g1 = mergedEnvelope3(work_ptr[0..n], 0, s);
            const g2 = mergedEnvelope3(work_ptr[0..n], s, n);
            const ov = g1.intersectionVolume(g2);
            const vol = g1.volume() + g2.volume();
            if (ov < best_overlap or (ov == best_overlap and vol < best_vol)) {
                best_overlap = ov;
                best_vol = vol;
                best_split = s;
                best_by_upper = (by_upper == 1);
            }
            s += 1;
        }
    }

    for (k of 0..n) {
        let item = entries[k];
        if (!best_by_upper) {
            item.sort_key = entries[k].env.lower.nth(best_axis);
            item.tie_key = entries[k].env.upper.nth(best_axis);
        } else {
            item.sort_key = entries[k].env.upper.nth(best_axis);
            item.tie_key = entries[k].env.lower.nth(best_axis);
        }
        work_ptr[k] = item;
    }
    sortSplitEntries3(work_ptr);
    return best_split;
}

/// 3D R*-tree spatial index storing objects `T` with `envelope(): AABB3`,
/// `distance2(Point3): f64`, and `containsPoint(Point3): bool`.
pub struct RTree3<T> {
    pub pool: NodePool3<T>,
    pub root_id: usize,
    pub count: usize,
    pub params: RTreeParams,
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): RTree3<T> {
        return RTree3<T> {
            pool: NodePool3(T).init(),
            root_id: NULL_NODE,
            count: 0,
            params: RTreeParams.defaultParams(),
            allocator: allocator,
        };
    }

    pub static fn initWithParams(allocator: std.mem.Allocator, params: RTreeParams): RTree3<T> {
        return RTree3<T> {
            pool: NodePool3(T).init(),
            root_id: NULL_NODE,
            count: 0,
            params: params.sanitized(),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.pool.deinit(_.allocator);
        _.root_id = NULL_NODE;
        _.count = 0;
    }

    pub fn size(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn rootEnvelope(): AABB3? {
        if (_.root_id == NULL_NODE or _.count == 0) return null;
        return _.pool.nodes.items[_.root_id].envelope;
    }

    fn chooseSubtree(parent_id: usize, target_env: AABB3): usize {
        const children = _.pool.nodes.items[parent_id].children.items;
        let best_idx: usize = 0;
        let best_enl: f64 = std.math.inf(f64);
        let best_vol: f64 = std.math.inf(f64);
        for (i of 0..children.len) {
            const cenv = _.pool.nodes.items[children[i]].envelope;
            const vol = cenv.volume();
            const enl = cenv.enlargement(target_env);
            if (enl < best_enl or (enl == best_enl and vol < best_vol)) {
                best_idx = i;
                best_enl = enl;
                best_vol = vol;
            }
        }
        return children[best_idx];
    }

    fn splitLeaf(*_, node_id: usize): !usize {
        const n = _.pool.nodes.items[node_id].items.items.len;
        let entries = try unsafe { _.allocator.alloc(SplitEntry3, n) };
        defer { unsafe { _.allocator.free(entries); } }
        let work = try unsafe { _.allocator.alloc(SplitEntry3, n) };
        defer { unsafe { _.allocator.free(work); } }
        for (i of 0..n) {
            entries[i] = SplitEntry3 {
                index: i,
                env: _.pool.nodes.items[node_id].items.items[i].envelope(),
                sort_key: 0.0,
                tie_key: 0.0,
            };
        }
        const split_idx = computeRStarSplit3(entries, work, _.params.min_size);
        const old_items = try unsafe { _.allocator.dupe(T, _.pool.nodes.items[node_id].items.items) };
        defer { unsafe { _.allocator.free(old_items); } }

        const sib = try _.pool.allocNode(_.allocator, .Leaf);
        _.pool.nodes.items[node_id].items.clearRetainingCapacity();
        for (i of 0..split_idx) {
            try _.pool.nodes.items[node_id].items.append(_.allocator, old_items[work[i].index]);
        }
        for (i of split_idx..n) {
            try _.pool.nodes.items[sib].items.append(_.allocator, old_items[work[i].index]);
        }
        _.pool.recomputeEnvelope(node_id);
        _.pool.recomputeEnvelope(sib);
        return sib;
    }

    fn splitParent(*_, node_id: usize): !usize {
        const n = _.pool.nodes.items[node_id].children.items.len;
        let entries = try unsafe { _.allocator.alloc(SplitEntry3, n) };
        defer { unsafe { _.allocator.free(entries); } }
        let work = try unsafe { _.allocator.alloc(SplitEntry3, n) };
        defer { unsafe { _.allocator.free(work); } }
        for (i of 0..n) {
            const cid = _.pool.nodes.items[node_id].children.items[i];
            entries[i] = SplitEntry3 {
                index: i,
                env: _.pool.nodes.items[cid].envelope,
                sort_key: 0.0,
                tie_key: 0.0,
            };
        }
        const split_idx = computeRStarSplit3(entries, work, _.params.min_size);
        const old_children = try unsafe { _.allocator.dupe(usize, _.pool.nodes.items[node_id].children.items) };
        defer { unsafe { _.allocator.free(old_children); } }

        const sib = try _.pool.allocNode(_.allocator, .Parent);
        _.pool.nodes.items[node_id].children.clearRetainingCapacity();
        for (i of 0..split_idx) {
            try _.pool.nodes.items[node_id].children.append(_.allocator, old_children[work[i].index]);
        }
        for (i of split_idx..n) {
            try _.pool.nodes.items[sib].children.append(_.allocator, old_children[work[i].index]);
        }
        _.pool.recomputeEnvelope(node_id);
        _.pool.recomputeEnvelope(sib);
        return sib;
    }

    /// Inserts a 3D object into the 3D R*-tree.
    pub fn insert(*_, object: T): !void {
        if (_.root_id == NULL_NODE) {
            _.root_id = try _.pool.allocNode(_.allocator, .Leaf);
        }
        let path: [64]usize = undefined;
        let path_len: usize = 0;
        let cur = _.root_id;
        const obj_env = object.envelope();
        while (!_.pool.nodes.items[cur].isLeaf()) {
            path[path_len] = cur;
            path_len += 1;
            cur = _.chooseSubtree(cur, obj_env);
        }
        try _.pool.nodes.items[cur].items.append(_.allocator, object);
        _.pool.nodes.items[cur].envelope.merge(obj_env);
        _.count += 1;

        let new_sib: usize = NULL_NODE;
        if (_.pool.nodes.items[cur].items.items.len > _.params.max_size) {
            new_sib = try _.splitLeaf(cur);
        }
        let d = path_len;
        while (d > 0) {
            d -= 1;
            const pid = path[d];
            if (new_sib != NULL_NODE) {
                try _.pool.nodes.items[pid].children.append(_.allocator, new_sib);
                if (_.pool.nodes.items[pid].children.items.len > _.params.max_size) {
                    new_sib = try _.splitParent(pid);
                } else {
                    _.pool.recomputeEnvelope(pid);
                    new_sib = NULL_NODE;
                }
            } else {
                _.pool.recomputeEnvelope(pid);
            }
        }
        if (new_sib != NULL_NODE) {
            const new_root = try _.pool.allocNode(_.allocator, .Parent);
            try _.pool.nodes.items[new_root].children.append(_.allocator, _.root_id);
            try _.pool.nodes.items[new_root].children.append(_.allocator, new_sib);
            _.pool.recomputeEnvelope(new_root);
            _.root_id = new_root;
        }
    }

    /// Returns all 3D objects whose envelopes intersect `envelope`.
    pub fn locateInEnvelopeIntersecting(allocator: std.mem.Allocator, envelope: AABB3): ![]T {
        let out: std.ArrayList(T) = .empty;
        errdefer out.deinit(allocator);
        if (_.root_id == NULL_NODE) return try out.toOwnedSlice(allocator);
        let stack = ManagedVec<usize>.init(allocator);
        try stack.push(_.root_id);
        while (nid := stack.pop()) {
            const node = &_.pool.nodes.items[nid];
            if (!node.envelope.intersects(envelope)) continue;
            if (node.isLeaf()) {
                for (item of node.items.items) {
                    if (envelope.intersects(item.envelope())) {
                        try out.append(allocator, item);
                    }
                }
            } else {
                for (cid of node.children.items) {
                    if (_.pool.nodes.items[cid].envelope.intersects(envelope)) {
                        try stack.push(cid);
                    }
                }
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Returns the single nearest 3D object to `query_point`, or `null` if empty.
    pub fn nearestNeighbor(query_point: Point3): T? {
        if (_.root_id == NULL_NODE or _.count == 0) return null;
        let best_obj: T? = null;
        let best_d2: f64 = std.math.inf(f64);
        _.nnDfs(_.root_id, query_point, &best_obj, &best_d2);
        return best_obj;
    }

    fn nnDfs(node_id: usize, q: Point3, best_obj: *(T?), best_d2: *f64) {
        const node = &_.pool.nodes.items[node_id];
        if (node.envelope.distance2(q) >= best_d2.*) return;
        if (node.isLeaf()) {
            for (item of node.items.items) {
                const d2 = item.distance2(q);
                if (d2 < best_d2.*) {
                    best_d2.* = d2;
                    best_obj.* = item;
                }
            }
            return;
        }
        for (cid of node.children.items) {
            if (_.pool.nodes.items[cid].envelope.distance2(q) < best_d2.*) {
                _.nnDfs(cid, q, best_obj, best_d2);
            }
        }
    }
}
