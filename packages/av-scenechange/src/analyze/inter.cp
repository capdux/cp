// Hierarchical block motion estimation (diamond, hexagon, full, and half-pel refinement)
// for inter-frame scenecut cost calculation.
const std = @import("std");
import { Frame, Plane, ChromaSubsampling, assertPixelType } from "v-frame";
import { Rational32, clamp, alignPowerOfTwoAndShift } from "../math.cp";
import { BlockSize, BlockOffset, MI_SIZE } from "../data/block.cp";
import { MotionVector, MEStats, FrameMEStats, mvCost, median3Mv } from "../data/motion.cp";
import { PlaneRegion, Rect, downscale } from "../data/plane.cp";
import { getSad, sadSubpelHalf } from "../data/sad.cp";
import { getSatd } from "../data/satd.cp";

/// Result of a motion vector search for a single block.
pub const MotionSearchResult = struct {
    mv: MotionVector,
    cost: u64,
    sad: u32,
};

/// Search bounds in full-pel offsets relative to the current block origin.
pub const SearchBounds = struct {
    min_x: i32,
    max_x: i32,
    min_y: i32,
    max_y: i32,

    pub static fn forBlock(
        bx: usize,
        by: usize,
        bw: usize,
        bh: usize,
        plane_w: usize,
        plane_h: usize,
        max_range: i32,
    ): SearchBounds {
        const x_i: i32 = @intCast(bx);
        const y_i: i32 = @intCast(by);
        const pw_i: i32 = @intCast(plane_w);
        const ph_i: i32 = @intCast(plane_h);
        const bw_i: i32 = @intCast(bw);
        const bh_i: i32 = @intCast(bh);

        const min_x = @max(-max_range, -x_i);
        const min_y = @max(-max_range, -y_i);
        const max_x = @min(max_range, pw_i - bw_i - x_i);
        const max_y = @min(max_range, ph_i - bh_i - y_i);

        return SearchBounds {
            min_x: min_x,
            max_x: @max(min_x, max_x),
            min_y: min_y,
            max_y: @max(min_y, max_y),
        };
    }

    pub fn clampX(dx: i32): i32 {
        return clamp(i32, dx, _.min_x, _.max_x);
    }

    pub fn clampY(dy: i32): i32 {
        return clamp(i32, dy, _.min_y, _.max_y);
    }

    pub fn contains(dx: i32, dy: i32): bool {
        return dx >= _.min_x and dx <= _.max_x and dy >= _.min_y and dy <= _.max_y;
    }
};

const Offset2D = struct {
    dx: i32,
    dy: i32,
};

const DIAMOND_4: [4]Offset2D = [
    Offset2D { dx: 0, dy: -1 },
    Offset2D { dx: 0, dy: 1 },
    Offset2D { dx: -1, dy: 0 },
    Offset2D { dx: 1, dy: 0 },
];

const SQUARE_8: [8]Offset2D = [
    Offset2D { dx: -1, dy: -1 },
    Offset2D { dx: 0, dy: -1 },
    Offset2D { dx: 1, dy: -1 },
    Offset2D { dx: -1, dy: 0 },
    Offset2D { dx: 1, dy: 0 },
    Offset2D { dx: -1, dy: 1 },
    Offset2D { dx: 0, dy: 1 },
    Offset2D { dx: 1, dy: 1 },
];

const HEXAGON_6: [6]Offset2D = [
    Offset2D { dx: -2, dy: 0 },
    Offset2D { dx: 2, dy: 0 },
    Offset2D { dx: -1, dy: -2 },
    Offset2D { dx: 1, dy: -2 },
    Offset2D { dx: -1, dy: 2 },
    Offset2D { dx: 1, dy: 2 },
];

