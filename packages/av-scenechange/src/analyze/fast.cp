// Fast scene change detection mode: resolution-adaptive box downscaling + average pixel SAD.
const std = @import("std");
import { Frame, Plane, assertPixelType } from "v-frame";
import { fastIdiv } from "../math.cp";
import { downscale, downscaleInPlace } from "../data/plane.cp";
import { sadPlane } from "../data/sad.cp";

/// Empirically tuned default threshold for 8-bit fast pixel-difference scenecut detection.
pub const FAST_THRESHOLD: f64 = 18.0;

/// Scene detection algorithm speed/accuracy mode.
pub const SceneDetectionSpeed = enum(u8) {
    /// Fastest scene detection using downscaled pixel-wise SAD comparison.
    Fast = 0,
    /// Full scene detection using intra/inter SATD costs, motion vectors, and importance blocks.
    Standard = 1,
    /// No content-based detection; only place keyframes at fixed intervals.
    None = 2,

    pub fn name(): []const u8 {
        return switch (_) {
            .Fast => "Fast",
            .Standard => "Standard",
            .None => "None",
        };
    }
};

/// Per-frame scenecut scoring result produced by Fast or Standard analysis.
pub const ScenecutResult = struct {
    /// Raw inter-frame cost (pixel SAD in Fast mode, motion-compensated SATD in Standard mode).
    inter_cost: f64,
    /// 8x8 importance block mean luma difference.
    imp_block_cost: f64,
    /// Backward-adjusted cost relative to preceding frames in the score deque.
    backward_adjusted_cost: f64,
    /// Forward-adjusted cost relative to lookahead frames (flash suppression).
    forward_adjusted_cost: f64,
    /// Threshold against which costs are compared.
    threshold: f64,

    pub static fn zero(threshold: f64): ScenecutResult {
        return ScenecutResult {
            inter_cost: 0.0,
            imp_block_cost: 0.0,
            backward_adjusted_cost: 0.0,
            forward_adjusted_cost: 0.0,
            threshold: threshold,
        };
    }

    pub fn exceedsThreshold(): bool {
        return _.inter_cost >= _.threshold;
    }
};

/// Selects the power-of-two downscaling factor for `Fast` mode based on the shorter frame edge.
/// Matches upstream `detect_scale_factor` table exactly:
/// - `<= 240`: `1` (no downscale)
/// - `241..=480`: `2`
/// - `481..=720`: `4`
/// - `721..=1080`: `8`
/// - `1081..=1600`: `16`
/// - `> 1600`: `32`
pub fn detectScaleFactor(width: usize, height: usize, speed_mode: SceneDetectionSpeed): usize {
    if (speed_mode != .Fast) return 1;
    const small_edge = @min(width, height);
    if (small_edge <= 240) return 1;
    if (small_edge <= 480) return 2;
    if (small_edge <= 720) return 4;
    if (small_edge <= 1080) return 8;
    if (small_edge <= 1600) return 16;
    return 32;
}

/// Computes the average SAD per pixel between two `Plane(T)`s normalized by `scaled_pixels`.
pub fn deltaInPlanes(
    comptime T: type,
    plane1: *const Plane(T),
    plane2: *const Plane(T),
    scaled_pixels: usize,
): f64 {
    assertPixelType(T);
    const delta = sadPlane(T, plane1, plane2);
    const denom = @max(@as(usize, 1), scaled_pixels);
    return @as(f64, @floatFromInt(delta)) / @as(f64, @floatFromInt(denom));
}

/// Executes a fast scenecut comparison between `frame1` and `frame2`, optionally downscaling
/// by `scale_factor` (> 1) into reusable planes `buf0`/`buf1`.
pub fn runFastScenecut(
    comptime T: type,
    allocator: std.mem.Allocator,
    frame1: *const Frame(T),
    frame2: *const Frame(T),
    scale_factor: usize,
    scaled_pixels: usize,
    threshold: f64,
    buf0: *(Plane(T)?),
    buf1: *(Plane(T)?),
): !ScenecutResult {
    assertPixelType(T);
    let delta: f64 = 0.0;

    if (scale_factor > 1) {
        if (buf0.* != null and buf1.* != null) {
            const tmp = buf0.*.?;
            buf0.* = buf1.*.?;
            buf1.* = tmp;
            downscaleInPlace(T, &frame2.y_plane, &buf1.*.?, scale_factor);
        } else {
            buf0.* = downscale(T, allocator, &frame1.y_plane, scale_factor)?;
            buf1.* = downscale(T, allocator, &frame2.y_plane, scale_factor)?;
        }
        delta = deltaInPlanes(T, &buf0.*.?, &buf1.*.?, scaled_pixels);
    } else {
        delta = deltaInPlanes(T, &frame1.y_plane, &frame2.y_plane, scaled_pixels);
    }

    return ScenecutResult {
        inter_cost: delta,
        imp_block_cost: delta,
        backward_adjusted_cost: delta,
        forward_adjusted_cost: delta,
        threshold: threshold,
    };
}
