// CoSE force-directed refinement phase for cytoscape-fcose@2.2.0 (port of src/fcose/cose.js).
// Performs spring, repulsion, gravity, compound bounding-box update, cooling,
// fixed/alignment/relative-placement constraint enforcement, and zero-degree tiling.

const std = @import("std");
import {
    FcoseQuality,
    FcoseNodeInput,
    FcoseEdgeInput,
    FcoseOptions,
    FixedNodeConstraint,
    AlignmentConstraint,
    RelativePlacementConstraint,
    findNodeIndex,
} from "./auxiliary.cp";

pub struct CoseStats {
    pub iterations: usize = 0;
    pub final_displacement: f64 = 0.0;
}

/// Enforce fixed node, alignment (vertical/horizontal), and relative placement constraints.
pub fn enforceConstraints(
    nodes: []const FcoseNodeInput,
    xs: []f64,
    ys: []f64,
    options: FcoseOptions,
) {
    let pass: usize = 0;
    while (pass < 4) : (pass += 1) {
        // 1. Fixed node constraints
        for (fc of options.fixed_node_constraints) {
            if (idx := findNodeIndex(nodes, fc.node_id)) {
                xs[idx] = fc.x;
                ys[idx] = fc.y;
            }
        }

        // 2. Relative placement constraints (left/right and top/bottom minimum gaps)
        for (rc of options.relative_placement_constraints) {
            if (rc.left != null && rc.right != null) {
                const li = findNodeIndex(nodes, rc.left.?);
                const ri = findNodeIndex(nodes, rc.right.?);
                if (li != null && ri != null) {
                    const l = li.?;
                    const r = ri.?;
                    const cur_gap = xs[r] - xs[l];
                    if (cur_gap < rc.gap) {
                        const deficit = rc.gap - cur_gap;
                        xs[r] += deficit;
                    }
                }
            }
            if (rc.top != null && rc.bottom != null) {
                const ti = findNodeIndex(nodes, rc.top.?);
                const bi = findNodeIndex(nodes, rc.bottom.?);
                if (ti != null && bi != null) {
                    const t = ti.?;
                    const b = bi.?;
                    const cur_gap = ys[b] - ys[t];
                    if (cur_gap < rc.gap) {
                        const deficit = rc.gap - cur_gap;
                        ys[b] += deficit;
                    }
                }
            }
        }

        // 3. Alignment constraints (average X for vertical groups, average Y for horizontal groups)
        if (ac := options.alignment_constraint) {
            for (grp of ac.vertical) {
                let sum_x: f64 = 0.0;
                let cnt: f64 = 0.0;
                for (nid of grp.node_ids) {
                    if (idx := findNodeIndex(nodes, nid)) {
                        sum_x += xs[idx];
                        cnt += 1.0;
                    }
                }
                if (cnt > 0.0) {
                    const avg_x = sum_x / cnt;
                    for (nid of grp.node_ids) {
                        if (idx := findNodeIndex(nodes, nid)) {
                            xs[idx] = avg_x;
                        }
                    }
                }
            }
            for (grp of ac.horizontal) {
                let sum_y: f64 = 0.0;
                let cnt: f64 = 0.0;
                for (nid of grp.node_ids) {
                    if (idx := findNodeIndex(nodes, nid)) {
                        sum_y += ys[idx];
                        cnt += 1.0;
                    }
                }
                if (cnt > 0.0) {
                    const avg_y = sum_y / cnt;
                    for (nid of grp.node_ids) {
                        if (idx := findNodeIndex(nodes, nid)) {
                            ys[idx] = avg_y;
                        }
                    }
                }
            }
        }
    }

    // Final fixed-node pin
    for (fc of options.fixed_node_constraints) {
        if (idx := findNodeIndex(nodes, fc.node_id)) {
            xs[idx] = fc.x;
            ys[idx] = fc.y;
        }
    }
}

