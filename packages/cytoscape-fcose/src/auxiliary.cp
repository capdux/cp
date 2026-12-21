// Auxiliary types, compound graph topology helpers, component discovery, packing,
// and constraint coordinate transformation for cytoscape-fcose@2.2.0.

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    FDLayoutConstants,
    PointD,
    DimensionD,
    RectangleD,
} from "layout-base";

pub const VERSION: []const u8 = "2.2.0";

pub enum FcoseQuality {
    Draft = 0,
    Default = 1,
    Proof = 2,
}

pub enum FcoseStep {
    All = 0,
    Transformed = 1,
    Enforced = 2,
    Cose = 3,
}

pub struct FcoseNodeInput {
    pub id: []const u8 = "";
    pub parent_id: ([]const u8)? = null;
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub width: f64 = 30.0;
    pub height: f64 = 30.0;
    pub locked: bool = false;
}

pub struct FcoseEdgeInput {
    pub id: []const u8 = "";
    pub source: []const u8 = "";
    pub target: []const u8 = "";
    pub ideal_length: f64? = null;
    pub elasticity: f64? = null;
}

pub struct FixedNodeConstraint {
    pub node_id: []const u8 = "";
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
}

pub struct AlignmentGroup {
    pub node_ids: []const []const u8 = &.{};
}

pub struct AlignmentConstraint {
    pub vertical: []const AlignmentGroup = &.{};
    pub horizontal: []const AlignmentGroup = &.{};
}

pub struct RelativePlacementConstraint {
    pub left: ([]const u8)? = null;
    pub right: ([]const u8)? = null;
    pub top: ([]const u8)? = null;
    pub bottom: ([]const u8)? = null;
    pub gap: f64 = 75.0;
}

pub struct FcoseOptions {
    pub quality: FcoseQuality = FcoseQuality.Default;
    pub randomize: bool = true;
    pub animate: bool = false;
    pub animation_duration: u32 = 1000;
    pub fit: bool = true;
    pub padding: f64 = 30.0;
    pub node_dimensions_include_labels: bool = false;
    pub uniform_node_dimensions: bool = false;
    pub pack_components: bool = true;
    pub step: FcoseStep = FcoseStep.All;
    // Spectral layout options
    pub sampling_type: bool = true; // true = greedy, false = random
    pub sample_size: usize = 25;
    pub node_separation: f64 = 75.0;
    pub pi_tol: f64 = 0.0000001;
    // CoSE layout options
    pub node_repulsion: f64 = FDLayoutConstants.DEFAULT_REPULSION_STRENGTH;
    pub ideal_edge_length: f64 = FDLayoutConstants.DEFAULT_EDGE_LENGTH;
    pub edge_elasticity: f64 = FDLayoutConstants.DEFAULT_SPRING_STRENGTH;
    pub nesting_factor: f64 = 0.1;
    pub gravity: f64 = 0.25;
    pub num_iter: usize = 2500;
    pub tile: bool = true;
    pub tiling_padding_vertical: f64 = 10.0;
    pub tiling_padding_horizontal: f64 = 10.0;
    pub gravity_range_compound: f64 = 1.5;
    pub gravity_compound: f64 = 1.0;
    pub gravity_range: f64 = 3.8;
    pub initial_energy_on_incremental: f64 = 0.3;
    pub seed: u64 = 12345;
    // Constraint options
    pub fixed_node_constraints: []const FixedNodeConstraint = &.{};
    pub alignment_constraint: AlignmentConstraint? = null;
    pub relative_placement_constraints: []const RelativePlacementConstraint = &.{};
}

pub struct FcoseNodePosition {
    pub id: []const u8 = "";
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub width: f64 = 30.0;
    pub height: f64 = 30.0;
    pub is_compound: bool = false;
}

pub struct FcoseLayoutResult {
    pub positions: []FcoseNodePosition = &.{};
    pub bounding_box: RectangleD = RectangleD{ x: 0.0, y: 0.0, width: 0.0, height: 0.0 };
    pub spectral_iterations: usize = 0;
    pub cose_iterations: usize = 0;
    pub component_count: usize = 0;
}

