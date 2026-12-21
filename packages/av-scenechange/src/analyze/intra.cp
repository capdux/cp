// Per-block 8x8 intra cost estimation using spatial prediction and 8x8 Hadamard SATD.
const std = @import("std");
import { Frame, Plane, pixelToU16, assertPixelType } from "v-frame";
import { PredictionVariant, predictDc8x8, predictH8x8, predictV8x8, predictSmooth8x8, predictPaeth8x8 } from "../data/prediction.cp";
import { satd8x8U16 } from "../data/satd.cp";
import { IMPORTANCE_BLOCK_SIZE } from "./importance.cp";

pub const INTRA_BLOCK_SIZE: usize = IMPORTANCE_BLOCK_SIZE; // 8x8

/// Summary statistics of intra costs for a single frame.
pub const IntraCostSummary = struct {
    block_count: usize,
    total_cost: u64,
    mean_cost: f64,
    max_cost: u32,
    min_cost: u32,
};

fn extractBlock8x8(comptime T: type, plane: *const Plane(T), px: usize, py: usize, out: *[64]u16) {
    const origin = plane.geometry().dataOrigin();
    const stride = plane.geometry().stride();
    const data = plane.data();
    const w = plane.width();
    const h = plane.height();

    let r: usize = 0;
    while (r < 8) {
        const y = @min(py + r, h - 1);
        const row_off = origin + y * stride;
        let c: usize = 0;
        while (c < 8) {
            const x = @min(px + c, w - 1);
            out[r * 8 + c] = pixelToU16(T, data[row_off + x]);
            c += 1;
        }
        r += 1;
    }
}

fn extractEdges8x8(
    comptime T: type,
    plane: *const Plane(T),
    px: usize,
    py: usize,
    bit_depth: usize,
    above: *[8]u16,
    left: *[8]u16,
    top_left: *u16,
) {
    const origin = plane.geometry().dataOrigin();
    const stride = plane.geometry().stride();
    const data = plane.data();
    const w = plane.width();
    const h = plane.height();
    const mid: u16 = @as(u16, 1) << @as(u4, @intCast(bit_depth - 1));

    if (py > 0) {
        const row_off = origin + (py - 1) * stride;
        let c: usize = 0;
        while (c < 8) {
            const x = @min(px + c, w - 1);
            above[c] = pixelToU16(T, data[row_off + x]);
            c += 1;
        }
    } else {
        @memset(above, mid);
    }

    if (px > 0) {
        let r: usize = 0;
        while (r < 8) {
            const y = @min(py + r, h - 1);
            left[r] = pixelToU16(T, data[origin + y * stride + (px - 1)]);
            r += 1;
        }
    } else {
        @memset(left, mid);
    }

    if (px > 0 and py > 0) {
        top_left.* = pixelToU16(T, data[origin + (py - 1) * stride + (px - 1)]);
    } else if (py > 0) {
        top_left.* = above[0];
    } else if (px > 0) {
        top_left.* = left[0];
    } else {
        top_left.* = mid;
    }
}

/// Estimates the minimum 8x8 intra SATD cost for every 8x8 block in `frame`'s luma plane.
/// Evaluates DC, Vertical, Horizontal, Smooth, and Paeth predictors (choosing the minimum cost).
pub fn estimateIntraCosts(
    comptime T: type,
    allocator: std.mem.Allocator,
    frame: *const Frame(T),
    bit_depth: usize,
): ![]u32 {
    assertPixelType(T);
    const plane = &frame.y_plane;
    const h_in_imp_b = plane.height() / INTRA_BLOCK_SIZE;
    const w_in_imp_b = plane.width() / INTRA_BLOCK_SIZE;
    const total_blocks = w_in_imp_b * h_in_imp_b;

    let costs = unsafe { allocator.alloc(u32, total_blocks) }?;
    if (total_blocks == 0) return costs;

    let org_blk: [64]u16 = undefined;
    let pred_blk: [64]u16 = undefined;
    let above: [8]u16 = undefined;
    let left: [8]u16 = undefined;
    let top_left: u16 = 0;

    let by: usize = 0;
    while (by < h_in_imp_b) {
        const py = by * INTRA_BLOCK_SIZE;
        let bx: usize = 0;
        while (bx < w_in_imp_b) {
            const px = bx * INTRA_BLOCK_SIZE;
            extractBlock8x8(T, plane, px, py, &org_blk);
            extractEdges8x8(T, plane, px, py, bit_depth, &above, &left, &top_left);

            const variant = PredictionVariant.fromPosition(bx, by);
            predictDc8x8(&pred_blk, variant, &above, &left, bit_depth);
            let best_cost = satd8x8U16(&org_blk, &pred_blk);

            if (variant.hasTop()) {
                predictV8x8(&pred_blk, &above);
                const v_cost = satd8x8U16(&org_blk, &pred_blk);
                if (v_cost < best_cost) best_cost = v_cost;
            }

            if (variant.hasLeft()) {
                predictH8x8(&pred_blk, &left);
                const h_cost = satd8x8U16(&org_blk, &pred_blk);
                if (h_cost < best_cost) best_cost = h_cost;
            }

            if (variant == .BOTH) {
                predictSmooth8x8(&pred_blk, &above, &left, bit_depth);
                const s_cost = satd8x8U16(&org_blk, &pred_blk);
                if (s_cost < best_cost) best_cost = s_cost;

                predictPaeth8x8(&pred_blk, &above, &left, top_left);
                const p_cost = satd8x8U16(&org_blk, &pred_blk);
                if (p_cost < best_cost) best_cost = p_cost;
            }

            // rav1e scales 8x8 intra SATD cost by block area normalization
            costs[by * w_in_imp_b + bx] = best_cost;
            bx += 1;
        }
        by += 1;
    }

    return costs;
}

/// Computes aggregate statistics (mean, min, max, total) over an intra cost slice.
pub fn summarizeIntraCosts(costs: []const u32): IntraCostSummary {
    if (costs.len == 0) {
        return IntraCostSummary {
            block_count: 0,
            total_cost: 0,
            mean_cost: 0.0,
            max_cost: 0,
            min_cost: 0,
        };
    }
    let total: u64 = 0;
    let max_v: u32 = 0;
    let min_v: u32 = std.math.maxInt(u32);
    for (c in costs) {
        total += @as(u64, c);
        if (c > max_v) max_v = c;
        if (c < min_v) min_v = c;
    }
    return IntraCostSummary {
        block_count: costs.len,
        total_cost: total,
        mean_cost: @as(f64, @floatFromInt(total)) / @as(f64, @floatFromInt(costs.len)),
        max_cost: max_v,
        min_cost: min_v,
    };
}
