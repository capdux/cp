// Unified outline collection (`OutlineGlyphCollection`, `OutlineGlyph`,
// `HintingInstance`) dispatching across TrueType `glyf`, PostScript `CFF`/`CFF2`,
// `VARC`, native hinting, and the FreeType-compatible autohinter.
//
// Ported from `skrifa::outline::mod` and `skrifa::outline::hint` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId } from "../../../font-types/src/index.cp";
import { FontRef } from "../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../instance.cp";
import { DrawError } from "./error.cp";
import {
    OutlineGlyphFormat,
    OutlinePen,
    AdjustedMetrics,
    DrawSettings,
    HintingMode,
    HintingEngine,
    Target,
} from "./path.cp";
import { GlyfOutlines } from "./glyf/mod.cp";
import { HintEngine } from "./glyf/hint/engine.cp";
import { CffOutlines } from "./cff/mod.cp";
import { AutohintInstance } from "./autohint/hint.cp";
import { VarcOutlines } from "./varc.cp";

// ============================================================================
// HintingInstance
// ============================================================================

/// Configured hinting instance holding either a TrueType bytecode `HintEngine`,
/// a CFF hinting configuration, or an `AutohintInstance` for a specific
/// `(FontRef, Size, LocationRef, HintingMode)`.
pub struct HintingInstance {
    allocator: std.mem.Allocator,
    sizeVal: Size,
    modeVal: HintingMode,
    formatVal: OutlineGlyphFormat,
    ttEngineOpt: HintEngine?,
    autohintOpt: AutohintInstance?,
    useCffHinting: bool,

    /// Creates a new `HintingInstance` for `outlines`, `sizeArg`, `location`, and `modeArg`.
    pub static fn new(
        allocator: std.mem.Allocator,
        outlines: OutlineGlyphCollection,
        sizeArg: Size,
        location: LocationRef,
        modeArg: HintingMode,
    ): HintingInstance! {
        let inst = HintingInstance {
            .allocator = allocator,
            .sizeVal = sizeArg,
            .modeVal = modeArg,
            .formatVal = outlines.format() orelse .glyf,
            .ttEngineOpt = null,
            .autohintOpt = null,
            .useCffHinting = false,
        };
        try inst.reconfigure(outlines, sizeArg, location, modeArg);
        return inst;
    }

    pub fn deinit(*_) {
        if (_.ttEngineOpt != null) {
            _.ttEngineOpt.?.deinit();
            _.ttEngineOpt = null;
        }
        if (_.autohintOpt != null) {
            _.autohintOpt.?.deinit();
            _.autohintOpt = null;
        }
    }

    /// Reconfigures this `HintingInstance` for a new `sizeArg`, `location`, or `modeArg`.
    pub fn reconfigure(
        *_,
        outlines: OutlineGlyphCollection,
        sizeArg: Size,
        location: LocationRef,
        modeArg: HintingMode,
    ): void! {
        _.sizeVal = sizeArg;
        _.modeVal = modeArg;
        _.useCffHinting = false;

        if (!modeArg.isHinted() or sizeArg.isUnscaled()) return;

        const fmt = outlines.format() orelse return DrawError.NoSources;
        _.formatVal = fmt;

        const wantAutohint = (modeArg.engine == .autohint) or
            (modeArg.engine == .auto and modeArg.target.isLight());

        if (wantAutohint) {
            if (_.autohintOpt != null) {
                _.autohintOpt.?.deinit();
                _.autohintOpt = null;
            }
            _.autohintOpt = AutohintInstance.new(_.allocator, outlines.font, sizeArg, modeArg.target) catch {
                return DrawError.HintError;
            };
            return;
        }

        if (fmt == .glyf) {
            if (_.ttEngineOpt == null) {
                _.ttEngineOpt = HintEngine.init(_.allocator, false) catch return DrawError.HintError;
            }
            _.ttEngineOpt.?.configure(outlines.font, sizeArg, location, modeArg.target) catch {
                return DrawError.HintError;
            };
        } else if (fmt == .cff or fmt == .cff2) {
            _.useCffHinting = true;
        }
    }

    pub fn size(): Size {
        return _.sizeVal;
    }

    pub fn mode(): HintingMode {
        return _.modeVal;
    }

    pub fn isAutohint(): bool {
        return _.autohintOpt != null;
    }
}

// ============================================================================
// OutlineGlyph
// ============================================================================

/// A single glyph handle within an `OutlineGlyphCollection`.
pub struct OutlineGlyph {
    collection: OutlineGlyphCollection,
    gid: GlyphId,

    /// Returns the `GlyphId` of this outline glyph.
    pub fn glyphId(): GlyphId {
        return _.gid;
    }

    /// Returns the `OutlineGlyphFormat` backing this glyph.
    pub fn format(): OutlineGlyphFormat? {
        return _.collection.format();
    }