/// Update compound parent node centers and dimensions to enclose their child nodes.
pub fn updateCompoundBounds(
    nodes: []const FcoseNodeInput,
    is_compound: []const bool,
    xs: []f64,
    ys: []f64,
    ws: []f64,
    hs: []f64,
    pad: f64,
) {
    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        if (!is_compound[i]) continue;
        let min_x: f64 = std.math.inf(f64);
        let min_y: f64 = std.math.inf(f64);
        let max_x: f64 = -std.math.inf(f64);
        let max_y: f64 = -std.math.inf(f64);
        let has_child = false;
        let j: usize = 0;
        while (j < nodes.len) : (j += 1) {
            if (pid := nodes[j].parent_id) {
                if (std.mem.eql(u8, pid, nodes[i].id)) {
                    has_child = true;
                    const hw = ws[j] * 0.5;
                    const hh = hs[j] * 0.5;
                    if (xs[j] - hw < min_x) min_x = xs[j] - hw;
                    if (ys[j] - hh < min_y) min_y = ys[j] - hh;
                    if (xs[j] + hw > max_x) max_x = xs[j] + hw;
                    if (ys[j] + hh > max_y) max_y = ys[j] + hh;
                }
            }
        }
        if (has_child) {
            xs[i] = (min_x + max_x) * 0.5;
            ys[i] = (min_y + max_y) * 0.5;
            ws[i] = (max_x - min_x) + pad * 2.0;
            hs[i] = (max_y - min_y) + pad * 2.0;
        }
    }
}

