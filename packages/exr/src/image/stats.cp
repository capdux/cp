// HDR image statistics, dynamic range diagnostics, and PSNR/RMSE quality comparison metrics.

const std = @import("std");
import { ExrError } from "../error.cp";
import { F16 } from "../math.cp";
import { FlatSamples } from "./mod.cp";
import { RgbaF32 } from "./recursive.cp";

/// Statistical summary of a single floating-point channel.
pub struct ChannelStats {
    pub sample_count: usize,
    pub finite_count: usize,
    pub nan_count: usize,
    pub inf_count: usize,
    pub negative_count: usize,
    pub min_val: f64,
    pub max_val: f64,
    pub mean: f64,
    pub variance: f64,
    pub std_dev: f64,
    pub rms: f64,

    /// Dynamic range in photographic stops (`log2(max / min_positive)`), or `0.0` if degenerate.
    pub fn dynamicRangeStops(): f64 {
        if (_.max_val <= 0.0 || _.min_val <= 0.0) return 0.0;
        return std.math.log2(_.max_val / _.min_val);
    }
}

/// Compute full statistical summary over an `f32` sample slice (using Welford's online algorithm).
pub fn computeStatsF32(samples: []const f32): ChannelStats {
    let stats = ChannelStats {
        sample_count: samples.len,
        finite_count: 0,
        nan_count: 0,
        inf_count: 0,
        negative_count: 0,
        min_val: std.math.inf(f64),
        max_val: -std.math.inf(f64),
        mean: 0.0,
        variance: 0.0,
        std_dev: 0.0,
        rms: 0.0,
    };

    let m2: f64 = 0.0;
    let sum_sq: f64 = 0.0;

    for (v_f32 of samples) {
        if (std.math.isNan(v_f32)) {
            stats.nan_count += 1;
            continue;
        }
        if (std.math.isInf(v_f32)) {
            stats.inf_count += 1;
            continue;
        }
        const v: f64 = v_f32 as f64;
        if (v < 0.0) stats.negative_count += 1;
        if (v < stats.min_val) stats.min_val = v;
        if (v > stats.max_val) stats.max_val = v;

        stats.finite_count += 1;
        const delta = v - stats.mean;
        stats.mean += delta / (stats.finite_count as f64);
        const delta2 = v - stats.mean;
        m2 += delta * delta2;
        sum_sq += v * v;
    }

    if (stats.finite_count == 0) {
        stats.min_val = 0.0;
        stats.max_val = 0.0;
    } else {
        stats.variance = m2 / (stats.finite_count as f64);
        stats.std_dev = @sqrt(stats.variance);
        stats.rms = @sqrt(sum_sq / (stats.finite_count as f64));
    }

    return stats;
}

/// Compute statistics over a `FlatSamples` channel (supports `F16`, `F32`, and `U32`).
pub fn computeStatsFlatSamples(samples: FlatSamples): ChannelStats {
    const n = samples.len();
    let stats = ChannelStats {
        sample_count: n,
        finite_count: 0,
        nan_count: 0,
        inf_count: 0,
        negative_count: 0,
        min_val: std.math.inf(f64),
        max_val: -std.math.inf(f64),
        mean: 0.0,
        variance: 0.0,
        std_dev: 0.0,
        rms: 0.0,
    };

    let m2: f64 = 0.0;
    let sum_sq: f64 = 0.0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const v_f32 = samples.getF32(i);
        if (std.math.isNan(v_f32)) {
            stats.nan_count += 1;
            continue;
        }
        if (std.math.isInf(v_f32)) {
            stats.inf_count += 1;
            continue;
        }
        const v: f64 = v_f32 as f64;
        if (v < 0.0) stats.negative_count += 1;
        if (v < stats.min_val) stats.min_val = v;
        if (v > stats.max_val) stats.max_val = v;

        stats.finite_count += 1;
        const delta = v - stats.mean;
        stats.mean += delta / (stats.finite_count as f64);
        const delta2 = v - stats.mean;
        m2 += delta * delta2;
        sum_sq += v * v;
    }

    if (stats.finite_count == 0) {
        stats.min_val = 0.0;
        stats.max_val = 0.0;
    } else {
        stats.variance = m2 / (stats.finite_count as f64);
        stats.std_dev = @sqrt(stats.variance);
        stats.rms = @sqrt(sum_sq / (stats.finite_count as f64));
    }

    return stats;
}

/// Compute log-average luminance (`exp(mean(ln(delta + Y)))`) of an `RgbaF32` HDR image
/// for photographic auto-exposure estimation (Reinhard 2002).
pub fn logAverageLuminance(pixels: []const RgbaF32): f64 {
    if (pixels.len == 0) return 0.0;
    const delta: f64 = 1e-4;
    let sum_log: f64 = 0.0;
    let count: usize = 0;

    for (p of pixels) {
        const lum = p.rgb().luminance();
        if (std.math.isFinite(lum) && lum >= 0.0) {
            sum_log += @log(delta + (lum as f64));
            count += 1;
        }
    }

    if (count == 0) return 0.0;
    return @exp(sum_log / (count as f64));
}

/// Quality comparison metrics between a reference buffer and a reconstructed/lossy buffer.
pub struct ImageDiffMetrics {
    pub max_abs_error: f64,
    pub mean_abs_error: f64,
    pub rmse: f64,
    pub psnr_db: f64,
}

/// Compute MAE, MaxAE, RMSE, and PSNR (relative to `peak_value`) between two `f32` slices.
pub fn compareBuffersF32(
    reference: []const f32,
    actual: []const f32,
    peak_value: f64,
): ImageDiffMetrics ! ExrError {
    if (reference.len != actual.len) return ExrError.InvalidBounds;
    if (reference.len == 0) {
        return ImageDiffMetrics {
            max_abs_error: 0.0,
            mean_abs_error: 0.0,
            rmse: 0.0,
            psnr_db: std.math.inf(f64),
        };
    }

    let max_err: f64 = 0.0;
    let sum_abs: f64 = 0.0;
    let sum_sq: f64 = 0.0;
    let i: usize = 0;
    while (i < reference.len) : (i += 1) {
        const diff = @abs((reference[i] as f64) - (actual[i] as f64));
        if (diff > max_err) max_err = diff;
        sum_abs += diff;
        sum_sq += diff * diff;
    }

    const n = reference.len as f64;
    const mse = sum_sq / n;
    const rmse = @sqrt(mse);
    const psnr: f64 = if (rmse <= 0.0)
        std.math.inf(f64)
    else
        20.0 * std.math.log10(peak_value / rmse);

    return ImageDiffMetrics {
        max_abs_error: max_err,
        mean_abs_error: sum_abs / n,
        rmse: rmse,
        psnr_db: psnr,
    };
}
