// Intra prediction variants and 8x8 spatial predictors (DC, V, H, Smooth, Paeth).
const std = @import("std");
import { clamp } from "../math.cp";

/// Edge availability variant for DC/intra prediction (matching rav1e's `PredictionVariant`).
pub const PredictionVariant = enum(u8) {
    NONE = 0,
    LEFT = 1,
    TOP = 2,
    BOTH = 3,

    pub static fn fromPosition(x: usize, y: usize): PredictionVariant {
        if (x > 0 and y > 0) return .BOTH;
        if (x > 0) return .LEFT;
        if (y > 0) return .TOP;
        return .NONE;
    }

    pub fn hasLeft(): bool {
        return _ == .LEFT or _ == .BOTH;
    }

    pub fn hasTop(): bool {
        return _ == .TOP or _ == .BOTH;
    }
};

/// AV1 intra prediction modes supported by scenechange intra cost analysis.
pub const IntraMode = enum(u8) {
    DC_PRED = 0,
    V_PRED = 1,
    H_PRED = 2,
    SMOOTH_PRED = 3,
    SMOOTH_V_PRED = 4,
    SMOOTH_H_PRED = 5,
    PAETH_PRED = 6,

    pub fn name(): []const u8 {
        return switch (_) {
            .DC_PRED => "DC_PRED",
            .V_PRED => "V_PRED",
            .H_PRED => "H_PRED",
            .SMOOTH_PRED => "SMOOTH_PRED",
            .SMOOTH_V_PRED => "SMOOTH_V_PRED",
            .SMOOTH_H_PRED => "SMOOTH_H_PRED",
            .PAETH_PRED => "PAETH_PRED",
        };
    }
};

/// 8-point smooth prediction weights from the AV1 specification (`sm_weight_arrays[8]`).
pub const SM_WEIGHTS_8: [8]u16 = [255, 149, 85, 64, 50, 40, 32, 26];

/// Computes the 8x8 DC prediction value for the given edge samples and bit depth.
pub fn computeDcValue8x8(
    variant: PredictionVariant,
    above: *const [8]u16,
    left: *const [8]u16,
    bit_depth: usize,
): u16 {
    return switch (variant) {
        .NONE => @as(u16, 1) << @as(u4, @intCast(bit_depth - 1)),
        .LEFT => blk: {
            let sum: u32 = 0;
            for (v in left.*) sum += v;
            break :blk @intCast((sum + 4) >> 3);
        },
        .TOP => blk: {
            let sum: u32 = 0;
            for (v in above.*) sum += v;
            break :blk @intCast((sum + 4) >> 3);
        },
        .BOTH => blk: {
            let sum: u32 = 0;
            for (v in above.*) sum += v;
            for (v in left.*) sum += v;
            break :blk @intCast((sum + 8) >> 4);
        },
    };
}

/// Fills an 8x8 prediction block using DC prediction.
pub fn predictDc8x8(
    out: *[64]u16,
    variant: PredictionVariant,
    above: *const [8]u16,
    left: *const [8]u16,
    bit_depth: usize,
) {
    const dc = computeDcValue8x8(variant, above, left, bit_depth);
    @memset(out, dc);
}

/// Fills an 8x8 prediction block using vertical (`V_PRED`) prediction.
pub fn predictV8x8(out: *[64]u16, above: *const [8]u16) {
    let r: usize = 0;
    while (r < 8) {
        @memcpy(out[r * 8 .. r * 8 + 8], above);
        r += 1;
    }
}

/// Fills an 8x8 prediction block using horizontal (`H_PRED`) prediction.
pub fn predictH8x8(out: *[64]u16, left: *const [8]u16) {
    let r: usize = 0;
    while (r < 8) {
        @memset(out[r * 8 .. r * 8 + 8], left[r]);
        r += 1;
    }
}

/// Fills an 8x8 prediction block using AV1 `PAETH_PRED` (gradient predictor).
pub fn predictPaeth8x8(
    out: *[64]u16,
    above: *const [8]u16,
    left: *const [8]u16,
    top_left: u16,
) {
    const tl: i32 = @intCast(top_left);
    let r: usize = 0;
    while (r < 8) {
        const l: i32 = @intCast(left[r]);
        let c: usize = 0;
        while (c < 8) {
            const t: i32 = @intCast(above[c]);
            const base = t + l - tl;
            const p_left = @abs(base - l);
            const p_top = @abs(base - t);
            const p_tl = @abs(base - tl);
            if (p_left <= p_top and p_left <= p_tl) {
                out[r * 8 + c] = left[r];
            } else if (p_top <= p_tl) {
                out[r * 8 + c] = above[c];
            } else {
                out[r * 8 + c] = top_left;
            }
            c += 1;
        }
        r += 1;
    }
}

/// Fills an 8x8 prediction block using AV1 `SMOOTH_PRED`.
pub fn predictSmooth8x8(
    out: *[64]u16,
    above: *const [8]u16,
    left: *const [8]u16,
    bit_depth: usize,
) {
    const max_val: i32 = (@as(i32, 1) << @as(u5, @intCast(bit_depth))) - 1;
    const below_pred: u32 = left[7];
    const right_pred: u32 = above[7];
    let r: usize = 0;
    while (r < 8) {
        const wy: u32 = SM_WEIGHTS_8[r];
        let c: usize = 0;
        while (c < 8) {
            const wx: u32 = SM_WEIGHTS_8[c];
            const pred_num: u32 = wy * @as(u32, above[c]) +
                (256 - wy) * below_pred +
                wx * @as(u32, left[r]) +
                (256 - wx) * right_pred +
                256;
            const pred_val: i32 = @intCast(pred_num >> 9);
            out[r * 8 + c] = @intCast(clamp(i32, pred_val, 0, max_val));
            c += 1;
        }
        r += 1;
    }
}
