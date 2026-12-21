// Beckmann et al. (1990) R*-tree insertion, chooseSubtree, margin/overlap split,
// and forced reinsertion algorithms mirroring `rstar/src/algorithm/rstar.rs`.

const std = @import("std");
import { Point2 } from "./point.cp";
import { AABB2 } from "./aabb.cp";
import { RTreeParams } from "./params.cp";
import { NodePool2 } from "./node.cp";

/// Entry descriptor used for sorting during R*-tree split axis/index selection.
pub struct SplitEntry2 {
    pub index: usize,
    pub env: AABB2,
    pub sort_key: f64,
    pub tie_key: f64,
}

/// Insertion-sort for small `SplitEntry2` slices (nodes typically have 5..33 entries,
/// where insertion sort is optimal and allocation-free).
pub fn sortSplitEntries(entries: *[]SplitEntry2) {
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

/// Computes the combined bounding box of `entries[start..end]`.
pub fn mergedEnvelopeOfEntries(entries: []const SplitEntry2, start: usize, end: usize): AABB2 {
    let box = AABB2.newEmpty();
    for (i of start..end) {
        box.merge(entries[i].env);
    }
    return box;
}

/// R*-tree `ChooseSubtree` for a 2D parent node:
/// - If children are leaves: chooses child minimizing **overlap enlargement**,
///   breaking ties by area enlargement, then smallest area.
/// - If children are internal nodes: chooses child minimizing **area enlargement**,
///   breaking ties by smallest area.
pub fn chooseSubtree2(
    comptime T: type,
    pool: *NodePool2<T>,
    parent_id: usize,
    target_env: AABB2,
): usize {
    const children = pool.nodes.items[parent_id].children.items;
    std.debug.assert(children.len > 0);
    const children_are_leaves = pool.nodes.items[children[0]].isLeaf();

    let best_idx: usize = 0;
    let best_primary: f64 = std.math.inf(f64);
    let best_enlargement: f64 = std.math.inf(f64);
    let best_area: f64 = std.math.inf(f64);

    for (i of 0..children.len) {
        const cid = children[i];
        const cenv = pool.nodes.items[cid].envelope;
        const merged = cenv.merged(target_env);
        const area = cenv.area();
        const enlargement = merged.area() - area;

        if (children_are_leaves) {
            let overlap_before: f64 = 0.0;
            let overlap_after: f64 = 0.0;
            for (j of 0..children.len) {
                if (j == i) continue;
                const other_env = pool.nodes.items[children[j]].envelope;
                overlap_before += cenv.intersectionArea(other_env);
                overlap_after += merged.intersectionArea(other_env);
            }
            const overlap_enlargement = overlap_after - overlap_before;
            if (overlap_enlargement < best_primary or
                (overlap_enlargement == best_primary and enlargement < best_enlargement) or
                (overlap_enlargement == best_primary and enlargement == best_enlargement and area < best_area))
            {
                best_idx = i;
                best_primary = overlap_enlargement;
                best_enlargement = enlargement;
                best_area = area;
            }
        } else {
            if (enlargement < best_enlargement or
                (enlargement == best_enlargement and area < best_area))
            {
                best_idx = i;
                best_enlargement = enlargement;
                best_area = area;
            }
        }
    }
    return children[best_idx];
}

/// Result of R*-tree `ChooseSplitAxis` + `ChooseSplitIndex`.
pub struct SplitPlan2 {
    pub axis: usize,
    pub sort_by_upper: bool,
    pub split_index: usize,
}

/// Implements Beckmann et al. `ChooseSplitAxis` and `ChooseSplitIndex` over `entries` (len = M + 1).
/// Mutates `work` so that on return `work[0..split_index]` is Group 1 and `work[split_index..]` is Group 2.
pub fn computeRStarSplit2(
    entries: []const SplitEntry2,
    work_ptr: *[]SplitEntry2,
    min_size: usize,
): SplitPlan2 {
    const n = entries.len;
    const max_split = n - min_size;

    // Step 1: ChooseSplitAxis — minimize sum of margins across all distributions on both lower & upper sorts
    let best_axis: usize = 0;
    let best_margin_sum: f64 = std.math.inf(f64);

    for (axis of 0..2) {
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
            sortSplitEntries(work_ptr);

            let split = min_size;
            while (split <= max_split) {
                const g1 = mergedEnvelopeOfEntries(work_ptr[0..n], 0, split);
                const g2 = mergedEnvelopeOfEntries(work_ptr[0..n], split, n);
                margin_sum += g1.margin() + g2.margin();
                split += 1;
            }
        }
        if (margin_sum < best_margin_sum) {
            best_margin_sum = margin_sum;
            best_axis = @intCast(axis);
        }
    }

    // Step 2: ChooseSplitIndex along best_axis — minimize overlap, tie-break by area
    let best_by_upper: bool = false;
    let best_split: usize = min_size;
    let best_overlap: f64 = std.math.inf(f64);
    let best_area: f64 = std.math.inf(f64);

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
        sortSplitEntries(work_ptr);

        let split = min_size;
        while (split <= max_split) {
            const g1 = mergedEnvelopeOfEntries(work_ptr[0..n], 0, split);
            const g2 = mergedEnvelopeOfEntries(work_ptr[0..n], split, n);
            const overlap = g1.intersectionArea(g2);
            const area = g1.area() + g2.area();
            if (overlap < best_overlap or (overlap == best_overlap and area < best_area)) {
                best_overlap = overlap;
                best_area = area;
                best_split = split;
                best_by_upper = (by_upper == 1);
            }
            split += 1;
        }
    }

    // Re-sort `work_ptr` according to the winning sort order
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
    sortSplitEntries(work_ptr);

    return SplitPlan2 {
        axis: best_axis,
        sort_by_upper: best_by_upper,
        split_index: best_split,
    };
}