fn evalFullPelCost(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    bx: usize,
    by: usize,
    bw: usize,
    bh: usize,
    dx: i32,
    dy: i32,
    pmv: MotionVector,
    lambda: u32,
    bit_depth: usize,
): MotionSearchResult {
    const ox: isize = @intCast(bx);
    const oy: isize = @intCast(by);
    const rx: isize = ox + @as(isize, dx);
    const ry: isize = oy + @as(isize, dy);
    const org_reg = PlaneRegion(T).new(org_plane, Rect.new(ox, oy, bw, bh));
    const ref_reg = PlaneRegion(T).new(ref_plane, Rect.new(rx, ry, bw, bh));
    const sad = getSad(T, org_reg, ref_reg, bw, bh, bit_depth);
    const mv = MotionVector.fromFullPel(@intCast(dy), @intCast(dx));
    const penalty = mvCost(mv, pmv, lambda);
    return MotionSearchResult {
        mv: mv,
        cost: @as(u64, sad) + @as(u64, penalty),
        sad: sad,
    };
}

/// Evaluates initial candidate predictors (zero MV, spatial neighbors, median, coarse hint)
/// and returns the lowest-cost starting point.
pub fn evaluateCandidates(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    bx: usize,
    by: usize,
    bw: usize,
    bh: usize,
    bounds: SearchBounds,
    candidates: []const MotionVector,
    pmv: MotionVector,
    lambda: u32,
    bit_depth: usize,
): MotionSearchResult {
    let best = evalFullPelCost(T, org_plane, ref_plane, bx, by, bw, bh, 0, 0, pmv, lambda, bit_depth);

    for (cand in candidates) {
        const dx = bounds.clampX(cand.toFullPelCol());
        const dy = bounds.clampY(cand.toFullPelRow());
        if (dx == 0 and dy == 0) continue;
        const res = evalFullPelCost(T, org_plane, ref_plane, bx, by, bw, bh, dx, dy, pmv, lambda, bit_depth);
        if (res.cost < best.cost) {
            best = res;
        }
    }
    return best;
}

/// Performs iterative hexagon search followed by 1-pel diamond/square refinement.
pub fn hexagonSearch(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    bx: usize,
    by: usize,
    bw: usize,
    bh: usize,
    bounds: SearchBounds,
    initial: MotionSearchResult,
    pmv: MotionVector,
    lambda: u32,
    bit_depth: usize,
    max_iters: usize,
): MotionSearchResult {
    let best = initial;
    let cx = best.mv.toFullPelCol();
    let cy = best.mv.toFullPelRow();

    let iter: usize = 0;
    while (iter < max_iters) {
        let improved = false;
        let next_x = cx;
        let next_y = cy;

        for (step in HEXAGON_6) {
            const nx = cx + step.dx;
            const ny = cy + step.dy;
            if (!bounds.contains(nx, ny)) continue;
            const res = evalFullPelCost(T, org_plane, ref_plane, bx, by, bw, bh, nx, ny, pmv, lambda, bit_depth);
            if (res.cost < best.cost) {
                best = res;
                next_x = nx;
                next_y = ny;
                improved = true;
            }
        }

        if (!improved) break;
        cx = next_x;
        cy = next_y;
        iter += 1;
    }

    // Fine 1-pel square refinement around the converged hexagon center
    for (step in SQUARE_8) {
        const nx = cx + step.dx;
        const ny = cy + step.dy;
        if (!bounds.contains(nx, ny)) continue;
        const res = evalFullPelCost(T, org_plane, ref_plane, bx, by, bw, bh, nx, ny, pmv, lambda, bit_depth);
        if (res.cost < best.cost) {
            best = res;
        }
    }

    return best;
}

