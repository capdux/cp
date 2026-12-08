// TrueType twilight zone manager, phantom-point metric adjuster, and
// composite hinting helpers (`TwilightZone`, `PhantomMetrics`).

const std = @import("std");
import { PointI32 } from "../../../../../font-types/src/index.cp";
import { PointFlags } from "../../../../../read-fonts/src/index.cp";
import { HintError } from "../../error.cp";
import { Zone } from "./zone.cp";
import { round26Dot6 } from "./math.cp";

// ============================================================================
// TwilightZone — Managed TrueType Zone 0 Buffer
// ============================================================================

/// Owns the backing buffers for TrueType Zone 0 (twilight zone), sized to
/// `maxp.maxTwilightPoints`.
pub struct TwilightZone {
    allocator: std.mem.Allocator,
    original: std.ArrayListUnmanaged(PointI32),
    points: std.ArrayListUnmanaged(PointI32),
    flags: std.ArrayListUnmanaged(PointFlags),
    touched: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator, pointCount: usize): TwilightZone! {
        const cap = @max(pointCount, 16);
        let tz = TwilightZone {
            .allocator = allocator,
            .original = std.ArrayListUnmanaged(PointI32).empty,
            .points = std.ArrayListUnmanaged(PointI32).empty,
            .flags = std.ArrayListUnmanaged(PointFlags).empty,
            .touched = std.ArrayListUnmanaged(u8).empty,
        };
        try tz.resize(cap);
        return tz;
    }

    pub fn deinit(*_) {
        _.original.deinit(_.allocator);
        _.points.deinit(_.allocator);
        _.flags.deinit(_.allocator);
        _.touched.deinit(_.allocator);
    }

    pub fn resize(*_, count: usize): void! {
        _.original.resize(_.allocator, count) catch return HintError.OutOfMemory;
        _.points.resize(_.allocator, count) catch return HintError.OutOfMemory;
        _.flags.resize(_.allocator, count) catch return HintError.OutOfMemory;
        _.touched.resize(_.allocator, count) catch return HintError.OutOfMemory;
        _.clear();
    }

    /// Zeroes all twilight points and touch flags.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.points.items.len) : (i += 1) {
            _.original.items[i] = PointI32.ZERO;
            _.points.items[i] = PointI32.ZERO;
            _.flags.items[i] = PointFlags { .bits = 0 };
            _.touched.items[i] = 0;
        }
    }

    pub fn len(): usize {
        return _.points.items.len;
    }

    /// Returns a `Zone` view over this twilight buffer.
    pub fn asZone(*_): Zone {
        return Zone {
            .unscaled = _.original.items,
            .original = _.original.items,
            .points = _.points.items,
            .flags = _.flags.items,
            .touched = _.touched.items,
            .contours = &.{},
        };
    }
}

// ============================================================================
// PhantomMetrics — TrueType 4-Phantom-Point Metric Extraction & Rounding
// ============================================================================

/// Encapsulates the 4 TrueType phantom points (`pp0` = left, `pp1` = right,
/// `pp2` = top, `pp3` = bottom) in `F26Dot6` pixel coordinates.
pub struct PhantomMetrics {
    pp0: PointI32,
    pp1: PointI32,
    pp2: PointI32,
    pp3: PointI32,

    pub static fn fromSlice(slice: []const PointI32): PhantomMetrics? {
        if (slice.len < 4) return null;
        return PhantomMetrics {
            .pp0 = slice[0],
            .pp1 = slice[1],
            .pp2 = slice[2],
            .pp3 = slice[3],
        };
    }

    /// Rounds horizontal phantom points `pp0.x` and `pp1.x` to integer pixels
    /// (matching FreeType's `tt_loader_set_pp`).
    pub fn roundHorizontal(*_) {
        _.pp0.x = round26Dot6(_.pp0.x);
        _.pp1.x = round26Dot6(_.pp1.x);
    }

    /// Returns the horizontal advance width in `F26Dot6` pixels (`pp1.x - pp0.x`).
    pub fn advanceWidthF26Dot6(): i32 {
        return _.pp1.x -% _.pp0.x;
    }

    /// Returns the horizontal advance width in floating-point pixels.
    pub fn advanceWidthPx(): f32 {
        return @as(f32, @floatFromInt(_.advanceWidthF26Dot6())) / 64.0;
    }

    /// Returns the left side bearing offset in floating-point pixels (`pp0.x / 64`).
    pub fn lsbPx(): f32 {
        return @as(f32, @floatFromInt(_.pp0.x)) / 64.0;
    }

    /// Returns the vertical advance height in `F26Dot6` pixels (`pp2.y - pp3.y`).
    pub fn advanceHeightF26Dot6(): i32 {
        return _.pp2.y -% _.pp3.y;
    }

    /// Returns the vertical advance height in floating-point pixels.
    pub fn advanceHeightPx(): f32 {
        return @as(f32, @floatFromInt(_.advanceHeightF26Dot6())) / 64.0;
    }
}
