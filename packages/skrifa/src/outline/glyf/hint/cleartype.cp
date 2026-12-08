// ClearType v40 subpixel hinting state, `ProjectionState`, `DropoutMode`,
// and `CowSlice` copy-on-write CVT/storage snapshots for TrueType hinting.
//
// Ported from `skrifa::outline::glyf::hint::{cleartype, projection, dropout, cow_slice}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { PointI32 } from "../../../../../font-types/src/index.cp";
import { HintError } from "../../error.cp";
import { Target, SmoothMode } from "../../path.cp";
import { UnitVector, GraphicsState } from "./graphics.cp";
import { mulDiv, dotProduct14, normalizeVector14 } from "./math.cp";

// ============================================================================
// DropoutMode (SCANCTRL / SCANTYPE)
// ============================================================================

/// Dropout control mode configured by `SCANCTRL` and `SCANTYPE`.
pub struct DropoutMode {
    /// Raw `SCANCTRL` bitmask (low 8 bits = ppem threshold, bits 8..13 = flags).
    scanControl: u32,
    /// Raw `SCANTYPE` rule selector (0..7).
    scanType: i32,

    pub static fn defaultVal(): DropoutMode {
        return DropoutMode {
            .scanControl = 0,
            .scanType = 0,
        };
    }

    /// Returns true if dropout control is active at `ppem` (with optional rotation/stretch).
    pub fn isEnabled(ppem: i32, isRotated: bool, isStretched: bool): bool {
        const threshold: i32 = @intCast(_.scanControl & 0xFF);
        // Disable flags (bits 11..13) take precedence over enable flags (bits 8..10)
        if ((_.scanControl & 0x0800) != 0 and ppem <= threshold) return false;
        if ((_.scanControl & 0x1000) != 0 and isRotated) return false;
        if ((_.scanControl & 0x2000) != 0 and isStretched) return false;

        if ((_.scanControl & 0x0100) != 0 and (threshold == 0xFF or ppem <= threshold)) return true;
        if ((_.scanControl & 0x0200) != 0 and isRotated) return true;
        if ((_.scanControl & 0x0400) != 0 and isStretched) return true;
        return false;
    }

    /// Returns true if stubs are excluded by `SCANTYPE` (rules 1, 5, 7).
    pub fn excludesStubs(): bool {
        return _.scanType == 1 or _.scanType == 5 or _.scanType == 7;
    }

    /// Returns true if smart dropout control is requested (`SCANTYPE` 4, 5, 6, 7).
    pub fn isSmart(): bool {
        return _.scanType >= 4 and _.scanType <= 7;
    }
}

// ============================================================================
// ClearTypeState (FreeType v40 Subpixel Hinting Compatibility)
// ============================================================================

/// Tracks FreeType v40 ClearType backwards-compatibility state during TrueType
/// glyph program execution.
///
/// In v40 ClearType mode, legacy TrueType instructions that move points along
/// the X axis or after both `IUP[x]` and `IUP[y]` have executed are selectively
/// inhibited to prevent horizontal distortion on anti-aliased / LCD displays.
pub struct ClearTypeState {
    /// True if ClearType subpixel hinting is enabled (smooth target).
    enabled: bool,
    /// True if symmetrical smoothing is enabled (grayscale / LCD).
    symmetricalSmoothing: bool,
    /// True if backwards-compatibility mode is active (default true in v40).
    backwardCompatibility: bool,
    /// True if the font's `prep` program enabled native ClearType via `INSTCTRL[3]`.
    nativeClearType: bool,
    /// True if the currently hinted glyph is a composite glyph.
    isComposite: bool,
    /// True once `IUP[x]` has executed in the current glyph.
    iupX: bool,
    /// True once `IUP[y]` has executed in the current glyph.
    iupY: bool,
    /// True if `SHPIX` is inhibited after IUP in backwards-compatibility mode.
    inhibitPostIupShpix: bool,
    /// True if `DELTAP` moves are inhibited along X in backwards-compatibility mode.
    inhibitXDelta: bool,

    pub static fn fromTarget(target: Target): ClearTypeState {
        const isSmooth = !target.isMono();
        return ClearTypeState {
            .enabled = isSmooth,
            .symmetricalSmoothing = isSmooth,
            .backwardCompatibility = isSmooth,
            .nativeClearType = false,
            .isComposite = false,
            .iupX = false,
            .iupY = false,
            .inhibitPostIupShpix = isSmooth,
            .inhibitXDelta = isSmooth,
        };
    }