/// Performs iterative diamond search around `initial` up to `max_iters` steps.
pub fn diamondSearch(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    bx: usize,
    by: usize,
    bw: usize,
    bh: usize,
    bounds: SearchBounds,
    initial: MotionSearchResult,
    pmv: MotionVector,
    lambda: u32,
    bit_depth: usize,
    max_iters: usize,
): MotionSearchResult {
    let best = initial;
    let cx = best.mv.toFullPelCol();
    let cy = best.mv.toFullPelRow();

    let iter: usize = 0;
    while (iter < max_iters) {
        let improved = false;
        let next_x = cx;
        let next_y = cy;

        for (step in DIAMOND_4) {
            const nx = cx + step.dx;
            const ny = cy + step.dy;
            if (!bounds.contains(nx, ny)) continue;
            const res = evalFullPelCost(T, org_plane, ref_plane, bx, by, bw, bh, nx, ny, pmv, lambda, bit_depth);
            if (res.cost < best.cost) {
                best = res;
                next_x = nx;
                next_y = ny;
                improved = true;
            }
        }

        if (!improved) break;
        cx = next_x;
        cy = next_y;
        iter += 1;
    }

    return best;
}

/// Refines a full-pel motion vector to half-pel (4/8-pel) precision using bilinear interpolation.
pub fn subpelHalfRefine(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    bx: usize,
    by: usize,
    bw: usize,
    bh: usize,
    initial: MotionSearchResult,
    pmv: MotionVector,
    lambda: u32,
): MotionSearchResult {
    let best = initial;
    const ox: isize = @intCast(bx);
    const oy: isize = @intCast(by);
    const base_rx_half: isize = (ox + @as(isize, initial.mv.toFullPelCol())) * 2;
    const base_ry_half: isize = (oy + @as(isize, initial.mv.toFullPelRow())) * 2;

    for (step in SQUARE_8) {
        const hx = base_rx_half + @as(isize, step.dx);
        const hy = base_ry_half + @as(isize, step.dy);
        const sad = sadSubpelHalf(T, org_plane, ref_plane, ox, oy, hx, hy, bw, bh);
        const mv = MotionVector.new(
            initial.mv.row + @as(i16, @intCast(step.dy * 4)),
            initial.mv.col + @as(i16, @intCast(step.dx * 4)),
        );
        const cost = @as(u64, sad) + @as(u64, mvCost(mv, pmv, lambda));
        if (cost < best.cost) {
            best = MotionSearchResult {
                mv: mv,
                cost: cost,
                sad: sad,
            };
        }
    }

    return best;
}

