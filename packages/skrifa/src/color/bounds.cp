// Exact bounding-box computation for COLRv0 and COLRv1 color glyphs.
//
// Ported from `skrifa::color::ColorGlyph::bounding_box` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    GlyphId,
    BoundingBoxF32,
} from "../../../font-types/src/index.cp";
import { FontRef } from "../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../instance.cp";
import { GlyphMetrics } from "../metrics.cp";
import {
    Transform,
    ColorOp,
    ColorOpKind,
    ColorPainter,
    ColorGlyph,
} from "./mod.cp";

// ============================================================================
// BoundsEvaluator — Replay ColorPainter Commands to Compute Enclosing AABB
// ============================================================================

/// Maximum transform/clip stack depth supported during bounding-box evaluation.
pub const MAX_BOUNDS_STACK: usize = 64;

/// Evaluates the union bounding box of a recorded `ColorPainter` command stream
/// by maintaining a transform stack and clip stack and querying glyph bounds
/// from `GlyphMetrics`.
pub struct BoundsEvaluator {
    transformStack: [MAX_BOUNDS_STACK]Transform,
    transformDepth: usize,
    clipStack: [MAX_BOUNDS_STACK]BoundingBoxF32?,
    clipDepth: usize,
    hasBounds: bool,
    unionBox: BoundingBoxF32,

    pub static fn init(): BoundsEvaluator {
        let ev = BoundsEvaluator {
            .transformStack = std.mem.zeroes([MAX_BOUNDS_STACK]Transform),
            .transformDepth = 1,
            .clipStack = std.mem.zeroes([MAX_BOUNDS_STACK]BoundingBoxF32?),
            .clipDepth = 0,
            .hasBounds = false,
            .unionBox = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
        };
        ev.transformStack[0] = Transform.IDENTITY;
        return ev;
    }

    pub fn currentTransform(): Transform {
        if (_.transformDepth == 0) return Transform.IDENTITY;
        return _.transformStack[_.transformDepth - 1];
    }

    /// Processes a single `ColorOp` using `metrics` to query glyph bounding boxes.
    pub fn processOp(*_, op: ColorOp, metrics: GlyphMetrics) {
        switch (op.kind) {
            .pushTransform => {
                if (_.transformDepth < MAX_BOUNDS_STACK) {
                    const cur = _.currentTransform();
                    _.transformStack[_.transformDepth] = cur.multiply(op.transform);
                    _.transformDepth += 1;
                }
            },
            .popTransform => {
                if (_.transformDepth > 1) {
                    _.transformDepth -= 1;
                }
            },
            .pushClipBox => {
                if (_.clipDepth < MAX_BOUNDS_STACK) {
                    const tb = _.currentTransform().transformBox(op.clipBox);
                    _.clipStack[_.clipDepth] = tb;
                    _.clipDepth += 1;
                }
            },
            .pushClipGlyph => {
                if (_.clipDepth < MAX_BOUNDS_STACK) {
                    let tbOpt: BoundingBoxF32? = null;
                    if (gb := metrics.bounds(op.glyphId)) {
                        tbOpt = _.currentTransform().transformBox(gb);
                    }
                    _.clipStack[_.clipDepth] = tbOpt;
                    _.clipDepth += 1;
                }
            },
            .popClip => {
                if (_.clipDepth > 0) {
                    _.clipDepth -= 1;
                }
            },
            .fill => {
                if (_.clipDepth > 0) {
                    if (cb := _.clipStack[_.clipDepth - 1]) {
                        _.unionWith(cb);
                    }
                }
            },
            .fillGlyph => {
                if (gb := metrics.bounds(op.glyphId)) {
                    const tb = _.currentTransform().transformBox(gb);
                    _.unionWith(tb);
                }
            },
            .pushLayer, .popLayer => {},
        }
    }

    fn unionWith(*_, box: BoundingBoxF32) {
        if (!_.hasBounds) {
            _.unionBox = box;
            _.hasBounds = true;
        } else {
            if (box.xMin < _.unionBox.xMin) _.unionBox.xMin = box.xMin;
            if (box.yMin < _.unionBox.yMin) _.unionBox.yMin = box.yMin;
            if (box.xMax > _.unionBox.xMax) _.unionBox.xMax = box.xMax;
            if (box.yMax > _.unionBox.yMax) _.unionBox.yMax = box.yMax;
        }
    }

    /// Returns the computed enclosing bounding box, or `null` if no fills occurred.
    pub fn result(): BoundingBoxF32? {
        if (!_.hasBounds) return null;
        return _.unionBox;
    }
}

/// Computes the enclosing bounding box for `colorGlyph` at `location` and `size`
/// (preferring the COLRv1 `ClipBox` if present, otherwise traversing the paint
/// graph with `BoundsEvaluator`).
pub fn computeColorGlyphBounds(
    allocator: std.mem.Allocator,
    font: FontRef,
    colorGlyph: ColorGlyph,
    location: LocationRef,
    size: Size,
): BoundingBoxF32?! {
    const scale = size.linearScale(font.unitsPerEm());
    if (cb := colorGlyph.clipBox(location)) {
        return BoundingBoxF32 {
            .xMin = cb.xMin * scale,
            .yMin = cb.yMin * scale,
            .xMax = cb.xMax * scale,
            .yMax = cb.yMax * scale,
        };
    }

    let painter = ColorPainter.init(allocator);
    defer painter.deinit();
    try colorGlyph.paint(location, &painter);

    const metrics = GlyphMetrics.new(font, size, location);
    let ev = BoundsEvaluator.init();
    for (op of painter.items()) {
        ev.processOp(op, metrics);
    }
    return ev.result();
}
