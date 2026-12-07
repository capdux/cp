// Source: crates.io/deltae@0.3.2 (https://gitlab.com/ryanobeirne/deltae.git, MIT) | Upstream LOC: 1213 -> CP LOC: 1090 (89.9%)
//
// Perceptual color difference (Delta E) calculator supporting CIE76, CIE94 (Graphics & Textiles),
// CIEDE2000, and CMC(l:c) with CIE Lab, Lch, and XYZ (D50) conversions.

const std = @import("std");

export {
    ValueError,
    valueErrorDescription,
    LAB_L_MIN,
    LAB_L_MAX,
    LAB_AB_MIN,
    LAB_AB_MAX,
    LCH_C_MIN,
    LCH_C_MAX,
    LCH_H_MIN,
    LCH_H_MAX,
    XYZ_MIN,
    XYZ_MAX,
    LabValue,
    LchValue,
    XyzValue,
} from "./color.cp";

export {
    PI_F32,
    toRadians,
    toDegrees,
    powiF32,
    roundF32,
    getHPrime,
    DEMethodKind,
    DEMethod,
    DE2000,
    DE1976,
    DE1994G,
    DE1994T,
    DECMC1,
    DECMC2,
    deltaE1976,
    deltaE1994,
    deltaE1994G,
    deltaE1994T,
    deltaE2000,
    deltaECmc,
    computeDeltaEValue,
} from "./delta.cp";

export {
    ParseDEMethodError,
    parseDEMethodErrorDescription,
    lchToLab,
    xyzToLab,
    labToLch,
    xyzToLch,
    labToXyz,
    lchToXyz,
    parseThreeFloats,
    parseDEMethod,
} from "./convert.cp";

export {
    Color,
    deltaEqLab,
    deltaEqLch,
    deltaEqXyz,
    deltaEq,
    deltaNe,
} from "./eq.cp";

import { LabValue, LchValue, XyzValue } from "./color.cp";
import { DEMethod, computeDeltaEValue, roundF32 } from "./delta.cp";
import { Color } from "./eq.cp";

/// Ordering result for comparing two `DeltaE` values.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// The measured perceptual color difference between two colors in CIE Lab space.
pub struct DeltaE {
    /// The mathematical method used for calculating color difference.
    pub method: DEMethod,
    /// The calculated Delta E value.
    pub value: f32,
    /// The reference color in CIE Lab space.
    pub reference: LabValue,
    /// The sample color in CIE Lab space.
    pub sample: LabValue,

    /// Compute a new `DeltaE` between two `LabValue` colors with the specified `DEMethod`.
    pub static fn new(reference: LabValue, sample: LabValue, method: DEMethod): DeltaE {
        let value = computeDeltaEValue(reference, sample, method);
        return DeltaE {
            method: method,
            value: value,
            reference: reference,
            sample: sample,
        };
    }

    /// Compute a new `DeltaE` between two tagged `Color` values (Lab, Lch, or XYZ).
    pub static fn fromColors(reference: Color, sample: Color, method: DEMethod): DeltaE {
        return DeltaE.new(reference.toLab(), sample.toLab(), method);
    }

    /// Compute a new `DeltaE` between two `LchValue` colors.
    pub static fn fromLch(reference: LchValue, sample: LchValue, method: DEMethod): DeltaE {
        return DeltaE.new(reference.toLab(), sample.toLab(), method);
    }

    /// Compute a new `DeltaE` between two `XyzValue` colors.
    pub static fn fromXyz(reference: XyzValue, sample: XyzValue, method: DEMethod): DeltaE {
        return DeltaE.new(reference.toLab(), sample.toLab(), method);
    }

    /// Recalculate this `DeltaE` using a different `DEMethod`.
    pub fn withMethod(new_method: DEMethod): DeltaE {
        return DeltaE.new(_.reference, _.sample, new_method);
    }

    /// Round the calculated `value` to `places` decimal places.
    pub fn roundTo(places: i32): DeltaE {
        return DeltaE {
            method: _.method,
            value: roundF32(_.value, places),
            reference: _.reference,
            sample: _.sample,
        };
    }

    /// Compare equality by `value`.
    pub fn eql(other: DeltaE): bool {
        return _.value == other.value;
    }

    /// Compare equality against a raw `f32` value.
    pub fn eqlF32(other: f32): bool {
        return _.value == other;
    }

    /// Compare ordering against another `DeltaE` by `value` (returns `null` if NaN).
    pub fn partialCmp(other: DeltaE): Ordering? {
        if (std.math.isNan(_.value) || std.math.isNan(other.value)) {
            return null;
        }
        if (_.value < other.value) return .Less;
        if (_.value > other.value) return .Greater;
        return .Equal;
    }

    /// Return `true` if `_.value <= tolerance`.
    pub fn withinTolerance(tolerance: f32): bool {
        return _.value <= tolerance;
    }

    /// Format the Delta E value as a decimal string.
    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        return std.fmt.allocPrint(alloc, "{d}", .{ _.value });
    }
}

/// Compute `DeltaE` for two `LabValue` colors (convenience wrapper).
pub fn delta(reference: LabValue, sample: LabValue, method: DEMethod): DeltaE {
    return DeltaE.new(reference, sample, method);
}
