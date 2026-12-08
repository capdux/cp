// 3-level hierarchical motion estimation pyramid (1/4-res -> 1/2-res -> full-res)
// with quarter-pel and eighth-pel subpixel refinement.
const std = @import("std");
import { Plane, assertPixelType } from "v-frame";
import { MotionVector, MEStats, FrameMEStats, mvCost } from "../data/motion.cp";
import { PlaneRegion, Rect, downscale } from "../data/plane.cp";
import { getSad } from "../data/sad.cp";
import { SubpelFilterKind, sadEighthPel8x8, satdEighthPel8x8 } from "../data/subpel.cp";
import { MotionSearchResult, SearchBounds, diamondSearch, hexagonSearch } from "./inter.cp";

/// Sampling mode for motion vector estimation across pyramid scales.
pub const MVSamplingMode = enum(u8) {
    /// Coarse initial pass without prior frame MV hints.
    Init = 0,
    /// Refinement pass using scaled MVs from coarser pyramid level.
    Refine = 1,
};

/// 3-level Gaussian/box image pyramid for coarse-to-fine motion estimation.
pub fn MotionPyramid(comptime T: type): type {
    assertPixelType(T);
    return struct {
        allocator: std.mem.Allocator,
        half: (Plane(T))?,
        quarter: (Plane(T))?,

        const Self = @This();

        pub static fn build(allocator: std.mem.Allocator, full: *const Plane(T)): !Self {
            let half: (Plane(T))? = null;
            let quarter: (Plane(T))? = null;
            if (full.width() >= 16 and full.height() >= 16) {
                half = downscale(T, allocator, full, 2)?;
                if (half.?.width() >= 16 and half.?.height() >= 16) {
                    quarter = downscale(T, allocator, &half.?, 2)?;
                }
            }
            return Self {
                allocator: allocator,
                half: half,
                quarter: quarter,
            };
        }

        pub fn deinit(*_) {
            if (_.quarter != null) _.quarter.?.deinit();
            if (_.half != null) _.half.?.deinit();
        }

        pub fn levels(): usize {
            if (_.quarter != null) return 3;
            if (_.half != null) return 2;
            return 1;
        }
    };
}

/// Exhaustive full-pel block search within `[-radius..radius]` around `(center_dx, center_dy)`.
pub fn fullSearchBlock(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    bx: usize,
    by: usize,
    bw: usize,
    bh: usize,
    bounds: SearchBounds,
    center_dx: i32,
    center_dy: i32,
    radius: i32,
    pmv: MotionVector,
    lambda: u32,
    bit_depth: usize,
): MotionSearchResult {
    assertPixelType(T);
    const ox: isize = @intCast(bx);
    const oy: isize = @intCast(by);
    const org_reg = PlaneRegion(T).new(org_plane, Rect.new(ox, oy, bw, bh));

    let best = MotionSearchResult {
        mv: MotionVector.default(),
        cost: std.math.maxInt(u64),
        sad: std.math.maxInt(u32),
    };

    const y_start = @max(bounds.min_y, center_dy - radius);
    const y_end = @min(bounds.max_y, center_dy + radius);
    const x_start = @max(bounds.min_x, center_dx - radius);
    const x_end = @min(bounds.max_x, center_dx + radius);

    let dy = y_start;
    while (dy <= y_end) {
        let dx = x_start;
        while (dx <= x_end) {
            const ref_reg = PlaneRegion(T).new(ref_plane, Rect.new(ox + @as(isize, dx), oy + @as(isize, dy), bw, bh));
            const sad = getSad(T, org_reg, ref_reg, bw, bh, bit_depth);
            const mv = MotionVector.fromFullPel(@intCast(dy), @intCast(dx));
            const cost = @as(u64, sad) + @as(u64, mvCost(mv, pmv, lambda));
            if (cost < best.cost) {
                best = MotionSearchResult { mv: mv, cost: cost, sad: sad };
            }
            dx += 1;
        }
        dy += 1;
    }

    return best;
}

const SubpelStep = struct { dx: i16, dy: i16 };

const SUBPEL_8: [8]SubpelStep = [
    SubpelStep { dx: -1, dy: -1 },
    SubpelStep { dx: 0, dy: -1 },
    SubpelStep { dx: 1, dy: -1 },
    SubpelStep { dx: -1, dy: 0 },
    SubpelStep { dx: 1, dy: 0 },
    SubpelStep { dx: -1, dy: 1 },
    SubpelStep { dx: 0, dy: 1 },
    SubpelStep { dx: 1, dy: 1 },
];

