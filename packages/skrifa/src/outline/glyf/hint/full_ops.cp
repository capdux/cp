// Extended TrueType hinting VM support: `HintInstanceCache`, ClearType-aware
// `MDRP`/`MIRP`/`SHPIX`/`DELTAP` wrappers, `CowSlice` snapshot restoration,
// and variable-font `GETVARIATION` integration.
//
// Companion to `skrifa::outline::glyf::hint::engine` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { F2Dot14, PointI32 } from "../../../../../font-types/src/index.cp";
import { FontRef } from "../../../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../../../instance.cp";
import { HintError } from "../../error.cp";
import { Target } from "../../path.cp";
import { ValueStack } from "./value_stack.cp";
import { GraphicsState, UnitVector, ZonePointer } from "./graphics.cp";
import { Zone } from "./zone.cp";
import { Cvt, Storage } from "./cvt.cp";
import { ClearTypeState, ProjectionState, DropoutMode, CowSlice } from "./cleartype.cp";
import { DistanceColor, distanceColorFromOpcode, EngineCompensation, execGetVariation, execGetData } from "./var_hint.cp";
import { HintEngine } from "./engine.cp";
import { mulDiv, absI32 } from "./math.cp";

// ============================================================================
// ClearType-Aware Move & Delta Helpers
// ============================================================================

/// Moves point `idx` in `zone` along `proj.freedom` by `distance`, applying
/// ClearType v40 backwards-compatibility rules (`inhibitMoveX`, post-IUP `SHPIX`).
pub fn movePointClearType(
    zone: *Zone,
    idx: usize,
    distance: i32,
    proj: ProjectionState,
    ct: ClearTypeState,
    isShpix: bool,
    isTwilight: bool,
): void! {
    if (idx >= zone.points.len) return HintError.InvalidPointIndex;
    const delta = proj.computeMove(distance, ct, isShpix, isTwilight);
    if (delta[0] != 0) {
        zone.points[idx].x +%= delta[0];
        if (idx < zone.touched.len) zone.touched[idx] |= 0x01;
    }
    if (delta[1] != 0) {
        zone.points[idx].y +%= delta[1];
        if (idx < zone.touched.len) zone.touched[idx] |= 0x02;
    }
}

/// Computes `MDRP` target distance with `DistanceColor` engine compensation,
/// single-width cut-in, rounding, and minimum distance enforcement.
pub fn computeMdrpDistance(
    opcode: u8,
    origDistRaw: i32,
    gs: GraphicsState,
    comp: EngineCompensation,
): i32 {
    let origDist = origDistRaw;
    if (absI32(origDist -% gs.singleWidthValue) < gs.singleWidthCutIn) {
        origDist = if (origDist >= 0) gs.singleWidthValue else -gs.singleWidthValue;
    }
    const color = distanceColorFromOpcode(opcode);
    let dist = if ((opcode & 0x04) != 0)
        comp.roundWithColor(gs.roundState, origDist, color)
    else
        origDist;

    if ((opcode & 0x08) != 0) {
        if (origDist >= 0) {
            if (dist < gs.minDistance) dist = gs.minDistance;
        } else {
            if (dist > -gs.minDistance) dist = -gs.minDistance;
        }
    }
    return dist;
}

/// Computes `MIRP` target distance with `autoFlip`, CVT cut-in, `DistanceColor`
/// engine compensation, rounding, and minimum distance enforcement.
pub fn computeMirpDistance(
    opcode: u8,
    origDist: i32,
    cvtDistRaw: i32,
    sameZone: bool,
    gs: GraphicsState,
    comp: EngineCompensation,
): i32 {
    let cvtDist = cvtDistRaw;
    if (absI32(cvtDist -% gs.singleWidthValue) < gs.singleWidthCutIn) {
        cvtDist = if (cvtDist >= 0) gs.singleWidthValue else -gs.singleWidthValue;
    }
    if (gs.autoFlip and ((origDist ^ cvtDist) < 0)) {
        cvtDist = -cvtDist;
    }
    const color = distanceColorFromOpcode(opcode);
    let dist = cvtDist;
    if ((opcode & 0x04) != 0) {
        if (sameZone and absI32(cvtDist -% origDist) > gs.controlValueCutIn) {
            cvtDist = origDist;
        }
        dist = comp.roundWithColor(gs.roundState, cvtDist, color);
    }
    if ((opcode & 0x08) != 0) {
        if (origDist >= 0) {
            if (dist < gs.minDistance) dist = gs.minDistance;
        } else {
            if (dist > -gs.minDistance) dist = -gs.minDistance;
        }
    }
    return dist;
}

// ============================================================================
// HintSnapshot — Copy-On-Write Snapshot of `prep` CVT & Storage
// ============================================================================

