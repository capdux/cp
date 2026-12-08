// CFF / CFF2 `FontMatrix` normalization, stem darkening curves, and counter-hint
// helpers.
//
// Ported from `skrifa::outline::cff::{mod, hint}` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Fixed } from "../../../../font-types/src/index.cp";
import { Transform } from "../../color/mod.cp";
import { FIXED_ONE, fixedMul, fixedDiv, f32ToFixed, fixedToF32 } from "./hint.cp";

// ============================================================================
// CffFontMatrix — 6-Element PostScript FontMatrix Decomposition
// ============================================================================

/// Represents a 6-element PostScript `FontMatrix` `[xx, yx, xy, yy, dx, dy]`
/// normalized to an effective scale factor plus unit-normalized sub-matrix
/// (matching FreeType / `skrifa::outline::cff::normalize_font_matrix`).
pub struct NormalizedFontMatrix {
    /// Effective vertical scale (`unitsPerEm` reciprocal denominator).
    scale: i32,
    /// Normalized 2x2 + translation matrix applied after scaling.
    transform: Transform,
    /// True if the matrix is the standard identity-scaled `0.001` matrix.
    isStandard: bool,

    /// Standard CFF FontMatrix `[0.001, 0, 0, 0.001, 0, 0]`.
    pub static fn standard(): NormalizedFontMatrix {
        return NormalizedFontMatrix {
            .scale = FIXED_ONE,
            .transform = Transform.IDENTITY,
            .isStandard = true,
        };
    }

    /// Normalizes a raw 6-element `f64` PostScript `FontMatrix` given `ppem`
    /// and `unitsPerEm`.
    pub static fn fromRaw(raw: [6]f64, ppem: f32, unitsPerEm: u16): NormalizedFontMatrix {
        const maxComp = @max(@max(@abs(raw[0]), @abs(raw[1])), @max(@abs(raw[2]), @abs(raw[3])));
        if (maxComp < 1e-12) {
            return NormalizedFontMatrix.standard();
        }
        // Standard matrix has xx == yy == 1/upem and yx == xy == dx == dy == 0
        const expected = if (unitsPerEm != 0) 1.0 / @as(f64, @floatFromInt(unitsPerEm)) else 0.001;
        const isStd = (@abs(raw[0] - expected) < 1e-7) and
            (@abs(raw[3] - expected) < 1e-7) and
            (@abs(raw[1]) < 1e-7) and
            (@abs(raw[2]) < 1e-7) and
            (@abs(raw[4]) < 1e-7) and
            (@abs(raw[5]) < 1e-7);

        const effScaleF: f64 = @as(f64, ppem) * maxComp;
        const invMax = 1.0 / maxComp;
        const scaleF32: f32 = @floatCast(effScaleF);
        const xxF32: f32 = @floatCast(raw[0] * invMax);
        const yxF32: f32 = @floatCast(raw[1] * invMax);
        const xyF32: f32 = @floatCast(raw[2] * invMax);
        const yyF32: f32 = @floatCast(raw[3] * invMax);
        const dxF32: f32 = @floatCast(raw[4] * @as(f64, ppem));
        const dyF32: f32 = @floatCast(raw[5] * @as(f64, ppem));
        return NormalizedFontMatrix {
            .scale = f32ToFixed(scaleF32),
            .transform = Transform.new(xxF32, yxF32, xyF32, yyF32, dxF32, dyF32),
            .isStandard = isStd,
        };
    }

    /// Combines a TopDict matrix and a FontDict (subfont) matrix (`top * sub`).
    pub static fn multiplyRaw(top: [6]f64, sub: [6]f64): [6]f64 {
        return .{
            top[0] * sub[0] + top[2] * sub[1],
            top[1] * sub[0] + top[3] * sub[1],
            top[0] * sub[2] + top[2] * sub[3],
            top[1] * sub[2] + top[3] * sub[3],
            top[0] * sub[4] + top[2] * sub[5] + top[4],
            top[1] * sub[4] + top[3] * sub[5] + top[5],
        };
    }
}

// ============================================================================
// Adobe CFF2 Piecewise-Linear Stem Darkening Parameters
// ============================================================================

/// Four `(scaledStemWidth, darkenAmount)` control points in 1/1000-em units,
/// matching Adobe's `cf2_computeDarkening` / FreeType `darkening_parameters`.
pub struct DarkeningParams {
    x1: i32,
    y1: i32,
    x2: i32,
    y2: i32,
    x3: i32,
    y3: i32,
    x4: i32,
    y4: i32,

    /// Default Adobe CFF2 darkening curve: (500, 400), (1000, 275), (1667, 275), (2333, 0).
    pub const DEFAULT: DarkeningParams = .{
        .x1 = 500,
        .y1 = 400,
        .x2 = 1000,
        .y2 = 275,
        .x3 = 1667,
        .y3 = 275,
        .x4 = 2333,
        .y4 = 0,
    };

    /// Evaluates the darkening amount (in character-space 16.16 Fixed units) for
    /// `scaledStem` (device-space pixels * 1000) and `scale` (`ppem / upem` in 16.16 Fixed).
    pub fn evaluate(scale: i32, stdWidth: i32): i32 {
        if (scale <= 0 or stdWidth <= 0) return 0;
        // Convert scaled stem width into 1/1000-pixel units
        const stemPx = fixedToF32(fixedMul(stdWidth, scale));
        const s: i32 = @intFromFloat(@round(stemPx * 1000.0));
        if (s >= _.x4) return 0;

        let darkenPer1000: f32 = 0.0;
        if (s <= _.x1) {
            darkenPer1000 = @as(f32, @floatFromInt(_.y1));
        } else if (s <= _.x2) {
            const t = @as(f32, @floatFromInt(s - _.x1)) / @as(f32, @floatFromInt(@max(1, _.x2 - _.x1)));
            darkenPer1000 = @as(f32, @floatFromInt(_.y1)) + t * @as(f32, @floatFromInt(_.y2 - _.y1));
        } else if (s <= _.x3) {
            const t = @as(f32, @floatFromInt(s - _.x2)) / @as(f32, @floatFromInt(@max(1, _.x3 - _.x2)));
            darkenPer1000 = @as(f32, @floatFromInt(_.y2)) + t * @as(f32, @floatFromInt(_.y3 - _.y2));
        } else {
            const t = @as(f32, @floatFromInt(s - _.x3)) / @as(f32, @floatFromInt(@max(1, _.x4 - _.x3)));
            darkenPer1000 = @as(f32, @floatFromInt(_.y3)) + t * @as(f32, @floatFromInt(_.y4 - _.y3));
        }

        // Convert device-space darkening (in pixels) back to character-space 16.16 Fixed
        const darkenPx = darkenPer1000 / 1000.0;
        const darkenDs = f32ToFixed(darkenPx);
        return fixedDiv(darkenDs, scale);
    }
}
