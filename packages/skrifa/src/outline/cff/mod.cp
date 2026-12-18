// PostScript CFF & CFF2 outline scaler (`CffOutlines`, `CffSubfont`).
//
// Ported from `skrifa::outline::cff::mod` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    F2Dot14,
    Fixed,
    GlyphId,
} from "../../../../font-types/src/index.cp";
import {
    FontRef,
    Cff,
    Cff2,
    CffFontRef,
    Subfont,
    PrivateDict,
    BlendState,
    CharStringSink,
    CharStringEvaluator,
    Hmtx,
    Hvar,
} from "../../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../../instance.cp";
import { DrawError } from "../error.cp";
import { OutlinePen, AdjustedMetrics, OutlineGlyphFormat } from "../path.cp";
import { HintParams, HintState, fixedMul, fixedToF32, f32ToFixed, FIXED_ONE } from "./hint.cp";

// ============================================================================
// CffSubfont — Resolved CFF/CFF2 Subfont Instance
// ============================================================================

/// A resolved subfont (FDSelect entry) within a `CFF` or `CFF2` table,
/// caching its `PrivateDict`, local subr index, and hinting parameters.
pub struct CffSubfont {
    indexVal: u16,
    subfont: Subfont,
    hintParams: HintParams,
    isCff2: bool,

    pub fn index(): u16 {
        return _.indexVal;
    }

    pub fn privateDict(): PrivateDict {
        return _.subfont.privateDict;
    }

    pub fn hintingParams(): HintParams {
        return _.hintParams;
    }
}

// ============================================================================
// CffOutlines
// ============================================================================

/// High-level PostScript `CFF` and `CFF2` outline scaler with support for
/// multi-subfont CID fonts, `CFF2` variable `BlendState` evaluation, `FontMatrix`
/// scaling, and Adobe stem hinting.
pub struct CffOutlines {
    cffRef: CffFontRef,
    hmtxOpt: Hmtx?,
    hvarOpt: Hvar?,
    unitsPerEmVal: u16,
    glyphCountVal: u32,
    isCff2Val: bool,

    /// Attempts to construct a `CffOutlines` scaler from `font`, checking
    /// `CFF ` first and then `CFF2`.
    pub static fn new(font: FontRef): CffOutlines? {
        // Try CFF v1 first
        const cffOpt: Cff? = font.cff() catch null;
        if (cff := cffOpt) {
            const cffRef = cff.fontRef(0) catch return null;
            const upem = font.unitsPerEm();
            return CffOutlines {
                .cffRef = cffRef,
                .hmtxOpt = font.hmtx() catch null,
                .hvarOpt = font.hvar() catch null,
                .unitsPerEmVal = if (upem != 0) upem else cffRef.unitsPerEm(),
                .glyphCountVal = cffRef.numGlyphs(),
                .isCff2Val = false,
            };
        }
        // Try CFF2
        const cff2Opt: Cff2? = font.cff2() catch null;
        if (cff2 := cff2Opt) {
            const cffRef = cff2.fontRef() catch return null;
            const upem = font.unitsPerEm();
            return CffOutlines {
                .cffRef = cffRef,
                .hmtxOpt = font.hmtx() catch null,
                .hvarOpt = font.hvar() catch null,
                .unitsPerEmVal = if (upem != 0) upem else cffRef.unitsPerEm(),
                .glyphCountVal = cffRef.numGlyphs(),
                .isCff2Val = true,
            };
        }
        return null;
    }

    /// Returns `.cff` or `.cff2`.
    pub fn format(): OutlineGlyphFormat {
        return if (_.isCff2Val) .cff2 else .cff;
    }

    pub fn isCff2(): bool {
        return _.isCff2Val;
    }

    pub fn unitsPerEm(): u16 {
        return _.unitsPerEmVal;
    }

    pub fn glyphCount(): u32 {
        return _.glyphCountVal;
    }

    /// Returns the number of subfonts (FDArray entries) in this CFF/CFF2 table.
    pub fn subfontCount(): u16 {
        return _.cffRef.subfontCount();
    }

