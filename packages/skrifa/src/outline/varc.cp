// Variable Composite (`VARC`) outline loader and transform composition.
//
// Ported from `skrifa::outline::varc` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    F2Dot14,
    GlyphId,
    GlyphId16,
} from "../../../font-types/src/index.cp";
import {
    FontRef,
    FontData,
    Cursor,
    Varc,
    VarcFlags,
    DecomposedTransform,
    MultiItemVariationStore,
    MultiItemVariationData,
    SparseVariationRegion,
    ConditionList,
    AxisIndicesList,
    VarcComponent,
    readVarUint32,
} from "../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../instance.cp";
import { GlyphDecycler } from "../decycler.cp";
import { Transform } from "../color/mod.cp";
import { DrawError } from "./error.cp";
import { OutlinePen, AdjustedMetrics } from "./path.cp";
import { GlyfOutlines } from "./glyf/mod.cp";
import { CffOutlines } from "./cff/mod.cp";

// ============================================================================
// Constants
// ============================================================================

/// Maximum recursion depth for nested VARC composite glyphs.
pub const MAX_VARC_DEPTH: usize = 64;

// ============================================================================
// VarcTransform — Decomposed Transform -> 2D Affine Matrix
// ============================================================================

/// Converts a `Varc` `DecomposedTransform` (translate, rotate, scale, skew,
/// tCenterX/Y) into a 2D affine `Transform` matrix per the VARC specification.
pub fn decomposedToAffine(dt: DecomposedTransform): Transform {
    // VARC transform order:
    // T(tx + cx, ty + cy) * Rotate(rot) * Scale(sx, sy) * Skew(kx, ky) * T(-cx, -cy)
    const cx = dt.centerX;
    const cy = dt.centerY;
    let m = Transform.translate(dt.translateX + cx, dt.translateY + cy);
    if (dt.rotation != 0.0) {
        m = m.multiply(Transform.rotateDegrees(dt.rotation * 180.0));
    }
    if (dt.scaleX != 1.0 or dt.scaleY != 1.0) {
        m = m.multiply(Transform.scale(dt.scaleX, dt.scaleY));
    }
    if (dt.skewX != 0.0 or dt.skewY != 0.0) {
        m = m.multiply(Transform.skewDegrees(dt.skewX * 180.0, dt.skewY * 180.0));
    }
    if (cx != 0.0 or cy != 0.0) {
        m = m.multiply(Transform.translate(-cx, -cy));
    }
    return m;
}

/// Evaluates a `MultiItemVariationStore` delta vector for `(outer, inner)` at `coords`
/// and writes accumulated floating-point deltas into `outDeltas`.
pub fn evalMultiVarDeltas(
    store: MultiItemVariationStore,
    varIdx: u32,
    coords: []const F2Dot14,
    outDeltas: []f32,
) {
    let i: usize = 0;
    while (i < outDeltas.len) : (i += 1) {
        outDeltas[i] = 0.0;
    }
    if (coords.len == 0) return;

    const outer: usize = @intCast((varIdx >> 16) & 0xFFFF);
    const inner: usize = @intCast(varIdx & 0xFFFF);
    const varDataOpt = store.variationData(outer) catch return;
    const varData = varDataOpt orelse return;
    const regionIndices = varData.regionIndices() catch return;
    const deltaSet = varData.deltaSet(inner) catch return;
    const deltaCount = deltaSet.count() catch return;

    const numRegions = regionIndices.len();
    if (numRegions == 0 or deltaCount == 0) return;

    const valuesPerRegion = deltaCount / numRegions;
    let r: usize = 0;
    while (r < numRegions) : (r += 1) {
        const regIdx = regionIndices.get(r) orelse continue;
        const region = store.region(regIdx) catch continue;
        // Compute product scalar across all sparse axis coordinates in this region
        let scalar: f32 = 1.0;
        const axisLen = region.len();
        let a: usize = 0;
        while (a < axisLen) : (a += 1) {
            const ac = region.axisCoord(a) orelse continue;
            const c = if (ac.axisIndex < coords.len) coords[ac.axisIndex] else F2Dot14.ZERO;
            scalar *= ac.computeScalar(c);
            if (scalar == 0.0) break;
        }
        if (scalar == 0.0) continue;

        let v: usize = 0;
        while (v < valuesPerRegion and v < outDeltas.len) : (v += 1) {
            const dVal = deltaSet.get(r * valuesPerRegion + v) catch 0;
            outDeltas[v] += scalar * @as(f32, @floatFromInt(dVal));
        }
    }
}

/// Transforms all commands in `srcPen` by affine `mat` and appends them to `dstPen`.
pub fn emitTransformedPen(srcPen: OutlinePen, mat: Transform, dstPen: *OutlinePen): void! {
    for (cmd of srcPen.items()) {
        switch (cmd.kind) {
            .MoveTo => {
                const p = mat.transformPoint(cmd.x0, cmd.y0);
                try dstPen.moveTo(p[0], p[1]);
            },
            .LineTo => {
                const p = mat.transformPoint(cmd.x0, cmd.y0);
                try dstPen.lineTo(p[0], p[1]);
            },
            .QuadTo => {
                const c = mat.transformPoint(cmd.x0, cmd.y0);
                const p = mat.transformPoint(cmd.x1, cmd.y1);
                try dstPen.quadTo(c[0], c[1], p[0], p[1]);
            },
            .CurveTo => {
                const c0 = mat.transformPoint(cmd.x0, cmd.y0);
                const c1 = mat.transformPoint(cmd.x1, cmd.y1);
                const p = mat.transformPoint(cmd.x2, cmd.y2);
                try dstPen.curveTo(c0[0], c0[1], c1[0], c1[1], p[0], p[1]);
            },
            .Close => {
                try dstPen.close();
            },
        }
    }
}