pub fn findNodeIndex(nodes: []const FcoseNodeInput, id: []const u8): usize? {
    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        if (std.mem.eql(u8, nodes[i].id, id)) return i;
    }
    return null;
}

/// Return indices of top-most nodes (nodes whose parent is null or not in `nodes`).
pub fn getTopMostNodes(allocator: std.mem.Allocator, nodes: []const FcoseNodeInput): ([]usize)! {
    let roots = std.ArrayList(usize).empty;
    errdefer roots.deinit(allocator);
    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        if (pid := nodes[i].parent_id) {
            if (findNodeIndex(nodes, pid) == null) {
                try roots.append(allocator, i);
            }
        } else {
            try roots.append(allocator, i);
        }
    }
    return roots.toOwnedSlice(allocator);
}

/// Build an undirected adjacency list including parent-child compound links.
pub fn buildAdjacency(
    allocator: std.mem.Allocator,
    nodes: []const FcoseNodeInput,
    edges: []const FcoseEdgeInput,
): ([]std.ArrayList(usize))! {
    let adj = try unsafe { allocator.alloc(std.ArrayList(usize), nodes.len) };
    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        adj[i] = std.ArrayList(usize).empty;
    }
    for (e of edges) {
        const s_opt = findNodeIndex(nodes, e.source);
        const t_opt = findNodeIndex(nodes, e.target);
        if (s_opt != null && t_opt != null) {
            const s = s_opt.?;
            const t = t_opt.?;
            if (s != t) {
                try adj[s].append(allocator, t);
                try adj[t].append(allocator, s);
            }
        }
    }
    i = 0;
    while (i < nodes.len) : (i += 1) {
        if (pid := nodes[i].parent_id) {
            if (pidx := findNodeIndex(nodes, pid)) {
                try adj[i].append(allocator, pidx);
                try adj[pidx].append(allocator, i);
            }
        }
    }
    return adj;
}

pub fn freeAdjacency(allocator: std.mem.Allocator, adj: []std.ArrayList(usize)) {
    let i: usize = 0;
    while (i < adj.len) : (i += 1) {
        adj[i].deinit(allocator);
    }
    unsafe { allocator.free(adj); }
}

/// Partition graph nodes into connected components via BFS.
pub fn findConnectedComponents(
    allocator: std.mem.Allocator,
    nodes: []const FcoseNodeInput,
    edges: []const FcoseEdgeInput,
): ([][]usize)! {
    const adj = try buildAdjacency(allocator, nodes, edges);
    defer freeAdjacency(allocator, adj);

    let visited = try unsafe { allocator.alloc(bool, nodes.len) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let components = std.ArrayList([]usize).empty;
    errdefer components.deinit(allocator);

    let queue = ManagedVec<usize>.init(allocator);

    let start: usize = 0;
    while (start < nodes.len) : (start += 1) {
        if (visited[start]) continue;
        let comp = std.ArrayList(usize).empty;
        errdefer comp.deinit(allocator);
        queue.clearRetainingCapacity();
        try queue.push(start);
        visited[start] = true;
        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const u = queue.items[head];
            try comp.append(allocator, u);
            for (v of adj[u].items) {
                if (!visited[v]) {
                    visited[v] = true;
                    try queue.push(v);
                }
            }
        }
        try components.append(allocator, try comp.toOwnedSlice(allocator));
    }
    return components.toOwnedSlice(allocator);
}

/// Compute the axis-aligned bounding box of a set of positioned nodes.
pub fn calcBoundingBox(xs: []const f64, ys: []const f64, ws: []const f64, hs: []const f64, indices: []const usize): RectangleD {
    if (indices.len == 0) return RectangleD{ x: 0.0, y: 0.0, width: 0.0, height: 0.0 };
    let min_x: f64 = std.math.inf(f64);
    let min_y: f64 = std.math.inf(f64);
    let max_x: f64 = -std.math.inf(f64);
    let max_y: f64 = -std.math.inf(f64);
    for (idx of indices) {
        const hw = ws[idx] * 0.5;
        const hh = hs[idx] * 0.5;
        if (xs[idx] - hw < min_x) min_x = xs[idx] - hw;
        if (ys[idx] - hh < min_y) min_y = ys[idx] - hh;
        if (xs[idx] + hw > max_x) max_x = xs[idx] + hw;
        if (ys[idx] + hh > max_y) max_y = ys[idx] + hh;
    }
    return RectangleD{
        x: min_x,
        y: min_y,
        width: max_x - min_x,
        height: max_y - min_y,
    };
}

