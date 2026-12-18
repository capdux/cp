// TrueType `glyf` outline loader, composite transformer, variable delta
// applier, and hinted/unhinted path emitter (`GlyfOutlines`).
//
// Ported from `skrifa::outline::glyf::mod` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    F2Dot14,
    Fixed,
    GlyphId,
    PointI32,
    PointF32,
} from "../../../../font-types/src/index.cp";
import {
    FontRef,
    Head,
    Maxp,
    Hhea,
    Hmtx,
    Vhea,
    Vmtx,
    Loca,
    Glyf,
    Glyph,
    SimpleGlyph,
    CompositeGlyph,
    Component,
    PointFlags,
    Gvar,
    Hvar,
    Vvar,
} from "../../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../../instance.cp";
import { GlyphDecycler } from "../../decycler.cp";
import { DrawError } from "../error.cp";
import { OutlinePen, AdjustedMetrics } from "../path.cp";
import { emitScaledContoursF26Dot6, emitScaledContoursF32 } from "../unscaled.cp";
import { ScaledOutline } from "./memory.cp";
import { applySimpleGlyphDeltas, computeCompositeGlyphDeltas } from "./deltas.cp";
import { mulFix, round26Dot6 } from "./hint/math.cp";
import { HintEngine } from "./hint/engine.cp";

// ============================================================================
// Constants
// ============================================================================

/// Maximum nesting depth for TrueType composite glyphs (matches FreeType/skrifa).
pub const MAX_COMPOSITE_DEPTH: usize = 32;

// ============================================================================
// GlyfOutlines
// ============================================================================

/// TrueType `glyf` + `loca` outline scaler supporting simple & composite glyphs,
/// `gvar`/`hvar`/`vvar` variations, and optional TrueType bytecode hinting.
pub struct GlyfOutlines {
    font: FontRef,
    loca: Loca,
    glyf: Glyf,
    hmtxOpt: Hmtx?,
    vmtxOpt: Vmtx?,
    gvarOpt: Gvar?,
    hvarOpt: Hvar?,
    vvarOpt: Vvar?,
    unitsPerEmVal: u16,
    glyphCountVal: u16,
    isScaledCompositeOffsetDefault: bool,

    /// Attempts to construct a `GlyfOutlines` scaler from `font`.
    /// Returns `null` if the font lacks `loca` or `glyf` tables.
    pub static fn new(font: FontRef): GlyfOutlines? {
        const loca = font.loca() catch return null;
        const glyf = font.glyf() catch return null;
        const headOpt: Head? = font.head() catch null;
        let upem: u16 = 0;
        let flags: u16 = 0;
        if (h := headOpt) {
            upem = h.unitsPerEm();
            flags = h.flags().toBits();
        }
        return GlyfOutlines {
            .font = font,
            .loca = loca,
            .glyf = glyf,
            .hmtxOpt = font.hmtx() catch null,
            .vmtxOpt = font.vmtx() catch null,
            .gvarOpt = font.gvar() catch null,
            .hvarOpt = font.hvar() catch null,
            .vvarOpt = font.vvar() catch null,
            .unitsPerEmVal = upem,
            .glyphCountVal = font.glyphCount(),
            .isScaledCompositeOffsetDefault = (flags & (1 << 11)) != 0,
        };
    }

    pub fn unitsPerEm(): u16 {
        return _.unitsPerEmVal;
    }

    pub fn glyphCount(): u16 {
        return _.glyphCountVal;
    }

