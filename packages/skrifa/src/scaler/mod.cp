// High-level unified glyph scaler (`Context`, `ScalerBuilder`, `Scaler`).
//
// Ported from `skrifa::scaler` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId } from "../../../font-types/src/index.cp";
import { FontRef } from "../../../read-fonts/src/index.cp";
import { Size, LocationRef, NormalizedCoord, Location } from "../instance.cp";
import { VariationSetting } from "../setting.cp";
import { AxisCollection } from "../variation.cp";
import { OutlinePen, AdjustedMetrics, DrawSettings, HintingMode } from "../outline/path.cp";
import { OutlineGlyphCollection, HintingInstance } from "../outline/mod.cp";
import { DrawError } from "../outline/error.cp";

// ============================================================================
// Context — Reusable Scaler Context
// ============================================================================

/// Reusable workspace context for constructing `Scaler` instances across
/// multiple fonts, sizes, and variation locations.
pub struct Context {
    allocator: std.mem.Allocator,
    locationBuf: Location,

    /// Creates a new scaler `Context` backed by `allocator`.
    pub static fn new(allocator: std.mem.Allocator): Context {
        return Context {
            .allocator = allocator,
            .locationBuf = Location.empty(),
        };
    }

    /// Releases internal buffers owned by this `Context`.
    pub fn deinit(*_) {
        _.locationBuf.deinit(_.allocator);
    }

    /// Creates a `ScalerBuilder` for `font` using this context.
    pub fn newScaler(*_, font: FontRef): ScalerBuilder {
        return ScalerBuilder {
            .ctx = _,
            .font = font,
            .sizeVal = Size.unscaled(),
            .hintingVal = HintingMode.NONE,
            .normalizedOpt = null,
        };
    }
}

// ============================================================================
// ScalerBuilder
// ============================================================================

/// Fluent builder for configuring and constructing a `Scaler`.
pub struct ScalerBuilder {
    ctx: *Context,
    font: FontRef,
    sizeVal: Size,
    hintingVal: HintingMode,
    normalizedOpt: LocationRef?,

    /// Sets the target `Size` (ppem or unscaled).
    pub fn size(*_, sizeArg: Size): *ScalerBuilder {
        _.sizeVal = sizeArg;
        return _;
    }

    /// Sets the `HintingMode` (none, strong, smooth, autohint).
    pub fn hint(*_, mode: HintingMode): *ScalerBuilder {
        _.hintingVal = mode;
        return _;
    }

    /// Sets the variation location using pre-normalized `F2Dot14` coordinates.
    pub fn normalizedCoords(*_, coords: []const NormalizedCoord): *ScalerBuilder {
        _.normalizedOpt = LocationRef.new(coords);
        return _;
    }

    /// Sets the variation location using user-space `VariationSetting`s (e.g. `wght = 700`).
    pub fn variationSettings(*_, settings: []const VariationSetting): (*ScalerBuilder)! {
        const axes = AxisCollection.new(_.font);
        _.ctx.locationBuf.deinit(_.ctx.allocator);
        _.ctx.locationBuf = try axes.location(_.ctx.allocator, settings);
        _.normalizedOpt = _.ctx.locationBuf.asRef();
        return _;
    }

    /// Builds the configured `Scaler`.
    pub fn build(*_): Scaler! {
        const loc = _.normalizedOpt orelse LocationRef.defaultVal();
        const outlines = OutlineGlyphCollection.new(_.font);
        let hintInstOpt: HintingInstance? = null;
        if (_.hintingVal.isHinted() and !_.sizeVal.isUnscaled() and !outlines.isEmpty()) {
            hintInstOpt = try HintingInstance.new(
                _.ctx.allocator,
                outlines,
                _.sizeVal,
                loc,
                _.hintingVal,
            );
        }
        return Scaler {
            .allocator = _.ctx.allocator,
            .outlines = outlines,
            .sizeVal = _.sizeVal,
            .locationVal = loc,
            .hintingVal = _.hintingVal,
            .hintInstOpt = hintInstOpt,
        };
    }
}

// ============================================================================
// Scaler
// ============================================================================

/// Configured glyph outline scaler capable of scaling and hinting multiple
/// glyphs from a font at a fixed `(Size, LocationRef, HintingMode)`.
pub struct Scaler {
    allocator: std.mem.Allocator,
    outlines: OutlineGlyphCollection,
    sizeVal: Size,
    locationVal: LocationRef,
    hintingVal: HintingMode,
    hintInstOpt: HintingInstance?,

    pub fn deinit(*_) {
        if (_.hintInstOpt != null) {
            _.hintInstOpt.?.deinit();
            _.hintInstOpt = null;
        }
    }

    pub fn size(): Size {
        return _.sizeVal;
    }

    pub fn location(): LocationRef {
        return _.locationVal;
    }

    pub fn hintingMode(): HintingMode {
        return _.hintingVal;
    }

    /// Scales (and hints, if configured) `gid` and emits its outline into `pen`.
    pub fn outline(*_, gid: GlyphId, pen: *OutlinePen): AdjustedMetrics! {
        const glyph = _.outlines.get(gid) orelse return DrawError.GlyphNotFound;
        if (_.hintInstOpt != null) {
            return glyph.drawWithHinting(_.allocator, _.locationVal, &_.hintInstOpt.?, pen);
        }
        return glyph.draw(
            _.allocator,
            DrawSettings.unhinted(_.sizeVal, _.locationVal),
            pen,
        );
    }
}