/// Pack multiple disconnected components into a compact 2D shelf layout with padding.
pub fn packComponentPositions(
    xs: []f64,
    ys: []f64,
    ws: []const f64,
    hs: []const f64,
    components: []const []usize,
    padding: f64,
) {
    if (components.len <= 1) return;
    let total_area: f64 = 0.0;
    for (comp of components) {
        const bb = calcBoundingBox(xs, ys, ws, hs, comp);
        total_area += (bb.width + padding) * (bb.height + padding);
    }
    const target_row_width = @max(std.math.sqrt(total_area) * 1.25, 200.0);
    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let row_height: f64 = 0.0;

    for (comp of components) {
        const bb = calcBoundingBox(xs, ys, ws, hs, comp);
        if (cur_x > 0.0 && cur_x + bb.width > target_row_width) {
            cur_x = 0.0;
            cur_y += row_height + padding;
            row_height = 0.0;
        }
        const dx = cur_x - bb.x;
        const dy = cur_y - bb.y;
        for (idx of comp) {
            xs[idx] += dx;
            ys[idx] += dy;
        }
        cur_x += bb.width + padding;
        if (bb.height > row_height) row_height = bb.height;
    }
}

/// Apply optimal 2D similarity transformation (translation + rotation + uniform scale)
/// to align spectral coordinates with fixed node constraints.
pub fn applyCoordinateTransformation(
    nodes: []const FcoseNodeInput,
    xs: []f64,
    ys: []f64,
    fixed_constraints: []const FixedNodeConstraint,
) {
    if (fixed_constraints.len == 0) return;
    let src_cx: f64 = 0.0;
    let src_cy: f64 = 0.0;
    let dst_cx: f64 = 0.0;
    let dst_cy: f64 = 0.0;
    let count: f64 = 0.0;

    for (fc of fixed_constraints) {
        if (idx := findNodeIndex(nodes, fc.node_id)) {
            src_cx += xs[idx];
            src_cy += ys[idx];
            dst_cx += fc.x;
            dst_cy += fc.y;
            count += 1.0;
        }
    }
    if (count < 1.0) return;
    src_cx /= count;
    src_cy /= count;
    dst_cx /= count;
    dst_cy /= count;

    if (count < 2.0) {
        const dx = dst_cx - src_cx;
        const dy = dst_cy - src_cy;
        let i: usize = 0;
        while (i < xs.len) : (i += 1) {
            xs[i] += dx;
            ys[i] += dy;
        }
        return;
    }

    let a_num: f64 = 0.0;
    let b_num: f64 = 0.0;
    let denom: f64 = 0.0;
    for (fc of fixed_constraints) {
        if (idx := findNodeIndex(nodes, fc.node_id)) {
            const sx = xs[idx] - src_cx;
            const sy = ys[idx] - src_cy;
            const tx = fc.x - dst_cx;
            const ty = fc.y - dst_cy;
            a_num += sx * tx + sy * ty;
            b_num += sx * ty - sy * tx;
            denom += sx * sx + sy * sy;
        }
    }
    if (denom < 1e-9) return;
    const scale_cos = a_num / denom;
    const scale_sin = b_num / denom;

    let i: usize = 0;
    while (i < xs.len) : (i += 1) {
        const sx = xs[i] - src_cx;
        const sy = ys[i] - src_cy;
        xs[i] = dst_cx + scale_cos * sx - scale_sin * sy;
        ys[i] = dst_cy + scale_sin * sx + scale_cos * sy;
    }
}
