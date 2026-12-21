// Importance block difference metric (8x8 mean luma delta across frames).
const std = @import("std");
import { Frame, Plane, pixelToU16, assertPixelType } from "v-frame";

pub const BLOCK_TO_PLANE_SHIFT: usize = 2;
pub const IMPORTANCE_BLOCK_TO_BLOCK_SHIFT: usize = 1;
/// Size of blocks for the importance computation, in pixels (8x8).
pub const IMPORTANCE_BLOCK_SIZE: usize = @as(usize, 1) << (IMPORTANCE_BLOCK_TO_BLOCK_SHIFT + BLOCK_TO_PLANE_SHIFT);
pub const IMP_BLOCK_MV_UNITS_PER_PIXEL: i64 = 8;
pub const IMP_BLOCK_SIZE_IN_MV_UNITS: i64 = @as(i64, @intCast(IMPORTANCE_BLOCK_SIZE)) * IMP_BLOCK_MV_UNITS_PER_PIXEL;
/// Empirically tuned threshold for importance block mean difference.
pub const IMP_BLOCK_DIFF_THRESHOLD: f64 = 7.0;

/// Sums all 64 pixels in the 8x8 importance block at block coordinates `(bx, by)`.
pub fn sum8x8Block(comptime T: type, plane: *const Plane(T), bx: usize, by: usize): i64 {
    assertPixelType(T);
    const px = bx * IMPORTANCE_BLOCK_SIZE;
    const py = by * IMPORTANCE_BLOCK_SIZE;
    const origin = plane.geometry().dataOrigin();
    const stride = plane.geometry().stride();
    const data = plane.data();

    let acc: i64 = 0;
    let row_idx: usize = 0;
    while (row_idx < IMPORTANCE_BLOCK_SIZE) {
        const row_start = origin + (py + row_idx) * stride + px;
        let col_idx: usize = 0;
        while (col_idx < IMPORTANCE_BLOCK_SIZE) {
            acc += @as(i64, pixelToU16(T, data[row_start + col_idx]));
            col_idx += 1;
        }
        row_idx += 1;
    }
    return acc;
}

/// Estimates the average 8x8 importance block mean difference between `frame` and `ref_frame`.
/// Matches upstream `estimate_importance_block_difference` formula exactly.
pub fn estimateImportanceBlockDifference(
    comptime T: type,
    frame: *const Frame(T),
    ref_frame: *const Frame(T),
): f64 {
    assertPixelType(T);
    const plane_org = &frame.y_plane;
    const plane_ref = &ref_frame.y_plane;
    const h_in_imp_b = plane_org.height() / IMPORTANCE_BLOCK_SIZE;
    const w_in_imp_b = plane_org.width() / IMPORTANCE_BLOCK_SIZE;
    if (w_in_imp_b == 0 or h_in_imp_b == 0) return 0.0;

    const count: i64 = @intCast(IMPORTANCE_BLOCK_SIZE * IMPORTANCE_BLOCK_SIZE);
    const half: i64 = @divTrunc(count, 2);
    let imp_block_costs: u64 = 0;

    let by: usize = 0;
    while (by < h_in_imp_b) {
        let bx: usize = 0;
        while (bx < w_in_imp_b) {
            const sum_org = sum8x8Block(T, plane_org, bx, by);
            const sum_ref = sum8x8Block(T, plane_ref, bx, by);
            const mean_org = @divTrunc(sum_org + half, count);
            const mean_ref = @divTrunc(sum_ref + half, count);
            const diff = @abs(mean_org - mean_ref);
            imp_block_costs += @as(u64, diff);
            bx += 1;
        }
        by += 1;
    }

    return @as(f64, @floatFromInt(imp_block_costs)) / @as(f64, @floatFromInt(w_in_imp_b * h_in_imp_b));
}

/// Computes the per-block importance difference map into a caller-owned slice.
pub fn computeImportanceMap(
    comptime T: type,
    allocator: std.mem.Allocator,
    frame: *const Frame(T),
    ref_frame: *const Frame(T),
): ![]u32 {
    assertPixelType(T);
    const plane_org = &frame.y_plane;
    const plane_ref = &ref_frame.y_plane;
    const h_in_imp_b = plane_org.height() / IMPORTANCE_BLOCK_SIZE;
    const w_in_imp_b = plane_org.width() / IMPORTANCE_BLOCK_SIZE;
    let out = unsafe { allocator.alloc(u32, w_in_imp_b * h_in_imp_b) }?;

    const count: i64 = @intCast(IMPORTANCE_BLOCK_SIZE * IMPORTANCE_BLOCK_SIZE);
    const half: i64 = @divTrunc(count, 2);
    let by: usize = 0;
    while (by < h_in_imp_b) {
        let bx: usize = 0;
        while (bx < w_in_imp_b) {
            const sum_org = sum8x8Block(T, plane_org, bx, by);
            const sum_ref = sum8x8Block(T, plane_ref, bx, by);
            const mean_org = @divTrunc(sum_org + half, count);
            const mean_ref = @divTrunc(sum_ref + half, count);
            out[by * w_in_imp_b + bx] = @intCast(@abs(mean_org - mean_ref));
            bx += 1;
        }
        by += 1;
    }
    return out;
}
