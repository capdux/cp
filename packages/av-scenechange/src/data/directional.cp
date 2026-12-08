// AV1 8x8 directional and smooth-axis intra predictors (D45, D67, D113, D135, D157, D203, SMOOTH_V, SMOOTH_H).
const std = @import("std");
import { clamp } from "../math.cp";
import { PredictionVariant, SM_WEIGHTS_8, predictDc8x8, predictV8x8, predictH8x8, predictSmooth8x8, predictPaeth8x8 } from "./prediction.cp";
import { satd8x8U16 } from "./satd.cp";

/// Full set of 13 AV1 luma intra prediction modes.
pub const DirectionalMode = enum(u8) {
    DC_PRED = 0,
    V_PRED = 1,
    H_PRED = 2,
    D45_PRED = 3,
    D135_PRED = 4,
    D113_PRED = 5,
    D157_PRED = 6,
    D203_PRED = 7,
    D67_PRED = 8,
    SMOOTH_PRED = 9,
    SMOOTH_V_PRED = 10,
    SMOOTH_H_PRED = 11,
    PAETH_PRED = 12,

    pub fn isDirectional(): bool {
        return switch (_) {
            .V_PRED, .H_PRED, .D45_PRED, .D135_PRED, .D113_PRED, .D157_PRED, .D203_PRED, .D67_PRED => true,
            else => false,
        };
    }

    pub fn nominalAngle(): u16 {
        return switch (_) {
            .V_PRED => 90,
            .H_PRED => 180,
            .D45_PRED => 45,
            .D67_PRED => 67,
            .D113_PRED => 113,
            .D135_PRED => 135,
            .D157_PRED => 157,
            .D203_PRED => 203,
            else => 0,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .DC_PRED => "DC_PRED",
            .V_PRED => "V_PRED",
            .H_PRED => "H_PRED",
            .D45_PRED => "D45_PRED",
            .D135_PRED => "D135_PRED",
            .D113_PRED => "D113_PRED",
            .D157_PRED => "D157_PRED",
            .D203_PRED => "D203_PRED",
            .D67_PRED => "D67_PRED",
            .SMOOTH_PRED => "SMOOTH_PRED",
            .SMOOTH_V_PRED => "SMOOTH_V_PRED",
            .SMOOTH_H_PRED => "SMOOTH_H_PRED",
            .PAETH_PRED => "PAETH_PRED",
        };
    }
};

/// Result of exhaustive 8x8 intra mode search.
pub const BestIntraModeResult = struct {
    mode: DirectionalMode,
    satd_cost: u32,
};

/// Vertical smooth predictor (`SMOOTH_V_PRED`) using 8-point AV1 smooth weights.
pub fn predictSmoothV8x8(
    out: *[64]u16,
    above: *const [8]u16,
    left: *const [8]u16,
    bit_depth: usize,
) {
    const max_val: i32 = (@as(i32, 1) << @as(u5, @intCast(bit_depth))) - 1;
    const below_pred: u32 = left[7];
    let r: usize = 0;
    while (r < 8) {
        const wy: u32 = SM_WEIGHTS_8[r];
        let c: usize = 0;
        while (c < 8) {
            const pred_num: u32 = wy * @as(u32, above[c]) + (256 - wy) * below_pred + 128;
            const pred_val: i32 = @intCast(pred_num >> 8);
            out[r * 8 + c] = @intCast(clamp(i32, pred_val, 0, max_val));
            c += 1;
        }
        r += 1;
    }
}

/// Horizontal smooth predictor (`SMOOTH_H_PRED`) using 8-point AV1 smooth weights.
pub fn predictSmoothH8x8(
    out: *[64]u16,
    above: *const [8]u16,
    left: *const [8]u16,
    bit_depth: usize,
) {
    const max_val: i32 = (@as(i32, 1) << @as(u5, @intCast(bit_depth))) - 1;
    const right_pred: u32 = above[7];
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            const wx: u32 = SM_WEIGHTS_8[c];
            const pred_num: u32 = wx * @as(u32, left[r]) + (256 - wx) * right_pred + 128;
            const pred_val: i32 = @intCast(pred_num >> 8);
            out[r * 8 + c] = @intCast(clamp(i32, pred_val, 0, max_val));
            c += 1;
        }
        r += 1;
    }
}

