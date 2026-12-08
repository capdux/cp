// Recursive pixel tuple representations and color conversion utilities for OpenEXR images.
// Ported from crates.io/exr@1.74.3 `src/image/recursive.rs`.

const std = @import("std");
import { F16 } from "../math.cp";
import { Sample } from "../block/samples.cp";

/// Sentinel type marking the base of a recursive channel/pixel tuple chain.
pub struct NoneMore {
    pub static fn init(): NoneMore {
        return NoneMore {};
    }
}

/// 3-channel RGB pixel in 32-bit floating-point (`f32`).
pub struct RgbF32 {
    pub r: f32,
    pub g: f32,
    pub b: f32,

    pub static fn new(r: f32, g: f32, b: f32): RgbF32 {
        return RgbF32 { r: r, g: g, b: b };
    }

    pub static fn zero(): RgbF32 {
        return RgbF32 { r: 0.0, g: 0.0, b: 0.0 };
    }

    pub fn withAlpha(a: f32): RgbaF32 {
        return RgbaF32 { r: _.r, g: _.g, b: _.b, a: a };
    }

    pub fn toF16(): RgbF16 {
        return RgbF16 {
            r: F16.fromF32(_.r),
            g: F16.fromF32(_.g),
            b: F16.fromF32(_.b),
        };
    }

    /// ITU-R BT.709 relative luminance (`Y = 0.2126 R + 0.7152 G + 0.0722 B`).
    pub fn luminance(): f32 {
        return 0.2126 * _.r + 0.7152 * _.g + 0.0722 * _.b;
    }

    pub fn isZero(): bool {
        return _.r == 0.0 && _.g == 0.0 && _.b == 0.0;
    }

    pub fn approxEql(other: RgbF32, eps: f32): bool {
        return @abs(_.r - other.r) <= eps &&
            @abs(_.g - other.g) <= eps &&
            @abs(_.b - other.b) <= eps;
    }
}

/// 4-channel RGBA pixel in 32-bit floating-point (`f32`).
pub struct RgbaF32 {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,

    pub static fn new(r: f32, g: f32, b: f32, a: f32): RgbaF32 {
        return RgbaF32 { r: r, g: g, b: b, a: a };
    }

    pub static fn zero(): RgbaF32 {
        return RgbaF32 { r: 0.0, g: 0.0, b: 0.0, a: 0.0 };
    }

    pub static fn opaqueBlack(): RgbaF32 {
        return RgbaF32 { r: 0.0, g: 0.0, b: 0.0, a: 1.0 };
    }

    pub static fn opaqueWhite(): RgbaF32 {
        return RgbaF32 { r: 1.0, g: 1.0, b: 1.0, a: 1.0 };
    }

    pub fn rgb(): RgbF32 {
        return RgbF32 { r: _.r, g: _.g, b: _.b };
    }

    pub fn toF16(): RgbaF16 {
        return RgbaF16 {
            r: F16.fromF32(_.r),
            g: F16.fromF32(_.g),
            b: F16.fromF32(_.b),
            a: F16.fromF32(_.a),
        };
    }

    pub fn isZero(): bool {
        return _.r == 0.0 && _.g == 0.0 && _.b == 0.0 && _.a == 0.0;
    }

    pub fn isTransparent(): bool {
        return _.a == 0.0;
    }

    pub fn approxEql(other: RgbaF32, eps: f32): bool {
        return @abs(_.r - other.r) <= eps &&
            @abs(_.g - other.g) <= eps &&
            @abs(_.b - other.b) <= eps &&
            @abs(_.a - other.a) <= eps;
    }
}

/// 3-channel RGB pixel in 16-bit half-precision floating-point (`F16`).
pub struct RgbF16 {
    pub r: F16,
    pub g: F16,
    pub b: F16,

    pub static fn new(r: F16, g: F16, b: F16): RgbF16 {
        return RgbF16 { r: r, g: g, b: b };
    }

    pub static fn zero(): RgbF16 {
        return RgbF16 { r: F16.ZERO, g: F16.ZERO, b: F16.ZERO };
    }

    pub fn toF32(): RgbF32 {
        return RgbF32 {
            r: _.r.toF32(),
            g: _.g.toF32(),
            b: _.b.toF32(),
        };
    }

    pub fn withAlpha(a: F16): RgbaF16 {
        return RgbaF16 { r: _.r, g: _.g, b: _.b, a: a };
    }
}

/// 4-channel RGBA pixel in 16-bit half-precision floating-point (`F16`).
pub struct RgbaF16 {
    pub r: F16,
    pub g: F16,
    pub b: F16,
    pub a: F16,

    pub static fn new(r: F16, g: F16, b: F16, a: F16): RgbaF16 {
        return RgbaF16 { r: r, g: g, b: b, a: a };
    }

    pub static fn zero(): RgbaF16 {
        return RgbaF16 { r: F16.ZERO, g: F16.ZERO, b: F16.ZERO, a: F16.ZERO };
    }

    pub fn toF32(): RgbaF32 {
        return RgbaF32 {
            r: _.r.toF32(),
            g: _.g.toF32(),
            b: _.b.toF32(),
            a: _.a.toF32(),
        };
    }

    pub fn rgb(): RgbF16 {
        return RgbF16 { r: _.r, g: _.g, b: _.b };
    }
}

/// Dynamic 4-component sample tuple (`R, G, B, A`) supporting mixed `Sample` types.
pub struct RgbaSample {
    pub r: Sample,
    pub g: Sample,
    pub b: Sample,
    pub a: Sample,

    pub fn toRgbaF32(): RgbaF32 {
        return RgbaF32.new(_.r.toF32(), _.g.toF32(), _.b.toF32(), _.a.toF32());
    }
}

/// Linear-to-sRGB transfer function for display preview / tone mapping.
pub fn linearToSrgb(linear: f32): f32 {
    if (linear <= 0.0) return 0.0;
    if (linear >= 1.0) return 1.0;
    if (linear <= 0.0031308) return 12.92 * linear;
    return 1.055 * std.math.pow(f32, linear, 1.0 / 2.4) - 0.055;
}

/// sRGB-to-linear transfer function for converting display values into linear OpenEXR space.
pub fn srgbToLinear(srgb: f32): f32 {
    if (srgb <= 0.0) return 0.0;
    if (srgb >= 1.0) return 1.0;
    if (srgb <= 0.04045) return srgb / 12.92;
    return std.math.pow(f32, (srgb + 0.055) / 1.055, 2.4);
}