    /// Computes initial 4 phantom points `[left, right, top, bottom]` in font units.
    pub fn phantomPoints(gid: GlyphId, coords: []const F2Dot14, bboxXMin: i16, bboxYMax: i16): [4]PointI32 {
        let advW: i32 = 0;
        let lsb: i32 = 0;
        if (hmtx := _.hmtxOpt) {
            if (a := hmtx.advance(gid)) advW = @as(i32, a);
            if (l := hmtx.sideBearing(gid)) lsb = @as(i32, l);
        }
        if (coords.len > 0) {
            if (hvar := _.hvarOpt) {
                if (d := hvar.advanceWidthDelta(gid, coords)) {
                    advW +%= @as(i32, @intFromFloat(@round(d.toF32())));
                }
                if (d := hvar.lsbDelta(gid, coords)) {
                    lsb +%= @as(i32, @intFromFloat(@round(d.toF32())));
                }
            }
        }
        const pp0x: i32 = @as(i32, bboxXMin) -% lsb;
        const pp1x: i32 = pp0x +% advW;

        let advH: i32 = @as(i32, _.unitsPerEmVal);
        let tsb: i32 = 0;
        if (vmtx := _.vmtxOpt) {
            if (a := vmtx.advance(gid)) advH = @as(i32, a);
            if (t := vmtx.sideBearing(gid)) tsb = @as(i32, t);
        }
        if (coords.len > 0) {
            if (vvar := _.vvarOpt) {
                if (d := vvar.advanceHeightDelta(gid, coords)) {
                    advH +%= @as(i32, @intFromFloat(@round(d.toF32())));
                }
                if (d := vvar.tsbDelta(gid, coords)) {
                    tsb +%= @as(i32, @intFromFloat(@round(d.toF32())));
                }
            }
        }
        const pp2y: i32 = @as(i32, bboxYMax) +% tsb;
        const pp3y: i32 = pp2y -% advH;

        return .{
            PointI32 { .x = pp0x, .y = 0 },
            PointI32 { .x = pp1x, .y = 0 },
            PointI32 { .x = 0, .y = pp2y },
            PointI32 { .x = 0, .y = pp3y },
        };
    }

    /// Loads and scales `gid` into `outline` (optionally executing TrueType
    /// hinting via `hintEngineOpt`), then emits the resulting contours to `pen`.
    pub fn draw(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        size: Size,
        location: LocationRef,
        hintEngineOpt: (*HintEngine)?,
        pen: *OutlinePen,
    ): AdjustedMetrics! {
        if (_.glyphCountVal > 0 and gid.toU32() >= _.glyphCountVal) {
            return DrawError.GlyphNotFound;
        }
        let outline = ScaledOutline.init(allocator);
        defer outline.deinit();

        let decycler = GlyphDecycler.new();
        const coords = location.effectiveCoords();
        const isUnscaled = size.isUnscaled();
        const fixedScale: i32 = if (isUnscaled) 0 else size.fixedLinearScale(_.unitsPerEmVal).toBits();
        const floatScale: f32 = size.linearScale(_.unitsPerEmVal);

        try _.loadGlyphRecursive(
            allocator,
            gid,
            coords,
            fixedScale,
            isUnscaled,
            hintEngineOpt,
            &decycler,
            &outline,
        );

        let metrics = AdjustedMetrics.defaultVal();
        metrics.hasTrueTypeInstructions = outline.hasInstructions;

        // Compute adjusted advance width & LSB from phantom points
        if (outline.points.items.len >= outline.glyphPointCount + 4) {
            const pp0 = outline.points.items[outline.glyphPointCount];
            const pp1 = outline.points.items[outline.glyphPointCount + 1];
            if (isUnscaled) {
                metrics.advanceWidth = @as(f32, @floatFromInt(pp1.x -% pp0.x));
                metrics.lsb = @as(f32, @floatFromInt(pp0.x));
            } else {
                const rawAdv = @as(f32, @floatFromInt(pp1.x -% pp0.x)) / 64.0;
                metrics.advanceWidth = if (hintEngineOpt != null) @round(rawAdv) else rawAdv;
                metrics.lsb = @as(f32, @floatFromInt(pp0.x)) / 64.0;
            }
        }

        // Emit contours to pen
        if (outline.glyphPointCount > 0) {
            if (isUnscaled) {
                let ptsF32 = allocator.alloc(PointF32, outline.glyphPointCount) catch return DrawError.OutOfMemory;
                defer allocator.free(ptsF32);
                const p0x = if (outline.points.items.len >= outline.glyphPointCount + 4)
                    outline.points.items[outline.glyphPointCount].x
                else
                    0;
                let i: usize = 0;
                while (i < outline.glyphPointCount) : (i += 1) {
                    ptsF32[i] = PointF32 {
                        .x = @as(f32, @floatFromInt(outline.points.items[i].x -% p0x)) * floatScale,
                        .y = @as(f32, @floatFromInt(outline.points.items[i].y)) * floatScale,
                    };
                }
                try emitScaledContoursF32(
                    ptsF32,
                    outline.flags.items[0..outline.glyphPointCount],
                    outline.contours.items,
                    pen,
                );
            } else {
                outline.alignToLeftPhantom();
                try emitScaledContoursF26Dot6(
                    outline.points.items[0..outline.glyphPointCount],
                    outline.flags.items[0..outline.glyphPointCount],
                    outline.contours.items,
                    pen,
                );
            }
        }

        return metrics;
    }