/// 45-degree diagonal predictor (`D45_PRED`, bottom-left to top-right).
pub fn predictD45_8x8(out: *[64]u16, above: *const [8]u16) {
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            const idx = r + c;
            if (idx + 2 < 8) {
                const a: u32 = above[idx];
                const b: u32 = above[idx + 1];
                const d: u32 = above[idx + 2];
                out[r * 8 + c] = @intCast((a + 2 * b + d + 2) >> 2);
            } else if (idx + 1 < 8) {
                const a: u32 = above[idx];
                const b: u32 = above[idx + 1];
                out[r * 8 + c] = @intCast((a + b + 1) >> 1);
            } else {
                out[r * 8 + c] = above[7];
            }
            c += 1;
        }
        r += 1;
    }
}

/// 135-degree diagonal predictor (`D135_PRED`, top-left to bottom-right).
pub fn predictD135_8x8(
    out: *[64]u16,
    above: *const [8]u16,
    left: *const [8]u16,
    top_left: u16,
) {
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            if (c > r) {
                const idx = c - r - 1;
                const prev: u32 = if (idx == 0) top_left else above[idx - 1];
                const cur: u32 = above[idx];
                const next: u32 = if (idx + 1 < 8) above[idx + 1] else above[7];
                out[r * 8 + c] = @intCast((prev + 2 * cur + next + 2) >> 2);
            } else if (r > c) {
                const idx = r - c - 1;
                const prev: u32 = if (idx == 0) top_left else left[idx - 1];
                const cur: u32 = left[idx];
                const next: u32 = if (idx + 1 < 8) left[idx + 1] else left[7];
                out[r * 8 + c] = @intCast((prev + 2 * cur + next + 2) >> 2);
            } else {
                const a: u32 = above[0];
                const l: u32 = left[0];
                const tl: u32 = top_left;
                out[r * 8 + c] = @intCast((a + 2 * tl + l + 2) >> 2);
            }
            c += 1;
        }
        r += 1;
    }
}

/// 67-degree steep-right predictor (`D67_PRED`, dx = 1/2 per row).
pub fn predictD67_8x8(out: *[64]u16, above: *const [8]u16) {
    let r: usize = 0;
    while (r < 8) {
        const shift = r >> 1;
        const odd = (r & 1) != 0;
        let c: usize = 0;
        while (c < 8) {
            const idx = c + shift;
            if (idx >= 7) {
                out[r * 8 + c] = above[7];
            } else if (!odd) {
                out[r * 8 + c] = @intCast((@as(u32, above[idx]) + @as(u32, above[idx + 1]) + 1) >> 1);
            } else {
                const next = if (idx + 2 < 8) above[idx + 2] else above[7];
                out[r * 8 + c] = @intCast((@as(u32, above[idx]) + 2 * @as(u32, above[idx + 1]) + @as(u32, next) + 2) >> 2);
            }
            c += 1;
        }
        r += 1;
    }
}

/// 113-degree steep-left predictor (`D113_PRED`, dx = -1/2 per row).
pub fn predictD113_8x8(
    out: *[64]u16,
    above: *const [8]u16,
    left: *const [8]u16,
    top_left: u16,
) {
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            const x2: isize = @as(isize, @intCast(c)) * 2 - @as(isize, @intCast(r + 1));
            if (x2 >= 0) {
                const base: usize = @intCast(x2 >> 1);
                if ((x2 & 1) == 0) {
                    const a: u32 = if (base == 0) top_left else above[base - 1];
                    const b: u32 = above[base];
                    out[r * 8 + c] = @intCast((a + b + 1) >> 1);
                } else {
                    out[r * 8 + c] = above[base];
                }
            } else {
                const ly: usize = @min(@as(usize, 7), @as(usize, @intCast(-x2 - 1)));
                out[r * 8 + c] = left[ly];
            }
            c += 1;
        }
        r += 1;
    }
}

/// 157-degree shallow-left predictor (`D157_PRED`, dy = -1/2 per col).
pub fn predictD157_8x8(
    out: *[64]u16,
    above: *const [8]u16,
    left: *const [8]u16,
    top_left: u16,
) {
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            const y2: isize = @as(isize, @intCast(r)) * 2 - @as(isize, @intCast(c + 1));
            if (y2 >= 0) {
                const base: usize = @intCast(y2 >> 1);
                if ((y2 & 1) == 0) {
                    const a: u32 = if (base == 0) top_left else left[base - 1];
                    const b: u32 = left[base];
                    out[r * 8 + c] = @intCast((a + b + 1) >> 1);
                } else {
                    out[r * 8 + c] = left[base];
                }
            } else {
                const ax: usize = @min(@as(usize, 7), @as(usize, @intCast(-y2 - 1)));
                out[r * 8 + c] = above[ax];
            }
            c += 1;
        }
        r += 1;
    }
}