    /// Resets per-glyph flags before executing a glyph's hinting program.
    pub fn resetForGlyph(*_, isComposite: bool) {
        _.isComposite = isComposite;
        _.iupX = false;
        _.iupY = false;
    }

    /// Updates ClearType mode when `INSTCTRL` selector 3 is executed in `prep`.
    pub fn setNativeClearType(*_, active: bool) {
        _.nativeClearType = active;
        if (active) {
            _.backwardCompatibility = false;
        }
    }

    /// Returns true if backwards-compatibility restrictions currently apply.
    pub fn inBackwardCompatibility(): bool {
        return _.enabled and _.backwardCompatibility and !_.nativeClearType;
    }

    /// Returns true if both `IUP[x]` and `IUP[y]` have already executed.
    pub fn isPostIup(): bool {
        return _.iupX and _.iupY;
    }

    /// Returns true if a point move along X should be inhibited.
    pub fn inhibitMoveX(): bool {
        return _.inBackwardCompatibility();
    }

    /// Returns true if a point move along Y should be inhibited.
    pub fn inhibitMoveY(isShpix: bool, isTwilight: bool): bool {
        if (!_.inBackwardCompatibility()) return false;
        if (isTwilight) return false;
        if (isShpix and _.inhibitPostIupShpix and _.isPostIup()) {
            return true;
        }
        return false;
    }

    /// Computes the `GETINFO` (0x88) bitmask response for `selector`.
    pub fn getInfoResponse(selector: i32, isRotated: bool, isStretched: bool): i32 {
        let res: i32 = 0;
        // Bit 0: interpreter version (40 = ClearType v40)
        if ((selector & (1 << 0)) != 0) {
            res |= 40;
        }
        // Bit 1: glyph rotated
        if ((selector & (1 << 1)) != 0 and isRotated) {
            res |= (1 << 8);
        }
        // Bit 2: glyph stretched
        if ((selector & (1 << 2)) != 0 and isStretched) {
            res |= (1 << 9);
        }
        // Bit 3: variation font (handled by caller if variable)
        // Bit 5: grayscale
        if ((selector & (1 << 5)) != 0 and _.enabled) {
            res |= (1 << 12);
        }
        // Bit 6: ClearType enabled
        if ((selector & (1 << 6)) != 0 and _.enabled) {
            res |= (1 << 13);
        }
        // Bit 10: symmetrical smoothing
        if ((selector & (1 << 10)) != 0 and _.symmetricalSmoothing) {
            res |= (1 << 17);
        }
        // Bit 11: ClearType subpixel positioning
        if ((selector & (1 << 11)) != 0 and _.enabled) {
            res |= (1 << 18);
        }
        return res;
    }
}

// ============================================================================
// ProjectionState — Optimized Projection / Freedom Vector Geometry
// ============================================================================

/// Fast-path axis tag for projection & freedom vectors.
pub enum VectorAxis: u8 {
    x,
    y,
    arbitrary,
}

/// Encapsulates TrueType projection, dual projection, and freedom vectors with
/// fast-path dispatch for cardinal X/Y axes and ClearType move filtering.
pub struct ProjectionState {
    proj: UnitVector,
    dualProj: UnitVector,
    freedom: UnitVector,
    fvDotPv: i32,
    projAxis: VectorAxis,
    dualAxis: VectorAxis,
    freedomAxis: VectorAxis,

    pub static fn defaultVal(): ProjectionState {
        return ProjectionState {
            .proj = UnitVector.X_AXIS,
            .dualProj = UnitVector.X_AXIS,
            .freedom = UnitVector.X_AXIS,
            .fvDotPv = 0x4000,
            .projAxis = .x,
            .dualAxis = .x,
            .freedomAxis = .x,
        };
    }

    fn classifyAxis(v: UnitVector): VectorAxis {
        if (v.x == 0x4000 and v.y == 0) return .x;
        if (v.x == 0 and v.y == 0x4000) return .y;
        return .arbitrary;
    }

    pub fn setProj(*_, v: UnitVector) {
        _.proj = v;
        _.dualProj = v;
        _.projAxis = classifyAxis(v);
        _.dualAxis = _.projAxis;
        _.recomputeDot();
    }