/// Holds a read-only `prep`-computed baseline of CVT and Storage entries and
/// provides fast copy-on-write per-glyph reset without re-running `prep`.
pub struct HintSnapshot {
    allocator: std.mem.Allocator,
    cvtBase: []i32,
    storageBase: []i32,
    cvtCow: CowSlice,
    storageCow: CowSlice,
    savedGs: GraphicsState,

    pub static fn capture(
        allocator: std.mem.Allocator,
        cvt: Cvt,
        storage: Storage,
        gs: GraphicsState,
    ): HintSnapshot! {
        const cvtBase = unsafe { allocator.dupe(i32, cvt.values.items) } catch return HintError.OutOfMemory;
        errdefer { unsafe { allocator.free(cvtBase); } }
        const storageBase = unsafe { allocator.dupe(i32, storage.values.items) } catch return HintError.OutOfMemory;
        errdefer { unsafe { allocator.free(storageBase); } }

        return HintSnapshot {
            .allocator = allocator,
            .cvtBase = cvtBase,
            .storageBase = storageBase,
            .cvtCow = CowSlice.fromBase(allocator, cvtBase),
            .storageCow = CowSlice.fromBase(allocator, storageBase),
            .savedGs = gs,
        };
    }

    pub fn deinit(*_) {
        _.cvtCow.deinit();
        _.storageCow.deinit();
        unsafe { _.allocator.free(_.cvtBase); }
        unsafe { _.allocator.free(_.storageBase); }
    }

    /// Resets per-glyph COW mutations back to the `prep` baseline in O(1).
    pub fn reset(*_) {
        _.cvtCow.reset();
        _.storageCow.reset();
    }

    /// Restores the baseline CVT and Storage arrays into a `HintEngine`.
    pub fn restoreIntoEngine(engine: *HintEngine) {
        const nCvt = @min(engine.cvt.values.items.len, _.cvtBase.len);
        if (nCvt > 0) {
            @memcpy(engine.cvt.values.items[0..nCvt], _.cvtBase[0..nCvt]);
        }
        const nSt = @min(engine.storage.values.items.len, _.storageBase.len);
        if (nSt > 0) {
            @memcpy(engine.storage.values.items[0..nSt], _.storageBase[0..nSt]);
        }
        engine.gs = _.savedGs;
        engine.gs.resetForGlyph();
    }
}

// ============================================================================
// HintInstanceKey & HintInstancePool
// ============================================================================

/// Cache key identifying a configured TrueType hinting instance (`ppem` + `target` + `locationHash`).
pub struct HintInstanceKey {
    ppemBits: u32,
    targetIsMono: bool,
    locationHash: u64,

    pub static fn compute(size: Size, location: LocationRef, target: Target): HintInstanceKey {
        const ppemF: f32 = size.ppem() orelse 0.0;
        let h: u64 = 0xcbf29ce484222325;
        for (c of location.effectiveCoords()) {
            const b: u16 = @bitCast(c.toBits());
            h ^= @as(u64, b);
            h *%= 0x100000001b3;
        }
        return HintInstanceKey {
            .ppemBits = @bitCast(ppemF),
            .targetIsMono = target.isMono(),
            .locationHash = h,
        };
    }

    pub fn eql(other: HintInstanceKey): bool {
        return _.ppemBits == other.ppemBits and
            _.targetIsMono == other.targetIsMono and
            _.locationHash == other.locationHash;
    }
}

/// Reusable single-slot TrueType `HintEngine` cache that avoids re-running
/// `fpgm` and `prep` when consecutive glyphs share the same `(Size, Location, Target)`.
pub struct HintEngineCache {
    engine: HintEngine,
    lastKey: HintInstanceKey?,
    hits: usize,
    misses: usize,

    pub static fn init(allocator: std.mem.Allocator): HintEngineCache! {
        return HintEngineCache {
            .engine = try HintEngine.init(allocator, false),
            .lastKey = null,
            .hits = 0,
            .misses = 0,
        };
    }

    pub fn deinit(*_) {
        _.engine.deinit();
    }

    /// Returns a pointer to a `HintEngine` configured for `(font, size, location, target)`.
    pub fn getOrConfigure(
        *_,
        font: FontRef,
        size: Size,
        location: LocationRef,
        target: Target,
    ): (*HintEngine)! {
        const key = HintInstanceKey.compute(size, location, target);
        if (prev := _.lastKey) {
            if (prev.eql(key)) {
                _.hits += 1;
                return &_.engine;
            }
        }
        _.misses += 1;
        try _.engine.configure(font, size, location, target);
        _.lastKey = key;
        return &_.engine;
    }
}
