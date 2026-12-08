// KaTeX Inter-Atom Math Spacing Table (TeXbook p. 170)
// Ported from src/spacingData.ts
const std = @import("std");
import { DomType, Measurement } from "./types.cp";

pub const THIN_SPACE = Measurement{ number: 3.0, unit: "mu" };
pub const MEDIUM_SPACE = Measurement{ number: 4.0, unit: "mu" };
pub const THICK_SPACE = Measurement{ number: 5.0, unit: "mu" };

pub enum SpaceKind {
    none,
    thin,
    medium,
    thick,

    pub fn toMeasurement(): Measurement? {
        return switch (_) {
            .none => null,
            .thin => THIN_SPACE,
            .medium => MEDIUM_SPACE,
            .thick => THICK_SPACE,
        };
    }

    pub fn toMu(): f64 {
        return switch (_) {
            .none => 0.0,
            .thin => 3.0,
            .medium => 4.0,
            .thick => 5.0,
        };
    }
}

/// Returns the TeX inter-atom spacing between `left` and `right` in normal (display/text) style.
pub fn getNormalSpacing(left: DomType, right: DomType): SpaceKind {
    return switch (left) {
        .mord => switch (right) {
            .mop => .thin,
            .mbin => .medium,
            .mrel => .thick,
            .minner => .thin,
            else => .none,
        },
        .mop => switch (right) {
            .mord => .thin,
            .mop => .thin,
            .mrel => .thick,
            .minner => .thin,
            else => .none,
        },
        .mbin => switch (right) {
            .mord => .medium,
            .mop => .medium,
            .mopen => .medium,
            .minner => .medium,
            else => .none,
        },
        .mrel => switch (right) {
            .mord => .thick,
            .mop => .thick,
            .mopen => .thick,
            .minner => .thick,
            else => .none,
        },
        .mopen => .none,
        .mclose => switch (right) {
            .mop => .thin,
            .mbin => .medium,
            .mrel => .thick,
            .minner => .thin,
            else => .none,
        },
        .mpunct => switch (right) {
            .mord => .thin,
            .mop => .thin,
            .mrel => .thin,
            .mopen => .thin,
            .mclose => .thin,
            .mpunct => .thin,
            .minner => .thin,
            else => .none,
        },
        .minner => switch (right) {
            .mord => .thin,
            .mop => .thin,
            .mbin => .medium,
            .mrel => .thick,
            .mopen => .thin,
            .mpunct => .thin,
            .minner => .thin,
            else => .none,
        },
    };
}

/// Returns the TeX inter-atom spacing in tight (script/scriptscript) style.
pub fn getTightSpacing(left: DomType, right: DomType): SpaceKind {
    return switch (left) {
        .mord => switch (right) {
            .mop => .thin,
            else => .none,
        },
        .mop => switch (right) {
            .mord => .thin,
            .mop => .thin,
            else => .none,
        },
        .mclose => switch (right) {
            .mop => .thin,
            else => .none,
        },
        .minner => switch (right) {
            .mop => .thin,
            else => .none,
        },
        else => .none,
    };
}

/// Unified spacing lookup for tight vs normal styles.
pub fn getInterAtomSpacing(left: DomType, right: DomType, isTight: bool): Measurement? {
    const kind = if (isTight) getTightSpacing(left, right) else getNormalSpacing(left, right);
    return kind.toMeasurement();
}