    pub fn setFreedom(*_, v: UnitVector) {
        _.freedom = v;
        _.freedomAxis = classifyAxis(v);
        _.recomputeDot();
    }

    pub fn setDualProj(*_, v: UnitVector) {
        _.dualProj = v;
        _.dualAxis = classifyAxis(v);
    }

    fn recomputeDot(*_) {
        let dot = dotProduct14(_.freedom.x, _.freedom.y, _.proj.x, _.proj.y);
        if (dot > -0x400 and dot < 0x400) {
            dot = 0x4000;
        }
        _.fvDotPv = dot;
    }

    /// Fast-path projection of `(dx, dy)` onto `proj`.
    pub fn project(dx: i32, dy: i32): i32 {
        return switch (_.projAxis) {
            .x => dx,
            .y => dy,
            .arbitrary => dotProduct14(dx, dy, _.proj.x, _.proj.y),
        };
    }

    /// Fast-path projection of `(dx, dy)` onto `dualProj`.
    pub fn dualProject(dx: i32, dy: i32): i32 {
        return switch (_.dualAxis) {
            .x => dx,
            .y => dy,
            .arbitrary => dotProduct14(dx, dy, _.dualProj.x, _.dualProj.y),
        };
    }

    /// Computes `(dx, dy)` displacement along `freedom` for projected `distance`,
    /// respecting ClearType backwards-compatibility axis inhibition.
    pub fn computeMove(distance: i32, ct: ClearTypeState, isShpix: bool, isTwilight: bool): [2]i32 {
        if (distance == 0) return .{ 0, 0 };
        let dx: i32 = 0;
        let dy: i32 = 0;
        if (_.freedom.x != 0 and !ct.inhibitMoveX()) {
            dx = if (_.freedomAxis == .x and _.projAxis == .x)
                distance
            else
                mulDiv(distance, _.freedom.x, _.fvDotPv);
        }
        if (_.freedom.y != 0 and !ct.inhibitMoveY(isShpix, isTwilight)) {
            dy = if (_.freedomAxis == .y and _.projAxis == .y)
                distance
            else
                mulDiv(distance, _.freedom.y, _.fvDotPv);
        }
        return .{ dx, dy };
    }
}

// ============================================================================
// CowSlice — Copy-On-Write Snapshot Buffer for CVT & Storage Area
// ============================================================================

/// Copy-on-write slice over a read-only `prep`-computed baseline (`base`),
/// lazily cloning into `owned` only when a glyph program mutates an entry
/// (`WCVTP`, `WCVTF`, `DELTAC`, `WS`).
///
/// Mirrors `skrifa::outline::glyf::hint::cow_slice::CowSlice`.
pub struct CowSlice {
    base: []const i32,
    owned: std.ArrayListUnmanaged(i32),
    allocator: std.mem.Allocator,
    isMutated: bool,

    pub static fn fromBase(allocator: std.mem.Allocator, base: []const i32): CowSlice {
        return CowSlice {
            .base = base,
            .owned = std.ArrayListUnmanaged(i32).empty,
            .allocator = allocator,
            .isMutated = false,
        };
    }

    pub fn deinit(*_) {
        _.owned.deinit(_.allocator);
    }

    pub fn len(): usize {
        return if (_.isMutated) _.owned.items.len else _.base.len;
    }

    /// Reads entry at `index`, returning `null` if out of bounds.
    pub fn get(index: usize): i32? {
        const s = if (_.isMutated) _.owned.items else _.base;
        if (index >= s.len) return null;
        return s[index];
    }

    /// Writes `value` at `index`, lazily cloning `base` into `owned` on first write.
    pub fn set(*_, index: usize, value: i32): void! {
        if (!_.isMutated) {
            if (index >= _.base.len) return HintError.InvalidCvtIndex;
            if (_.base[index] == value) return;
            _.owned.clearRetainingCapacity();
            _.owned.appendSlice(_.allocator, _.base) catch return HintError.OutOfMemory;
            _.isMutated = true;
        }
        if (index >= _.owned.items.len) return HintError.InvalidCvtIndex;
        _.owned.items[index] = value;
    }

    /// Resets back to the read-only `base` snapshot without freeing `owned` capacity.
    pub fn reset(*_) {
        _.isMutated = false;
    }
}
