// packages/deltae/src/color.cp — CIE Lab, Lch, and XYZ color types, validation, rounding, and formatting

const std = @import("std");
import { toRadians, roundF32, DEMethod, computeDeltaEValue } from "./delta.cp";
import { labToLch, lchToLab, labToXyz, xyzToLab, lchToXyz, xyzToLch, parseThreeFloats } from "./convert.cp";

/// Error set returned when constructing or parsing invalid color values.
pub err ValueError {
    /// One or more color components are outside their valid CIE range.
    OutOfBounds,
    /// Input string is malformed or does not contain 3 valid floats.
    BadFormat,
}

/// Human-readable description of a `ValueError`.
pub fn valueErrorDescription(e: ValueError): []const u8 {
    return switch (e) {
        error.OutOfBounds => "Value is out of range!",
        error.BadFormat => "Value is malformed!",
    };
}

// Validation bounds matching upstream deltae/src/validate.rs
pub const LAB_L_MIN: f32 = 0.0;
pub const LAB_L_MAX: f32 = 100.0;
pub const LAB_AB_MIN: f32 = -128.0;
pub const LAB_AB_MAX: f32 = 128.0;
pub const LCH_C_MIN: f32 = 0.0;
pub const LCH_C_MAX: f32 = 181.01933;
pub const LCH_H_MIN: f32 = 0.0;
pub const LCH_H_MAX: f32 = 360.0;
pub const XYZ_MIN: f32 = 0.0;
pub const XYZ_MAX: f32 = 1.0;

fn inRange(v: f32, lo: f32, hi: f32): bool {
    return v >= lo && v <= hi;
}

/// CIE L*a*b* color value (`L*` in `[0, 100]`, `a*` and `b*` in `[-128, 128]`).
pub struct LabValue {
    /// Lightness (`0.0 ..= 100.0`).
    pub l: f32,
    /// Green - Magenta (`-128.0 ..= 128.0`).
    pub a: f32,
    /// Blue - Yellow (`-128.0 ..= 128.0`).
    pub b: f32,

    /// Construct and validate a `LabValue` from 3 `f32` components.
    pub static fn new(l: f32, a: f32, b: f32): ValueError!LabValue {
        let v = LabValue { l: l, a: a, b: b };
        return v.validate();
    }

    /// Construct an unvalidated `LabValue` directly.
    pub static fn unchecked(l: f32, a: f32, b: f32): LabValue {
        return LabValue { l: l, a: a, b: b };
    }

    /// Default black `LabValue { 0, 0, 0 }`.
    pub static fn defaultValue(): LabValue {
        return LabValue { l: 0.0, a: 0.0, b: 0.0 };
    }

    /// Construct a validated `LabValue` from a 3-element array.
    pub static fn fromArray(arr: [3]f32): ValueError!LabValue {
        return LabValue.new(arr[0], arr[1], arr[2]);
    }

    /// Parse a comma-separated string such as `"89.73, 1.88, -6.96"` into a validated `LabValue`.
    pub static fn fromStr(s: []const u8): ValueError!LabValue {
        let vals = try parseThreeFloats(s);
        return LabValue.new(vals[0], vals[1], vals[2]);
    }

    /// Convert an `LchValue` into a `LabValue`.
    pub static fn fromLch(lch: LchValue): LabValue {
        return lchToLab(lch);
    }

    /// Convert an `XyzValue` (D50) into a `LabValue`.
    pub static fn fromXyz(xyz: XyzValue): LabValue {
        return xyzToLab(xyz);
    }

    /// Validate that `l`, `a`, and `b` are within CIE Lab bounds.
    pub fn validate(): ValueError!LabValue {
        if (inRange(_.l, LAB_L_MIN, LAB_L_MAX)
            && inRange(_.a, LAB_AB_MIN, LAB_AB_MAX)
            && inRange(_.b, LAB_AB_MIN, LAB_AB_MAX))
        {
            return _;
        }
        return error.OutOfBounds;
    }

    /// Round each component to `places` decimal places.
    pub fn roundTo(places: i32): LabValue {
        return LabValue {
            l: roundF32(_.l, places),
            a: roundF32(_.a, places),
            b: roundF32(_.b, places),
        };
    }

