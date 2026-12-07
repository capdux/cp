// packages/deltae/src/eq.cp — Color equivalence and tolerance comparison helpers

import { LabValue, LchValue, XyzValue } from "./color.cp";
import { DEMethod, computeDeltaEValue } from "./delta.cp";

/// Unified tagged color value supporting Lab, Lch, and XYZ interchangeably.
pub enum Color {
    Lab: LabValue,
    Lch: LchValue,
    Xyz: XyzValue,

    /// Convert any `Color` variant to `LabValue`.
    pub fn toLab(): LabValue {
        return switch (_) {
            .Lab => |v| v,
            .Lch => |v| v.toLab(),
            .Xyz => |v| v.toLab(),
        };
    }

    /// Convert any `Color` variant to `LchValue`.
    pub fn toLch(): LchValue {
        return switch (_) {
            .Lab => |v| v.toLch(),
            .Lch => |v| v,
            .Xyz => |v| v.toLch(),
        };
    }

    /// Convert any `Color` variant to `XyzValue`.
    pub fn toXyz(): XyzValue {
        return switch (_) {
            .Lab => |v| v.toXyz(),
            .Lch => |v| v.toXyz(),
            .Xyz => |v| v,
        };
    }

    /// Check whether this color is within `tolerance` Delta E of `other`.
    pub fn deltaEq(other: Color, method: DEMethod, tolerance: f32): bool {
        return computeDeltaEValue(_.toLab(), other.toLab(), method) <= tolerance;
    }
}

/// Return true if two `LabValue` colors are within `tolerance` Delta E.
pub fn deltaEqLab(a: LabValue, b: LabValue, method: DEMethod, tolerance: f32): bool {
    return computeDeltaEValue(a, b, method) <= tolerance;
}

/// Return true if two `LchValue` colors are within `tolerance` Delta E.
pub fn deltaEqLch(a: LchValue, b: LchValue, method: DEMethod, tolerance: f32): bool {
    return computeDeltaEValue(a.toLab(), b.toLab(), method) <= tolerance;
}

/// Return true if two `XyzValue` colors are within `tolerance` Delta E.
pub fn deltaEqXyz(a: XyzValue, b: XyzValue, method: DEMethod, tolerance: f32): bool {
    return computeDeltaEValue(a.toLab(), b.toLab(), method) <= tolerance;
}

/// Return true if two tagged `Color` values are within `tolerance` Delta E.
pub fn deltaEq(a: Color, b: Color, method: DEMethod, tolerance: f32): bool {
    return a.deltaEq(b, method, tolerance);
}

/// Return true if two tagged `Color` values differ by more than `tolerance` Delta E.
pub fn deltaNe(a: Color, b: Color, method: DEMethod, tolerance: f32): bool {
    return !a.deltaEq(b, method, tolerance);
}
