// Scratch memory buffers for TrueType `glyf` outline scaling and hinting.
//
// Ported from `skrifa::outline::glyf::memory` and `outline.rs` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { PointI32 } from "../../../../font-types/src/index.cp";
import { PointFlags } from "../../../../read-fonts/src/index.cp";
import { DrawError } from "../error.cp";
import { Zone } from "./hint/zone.cp";

// ============================================================================
// ScaledOutline — Working Outline Buffer (with 4 Phantom Points)
// ============================================================================

/// Working outline buffer holding unscaled, original scaled, and hinted
/// `F26Dot6` coordinates, point flags, touch masks, and contour end indices.
pub struct ScaledOutline {
    allocator: std.mem.Allocator,
    unscaled: std.ArrayListUnmanaged(PointI32),
    original: std.ArrayListUnmanaged(PointI32),
    points: std.ArrayListUnmanaged(PointI32),
    flags: std.ArrayListUnmanaged(PointFlags),
    touched: std.ArrayListUnmanaged(u8),
    contours: std.ArrayListUnmanaged(u16),
    /// True if any point or component contains TrueType bytecode instructions.
    hasInstructions: bool,
    /// Number of real outline points (excluding the 4 trailing phantom points).
    glyphPointCount: usize,

    pub static fn init(allocator: std.mem.Allocator): ScaledOutline {
        return ScaledOutline {
            .allocator = allocator,
            .unscaled = std.ArrayListUnmanaged(PointI32).empty,
            .original = std.ArrayListUnmanaged(PointI32).empty,
            .points = std.ArrayListUnmanaged(PointI32).empty,
            .flags = std.ArrayListUnmanaged(PointFlags).empty,
            .touched = std.ArrayListUnmanaged(u8).empty,
            .contours = std.ArrayListUnmanaged(u16).empty,
            .hasInstructions = false,
            .glyphPointCount = 0,
        };
    }

    pub fn deinit(*_) {
        _.unscaled.deinit(_.allocator);
        _.original.deinit(_.allocator);
        _.points.deinit(_.allocator);
        _.flags.deinit(_.allocator);
        _.touched.deinit(_.allocator);
        _.contours.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.unscaled.clearRetainingCapacity();
        _.original.clearRetainingCapacity();
        _.points.clearRetainingCapacity();
        _.flags.clearRetainingCapacity();
        _.touched.clearRetainingCapacity();
        _.contours.clearRetainingCapacity();
        _.hasInstructions = false;
        _.glyphPointCount = 0;
    }

    /// Resizes all per-point arrays to `totalPoints` (including 4 phantom points).
    pub fn resizePoints(*_, totalPoints: usize): void! {
        _.unscaled.resize(_.allocator, totalPoints) catch return DrawError.OutOfMemory;
        _.original.resize(_.allocator, totalPoints) catch return DrawError.OutOfMemory;
        _.points.resize(_.allocator, totalPoints) catch return DrawError.OutOfMemory;
        _.flags.resize(_.allocator, totalPoints) catch return DrawError.OutOfMemory;
        _.touched.resize(_.allocator, totalPoints) catch return DrawError.OutOfMemory;
    }

    /// Returns a TrueType hinting `Zone` view over this outline's buffers.
    pub fn asZone(*_): Zone {
        return Zone {
            .unscaled = _.unscaled.items,
            .original = _.original.items,
            .points = _.points.items,
            .flags = _.flags.items,
            .touched = _.touched.items,
            .contours = _.contours.items,
        };
    }

    /// Returns the 4 phantom points slice (if present).
    pub fn phantomPoints(): []const PointI32 {
        if (_.points.items.len < _.glyphPointCount + 4) {
            return &.{};
        }
        return _.points.items[_.glyphPointCount .. _.glyphPointCount + 4];
    }

    /// Shifts all outline points horizontally so that the left phantom point
    /// (`phantom[0].x`) aligns to 0 (TrueType `lsb` origin adjustment).
    pub fn alignToLeftPhantom(*_) {
        if (_.points.items.len < _.glyphPointCount + 4) return;
        const p0x = _.points.items[_.glyphPointCount].x;
        if (p0x == 0) return;
        let i: usize = 0;
        while (i < _.glyphPointCount) : (i += 1) {
            _.points.items[i].x -%= p0x;
        }
    }
}