    fn loadGlyphRecursive(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        coords: []const F2Dot14,
        fixedScale: i32,
        isUnscaled: bool,
        hintEngineOpt: (*HintEngine)?,
        decycler: *GlyphDecycler,
        out: *ScaledOutline,
    ): void! {
        if (decycler.currentDepth() >= MAX_COMPOSITE_DEPTH) {
            return DrawError.RecursionLimitExceeded;
        }
        decycler.enter(gid.toU32()) catch return DrawError.CycleDetected;
        defer decycler.exit();

        const range = _.loca.getRange(gid) orelse return DrawError.GlyphNotFound;
        if (range.isEmpty()) {
            // Empty glyph (e.g. space): populate only 4 phantom points
            const pp = _.phantomPoints(gid, coords, 0, 0);
            try out.resizePoints(4);
            out.glyphPointCount = 0;
            let i: usize = 0;
            while (i < 4) : (i += 1) {
                out.unscaled.items[i] = pp[i];
                const scaled = if (isUnscaled) pp[i] else PointI32 {
                    .x = mulFix(pp[i].x, fixedScale),
                    .y = mulFix(pp[i].y, fixedScale),
                };
                out.original.items[i] = scaled;
                out.points.items[i] = scaled;
                out.flags.items[i] = PointFlags { .bits = 0 };
                out.touched.items[i] = 0;
            }
            return;
        }

        const glyph = _.glyf.glyphAtRange(range) catch return DrawError.ReadError;
        if (simple := glyph.asSimple()) {
            try _.loadSimpleGlyph(allocator, gid, simple, coords, fixedScale, isUnscaled, hintEngineOpt, out);
        } else if (comp := glyph.asComposite()) {
            try _.loadCompositeGlyph(allocator, gid, comp, coords, fixedScale, isUnscaled, hintEngineOpt, decycler, out);
        }
    }

    fn loadSimpleGlyph(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        simple: SimpleGlyph,
        coords: []const F2Dot14,
        fixedScale: i32,
        isUnscaled: bool,
        hintEngineOpt: (*HintEngine)?,
        out: *ScaledOutline,
    ): void! {
        let decoded = simple.readPointsAlloc(allocator) catch return DrawError.ReadError;
        defer decoded.deinit(allocator);

        const nPts = decoded.points.len;
        const total = nPts + 4;
        try out.resizePoints(total);
        out.glyphPointCount = nPts;

        // Copy contour end indices
        out.contours.clearRetainingCapacity();
        const cEnds = simple.endPtsOfContours();
        let ci: usize = 0;
        while (ci < cEnds.len()) : (ci += 1) {
            out.contours.append(allocator, cEnds.get(ci) orelse 0) catch return DrawError.OutOfMemory;
        }

        // Copy unscaled points & flags
        let i: usize = 0;
        while (i < nPts) : (i += 1) {
            out.unscaled.items[i] = PointI32 {
                .x = @as(i32, decoded.points[i].x),
                .y = @as(i32, decoded.points[i].y),
            };
            out.flags.items[i] = decoded.flags[i];
            out.touched.items[i] = 0;
        }

        // Populate 4 phantom points
        const pp = _.phantomPoints(gid, coords, simple.xMin(), simple.yMax());
        let p: usize = 0;
        while (p < 4) : (p += 1) {
            out.unscaled.items[nPts + p] = pp[p];
            out.flags.items[nPts + p] = PointFlags { .bits = 0 };
            out.touched.items[nPts + p] = 0;
        }

        // Apply gvar deltas if variable
        if (coords.len > 0) {
            if (gvar := _.gvarOpt) {
                let ptsSlice = out.unscaled.items[0..total];
                try applySimpleGlyphDeltas(
                    allocator,
                    gvar,
                    gid,
                    coords,
                    ptsSlice,
                    out.contours.items,
                );
            }
        }

        // Scale points to F26Dot6 (or keep unscaled)
        let k: usize = 0;
        while (k < total) : (k += 1) {
            const u = out.unscaled.items[k];
            const s = if (isUnscaled) u else PointI32 {
                .x = mulFix(u.x, fixedScale),
                .y = mulFix(u.y, fixedScale),
            };
            out.original.items[k] = s;
            out.points.items[k] = s;
        }

        // Round phantom points to pixel grid when hinted
        if (!isUnscaled and hintEngineOpt != null) {
            out.points.items[nPts].x = round26Dot6(out.points.items[nPts].x);
            out.points.items[nPts + 1].x = round26Dot6(out.points.items[nPts + 1].x);
            out.original.items[nPts].x = out.points.items[nPts].x;
            out.original.items[nPts + 1].x = out.points.items[nPts + 1].x;
        }

        // Execute glyph hinting bytecode if present and hinting is active
        const instr = simple.instructions();
        if (instr.len > 0) {
            out.hasInstructions = true;
            if (engine := hintEngineOpt) {
                if (!isUnscaled) {
                    let zone = out.asZone();
                    engine.hintGlyph(instr, &zone) catch {};
                }
            }
        }
    }

