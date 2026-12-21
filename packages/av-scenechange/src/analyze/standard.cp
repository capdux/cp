// Standard scene change detection combining intra SATD, motion-compensated inter SATD,
// and 8x8 importance block difference.
const std = @import("std");
import { Frame, ChromaSubsampling, assertPixelType } from "v-frame";
import { Rational32, alignPowerOfTwoAndShift } from "../math.cp";
import { FrameMEStats } from "../data/motion.cp";
import { ScenecutResult } from "./fast.cp";
import { estimateImportanceBlockDifference, IMP_BLOCK_DIFF_THRESHOLD } from "./importance.cp";
import { estimateIntraCosts, summarizeIntraCosts } from "./intra.cp";
import { estimateInterCosts } from "./inter.cp";

/// Bias determining scenecut threshold sensitivity (`threshold = intra_cost * (1.0 - BIAS)`).
pub const STANDARD_BIAS: f64 = 0.7;

/// Computes full Standard-mode `ScenecutResult` comparing `frame2` (current) against `frame1` (reference).
pub fn runCostScenecut(
    comptime T: type,
    allocator: std.mem.Allocator,
    frame1: *const Frame(T),
    frame2: *const Frame(T),
    width: usize,
    height: usize,
    bit_depth: usize,
    frame_rate: Rational32,
    chroma_sampling: ChromaSubsampling,
    me_stats_opt: *(FrameMEStats?),
): !ScenecutResult {
    assertPixelType(T);
    const cols = 2 * alignPowerOfTwoAndShift(width, 3);
    const rows = 2 * alignPowerOfTwoAndShift(height, 3);

    if (me_stats_opt.* == null) {
        me_stats_opt.* = FrameMEStats.new(allocator, cols, rows)?;
    }

    const intra_costs = estimateIntraCosts(T, allocator, frame2, bit_depth)?;
    defer { unsafe { allocator.free(intra_costs); } }
    const intra_summary = summarizeIntraCosts(intra_costs);

    const mv_inter_cost = estimateInterCosts(
        T,
        allocator,
        frame2,
        frame1,
        bit_depth,
        frame_rate,
        chroma_sampling,
        &me_stats_opt.*.?,
    )?;

    const imp_block_cost = estimateImportanceBlockDifference(T, frame2, frame1);
    const threshold = intra_summary.mean_cost * (1.0 - STANDARD_BIAS);

    return ScenecutResult {
        inter_cost: mv_inter_cost,
        imp_block_cost: imp_block_cost,
        backward_adjusted_cost: 0.0,
        forward_adjusted_cost: 0.0,
        threshold: threshold,
    };
}

/// Evaluates whether a `ScenecutResult` qualifies as a scene cut given adaptive backward/forward
/// lookahead costs in `score_deque`.
pub fn evaluateAdaptiveScenecut(
    score_deque: []ScenecutResult,
    deque_offset: usize,
    lookahead_offset: usize,
): bool {
    if (score_deque.len == 0 or deque_offset >= score_deque.len) return false;
    let current = &score_deque[deque_offset];

    // Compute backward mean cost (up to `deque_offset` preceding frames)
    let back_sum: f64 = 0.0;
    let back_cnt: usize = 0;
    let i: usize = 0;
    while (i < deque_offset) {
        back_sum += score_deque[i].inter_cost;
        back_cnt += 1;
        i += 1;
    }
    const back_mean = if (back_cnt > 0) back_sum / @as(f64, @floatFromInt(back_cnt)) else 0.0;

    // Compute forward mean cost (up to `lookahead_offset` following frames) for flash suppression
    let fwd_sum: f64 = 0.0;
    let fwd_cnt: usize = 0;
    const fwd_end = @min(score_deque.len, deque_offset + 1 + lookahead_offset);
    let j: usize = deque_offset + 1;
    while (j < fwd_end) {
        fwd_sum += score_deque[j].inter_cost;
        fwd_cnt += 1;
        j += 1;
    }
    const fwd_mean = if (fwd_cnt > 0) fwd_sum / @as(f64, @floatFromInt(fwd_cnt)) else 0.0;

    current.backward_adjusted_cost = @max(0.0, current.inter_cost - back_mean);
    current.forward_adjusted_cost = @max(0.0, current.inter_cost - fwd_mean);

    // Threshold check matching rav1e's dual condition (inter cost + importance block diff)
    const exceeds_inter = current.inter_cost >= current.threshold and
        current.backward_adjusted_cost >= current.threshold * 0.5 and
        (fwd_cnt == 0 or current.forward_adjusted_cost >= current.threshold * 0.25);

    const exceeds_imp = current.imp_block_cost >= IMP_BLOCK_DIFF_THRESHOLD;
    return exceeds_inter and exceeds_imp;
}