    /// Draws this glyph outline using `settings` (unhinted or hinted) into `pen`.
    pub fn draw(
        allocator: std.mem.Allocator,
        settings: DrawSettings,
        pen: *OutlinePen,
    ): AdjustedMetrics! {
        if (settings.hinting.isHinted() and !settings.size.isUnscaled()) {
            let inst = try HintingInstance.new(
                allocator,
                _.collection,
                settings.size,
                settings.location,
                settings.hinting,
            );
            defer inst.deinit();
            return _.drawWithHinting(allocator, settings.location, &inst, pen);
        }
        return _.collection.drawUnhinted(allocator, _.gid, settings.size, settings.location, pen);
    }

    /// Draws this glyph outline using a pre-configured `HintingInstance`.
    pub fn drawWithHinting(
        allocator: std.mem.Allocator,
        location: LocationRef,
        hinting: *HintingInstance,
        pen: *OutlinePen,
    ): AdjustedMetrics! {
        if (hinting.autohintOpt != null) {
            let unscaledPen = OutlinePen.init(allocator);
            defer unscaledPen.deinit();
            const metrics = try _.collection.drawUnhinted(
                allocator,
                _.gid,
                Size.unscaled(),
                location,
                &unscaledPen,
            );
            hinting.autohintOpt.?.hintOutline(_.gid, unscaledPen, pen) catch return DrawError.HintError;
            return metrics;
        }

        if (glyf := _.collection.glyfOpt) {
            const engPtr: (*HintEngine)? = if (hinting.ttEngineOpt != null) &hinting.ttEngineOpt.? else null;
            return glyf.draw(allocator, _.gid, hinting.sizeVal, location, engPtr, pen);
        }
        if (cff := _.collection.cffOpt) {
            return cff.draw(allocator, _.gid, hinting.sizeVal, location, hinting.useCffHinting, pen);
        }
        if (varc := _.collection.varcOpt) {
            return varc.draw(allocator, _.gid, hinting.sizeVal, location, pen);
        }
        return DrawError.NoSources;
    }
}

// ============================================================================
// OutlineGlyphCollection
// ============================================================================

/// Collection of scalable glyph outlines in a font (`glyf`, `CFF`, `CFF2`, `VARC`).
pub struct OutlineGlyphCollection {
    font: FontRef,
    formatOpt: OutlineGlyphFormat?,
    glyfOpt: GlyfOutlines?,
    cffOpt: CffOutlines?,
    varcOpt: VarcOutlines?,
    glyphCountVal: u32,

    /// Creates a new `OutlineGlyphCollection` from `font`, preferring `VARC`
    /// if present, then `glyf`, then `CFF`/`CFF2`.
    pub static fn new(font: FontRef): OutlineGlyphCollection {
        const varcOpt = VarcOutlines.new(font);
        const glyfOpt = GlyfOutlines.new(font);
        const cffOpt = CffOutlines.new(font);

        let fmt: OutlineGlyphFormat? = null;
        let count: u32 = @as(u32, font.glyphCount());
        if (varcOpt != null) {
            fmt = .varc;
        } else if (glyfOpt != null) {
            fmt = .glyf;
        } else if (cff := cffOpt) {
            fmt = cff.format();
            if (count == 0) count = cff.glyphCount();
        }

        return OutlineGlyphCollection {
            .font = font,
            .formatOpt = fmt,
            .glyfOpt = glyfOpt,
            .cffOpt = cffOpt,
            .varcOpt = varcOpt,
            .glyphCountVal = count,
        };
    }

    /// Returns the primary `OutlineGlyphFormat`, or `null` if no outlines exist.
    pub fn format(): OutlineGlyphFormat? {
        return _.formatOpt;
    }

    /// Returns the total number of glyphs in the collection.
    pub fn len(): u32 {
        return _.glyphCountVal;
    }

    /// Returns true if the font has no supported outline tables.
    pub fn isEmpty(): bool {
        return _.formatOpt == null or _.glyphCountVal == 0;
    }

    /// Returns an `OutlineGlyph` handle for `gid`, or `null` if out of bounds.
    pub fn get(gid: GlyphId): OutlineGlyph? {
        if (_.formatOpt == null) return null;
        if (_.glyphCountVal > 0 and gid.toU32() >= _.glyphCountVal) return null;
        return OutlineGlyph {
            .collection = _.*,
            .gid = gid,
        };
    }

    /// Draws `gid` without hinting at `size` and `location` into `pen`.
    pub fn drawUnhinted(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        size: Size,
        location: LocationRef,
        pen: *OutlinePen,
    ): AdjustedMetrics! {
        if (varc := _.varcOpt) {
            if (varc.contains(gid)) {
                return varc.draw(allocator, gid, size, location, pen);
            }
        }
        if (glyf := _.glyfOpt) {
            return glyf.draw(allocator, gid, size, location, null, pen);
        }
        if (cff := _.cffOpt) {
            return cff.draw(allocator, gid, size, location, false, pen);
        }
        return DrawError.NoSources;
    }
}
