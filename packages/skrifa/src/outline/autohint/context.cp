// Autohinter context, style metrics cache, outline recorder, and unified
// Latin/CJK/Indic hinting dispatch (`AutohintContext`, `StyleMetricsCache`,
// `HintedGlyphMetrics`).
//
// Ported from `skrifa::outline::autohint::{context, recorder, instance}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId } from "../../../../font-types/src/index.cp";
import { FontRef } from "../../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../../instance.cp";
import { OutlinePen, Target } from "../path.cp";
import { ScriptId, ScriptClass, ScriptGroup, GlyphStyleMap } from "./style.cp";
import { StyleClassId, STYLE_CLASS_COUNT, StyleClass } from "./scripts.cp";
import { Scale, ScaledStyleMetrics } from "./metrics.cp";
import { UnscaledStyleMetrics } from "./blues.cp";
import { AutohintOutline } from "./outline.cp";
import { AxisHints } from "./topo.cp";
import { hintAxisEdges, alignEdgePoints, alignStrongPoints, alignWeakPoints } from "./hint.cp";
import { linkCjkSegments, hintCjkEdges, hintIndicEdgesTopToBottom } from "./cjk.cp";
import { Shaper, ShaperMode } from "./shape.cp";

// ============================================================================
// HintedGlyphMetrics
// ============================================================================

/// Side-bearing & advance deltas computed by the autohinter after grid-fitting
/// a glyph outline (matching `skrifa::outline::autohint::HintedMetrics`).
pub struct HintedGlyphMetrics {
    /// Horizontal adjustment to left side bearing (`F26Dot6`).
    lsbDelta: i32,
    /// Horizontal adjustment to right side bearing (`F26Dot6`).
    rsbDelta: i32,
    /// Number of horizontal edges detected & fitted.
    hEdgeCount: usize,
    /// Number of vertical edges detected & fitted.
    vEdgeCount: usize,
    /// Style class applied to this glyph.
    styleClass: StyleClassId,

    pub static fn zero(sc: StyleClassId): HintedGlyphMetrics {
        return HintedGlyphMetrics {
            .lsbDelta = 0,
            .rsbDelta = 0,
            .hEdgeCount = 0,
            .vEdgeCount = 0,
            .styleClass = sc,
        };
    }
}

// ============================================================================
// StyleMetricsCache
// ============================================================================

/// Lazy cache of computed `ScaledStyleMetrics` indexed by `StyleClassId`
/// (up to 75 style classes).
pub struct StyleMetricsCache {
    entries: [STYLE_CLASS_COUNT]ScaledStyleMetrics?,
    populatedCount: usize,

    pub static fn init(): StyleMetricsCache {
        return StyleMetricsCache {
            .entries = std.mem.zeroes([STYLE_CLASS_COUNT]ScaledStyleMetrics?),
            .populatedCount = 0,
        };
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < STYLE_CLASS_COUNT) : (i += 1) {
            _.entries[i] = null;
        }
        _.populatedCount = 0;
    }

    pub fn get(id: StyleClassId): ScaledStyleMetrics? {
        return _.entries[@intFromEnum(id)];
    }

    pub fn put(*_, id: StyleClassId, metrics: ScaledStyleMetrics) {
        const idx = @intFromEnum(id);
        if (_.entries[idx] == null) {
            _.populatedCount += 1;
        }
        _.entries[idx] = metrics;
    }

    pub fn count(): usize {
        return _.populatedCount;
    }
}

// ============================================================================
// AutohintContext
// ============================================================================

/// Full multi-script autohinting context supporting all 75 `StyleClassId`s,
/// GSUB feature style assignment (`Shaper`), outline-driven blue zone
/// measurement, and Latin / CJK / Indic edge grid-fitting dispatch.
pub struct AutohintContext {
    allocator: std.mem.Allocator,
    font: FontRef,
    size: Size,
    location: LocationRef,
    target: Target,
    unitsPerEm: u16,
    scale: Scale,
    styleMap: GlyphStyleMap,
    glyphStyleClasses: std.ArrayListUnmanaged(StyleClassId),
    cache: StyleMetricsCache,

    /// Builds a new `AutohintContext` for `(font, size, location, target, shaperMode)`.
    pub static fn new(
        allocator: std.mem.Allocator,
        font: FontRef,
        size: Size,
        location: LocationRef,
        target: Target,
        shaperMode: ShaperMode,
    ): AutohintContext! {
        const upem = font.unitsPerEm();
        const actualUpem = if (upem != 0) upem else 1000;
        const sc = Scale.new(size, actualUpem, target.isLight());

        let styleMap = try GlyphStyleMap.build(allocator, font);
        errdefer styleMap.deinit();

        const numGlyphs: usize = @as(usize, font.glyphCount());
        let styleClasses = std.ArrayListUnmanaged(StyleClassId).empty;
        errdefer styleClasses.deinit(allocator);
        try styleClasses.resize(allocator, numGlyphs);

        let baseScripts = try unsafe { allocator.alloc(ScriptId, numGlyphs) };
        defer { unsafe { allocator.free(baseScripts); } }
        let i: usize = 0;
        while (i < numGlyphs) : (i += 1) {
            const gs = styleMap.get(GlyphId.new(@intCast(i)));
            baseScripts[i] = gs.scriptId();
            styleClasses.items[i] = StyleClass.defaultForScript(baseScripts[i]);
        }

        // Run GSUB feature shaper if enabled
        const shaper = Shaper.new(font, shaperMode);
        if (shaper.hasGsub()) {
            try shaper.assignFeatureStyles(allocator, baseScripts, styleClasses.items);
        }

        return AutohintContext {
            .allocator = allocator,
            .font = font,
            .size = size,
            .location = location,
            .target = target,
            .unitsPerEm = actualUpem,
            .scale = sc,
            .styleMap = styleMap,
            .glyphStyleClasses = styleClasses,
            .cache = StyleMetricsCache.init(),
        };
    }

