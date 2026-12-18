// COLRv0 and COLRv1 paint graph traversal with cycle detection.
//
// Ported from `skrifa::color::traversal` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    GlyphId,
    GlyphId16,
} from "../../../font-types/src/index.cp";
import {
    Colr,
    BaseGlyphRecord,
    LayerRecord,
    Paint,
    PaintFormat,
    LayerList,
    BaseGlyphList,
    ColorLine,
    VarColorLine,
    CompositeMode,
} from "../../../read-fonts/src/index.cp";
import { DefaultDecycler, DecyclerError } from "../decycler.cp";
import { ColorError, Brush, Transform, ColorPainter } from "./mod.cp";
import { ColrInstance } from "./instance.cp";

// ============================================================================
// COLRv0 Traversal
// ============================================================================

/// Traverses a COLRv0 base glyph record, emitting `fillGlyph` for each layer.
pub fn traverseV0(
    colr: Colr,
    rec: BaseGlyphRecord,
    painter: *ColorPainter,
): void! {
    let i: usize = 0;
    while (i < rec.numLayers) : (i += 1) {
        const layer = colr.v0GlyphLayer(rec, i) orelse break;
        const brush = Brush.solid(layer.paletteIndex, 1.0);
        try painter.fillGlyph(GlyphId.fromU16(layer.glyphId.toU16()), brush);
    }
}

// ============================================================================
// COLRv1 Traversal
// ============================================================================

/// Maximum nesting depth for COLRv1 paint graph traversal (per OpenType spec).
pub const MAX_COLR_NESTING_DEPTH: usize = 64;

/// Entry point for COLRv1 paint graph traversal of `glyphId`.
///
/// Applies any clip box from `ClipList`, initializes a `DefaultDecycler` to
/// guard against cycles and excessive depth, and recursively visits `rootPaint`.
pub fn traverseV1(
    inst: ColrInstance,
    glyphId: GlyphId16,
    rootPaint: Paint,
    painter: *ColorPainter,
): void! {
    let hasClip = false;
    if (cb := inst.clipBox(glyphId)) {
        try painter.pushClipBox(cb.toBoundingBox());
        hasClip = true;
    }
    defer {
        if (hasClip) {
            painter.popClip() catch {};
        }
    }

    let decycler = DefaultDecycler.new();
    const layerListOpt: LayerList? = inst.colr.layerList() catch null;
    const baseListOpt: BaseGlyphList? = inst.colr.baseGlyphList() catch null;

    try visitPaint(inst, layerListOpt, baseListOpt, rootPaint, &decycler, painter);
}

/// Computes a unique node identifier for a `Paint` table (using its data slice
/// pointer address relative to the COLR table).
fn paintNodeId(paint: Paint): usize {
    return unsafe { @intFromPtr(paint.data.asBytes().ptr) };
}