/// Splits an overflowing 2D leaf node `node_id` into `node_id` (left group) and a newly
/// allocated sibling leaf node (right group), returning the sibling's `NodeId`.
pub fn splitLeafNode2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    node_id: usize,
    params: RTreeParams,
): !usize {
    const n = pool.nodes.items[node_id].items.items.len;
    let entries = try unsafe { allocator.alloc(SplitEntry2, n) };
    defer { unsafe { allocator.free(entries); } }
    let work = try unsafe { allocator.alloc(SplitEntry2, n) };
    defer { unsafe { allocator.free(work); } }

    for (i of 0..n) {
        entries[i] = SplitEntry2 {
            index: i,
            env: pool.nodes.items[node_id].items.items[i].envelope(),
            sort_key: 0.0,
            tie_key: 0.0,
        };
    }

    const plan = computeRStarSplit2(entries, work, params.min_size);
    const old_items = try unsafe { allocator.dupe(T, pool.nodes.items[node_id].items.items) };
    defer { unsafe { allocator.free(old_items); } }

    const sibling_id = try pool.allocNode(allocator, .Leaf);
    pool.nodes.items[node_id].items.clearRetainingCapacity();

    for (i of 0..plan.split_index) {
        try pool.nodes.items[node_id].items.append(allocator, old_items[work[i].index]);
    }
    for (i of plan.split_index..n) {
        try pool.nodes.items[sibling_id].items.append(allocator, old_items[work[i].index]);
    }

    pool.recomputeEnvelope(node_id);
    pool.recomputeEnvelope(sibling_id);
    return sibling_id;
}

/// Splits an overflowing 2D internal parent node `node_id` into `node_id` and a new sibling parent.
pub fn splitParentNode2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    node_id: usize,
    params: RTreeParams,
): !usize {
    const n = pool.nodes.items[node_id].children.items.len;
    let entries = try unsafe { allocator.alloc(SplitEntry2, n) };
    defer { unsafe { allocator.free(entries); } }
    let work = try unsafe { allocator.alloc(SplitEntry2, n) };
    defer { unsafe { allocator.free(work); } }

    for (i of 0..n) {
        const cid = pool.nodes.items[node_id].children.items[i];
        entries[i] = SplitEntry2 {
            index: i,
            env: pool.nodes.items[cid].envelope,
            sort_key: 0.0,
            tie_key: 0.0,
        };
    }

    const plan = computeRStarSplit2(entries, work, params.min_size);
    const old_children = try unsafe { allocator.dupe(usize, pool.nodes.items[node_id].children.items) };
    defer { unsafe { allocator.free(old_children); } }

    const sibling_id = try pool.allocNode(allocator, .Parent);
    pool.nodes.items[node_id].children.clearRetainingCapacity();

    for (i of 0..plan.split_index) {
        try pool.nodes.items[node_id].children.append(allocator, old_children[work[i].index]);
    }
    for (i of plan.split_index..n) {
        try pool.nodes.items[sibling_id].children.append(allocator, old_children[work[i].index]);
    }

    pool.recomputeEnvelope(node_id);
    pool.recomputeEnvelope(sibling_id);
    return sibling_id;
}

/// Removes the `count` farthest leaf items from `node_id`'s bounding-box center and appends
/// them to `reinsert_out` (Beckmann et al. `ReInsert` step).
pub fn extractFarthestLeafItems2(
    comptime T: type,
    allocator: std.mem.Allocator,
    pool: *NodePool2<T>,
    node_id: usize,
    count: usize,
    reinsert_out: *std.ArrayList(T),
): !void {
    const n = pool.nodes.items[node_id].items.items.len;
    if (count == 0 or count >= n) return;

    pool.recomputeEnvelope(node_id);
    const center = pool.nodes.items[node_id].envelope.center();

    let entries = try unsafe { allocator.alloc(SplitEntry2, n) };
    defer { unsafe { allocator.free(entries); } }
    for (i of 0..n) {
        const env = pool.nodes.items[node_id].items.items[i].envelope();
        entries[i] = SplitEntry2 {
            index: i,
            env: env,
            sort_key: env.center().distance2(center),
            tie_key: @floatFromInt(i),
        };
    }
    sortSplitEntries(entries);

    const old_items = try unsafe { allocator.dupe(T, pool.nodes.items[node_id].items.items) };
    defer { unsafe { allocator.free(old_items); } }
    pool.nodes.items[node_id].items.clearRetainingCapacity();

    const keep = n - count;
    for (i of 0..keep) {
        try pool.nodes.items[node_id].items.append(allocator, old_items[entries[i].index]);
    }
    // Append farthest items in close-reinsert order
    for (i of keep..n) {
        try reinsert_out.append(allocator, old_items[entries[i].index]);
    }
    pool.recomputeEnvelope(node_id);
}