    pub fn deinit(*_) {
        _.styleMap.deinit();
        _.glyphStyleClasses.deinit(_.allocator);
    }

    /// Returns the assigned `StyleClassId` for `gid`.
    pub fn styleClassForGlyph(gid: GlyphId): StyleClassId {
        const idx: usize = @intCast(gid.toU32());
        if (idx < _.glyphStyleClasses.items.len) {
            return _.glyphStyleClasses.items[idx];
        }
        return StyleClass.defaultForScript(_.styleMap.defaultScript);
    }

    /// Retrieves or lazily computes the `ScaledStyleMetrics` for `scId`.
    pub fn styleMetricsFor(*_, scId: StyleClassId): ScaledStyleMetrics! {
        if (cached := _.cache.get(scId)) {
            return cached;
        }
        const scInfo = StyleClass.forId(scId);
        const unscaled = try UnscaledStyleMetrics.compute(
            _.allocator,
            _.font,
            scInfo.script,
            _.location,
        );
        const scaled = ScaledStyleMetrics.init(
            scInfo.script,
            _.scale,
            unscaled.widthsX[0..unscaled.widthCountX],
            unscaled.widthsY[0..unscaled.widthCountY],
            unscaled.blues[0..unscaled.blueCount],
        );
        _.cache.put(scId, scaled);
        return scaled;
    }

    /// Hints an unscaled glyph outline `unscaledPen` for `gid`, automatically
    /// selecting Latin, CJK, or Indic hinting rules based on the glyph's script,
    /// and emits the hinted contours into `outPen`.
    pub fn hintGlyph(
        *_,
        gid: GlyphId,
        unscaledPen: OutlinePen,
        outPen: *OutlinePen,
    ): HintedGlyphMetrics! {
        const scId = _.styleClassForGlyph(gid);
        const scInfo = StyleClass.forId(scId);
        const scriptClass = ScriptClass.forId(scInfo.script);
        const styleMetrics = try _.styleMetricsFor(scId);

        let metrics = HintedGlyphMetrics.zero(scId);
        let outline = AutohintOutline.init(_.allocator, _.unitsPerEm);
        defer outline.deinit();

        try outline.loadFromPen(unscaledPen, styleMetrics.scale);
        if (outline.points.items.len == 0) return metrics;

        const maxStemWidth: i32 = @max(1, @divTrunc(@as(i32, _.unitsPerEm), 2));

        // Horizontal axis (X coords / vertical stems)
        if (styleMetrics.scale.isHorizontalHinted()) {
            let axisX = AxisHints.init(_.allocator, 0);
            defer axisX.deinit();
            try axisX.computeSegments(outline);
            if (scriptClass.group == .cjk) {
                linkCjkSegments(&axisX, _.unitsPerEm);
            } else {
                axisX.linkSegments(maxStemWidth);
            }
            try axisX.computeEdges(styleMetrics.axes[0], styleMetrics);
            if (scriptClass.group == .cjk) {
                hintCjkEdges(&axisX, styleMetrics.axes[0]);
            } else {
                hintAxisEdges(&axisX, styleMetrics.axes[0]);
            }
            metrics.vEdgeCount = axisX.edges.items.len;
            if (axisX.edges.items.len > 0) {
                const firstE = axisX.edges.items[0];
                const lastE = axisX.edges.items[axisX.edges.items.len - 1];
                metrics.lsbDelta = firstE.pos -% firstE.opos;
                metrics.rsbDelta = lastE.pos -% lastE.opos;
            }
            alignEdgePoints(&outline, axisX);
            alignStrongPoints(&outline, axisX);
            alignWeakPoints(&outline, 0);
        }

        // Vertical axis (Y coords / horizontal stems + blue zones)
        if (styleMetrics.scale.isVerticalHinted()) {
            let axisY = AxisHints.init(_.allocator, 1);
            defer axisY.deinit();
            try axisY.computeSegments(outline);
            if (scriptClass.group == .cjk) {
                linkCjkSegments(&axisY, _.unitsPerEm);
            } else {
                axisY.linkSegments(maxStemWidth);
            }
            try axisY.computeEdges(styleMetrics.axes[1], styleMetrics);
            if (scriptClass.group == .cjk) {
                hintCjkEdges(&axisY, styleMetrics.axes[1]);
            } else if (scriptClass.hintTopToBottom) {
                hintIndicEdgesTopToBottom(&axisY, styleMetrics.axes[1]);
            } else {
                hintAxisEdges(&axisY, styleMetrics.axes[1]);
            }
            metrics.hEdgeCount = axisY.edges.items.len;
            alignEdgePoints(&outline, axisY);
            alignStrongPoints(&outline, axisY);
            alignWeakPoints(&outline, 1);
        }

        try outline.emitToPen(outPen);
        return metrics;
    }
}