/// Runs motion estimation for an entire frame against `ref_frame`, populating `me_stats`
/// and returning the average SATD inter cost per 8x8 block.
pub fn estimateInterCosts(
    comptime T: type,
    allocator: std.mem.Allocator,
    frame: *const Frame(T),
    ref_frame: *const Frame(T),
    bit_depth: usize,
    frame_rate: Rational32,
    chroma_sampling: ChromaSubsampling,
    me_stats: *FrameMEStats,
): !f64 {
    assertPixelType(T);
    * = frame_rate;
    * = chroma_sampling;

    const org_y = &frame.y_plane;
    const ref_y = &ref_frame.y_plane;
    const w = org_y.width();
    const h = org_y.height();
    const bsize: usize = 8;
    const w_in_b = w / bsize;
    const h_in_b = h / bsize;
    if (w_in_b == 0 or h_in_b == 0) return 0.0;

    // Optional 2x downscaled coarse pass for larger resolutions
    let coarse_org: Plane(T)? = null;
    let coarse_ref: Plane(T)? = null;
    defer {
        if (coarse_org != null) coarse_org.?.deinit();
        if (coarse_ref != null) coarse_ref.?.deinit();
    }
    if (w >= 64 and h >= 64) {
        coarse_org = downscale(T, allocator, org_y, 2) catch null;
        coarse_ref = downscale(T, allocator, ref_y, 2) catch null;
    }

    const lambda: u32 = @as(u32, 1) << @as(u5, @intCast(bit_depth - 6));
    const search_range: i32 = 16;

    let total_satd: u64 = 0;
    let by: usize = 0;
    while (by < h_in_b) {
        const py = by * bsize;
        const mi_y = by * 2;
        let bx: usize = 0;
        while (bx < w_in_b) {
            const px = bx * bsize;
            const mi_x = bx * 2;

            // Gather spatial predictor candidates (left, top, top-right, median)
            let cands: [5]MotionVector = [
                MotionVector.default(),
                MotionVector.default(),
                MotionVector.default(),
                MotionVector.default(),
                MotionVector.default(),
            ];
            let cand_len: usize = 0;
            let mv_left = MotionVector.default();
            let mv_top = MotionVector.default();
            let mv_tr = MotionVector.default();

            if (mi_x >= 2) {
                mv_left = me_stats.get(mi_x - 2, mi_y).mv;
                cands[cand_len] = mv_left;
                cand_len += 1;
            }
            if (mi_y >= 2) {
                mv_top = me_stats.get(mi_x, mi_y - 2).mv;
                cands[cand_len] = mv_top;
                cand_len += 1;
                if (mi_x + 2 < me_stats.cols) {
                    mv_tr = me_stats.get(mi_x + 2, mi_y - 2).mv;
                    cands[cand_len] = mv_tr;
                    cand_len += 1;
                }
            }
            const pmv = if (cand_len >= 3)
                median3Mv(mv_left, mv_top, mv_tr)
            else if (cand_len >= 1)
                cands[0]
            else
                MotionVector.default();

            if (cand_len >= 2 and cand_len < cands.len) {
                cands[cand_len] = pmv;
                cand_len += 1;
            }

            // Coarse 2x-downscaled hint if available
            if (coarse_org != null and coarse_ref != null and cand_len < cands.len) {
                const c_org = &coarse_org.?;
                const c_ref = &coarse_ref.?;
                const c_bounds = SearchBounds.forBlock(px / 2, py / 2, 4, 4, c_org.width(), c_org.height(), 8);
                const c_init = evalFullPelCost(T, c_org, c_ref, px / 2, py / 2, 4, 4, 0, 0, MotionVector.default(), lambda, bit_depth);
                const c_best = diamondSearch(T, c_org, c_ref, px / 2, py / 2, 4, 4, c_bounds, c_init, MotionVector.default(), lambda, bit_depth, 4);
                cands[cand_len] = c_best.mv.scale(2, 1);
                cand_len += 1;
            }

            const bounds = SearchBounds.forBlock(px, py, bsize, bsize, w, h, search_range);
            const init_res = evaluateCandidates(
                T,
                org_y,
                ref_y,
                px,
                py,
                bsize,
                bsize,
                bounds,
                cands[0..cand_len],
                pmv,
                lambda,
                bit_depth,
            );
            const hex_res = hexagonSearch(
                T,
                org_y,
                ref_y,
                px,
                py,
                bsize,
                bsize,
                bounds,
                init_res,
                pmv,
                lambda,
                bit_depth,
                6,
            );
            const final_res = subpelHalfRefine(
                T,
                org_y,
                ref_y,
                px,
                py,
                bsize,
                bsize,
                hex_res,
                pmv,
                lambda,
            );

            // Evaluate 8x8 Hadamard SATD at best full-pel MV
            const best_rx: isize = @as(isize, @intCast(px)) + @as(isize, final_res.mv.toFullPelCol());
            const best_ry: isize = @as(isize, @intCast(py)) + @as(isize, final_res.mv.toFullPelRow());
            const org_reg = PlaneRegion(T).new(org_y, Rect.new(@intCast(px), @intCast(py), bsize, bsize));
            const ref_reg = PlaneRegion(T).new(ref_y, Rect.new(best_rx, best_ry, bsize, bsize));
            const satd = getSatd(T, org_reg, ref_reg, bsize, bsize, bit_depth);

            me_stats.fillBlock(mi_x, mi_y, 2, 2, MEStats {
                mv: final_res.mv,
                normalized_sad: final_res.sad / 64,
            });
            total_satd += @as(u64, satd);
            bx += 1;
        }
        by += 1;
    }

    return @as(f64, @floatFromInt(total_satd)) / @as(f64, @floatFromInt(w_in_b * h_in_b));
}