// ============================================================================
// VarcOutlines
// ============================================================================

/// Variable Composite (`VARC`) outline scaler that resolves nested VARC
/// components and delegates leaf glyphs to `GlyfOutlines` or `CffOutlines`.
pub struct VarcOutlines {
    font: FontRef,
    varc: Varc,
    glyfOpt: GlyfOutlines?,
    cffOpt: CffOutlines?,
    unitsPerEmVal: u16,

    /// Attempts to create a `VarcOutlines` scaler from `font`.
    /// Returns `null` if the font has no `VARC` table.
    pub static fn new(font: FontRef): VarcOutlines? {
        const varc = font.varc() catch return null;
        return VarcOutlines {
            .font = font,
            .varc = varc,
            .glyfOpt = GlyfOutlines.new(font),
            .cffOpt = CffOutlines.new(font),
            .unitsPerEmVal = font.unitsPerEm(),
        };
    }

    /// Returns true if `gid` is present in the `VARC` coverage table.
    pub fn contains(gid: GlyphId): bool {
        const gid16 = gid.tryToGlyphId16() catch null orelse return false;
        const idxOpt = _.varc.coverageIndex(gid16) catch return false;
        return idxOpt != null;
    }

    /// Draws `gid` at `size` and `location` into `pen`, recursively resolving
    /// VARC components and applying composed affine transforms.
    pub fn draw(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        size: Size,
        location: LocationRef,
        pen: *OutlinePen,
    ): AdjustedMetrics! {
        let decycler = GlyphDecycler.new();
        const scaleF = size.linearScale(_.unitsPerEmVal);
        const rootTransform = Transform.scale(scaleF, scaleF);
        try _.drawRecursive(allocator, gid, location, rootTransform, &decycler, pen);
        return AdjustedMetrics.defaultVal();
    }

    fn drawRecursive(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        location: LocationRef,
        parentTransform: Transform,
        decycler: *GlyphDecycler,
        pen: *OutlinePen,
    ): void! {
        if (decycler.currentDepth() >= MAX_VARC_DEPTH) {
            return DrawError.RecursionLimitExceeded;
        }
        decycler.enter(gid.toU32()) catch return DrawError.CycleDetected;
        defer decycler.exit();

        const gid16 = gid.tryToGlyphId16() catch null orelse return DrawError.GlyphNotFound;
        const glyphDataOpt = _.varc.glyphData(gid16) catch return DrawError.ReadError;
        if (gData := glyphDataOpt) {
            // Parse VARC component stream
            let cur = Cursor.new(gData);
            const multiStoreOpt: MultiItemVariationStore? = _.varc.multiVarStore() catch null;

            while (cur.remainingBytes() > 0) {
                const comp = VarcComponent.readNext(&cur) catch return DrawError.ReadError;
                let dt = comp.transform;

                // Apply MultiItemVariationStore transform deltas if flagged
                if (comp.flags.transformHasVariation()) {
                    if (store := multiStoreOpt) {
                        if (tvIdx := comp.transformVarIndex) {
                            let deltas: [9]f32 = std.mem.zeroes([9]f32);
                            let deltaSlice: []f32 = &deltas;
                            evalMultiVarDeltas(store, tvIdx, location.effectiveCoords(), deltaSlice);
                            dt.translateX += deltas[0];
                            dt.translateY += deltas[1];
                            dt.rotation += deltas[2] / 4096.0;
                            dt.scaleX += deltas[3] / 1024.0;
                            dt.scaleY += deltas[4] / 1024.0;
                            dt.skewX += deltas[5] / 4096.0;
                            dt.skewY += deltas[6] / 4096.0;
                            dt.centerX += deltas[7];
                            dt.centerY += deltas[8];
                        }
                    }
                }

                const localMat = decomposedToAffine(dt);
                const composed = parentTransform.multiply(localMat);

                try _.drawRecursive(
                    allocator,
                    comp.glyphId,
                    location,
                    composed,
                    decycler,
                    pen,
                );
            }
            return;
        }

        // Leaf glyph: draw unscaled from glyf or CFF, then transform by `parentTransform`
        let tmpPen = OutlinePen.init(allocator);
        defer tmpPen.deinit();

        if (glyf := _.glyfOpt) {
            * = try glyf.draw(allocator, gid, Size.unscaled(), location, null, &tmpPen);
        } else if (cff := _.cffOpt) {
            * = try cff.draw(allocator, gid, Size.unscaled(), location, false, &tmpPen);
        } else {
            return DrawError.NoSources;
        }

        try emitTransformedPen(tmpPen, parentTransform, pen);
    }
}
