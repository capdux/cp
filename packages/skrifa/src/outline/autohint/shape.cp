// OpenType GSUB feature shaper for autohinter style assignment (`Shaper`,
// `ShaperMode`, `FeatureCoverage`).
//
// Ported from `skrifa::outline::autohint::shape` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId, GlyphId16, Tag } from "../../../../font-types/src/index.cp";
import {
    FontRef,
    Gsub,
    IntSet,
    FeatureFilter,
    ClosureContext,
    closureGsubWithFeatures,
} from "../../../../read-fonts/src/index.cp";
import { ScriptId, GlyphStyle } from "./style.cp";
import { StyleClass, StyleClassId, STYLE_CLASSES, STYLE_CLASS_COUNT } from "./scripts.cp";

// ============================================================================
// ShaperMode
// ============================================================================

/// Controls how the autohinter discovers feature-substituted glyphs (e.g.
/// small caps, superscripts, subscripts, ordinals).
pub enum ShaperMode: u8 {
    /// Use built-in OpenType GSUB coverage closure (default).
    bestEffort,
    /// Disable GSUB feature shaping (use `cmap` script assignment only).
    none,
}

// ============================================================================
// Shaper — GSUB Feature Coverage Resolver
// ============================================================================

/// Inspects a font's `GSUB` table to identify output glyphs produced by
/// typographic features (`c2cp`, `c2sc`, `ordn`, `pcap`, `sinf`, `smcp`,
/// `subs`, `sups`, `titl`) so the autohinter can assign them dedicated
/// `StyleClassId`s and separate blue zones.
pub struct Shaper {
    font: FontRef,
    gsubOpt: Gsub?,
    mode: ShaperMode,

    pub static fn new(font: FontRef, mode: ShaperMode): Shaper {
        const gsubOpt: Gsub? = if (mode == .none) null else (font.gsub() catch null);
        return Shaper {
            .font = font,
            .gsubOpt = gsubOpt,
            .mode = mode,
        };
    }

    /// Returns true if the font has a readable `GSUB` table and shaping is enabled.
    pub fn hasGsub(): bool {
        return _.gsubOpt != null;
    }

    /// Computes the set of glyph IDs reachable via `featureTag` in `GSUB`
    /// starting from `seedGlyphs`, writing the result into `outGlyphs`.
    pub fn collectFeatureGlyphs(
        allocator: std.mem.Allocator,
        featureTag: Tag,
        seedGlyphs: *const IntSet,
        outGlyphs: *IntSet,
    ): void! {
        const gsub = _.gsubOpt orelse return;
        let tags: [1]Tag = .{ featureTag };
        let filter = FeatureFilter.all();
        filter.featureTags = &tags;
        filter.includeAllFeatures = false;
        let ctx = ClosureContext.init(allocator);
        defer ctx.deinit();
        let it = seedGlyphs.iter();
        while (g := it.next()) {
            try ctx.glyphs.insert(allocator, g);
            try outGlyphs.insert(allocator, g);
        }
        * = closureGsubWithFeatures(gsub, filter, null, &ctx) catch return;
        let oit = ctx.outputGlyphs.iter();
        while (og := oit.next()) {
            try outGlyphs.insert(allocator, og);
        }
    }

    /// Assigns feature-specific `StyleClassId`s across `styleIds` (length = `numGlyphs`)
    /// by running GSUB closure for each feature-tagged `StyleClass` in `STYLE_CLASSES`.
    pub fn assignFeatureStyles(
        allocator: std.mem.Allocator,
        baseScripts: []const ScriptId,
        styleIds: *[]StyleClassId,
    ): void! {
        if (_.gsubOpt == null) return;
        const n = @min(baseScripts.len, styleIds.len);

        // Initialize every glyph to its script's default StyleClassId
        let i: usize = 0;
        while (i < n) : (i += 1) {
            styleIds[i] = StyleClass.defaultForScript(baseScripts[i]);
        }

        // For each style class that has an OpenType feature tag, run GSUB closure
        let scIdx: usize = 0;
        while (scIdx < STYLE_CLASS_COUNT) : (scIdx += 1) {
            const sc = STYLE_CLASSES[scIdx];
            const ft = sc.featureTag orelse continue;

            let seed = IntSet.empty();
            defer seed.deinit(allocator);
            let k: usize = 0;
            while (k < n) : (k += 1) {
                if (baseScripts[k] == sc.script) {
                    try seed.insert(allocator, @intCast(k));
                }
            }
            if (seed.isEmpty()) continue;

            let closed = IntSet.empty();
            defer closed.deinit(allocator);
            try _.collectFeatureGlyphs(allocator, ft, &seed, &closed);

            // Any newly introduced glyph (in `closed` but not in `seed`) receives `sc.id`
            let it = closed.iter();
            while (gidRaw := it.next()) {
                if (seed.contains(gidRaw)) continue;
                const idx: usize = @intCast(gidRaw);
                if (idx < n) {
                    styleIds[idx] = sc.id;
                }
            }
        }
    }
}
