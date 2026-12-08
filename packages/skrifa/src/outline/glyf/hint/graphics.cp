// TrueType hinting graphics state (`GraphicsState`, projection/freedom vectors,
// reference points, zone pointers, ClearType / `INSTCTRL` flags).
//
// Ported from `skrifa::outline::glyf::hint::{graphics, projection, cleartype, dropout}`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { RoundState } from "./round.cp";
import { dotProduct14, mulDiv, normalizeVector14 } from "./math.cp";

// ============================================================================
// ZonePointer & CoordAxis
// ============================================================================

/// TrueType zone selector (`0` = twilight zone, `1` = glyph zone).
pub enum ZonePointer: u8 {
    twilight = 0,
    glyph = 1,

    pub static fn fromI32(v: i32): ZonePointer? {
        if (v == 0) return .twilight;
        if (v == 1) return .glyph;
        return null;
    }
}

/// Cardinal axis used by fast-path projection/freedom vector checks.
pub enum CoordAxis: u8 {
    x,
    y,
    both,
}

// ============================================================================
// UnitVector (F2Dot14)
// ============================================================================

/// 2D unit vector with `F2Dot14` components (`0x4000` = 1.0).
pub struct UnitVector {
    x: i32,
    y: i32,

    pub const X_AXIS: UnitVector = .{ .x = 0x4000, .y = 0 };
    pub const Y_AXIS: UnitVector = .{ .x = 0, .y = 0x4000 };

    pub static fn new(x: i32, y: i32): UnitVector {
        return UnitVector { .x = x, .y = y };
    }

    pub static fn fromLine(dx: i32, dy: i32, perpendicular: bool): UnitVector {
        const n = normalizeVector14(dx, dy);
        if (perpendicular) {
            return UnitVector { .x = -n[1], .y = n[0] };
        }
        return UnitVector { .x = n[0], .y = n[1] };
    }

    /// Projects vector `(dx, dy)` onto this unit vector.
    pub fn project(dx: i32, dy: i32): i32 {
        if (_.x == 0x4000 and _.y == 0) return dx;
        if (_.x == 0 and _.y == 0x4000) return dy;
        return dotProduct14(dx, dy, _.x, _.y);
    }

    /// Returns the dot product with another `UnitVector` in `F2Dot14` units.
    pub fn dot(other: UnitVector): i32 {
        return dotProduct14(_.x, _.y, other.x, other.y);
    }

    pub fn isXAxis(): bool {
        return _.x == 0x4000 and _.y == 0;
    }

    pub fn isYAxis(): bool {
        return _.x == 0 and _.y == 0x4000;
    }
}

// ============================================================================
// GraphicsState
// ============================================================================

/// Complete TrueType Virtual Machine Graphics State (per OpenType specification
/// and FreeType v40 ClearType backwards-compatibility rules).
pub struct GraphicsState {
    /// Reference point 0, 1, 2.
    rp0: usize,
    rp1: usize,
    rp2: usize,
    /// Zone pointers 0, 1, 2 (`twilight` or `glyph`).
    zp0: ZonePointer,
    zp1: ZonePointer,
    zp2: ZonePointer,
    /// Freedom vector (direction points may move).
    freedomVector: UnitVector,
    /// Projection vector (direction distances are measured).
    projVector: UnitVector,
    /// Dual projection vector (for measuring original outline distances).
    dualProjVector: UnitVector,
    /// Dot product of `freedomVector` and `projVector` (`F2Dot14`).
    fvDotPv: i32,
    /// Loop counter for `SLOOP` (default 1).
    loop: u32,
    /// Minimum distance (`SMD`, in `F26Dot6`, default 64 = 1px).
    minDistance: i32,
    /// Control value cut-in (`SCVTCI`, in `F26Dot6`, default 68 = 17/16 px).
    controlValueCutIn: i32,
    /// Single width cut-in (`SSWCI`, in `F26Dot6`, default 0).
    singleWidthCutIn: i32,
    /// Single width value (`SSW`, in `F26Dot6`, default 0).
    singleWidthValue: i32,
    /// Delta base (`SDB`, default 9).
    deltaBase: u16,
    /// Delta shift (`SDS`, default 3).
    deltaShift: u16,
    /// Auto-flip flag (`FLIPON`/`FLIPOFF`, default true).
    autoFlip: bool,
    /// Active rounding state.
    roundState: RoundState,
    /// Scan control / dropout control flags (`SCANCTRL` / `SCANTYPE`).
    scanControl: u32,
    scanType: i32,
    /// Instruction execution control (`INSTCTRL`) bitfield:
    /// bit 0: inhibit grid-fitting; bit 1: ignore CVT changes; bit 2: native ClearType.
    instructControl: u8,
    /// True if in ClearType v40 backward-compatibility mode (X-axis moves inhibited).
    backwardCompatibility: bool,
    /// True if ClearType subpixel hinting is enabled.
    isSubpixel: bool,
    /// True if running in monochrome (aliased) target mode.
    isMono: bool,
    /// Current pixels per em (integer).
    ppem: i32,
    /// Current point size (F26Dot6).
    pointSize: i32,
    /// 16.16 fixed-point scale factor (`ppem * 64 * 65536 / upem`).
    scale: i32,
    /// True if IUP has been executed in X and/or Y in the current glyph program.
    iupX: bool,
    iupY: bool,