    /// Returns the subfont index for `gid`.
    pub fn subfontIndex(gid: GlyphId): u16 {
        return _.cffRef.subfontIndex(gid);
    }

    /// Resolves a `CffSubfont` at `subfontIdx`, `size`, `location`, and `isHinted`.
    pub fn subfont(
        subfontIdx: u16,
        size: Size,
        location: LocationRef,
        isHinted: bool,
    ): CffSubfont! {
        const coords = location.effectiveCoords();
        const sf = _.cffRef.subfont(subfontIdx, coords) catch return DrawError.InvalidSubfont;
        const scaleF32 = size.linearScale(_.unitsPerEmVal);
        const scaleFixed = f32ToFixed(scaleF32);
        const hp = if (isHinted and !size.isUnscaled())
            HintParams.fromPrivateDict(sf.privateDict, scaleFixed, scaleFixed, true)
        else
            HintParams.unhinted(scaleFixed, scaleFixed);

        return CffSubfont {
            .indexVal = subfontIdx,
            .subfont = sf,
            .hintParams = hp,
            .isCff2 = _.isCff2Val,
        };
    }

    /// Evaluates and draws `gid` at `size`, `location`, and `isHinted` into `pen`.
    pub fn draw(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        size: Size,
        location: LocationRef,
        isHinted: bool,
        pen: *OutlinePen,
    ): AdjustedMetrics! {
        if (gid.toU32() >= _.glyphCountVal) {
            return DrawError.GlyphNotFound;
        }
        const sfIdx = _.subfontIndex(gid);
        const sf = try _.subfont(sfIdx, size, location, isHinted);
        return _.drawWithSubfont(allocator, gid, sf, size, location, pen);
    }

    /// Evaluates and draws `gid` using a pre-resolved `CffSubfont`.
    pub fn drawWithSubfont(
        allocator: std.mem.Allocator,
        gid: GlyphId,
        sf: CffSubfont,
        size: Size,
        location: LocationRef,
        pen: *OutlinePen,
    ): AdjustedMetrics! {
        const csBytes = _.cffRef.charstringData(gid) catch return DrawError.GlyphNotFound;
        const coords = location.effectiveCoords();

        let blend = BlendState.none();
        if (_.isCff2Val and coords.len > 0) {
            blend = _.cffRef.blendState(coords, sf.subfont.privateDict.variationStoreIndex) catch BlendState.none();
        }

        const eval = CharStringEvaluator.new(
            _.isCff2Val,
            _.cffRef.globalSubrs,
            sf.subfont.localSubrs,
            blend,
        );

        let sink = CharStringSink.init(allocator);
        defer sink.deinit();

        const res = eval.evaluate(csBytes, &sink) catch return DrawError.CharStringError;

        let hintState = HintState.init(sf.hintParams);
        try hintState.emitToPen(sink, pen);

        // Compute adjusted metrics from hmtx + hvar (or charstring width fallback)
        let metrics = AdjustedMetrics.defaultVal();
        const scaleF32 = size.linearScale(_.unitsPerEmVal);
        if (hmtx := _.hmtxOpt) {
            if (adv := hmtx.advance(gid)) {
                let advF: f32 = @as(f32, @floatFromInt(adv));
                if (coords.len > 0) {
                    if (hvar := _.hvarOpt) {
                        if (d := hvar.advanceWidthDelta(gid, coords)) {
                            advF += d.toF32();
                        }
                    }
                }
                metrics.advanceWidth = advF * scaleF32;
            }
            if (lsb := hmtx.sideBearing(gid)) {
                let lsbF: f32 = @as(f32, @floatFromInt(lsb));
                if (coords.len > 0) {
                    if (hvar := _.hvarOpt) {
                        if (d := hvar.lsbDelta(gid, coords)) {
                            lsbF += d.toF32();
                        }
                    }
                }
                metrics.lsb = lsbF * scaleF32;
            }
        } else if (res.hasWidth) {
            const rawW = sf.subfont.nominalWidthX().toF32() + res.widthDelta.toF32();
            metrics.advanceWidth = rawW * scaleF32;
        }

        return metrics;
    }
}