/// Refines an 8x8 motion vector down to quarter-pel (2/8-pel) and optionally eighth-pel (1/8-pel)
/// precision using bilinear SAD or 8-tap SATD.
pub fn subpelRefine8x8(
    comptime T: type,
    org_plane: *const Plane(T),
    ref_plane: *const Plane(T),
    bx: usize,
    by: usize,
    initial: MotionSearchResult,
    pmv: MotionVector,
    lambda: u32,
    eighth_pel: bool,
    filter_kind: SubpelFilterKind,
    bit_depth: usize,
): MotionSearchResult {
    assertPixelType(T);
    const ox: isize = @intCast(bx);
    const oy: isize = @intCast(by);
    let best = initial;

    // Step 1: half-pel (step = 4 eighth-pels), Step 2: quarter-pel (step = 2), Step 3: eighth-pel (step = 1)
    const steps: [3]i16 = [4, 2, 1];
    const num_stages: usize = if (eighth_pel) 3 else 2;

    let stage: usize = 0;
    while (stage < num_stages) {
        const step_sz = steps[stage];
        const base_mv = best.mv;
        for (off in SUBPEL_8) {
            const cand = MotionVector.new(
                base_mv.row + off.dy * step_sz,
                base_mv.col + off.dx * step_sz,
            );
            const rx8: isize = ox * 8 + @as(isize, cand.col);
            const ry8: isize = oy * 8 + @as(isize, cand.row);
            const dist = if (stage == num_stages - 1 and filter_kind != .Bilinear)
                satdEighthPel8x8(T, org_plane, ref_plane, ox, oy, rx8, ry8, filter_kind, bit_depth)
            else
                sadEighthPel8x8(T, org_plane, ref_plane, ox, oy, rx8, ry8);
            const cost = @as(u64, dist) + @as(u64, mvCost(cand, pmv, lambda));
            if (cost < best.cost) {
                best = MotionSearchResult { mv: cand, cost: cost, sad: dist };
            }
        }
        stage += 1;
    }

    return best;
}

/// Runs coarse-to-fine 3-level pyramid motion estimation for a single 8x8 block at `(bx, by)`.
pub fn estimateBlockPyramid(
    comptime T: type,
    org_full: *const Plane(T),
    ref_full: *const Plane(T),
    org_pyr: *const MotionPyramid(T),
    ref_pyr: *const MotionPyramid(T),
    bx: usize,
    by: usize,
    pmv: MotionVector,
    lambda: u32,
    bit_depth: usize,
): MotionSearchResult {
    assertPixelType(T);
    let hint = MotionVector.default();

    // Level 2: 1/4 resolution coarse search
    if (org_pyr.quarter != null and ref_pyr.quarter != null) {
        const oq = &org_pyr.quarter.?;
        const rq = &ref_pyr.quarter.?;
        const qx = @min(bx / 4, if (oq.width() >= 4) oq.width() - 4 else 0);
        const qy = @min(by / 4, if (oq.height() >= 4) oq.height() - 4 else 0);
        const q_bounds = SearchBounds.forBlock(qx, qy, 4, 4, oq.width(), oq.height(), 8);
        const q_res = fullSearchBlock(T, oq, rq, qx, qy, 4, 4, q_bounds, 0, 0, 4, MotionVector.default(), lambda, bit_depth);
        hint = q_res.mv.scale(2, 1);
    }

    // Level 1: 1/2 resolution refinement
    if (org_pyr.half != null and ref_pyr.half != null) {
        const oh = &org_pyr.half.?;
        const rh = &ref_pyr.half.?;
        const hx = @min(bx / 2, if (oh.width() >= 4) oh.width() - 4 else 0);
        const hy = @min(by / 2, if (oh.height() >= 4) oh.height() - 4 else 0);
        const h_bounds = SearchBounds.forBlock(hx, hy, 4, 4, oh.width(), oh.height(), 12);
        const h_init = MotionSearchResult {
            mv: hint,
            cost: std.math.maxInt(u64),
            sad: std.math.maxInt(u32),
        };
        const h_res = diamondSearch(T, oh, rh, hx, hy, 4, 4, h_bounds, h_init, MotionVector.default(), lambda, bit_depth, 4);
        hint = h_res.mv.scale(2, 1);
    }

    // Level 0: full resolution hexagon + quarter-pel refinement
    const f_bounds = SearchBounds.forBlock(bx, by, 8, 8, org_full.width(), org_full.height(), 16);
    const cx = f_bounds.clampX(hint.toFullPelCol());
    const cy = f_bounds.clampY(hint.toFullPelRow());
    const ox: isize = @intCast(bx);
    const oy: isize = @intCast(by);
    const org_reg = PlaneRegion(T).new(org_full, Rect.new(ox, oy, 8, 8));
    const ref_reg = PlaneRegion(T).new(ref_full, Rect.new(ox + @as(isize, cx), oy + @as(isize, cy), 8, 8));
    const init_sad = getSad(T, org_reg, ref_reg, 8, 8, bit_depth);
    const init_mv = MotionVector.fromFullPel(@intCast(cy), @intCast(cx));
    const init_res = MotionSearchResult {
        mv: init_mv,
        cost: @as(u64, init_sad) + @as(u64, mvCost(init_mv, pmv, lambda)),
        sad: init_sad,
    };
    const hex = hexagonSearch(T, org_full, ref_full, bx, by, 8, 8, f_bounds, init_res, pmv, lambda, bit_depth, 6);
    return subpelRefine8x8(T, org_full, ref_full, bx, by, hex, pmv, lambda, false, .Bilinear, bit_depth);
}