    /// Initializes the Graphics State to the OpenType default values.
    pub static fn defaultVal(): GraphicsState {
        return GraphicsState {
            .rp0 = 0,
            .rp1 = 0,
            .rp2 = 0,
            .zp0 = .glyph,
            .zp1 = .glyph,
            .zp2 = .glyph,
            .freedomVector = UnitVector.X_AXIS,
            .projVector = UnitVector.X_AXIS,
            .dualProjVector = UnitVector.X_AXIS,
            .fvDotPv = 0x4000,
            .loop = 1,
            .minDistance = 64,
            .controlValueCutIn = 68,
            .singleWidthCutIn = 0,
            .singleWidthValue = 0,
            .deltaBase = 9,
            .deltaShift = 3,
            .autoFlip = true,
            .roundState = RoundState.defaultVal(),
            .scanControl = 0,
            .scanType = 0,
            .instructControl = 0,
            .backwardCompatibility = true,
            .isSubpixel = true,
            .isMono = false,
            .ppem = 0,
            .pointSize = 0,
            .scale = 0,
            .iupX = false,
            .iupY = false,
        };
    }

    /// Recomputes `fvDotPv` whenever `freedomVector` or `projVector` changes.
    /// If the dot product is near zero (< 1/16), clamps to `0x4000` (per spec).
    pub fn updateProjection(*_) {
        let dot = _.freedomVector.dot(_.projVector);
        if (dot > -0x400 and dot < 0x400) {
            dot = 0x4000;
        }
        _.fvDotPv = dot;
    }

    /// Sets both `projVector` and `dualProjVector` and updates `fvDotPv`.
    pub fn setProjVector(*_, v: UnitVector) {
        _.projVector = v;
        _.dualProjVector = v;
        _.updateProjection();
    }

    /// Sets `freedomVector` and updates `fvDotPv`.
    pub fn setFreedomVector(*_, v: UnitVector) {
        _.freedomVector = v;
        _.updateProjection();
    }

    /// Resets per-glyph transient state (reference points, vectors, loop, IUP flags)
    /// while preserving `prep`-configured CVT/rounding/delta defaults.
    pub fn resetForGlyph(*_) {
        _.rp0 = 0;
        _.rp1 = 0;
        _.rp2 = 0;
        _.zp0 = .glyph;
        _.zp1 = .glyph;
        _.zp2 = .glyph;
        _.freedomVector = UnitVector.X_AXIS;
        _.projVector = UnitVector.X_AXIS;
        _.dualProjVector = UnitVector.X_AXIS;
        _.fvDotPv = 0x4000;
        _.loop = 1;
        _.iupX = false;
        _.iupY = false;
    }

    /// Computes `(dx, dy)` displacement along `freedomVector` to achieve
    /// `distance` along `projVector`.
    pub fn moveDelta(distance: i32): [2]i32 {
        if (distance == 0) return .{ 0, 0 };
        let dx: i32 = 0;
        let dy: i32 = 0;
        if (_.freedomVector.x != 0) {
            // In ClearType v40 backward-compatibility mode, X moves are inhibited
            if (!(_.backwardCompatibility and _.isSubpixel)) {
                dx = mulDiv(distance, _.freedomVector.x, _.fvDotPv);
            }
        }
        if (_.freedomVector.y != 0) {
            dy = mulDiv(distance, _.freedomVector.y, _.fvDotPv);
        }
        return .{ dx, dy };
    }

    /// Returns true if grid-fitting is inhibited by `INSTCTRL` bit 0.
    pub fn isGridFitInhibited(): bool {
        return (_.instructControl & 0x01) != 0;
    }

    /// Returns true if both `IUP[x]` and `IUP[y]` have been executed.
    pub fn isIupDone(): bool {
        return _.iupX and _.iupY;
    }
}