    /// Convert to `LchValue`.
    pub fn toLch(): LchValue {
        return labToLch(_);
    }

    /// Convert to `XyzValue`.
    pub fn toXyz(): XyzValue {
        return labToXyz(_);
    }

    /// Return `LabValue` identity (for uniform conversion ergonomics).
    pub fn toLab(): LabValue {
        return _;
    }

    /// Compute the scalar Delta E value between this color and another `LabValue`.
    pub fn deltaValue(other: LabValue, method: DEMethod): f32 {
        return computeDeltaEValue(_, other, method);
    }

    /// Check whether this color is within `tolerance` Delta E of `other`.
    pub fn deltaEq(other: LabValue, method: DEMethod, tolerance: f32): bool {
        return computeDeltaEValue(_, other, method) <= tolerance;
    }

    /// Exact component-wise equality.
    pub fn eql(other: LabValue): bool {
        return _.l == other.l && _.a == other.a && _.b == other.b;
    }

    /// Format as `[L:{l}, a:{a}, b:{b}]`.
    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        return std.fmt.allocPrint(alloc, "[L:{d}, a:{d}, b:{d}]", .{ _.l, _.a, _.b });
    }
}

/// CIE Lch (Lightness, Chroma, Hue) color value.
pub struct LchValue {
    /// Lightness (`0.0 ..= 100.0`).
    pub l: f32,
    /// Chroma (`0.0 ..= 181.01933`).
    pub c: f32,
    /// Hue in degrees (`0.0 ..= 360.0`).
    pub h: f32,

    /// Construct and validate an `LchValue` from 3 `f32` components.
    pub static fn new(l: f32, c: f32, h: f32): ValueError!LchValue {
        let v = LchValue { l: l, c: c, h: h };
        return v.validate();
    }

    /// Construct an unvalidated `LchValue` directly.
    pub static fn unchecked(l: f32, c: f32, h: f32): LchValue {
        return LchValue { l: l, c: c, h: h };
    }

    /// Default black `LchValue { 0, 0, 0 }`.
    pub static fn defaultValue(): LchValue {
        return LchValue { l: 0.0, c: 0.0, h: 0.0 };
    }

    /// Construct a validated `LchValue` from a 3-element array.
    pub static fn fromArray(arr: [3]f32): ValueError!LchValue {
        return LchValue.new(arr[0], arr[1], arr[2]);
    }

    /// Parse a comma-separated string into a validated `LchValue`.
    pub static fn fromStr(s: []const u8): ValueError!LchValue {
        let vals = try parseThreeFloats(s);
        return LchValue.new(vals[0], vals[1], vals[2]);
    }

    /// Convert a `LabValue` into an `LchValue`.
    pub static fn fromLab(lab: LabValue): LchValue {
        return labToLch(lab);
    }

    /// Convert an `XyzValue` into an `LchValue`.
    pub static fn fromXyz(xyz: XyzValue): LchValue {
        return xyzToLch(xyz);
    }

    /// Return hue angle in radians rather than degrees.
    pub fn hueRadians(): f32 {
        return toRadians(_.h);
    }

    /// Validate that `l`, `c`, and `h` are within CIE Lch bounds.
    pub fn validate(): ValueError!LchValue {
        if (inRange(_.l, LAB_L_MIN, LAB_L_MAX)
            && inRange(_.c, LCH_C_MIN, LCH_C_MAX)
            && inRange(_.h, LCH_H_MIN, LCH_H_MAX))
        {
            return _;
        }
        return error.OutOfBounds;
    }

    /// Round each component to `places` decimal places.
    pub fn roundTo(places: i32): LchValue {
        return LchValue {
            l: roundF32(_.l, places),
            c: roundF32(_.c, places),
            h: roundF32(_.h, places),
        };
    }

    /// Convert to `LabValue`.
    pub fn toLab(): LabValue {
        return lchToLab(_);
    }

    /// Convert to `XyzValue`.
    pub fn toXyz(): XyzValue {
        return lchToXyz(_);
    }

    /// Compute the scalar Delta E value between this color and another `LabValue`.
    pub fn deltaValue(other: LabValue, method: DEMethod): f32 {
        return computeDeltaEValue(_.toLab(), other, method);
    }