/// 203-degree shallow-upward predictor (`D203_PRED`, dy = +1/2 per col).
pub fn predictD203_8x8(out: *[64]u16, left: *const [8]u16) {
    let r: usize = 0;
    while (r < 8) {
        let c: usize = 0;
        while (c < 8) {
            const shift = c >> 1;
            const odd = (c & 1) != 0;
            const idx = r + shift;
            if (idx >= 7) {
                out[r * 8 + c] = left[7];
            } else if (!odd) {
                out[r * 8 + c] = @intCast((@as(u32, left[idx]) + @as(u32, left[idx + 1]) + 1) >> 1);
            } else {
                const next = if (idx + 2 < 8) left[idx + 2] else left[7];
                out[r * 8 + c] = @intCast((@as(u32, left[idx]) + 2 * @as(u32, left[idx + 1]) + @as(u32, next) + 2) >> 2);
            }
            c += 1;
        }
        r += 1;
    }
}

/// Dispatches any of the 13 AV1 `DirectionalMode` predictors into `out`.
pub fn predictMode8x8(
    mode: DirectionalMode,
    out: *[64]u16,
    variant: PredictionVariant,
    above: *const [8]u16,
    left: *const [8]u16,
    top_left: u16,
    bit_depth: usize,
) {
    switch (mode) {
        .DC_PRED => predictDc8x8(out, variant, above, left, bit_depth),
        .V_PRED => predictV8x8(out, above),
        .H_PRED => predictH8x8(out, left),
        .D45_PRED => predictD45_8x8(out, above),
        .D135_PRED => predictD135_8x8(out, above, left, top_left),
        .D113_PRED => predictD113_8x8(out, above, left, top_left),
        .D157_PRED => predictD157_8x8(out, above, left, top_left),
        .D203_PRED => predictD203_8x8(out, left),
        .D67_PRED => predictD67_8x8(out, above),
        .SMOOTH_PRED => predictSmooth8x8(out, above, left, bit_depth),
        .SMOOTH_V_PRED => predictSmoothV8x8(out, above, left, bit_depth),
        .SMOOTH_H_PRED => predictSmoothH8x8(out, above, left, bit_depth),
        .PAETH_PRED => predictPaeth8x8(out, above, left, top_left),
    }
}

/// Evaluates all available intra modes for an 8x8 block and returns the lowest-SATD mode.
pub fn selectBestIntraMode8x8(
    org: *const [64]u16,
    variant: PredictionVariant,
    above: *const [8]u16,
    left: *const [8]u16,
    top_left: u16,
    bit_depth: usize,
): BestIntraModeResult {
    let pred: [64]u16 = undefined;
    predictDc8x8(&pred, variant, above, left, bit_depth);
    let best = BestIntraModeResult {
        mode: .DC_PRED,
        satd_cost: satd8x8U16(org, &pred),
    };

    const all_modes: [12]DirectionalMode = [
        .V_PRED,
        .H_PRED,
        .D45_PRED,
        .D135_PRED,
        .D113_PRED,
        .D157_PRED,
        .D203_PRED,
        .D67_PRED,
        .SMOOTH_PRED,
        .SMOOTH_V_PRED,
        .SMOOTH_H_PRED,
        .PAETH_PRED,
    ];

    for (m in all_modes) {
        const needs_top = (m == .V_PRED or m == .D45_PRED or m == .D67_PRED or m == .D135_PRED or m == .D113_PRED or m == .D157_PRED or m == .SMOOTH_PRED or m == .SMOOTH_V_PRED or m == .SMOOTH_H_PRED or m == .PAETH_PRED);
        const needs_left = (m == .H_PRED or m == .D203_PRED or m == .D135_PRED or m == .D113_PRED or m == .D157_PRED or m == .SMOOTH_PRED or m == .SMOOTH_V_PRED or m == .SMOOTH_H_PRED or m == .PAETH_PRED);
        if (needs_top and !variant.hasTop()) continue;
        if (needs_left and !variant.hasLeft()) continue;

        predictMode8x8(m, &pred, variant, above, left, top_left, bit_depth);
        const c = satd8x8U16(org, &pred);
        if (c < best.satd_cost) {
            best = BestIntraModeResult { mode: m, satd_cost: c };
        }
    }
    return best;
}