/// Run the CoSE force-directed refinement phase on initialized node positions.
pub fn coseLayout(
    allocator: std.mem.Allocator,
    nodes: []const FcoseNodeInput,
    edges: []const FcoseEdgeInput,
    is_compound: []const bool,
    xs: []f64,
    ys: []f64,
    ws: []f64,
    hs: []f64,
    options: FcoseOptions,
): CoseStats! {
    const n = nodes.len;
    if (n <= 1) return CoseStats{};

    let fx = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(fx); } }
    let fy = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(fy); } }

    // Pre-resolve edge endpoints
    let src_idx = try unsafe { allocator.alloc(usize, edges.len) };
    defer { unsafe { allocator.free(src_idx); } }
    let tgt_idx = try unsafe { allocator.alloc(usize, edges.len) };
    defer { unsafe { allocator.free(tgt_idx); } }
    let edge_valid = try unsafe { allocator.alloc(bool, edges.len) };
    defer { unsafe { allocator.free(edge_valid); } }

    let ei: usize = 0;
    while (ei < edges.len) : (ei += 1) {
        const s = findNodeIndex(nodes, edges[ei].source);
        const t = findNodeIndex(nodes, edges[ei].target);
        if (s != null && t != null && s.? != t.?) {
            src_idx[ei] = s.?;
            tgt_idx[ei] = t.?;
            edge_valid[ei] = true;
        } else {
            src_idx[ei] = 0;
            tgt_idx[ei] = 0;
            edge_valid[ei] = false;
        }
    }

    const max_iters: usize = switch (options.quality) {
        FcoseQuality.Draft => 0,
        FcoseQuality.Default => @min(options.num_iter, @as(usize, 250)),
        FcoseQuality.Proof => @min(options.num_iter, @as(usize, 600)),
    };
    const cooling_rate: f64 = if (options.quality == FcoseQuality.Proof) 0.99 else 0.96;
    let cooling: f64 = if (!options.randomize) options.initial_energy_on_incremental else 1.0;
    const max_step_base: f64 = options.ideal_edge_length * 0.5;
    const convergence_tol: f64 = 0.05 * @as(f64, @floatFromInt(n));

    let iter: usize = 0;
    let last_disp: f64 = 0.0;
    while (iter < max_iters) : (iter += 1) {
        @memset(fx, 0.0);
        @memset(fy, 0.0);

        // 1. Repulsion forces between all non-compound pairs
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (is_compound[i]) continue;
            let j: usize = i + 1;
            while (j < n) : (j += 1) {
                if (is_compound[j]) continue;
                let dx = xs[i] - xs[j];
                let dy = ys[i] - ys[j];
                let dist_sq = dx * dx + dy * dy;
                if (dist_sq < 0.01) {
                    dx = 0.1;
                    dy = 0.1;
                    dist_sq = 0.02;
                }
                const dist = std.math.sqrt(dist_sq);
                const min_sep = (ws[i] + ws[j] + hs[i] + hs[j]) * 0.25;
                const eff_dist = @max(dist - min_sep * 0.5, 1.0);
                const rep = options.node_repulsion / (eff_dist * eff_dist);
                const rx = (dx / dist) * rep;
                const ry = (dy / dist) * rep;
                fx[i] += rx;
                fy[i] += ry;
                fx[j] -= rx;
                fy[j] -= ry;
            }
        }

        // 2. Spring forces along edges
        ei = 0;
        while (ei < edges.len) : (ei += 1) {
            if (!edge_valid[ei]) continue;
            const u = src_idx[ei];
            const v = tgt_idx[ei];
            const dx = xs[v] - xs[u];
            const dy = ys[v] - ys[u];
            const dist = @max(std.math.sqrt(dx * dx + dy * dy), 0.01);
            const ideal = edges[ei].ideal_length ?? options.ideal_edge_length;
            const elast = edges[ei].elasticity ?? options.edge_elasticity;
            const force = elast * (dist - ideal);
            const sx = (dx / dist) * force;
            const sy = (dy / dist) * force;
            fx[u] += sx;
            fy[u] += sy;
            fx[v] -= sx;
            fy[v] -= sy;
        }

        // 3. Center gravity + compound parent attraction
        let cx: f64 = 0.0;
        let cy: f64 = 0.0;
        let leaf_cnt: f64 = 0.0;
        i = 0;
        while (i < n) : (i += 1) {
            if (!is_compound[i]) {
                cx += xs[i];
                cy += ys[i];
                leaf_cnt += 1.0;
            }
        }
        if (leaf_cnt > 0.0) {
            cx /= leaf_cnt;
            cy /= leaf_cnt;
        }
        i = 0;
        while (i < n) : (i += 1) {
            if (is_compound[i]) continue;
            fx[i] += (cx - xs[i]) * options.gravity * 0.05;
            fy[i] += (cy - ys[i]) * options.gravity * 0.05;
            if (pid := nodes[i].parent_id) {
                if (pidx := findNodeIndex(nodes, pid)) {
                    fx[i] += (xs[pidx] - xs[i]) * options.gravity_compound * options.nesting_factor;
                    fy[i] += (ys[pidx] - ys[i]) * options.gravity_compound * options.nesting_factor;
                }
            }
        }

        // 4. Integrate displacements clamped by cooling temperature
        const max_step = @max(max_step_base * cooling, 0.5);
        let total_disp: f64 = 0.0;
        i = 0;
        while (i < n) : (i += 1) {
            if (is_compound[i] || nodes[i].locked) continue;
            const mag = std.math.sqrt(fx[i] * fx[i] + fy[i] * fy[i]);
            if (mag > 1e-9) {
                const step = @min(mag * 0.1 * cooling, max_step);
                const dx = (fx[i] / mag) * step;
                const dy = (fy[i] / mag) * step;
                xs[i] += dx;
                ys[i] += dy;
                total_disp += step;
            }
        }

        enforceConstraints(nodes, xs, ys, options);
        updateCompoundBounds(nodes, is_compound, xs, ys, ws, hs, 10.0);

        last_disp = total_disp;
        cooling *= cooling_rate;
        if (total_disp < convergence_tol) {
            iter += 1;
            break;
        }
    }

    return CoseStats{
        iterations: iter,
        final_displacement: last_disp,
    };
}