    /// Check whether this color is within `tolerance` Delta E of `other`.
    pub fn deltaEq(other: LabValue, method: DEMethod, tolerance: f32): bool {
        return computeDeltaEValue(_.toLab(), other, method) <= tolerance;
    }

    /// Exact component-wise equality.
    pub fn eql(other: LchValue): bool {
        return _.l == other.l && _.c == other.c && _.h == other.h;
    }

    /// Format as `[L:{l}, c:{c}, h:{h}]`.
    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        return std.fmt.allocPrint(alloc, "[L:{d}, c:{d}, h:{d}]", .{ _.l, _.c, _.h });
    }
}

/// CIE 1931 XYZ color value (D50 white point, each channel in `[0.0, 1.0]`).
pub struct XyzValue {
    /// X channel (`0.0 ..= 1.0`).
    pub x: f32,
    /// Y luminance channel (`0.0 ..= 1.0`).
    pub y: f32,
    /// Z channel (`0.0 ..= 1.0`).
    pub z: f32,

    /// Construct and validate an `XyzValue` from 3 `f32` components.
    pub static fn new(x: f32, y: f32, z: f32): ValueError!XyzValue {
        let v = XyzValue { x: x, y: y, z: z };
        return v.validate();
    }

    /// Construct an unvalidated `XyzValue` directly.
    pub static fn unchecked(x: f32, y: f32, z: f32): XyzValue {
        return XyzValue { x: x, y: y, z: z };
    }

    /// Default black `XyzValue { 0, 0, 0 }`.
    pub static fn defaultValue(): XyzValue {
        return XyzValue { x: 0.0, y: 0.0, z: 0.0 };
    }

    /// Construct a validated `XyzValue` from a 3-element array.
    pub static fn fromArray(arr: [3]f32): ValueError!XyzValue {
        return XyzValue.new(arr[0], arr[1], arr[2]);
    }

    /// Parse a comma-separated string into a validated `XyzValue`.
    pub static fn fromStr(s: []const u8): ValueError!XyzValue {
        let vals = try parseThreeFloats(s);
        return XyzValue.new(vals[0], vals[1], vals[2]);
    }

    /// Convert a `LabValue` into an `XyzValue`.
    pub static fn fromLab(lab: LabValue): XyzValue {
        return labToXyz(lab);
    }

    /// Convert an `LchValue` into an `XyzValue`.
    pub static fn fromLch(lch: LchValue): XyzValue {
        return lchToXyz(lch);
    }

    /// Validate that `x`, `y`, and `z` are within `[0.0, 1.0]`.
    pub fn validate(): ValueError!XyzValue {
        if (inRange(_.x, XYZ_MIN, XYZ_MAX)
            && inRange(_.y, XYZ_MIN, XYZ_MAX)
            && inRange(_.z, XYZ_MIN, XYZ_MAX))
        {
            return _;
        }
        return error.OutOfBounds;
    }

    /// Round each component to `places` decimal places.
    pub fn roundTo(places: i32): XyzValue {
        return XyzValue {
            x: roundF32(_.x, places),
            y: roundF32(_.y, places),
            z: roundF32(_.z, places),
        };
    }

    /// Convert to `LabValue`.
    pub fn toLab(): LabValue {
        return xyzToLab(_);
    }

    /// Convert to `LchValue`.
    pub fn toLch(): LchValue {
        return xyzToLch(_);
    }

    /// Compute the scalar Delta E value between this color and another `LabValue`.
    pub fn deltaValue(other: LabValue, method: DEMethod): f32 {
        return computeDeltaEValue(_.toLab(), other, method);
    }

    /// Check whether this color is within `tolerance` Delta E of `other`.
    pub fn deltaEq(other: LabValue, method: DEMethod, tolerance: f32): bool {
        return computeDeltaEValue(_.toLab(), other, method) <= tolerance;
    }

    /// Exact component-wise equality.
    pub fn eql(other: XyzValue): bool {
        return _.x == other.x && _.y == other.y && _.z == other.z;
    }

    /// Format as `[X:{x}, Y:{y}, Z:{z}]`.
    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        return std.fmt.allocPrint(alloc, "[X:{d}, Y:{d}, Z:{d}]", .{ _.x, _.y, _.z });
    }
}