/// Recursively traverses a COLRv1 `Paint` node.
fn visitPaint(
    inst: ColrInstance,
    layerListOpt: LayerList?,
    baseListOpt: BaseGlyphList?,
    paint: Paint,
    decycler: *DefaultDecycler,
    painter: *ColorPainter,
): void! {
    const nodeId = paintNodeId(paint);
    if (decycler.currentDepth() >= decycler.maxDepth()) {
        return ColorError.DepthLimitExceeded;
    }
    decycler.enter(nodeId) catch return ColorError.CycleDetected;
    defer decycler.exit();

    switch (paint.format) {
        .ColrLayers => {
            const p = paint.asColrLayers() catch return ColorError.MalformedTable;
            const ll = layerListOpt orelse return;
            let i: usize = 0;
            while (i < p.numLayers) : (i += 1) {
                const layerIdx = @as(usize, p.firstLayerIndex) + i;
                const child = ll.paint(layerIdx) catch return ColorError.InvalidPaintOffset;
                try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
            }
        },

        .Solid => {
            const p = paint.asSolid() catch return ColorError.MalformedTable;
            const alphaVal = std.math.clamp(p.alpha.toF32(), 0.0, 1.0);
            try painter.fill(Brush.solid(p.paletteIndex, alphaVal));
        },

        .VarSolid => {
            const p = paint.asVarSolid() catch return ColorError.MalformedTable;
            const alphaVal = std.math.clamp(
                p.alpha.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0),
                0.0,
                1.0,
            );
            try painter.fill(Brush.solid(p.paletteIndex, alphaVal));
        },

        .LinearGradient => {
            const p = paint.asLinearGradient() catch return ColorError.MalformedTable;
            const cl = p.colorLine() catch return ColorError.MalformedTable;
            let resolved = inst.resolveColorLine(cl);
            * = resolved.normalizeOffsets();
            const pts = ColrInstance.resolveLinearGradientPoints(
                @as(f32, @floatFromInt(p.x0.raw)),
                @as(f32, @floatFromInt(p.y0.raw)),
                @as(f32, @floatFromInt(p.x1.raw)),
                @as(f32, @floatFromInt(p.y1.raw)),
                @as(f32, @floatFromInt(p.x2.raw)),
                @as(f32, @floatFromInt(p.y2.raw)),
            );
            try painter.fill(Brush.linearGradient(pts[0], pts[1], pts[2], pts[3], resolved.extend, resolved.slice()));
        },

        .VarLinearGradient => {
            const p = paint.asVarLinearGradient() catch return ColorError.MalformedTable;
            const cl = p.colorLine() catch return ColorError.MalformedTable;
            let resolved = inst.resolveVarColorLine(cl);
            * = resolved.normalizeOffsets();
            const x0 = @as(f32, @floatFromInt(p.x0.raw)) + inst.varDelta(p.varIndexBase, 0);
            const y0 = @as(f32, @floatFromInt(p.y0.raw)) + inst.varDelta(p.varIndexBase, 1);
            const x1 = @as(f32, @floatFromInt(p.x1.raw)) + inst.varDelta(p.varIndexBase, 2);
            const y1 = @as(f32, @floatFromInt(p.y1.raw)) + inst.varDelta(p.varIndexBase, 3);
            const x2 = @as(f32, @floatFromInt(p.x2.raw)) + inst.varDelta(p.varIndexBase, 4);
            const y2 = @as(f32, @floatFromInt(p.y2.raw)) + inst.varDelta(p.varIndexBase, 5);
            const pts = ColrInstance.resolveLinearGradientPoints(x0, y0, x1, y1, x2, y2);
            try painter.fill(Brush.linearGradient(pts[0], pts[1], pts[2], pts[3], resolved.extend, resolved.slice()));
        },

        .RadialGradient => {
            const p = paint.asRadialGradient() catch return ColorError.MalformedTable;
            const cl = p.colorLine() catch return ColorError.MalformedTable;
            let resolved = inst.resolveColorLine(cl);
            * = resolved.normalizeOffsets();
            try painter.fill(Brush.radialGradient(
                @as(f32, @floatFromInt(p.x0.raw)),
                @as(f32, @floatFromInt(p.y0.raw)),
                @as(f32, @floatFromInt(p.radius0.raw)),
                @as(f32, @floatFromInt(p.x1.raw)),
                @as(f32, @floatFromInt(p.y1.raw)),
                @as(f32, @floatFromInt(p.radius1.raw)),
                resolved.extend,
                resolved.slice(),
            ));
        },

        .VarRadialGradient => {
            const p = paint.asVarRadialGradient() catch return ColorError.MalformedTable;
            const cl = p.colorLine() catch return ColorError.MalformedTable;
            let resolved = inst.resolveVarColorLine(cl);
            * = resolved.normalizeOffsets();
            const x0 = @as(f32, @floatFromInt(p.x0.raw)) + inst.varDelta(p.varIndexBase, 0);
            const y0 = @as(f32, @floatFromInt(p.y0.raw)) + inst.varDelta(p.varIndexBase, 1);
            const r0 = @max(0.0, @as(f32, @floatFromInt(p.radius0.raw)) + inst.varDelta(p.varIndexBase, 2));
            const x1 = @as(f32, @floatFromInt(p.x1.raw)) + inst.varDelta(p.varIndexBase, 3);
            const y1 = @as(f32, @floatFromInt(p.y1.raw)) + inst.varDelta(p.varIndexBase, 4);
            const r1 = @max(0.0, @as(f32, @floatFromInt(p.radius1.raw)) + inst.varDelta(p.varIndexBase, 5));
            try painter.fill(Brush.radialGradient(x0, y0, r0, x1, y1, r1, resolved.extend, resolved.slice()));
        },

        .SweepGradient => {
            const p = paint.asSweepGradient() catch return ColorError.MalformedTable;
            const cl = p.colorLine() catch return ColorError.MalformedTable;
            let resolved = inst.resolveColorLine(cl);
            * = resolved.normalizeOffsets();
            const startDeg = ColrInstance.sweepAngleToDegrees(p.startAngle.toF32());
            const endDeg = ColrInstance.sweepAngleToDegrees(p.endAngle.toF32());
            try painter.fill(Brush.sweepGradient(
                @as(f32, @floatFromInt(p.centerX.raw)),
                @as(f32, @floatFromInt(p.centerY.raw)),
                startDeg,
                endDeg,
                resolved.extend,
                resolved.slice(),
            ));
        },

        .VarSweepGradient => {
            const p = paint.asVarSweepGradient() catch return ColorError.MalformedTable;
            const cl = p.colorLine() catch return ColorError.MalformedTable;
            let resolved = inst.resolveVarColorLine(cl);
            * = resolved.normalizeOffsets();
            const cx = @as(f32, @floatFromInt(p.centerX.raw)) + inst.varDelta(p.varIndexBase, 0);
            const cy = @as(f32, @floatFromInt(p.centerY.raw)) + inst.varDelta(p.varIndexBase, 1);
            const startDeg = ColrInstance.sweepAngleToDegrees(
                p.startAngle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 2),
            );
            const endDeg = ColrInstance.sweepAngleToDegrees(
                p.endAngle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 3),
            );
            try painter.fill(Brush.sweepGradient(cx, cy, startDeg, endDeg, resolved.extend, resolved.slice()));
        },

        .Glyph => {
            const p = paint.asGlyph() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushClipGlyph(GlyphId.fromU16(p.glyphId.toU16()));
            defer painter.popClip() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .ColrGlyph => {
            const p = paint.asColrGlyph() catch return ColorError.MalformedTable;
            const bl = baseListOpt orelse return;
            const subOpt = bl.findPaint(p.glyphId) catch return ColorError.InvalidPaintOffset;
            if (sub := subOpt) {
                try visitPaint(inst, layerListOpt, baseListOpt, sub, decycler, painter);
            }
        },

        .Transform => {
            const p = paint.asTransform() catch return ColorError.MalformedTable;
            const aff = p.transform() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(ColrInstance.resolveAffine(aff));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarTransform => {
            const p = paint.asVarTransform() catch return ColorError.MalformedTable;
            const vaff = p.transform() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(inst.resolveVarAffine(vaff));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .Translate => {
            const p = paint.asTranslate() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(Transform.translate(
                @as(f32, @floatFromInt(p.dx.raw)),
                @as(f32, @floatFromInt(p.dy.raw)),
            ));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarTranslate => {
            const p = paint.asVarTranslate() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const dx = @as(f32, @floatFromInt(p.dx.raw)) + inst.varDelta(p.varIndexBase, 0);
            const dy = @as(f32, @floatFromInt(p.dy.raw)) + inst.varDelta(p.varIndexBase, 1);
            try painter.pushTransform(Transform.translate(dx, dy));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .Scale => {
            const p = paint.asScale() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(Transform.scale(p.scaleX.toF32(), p.scaleY.toF32()));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarScale => {
            const p = paint.asVarScale() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const sx = p.scaleX.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0);
            const sy = p.scaleY.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 1);
            try painter.pushTransform(Transform.scale(sx, sy));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .ScaleAroundCenter => {
            const p = paint.asScaleAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(Transform.scaleAroundCenter(
                p.scaleX.toF32(),
                p.scaleY.toF32(),
                @as(f32, @floatFromInt(p.centerX.raw)),
                @as(f32, @floatFromInt(p.centerY.raw)),
            ));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarScaleAroundCenter => {
            const p = paint.asVarScaleAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const sx = p.scaleX.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0);
            const sy = p.scaleY.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 1);
            const cx = @as(f32, @floatFromInt(p.centerX.raw)) + inst.varDelta(p.varIndexBase, 2);
            const cy = @as(f32, @floatFromInt(p.centerY.raw)) + inst.varDelta(p.varIndexBase, 3);
            try painter.pushTransform(Transform.scaleAroundCenter(sx, sy, cx, cy));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .ScaleUniform => {
            const p = paint.asScaleUniform() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const s = p.scale.toF32();
            try painter.pushTransform(Transform.scale(s, s));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarScaleUniform => {
            const p = paint.asVarScaleUniform() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const s = p.scale.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0);
            try painter.pushTransform(Transform.scale(s, s));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .ScaleUniformAroundCenter => {
            const p = paint.asScaleUniformAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const s = p.scale.toF32();
            try painter.pushTransform(Transform.scaleAroundCenter(
                s,
                s,
                @as(f32, @floatFromInt(p.centerX.raw)),
                @as(f32, @floatFromInt(p.centerY.raw)),
            ));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarScaleUniformAroundCenter => {
            const p = paint.asVarScaleUniformAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const s = p.scale.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0);
            const cx = @as(f32, @floatFromInt(p.centerX.raw)) + inst.varDelta(p.varIndexBase, 1);
            const cy = @as(f32, @floatFromInt(p.centerY.raw)) + inst.varDelta(p.varIndexBase, 2);
            try painter.pushTransform(Transform.scaleAroundCenter(s, s, cx, cy));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .Rotate => {
            const p = paint.asRotate() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(Transform.rotateDegrees(
                ColrInstance.halfTurnsToDegrees(p.angle.toF32()),
            ));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarRotate => {
            const p = paint.asVarRotate() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const deg = ColrInstance.halfTurnsToDegrees(
                p.angle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0),
            );
            try painter.pushTransform(Transform.rotateDegrees(deg));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .RotateAroundCenter => {
            const p = paint.asRotateAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(Transform.rotateAroundCenter(
                ColrInstance.halfTurnsToDegrees(p.angle.toF32()),
                @as(f32, @floatFromInt(p.centerX.raw)),
                @as(f32, @floatFromInt(p.centerY.raw)),
            ));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarRotateAroundCenter => {
            const p = paint.asVarRotateAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const deg = ColrInstance.halfTurnsToDegrees(
                p.angle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0),
            );
            const cx = @as(f32, @floatFromInt(p.centerX.raw)) + inst.varDelta(p.varIndexBase, 1);
            const cy = @as(f32, @floatFromInt(p.centerY.raw)) + inst.varDelta(p.varIndexBase, 2);
            try painter.pushTransform(Transform.rotateAroundCenter(deg, cx, cy));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .Skew => {
            const p = paint.asSkew() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(Transform.skewDegrees(
                ColrInstance.halfTurnsToDegrees(p.xSkewAngle.toF32()),
                ColrInstance.halfTurnsToDegrees(p.ySkewAngle.toF32()),
            ));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarSkew => {
            const p = paint.asVarSkew() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const xDeg = ColrInstance.halfTurnsToDegrees(
                p.xSkewAngle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0),
            );
            const yDeg = ColrInstance.halfTurnsToDegrees(
                p.ySkewAngle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 1),
            );
            try painter.pushTransform(Transform.skewDegrees(xDeg, yDeg));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .SkewAroundCenter => {
            const p = paint.asSkewAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            try painter.pushTransform(Transform.skewAroundCenter(
                ColrInstance.halfTurnsToDegrees(p.xSkewAngle.toF32()),
                ColrInstance.halfTurnsToDegrees(p.ySkewAngle.toF32()),
                @as(f32, @floatFromInt(p.centerX.raw)),
                @as(f32, @floatFromInt(p.centerY.raw)),
            ));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .VarSkewAroundCenter => {
            const p = paint.asVarSkewAroundCenter() catch return ColorError.MalformedTable;
            const child = p.paint() catch return ColorError.InvalidPaintOffset;
            const xDeg = ColrInstance.halfTurnsToDegrees(
                p.xSkewAngle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 0),
            );
            const yDeg = ColrInstance.halfTurnsToDegrees(
                p.ySkewAngle.toF32() + inst.varDeltaF2Dot14(p.varIndexBase, 1),
            );
            const cx = @as(f32, @floatFromInt(p.centerX.raw)) + inst.varDelta(p.varIndexBase, 2);
            const cy = @as(f32, @floatFromInt(p.centerY.raw)) + inst.varDelta(p.varIndexBase, 3);
            try painter.pushTransform(Transform.skewAroundCenter(xDeg, yDeg, cx, cy));
            defer painter.popTransform() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, child, decycler, painter);
        },

        .Composite => {
            const p = paint.asComposite() catch return ColorError.MalformedTable;
            const backdrop = p.backdropPaint() catch return ColorError.InvalidPaintOffset;
            const src = p.sourcePaint() catch return ColorError.InvalidPaintOffset;
            try painter.pushLayer(.SrcOver);
            defer painter.popLayer() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, backdrop, decycler, painter);
            try painter.pushLayer(p.compositeMode);
            defer painter.popLayer() catch {};
            try visitPaint(inst, layerListOpt, baseListOpt, src, decycler, painter);
        },
    }
}