    fn loadCompositeGlyph(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        comp: CompositeGlyph,
        coords: []const F2Dot14,
        fixedScale: i32,
        isUnscaled: bool,
        hintEngineOpt: (*HintEngine)?,
        decycler: *GlyphDecycler,
        out: *ScaledOutline,
    ): void! {
        // Count components first
        const compCount = comp.componentCount();
        let deltaBuf = allocator.alloc(PointI32, compCount + 4) catch return DrawError.OutOfMemory;
        defer allocator.free(deltaBuf);
        if (coords.len > 0) {
            if (gvar := _.gvarOpt) {
                try computeCompositeGlyphDeltas(allocator, gvar, gid, coords, deltaBuf);
            } else {
                let z: usize = 0;
                while (z < deltaBuf.len) : (z += 1) deltaBuf[z] = PointI32.ZERO;
            }
        } else {
            let z: usize = 0;
            while (z < deltaBuf.len) : (z += 1) deltaBuf[z] = PointI32.ZERO;
        }

        let accumUnscaled = std.ArrayListUnmanaged(PointI32).empty;
        defer accumUnscaled.deinit(allocator);
        let accumOrig = std.ArrayListUnmanaged(PointI32).empty;
        defer accumOrig.deinit(allocator);
        let accumPts = std.ArrayListUnmanaged(PointI32).empty;
        defer accumPts.deinit(allocator);
        let accumFlags = std.ArrayListUnmanaged(PointFlags).empty;
        defer accumFlags.deinit(allocator);
        let accumTouched = std.ArrayListUnmanaged(u8).empty;
        defer accumTouched.deinit(allocator);
        let accumContours = std.ArrayListUnmanaged(u16).empty;
        defer accumContours.deinit(allocator);

        let metricsPhantom: [4]PointI32 = _.phantomPoints(gid, coords, comp.xMin(), comp.yMax());
        // Apply composite phantom deltas
        let ph: usize = 0;
        while (ph < 4) : (ph += 1) {
            metricsPhantom[ph].x +%= deltaBuf[compCount + ph].x;
            metricsPhantom[ph].y +%= deltaBuf[compCount + ph].y;
        }
        let hasUseMyMetrics = false;
        let useMyMetricsPhantom: [4]PointI32 = metricsPhantom;

        let it = comp.components();
        let compIdx: usize = 0;
        while (c := it.next()) {
            let sub = ScaledOutline.init(allocator);
            defer sub.deinit();

            try _.loadGlyphRecursive(
                allocator,
                c.glyph,
                coords,
                fixedScale,
                isUnscaled,
                hintEngineOpt,
                decycler,
                &sub,
            );

            if (sub.hasInstructions) out.hasInstructions = true;

            // Compute component translation offset (XY offset or anchor point matching)
            let offX: i32 = 0;
            let offY: i32 = 0;
            if (c.anchor.isOffset()) {
                let rawDx: i32 = @as(i32, c.anchor.x) +% deltaBuf[compIdx].x;
                let rawDy: i32 = @as(i32, c.anchor.y) +% deltaBuf[compIdx].y;
                const useScaledOff = c.flags.scaledComponentOffset() or
                    (!c.flags.unscaledComponentOffset() and _.isScaledCompositeOffsetDefault);
                if (useScaledOff and !c.transform.isIdentity()) {
                    const tp = c.transform.transformPointI32(PointI32 { .x = rawDx, .y = rawDy });
                    rawDx = tp.x;
                    rawDy = tp.y;
                }
                if (isUnscaled) {
                    offX = rawDx;
                    offY = rawDy;
                } else {
                    offX = mulFix(rawDx, fixedScale);
                    offY = mulFix(rawDy, fixedScale);
                    if (c.flags.roundXyToGrid() and hintEngineOpt != null) {
                        offX = round26Dot6(offX);
                        offY = round26Dot6(offY);
                    }
                }
            } else {
                // Anchor point matching: align sub[childPt] to accum[parentPt]
                const parentPtIdx = @as(usize, @intCast(@max(0, c.anchor.x)));
                const childPtIdx = @as(usize, @intCast(@max(0, c.anchor.y)));
                if (parentPtIdx < accumPts.items.len and childPtIdx < sub.glyphPointCount) {
                    const pPt = accumPts.items[parentPtIdx];
                    const cPt = c.transform.transformPointI32(sub.points.items[childPtIdx]);
                    offX = pPt.x -% cPt.x;
                    offY = pPt.y -% cPt.y;
                }
            }

            // Record base point offset for contour indices
            const basePtOffset: u16 = @intCast(accumPts.items.len);

            // Transform and append component points
            let pi: usize = 0;
            while (pi < sub.glyphPointCount) : (pi += 1) {
                const tPt = c.transform.transformPointI32(sub.points.items[pi]);
                const tOrig = c.transform.transformPointI32(sub.original.items[pi]);
                const tUnsc = c.transform.transformPointI32(sub.unscaled.items[pi]);
                accumPts.append(allocator, PointI32 { .x = tPt.x +% offX, .y = tPt.y +% offY }) catch return DrawError.OutOfMemory;
                accumOrig.append(allocator, PointI32 { .x = tOrig.x +% offX, .y = tOrig.y +% offY }) catch return DrawError.OutOfMemory;
                accumUnscaled.append(allocator, PointI32 { .x = tUnsc.x, .y = tUnsc.y }) catch return DrawError.OutOfMemory;
                accumFlags.append(allocator, sub.flags.items[pi]) catch return DrawError.OutOfMemory;
                accumTouched.append(allocator, 0) catch return DrawError.OutOfMemory;
            }

            // Append shifted contour end indices
            for (endU16 of sub.contours.items) {
                accumContours.append(allocator, endU16 +% basePtOffset) catch return DrawError.OutOfMemory;
            }

            if (c.flags.useMyMetrics() and !hasUseMyMetrics and sub.points.items.len >= sub.glyphPointCount + 4) {
                hasUseMyMetrics = true;
                let k: usize = 0;
                while (k < 4) : (k += 1) {
                    useMyMetricsPhantom[k] = sub.points.items[sub.glyphPointCount + k];
                }
            }

            compIdx += 1;
        }

        // Write accumulated outline + 4 phantom points into `out`
        const nPts = accumPts.items.len;
        try out.resizePoints(nPts + 4);
        out.glyphPointCount = nPts;
        out.contours.clearRetainingCapacity();
        out.contours.appendSlice(allocator, accumContours.items) catch return DrawError.OutOfMemory;

        let i: usize = 0;
        while (i < nPts) : (i += 1) {
            out.unscaled.items[i] = accumUnscaled.items[i];
            out.original.items[i] = accumOrig.items[i];
            out.points.items[i] = accumPts.items[i];
            out.flags.items[i] = accumFlags.items[i];
            out.touched.items[i] = accumTouched.items[i];
        }

        let k: usize = 0;
        while (k < 4) : (k += 1) {
            const pp = if (hasUseMyMetrics) useMyMetricsPhantom[k] else blk: {
                const u = metricsPhantom[k];
                break :blk if (isUnscaled) u else PointI32 {
                    .x = mulFix(u.x, fixedScale),
                    .y = mulFix(u.y, fixedScale),
                };
            };
            out.unscaled.items[nPts + k] = metricsPhantom[k];
            out.original.items[nPts + k] = pp;
            out.points.items[nPts + k] = pp;
            out.flags.items[nPts + k] = PointFlags { .bits = 0 };
            out.touched.items[nPts + k] = 0;
        }

        // Execute composite glyph instructions if present
        if (instr := comp.instructions()) {
            if (instr.len > 0) {
                out.hasInstructions = true;
                if (engine := hintEngineOpt) {
                    if (!isUnscaled) {
                        let zone = out.asZone();
                        engine.hintGlyph(instr, &zone) catch {};
                    }
                }
            }
        }
    }
}
