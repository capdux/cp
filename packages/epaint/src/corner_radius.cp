// packages/epaint/src/corner_radius.cp — Compact u8 per-corner rounding (epaint::CornerRadius)
const std = @import("std");

/// How rounded the corners of things should be.
///
/// Specifies the corner radius of the underlying geometric shape (e.g. rectangle).
/// Uses `u8` to save space, so rounding is limited to integers in `[0, 255]`.
/// For floating-point calculations, use `CornerRadiusF32`.
pub struct CornerRadius {
    /// Radius of the rounding of the North-West (left top) corner.
    nw: u8 = 0,
    /// Radius of the rounding of the North-East (right top) corner.
    ne: u8 = 0,
    /// Radius of the rounding of the South-West (left bottom) corner.
    sw: u8 = 0,
    /// Radius of the rounding of the South-East (right bottom) corner.
    se: u8 = 0,

    /// No rounding on any corner.
    pub const ZERO: CornerRadius = CornerRadius{
        nw: 0,
        ne: 0,
        sw: 0,
        se: 0,
    };

    /// Default corner radius (ZERO).
    pub static fn default(): CornerRadius {
        return CornerRadius.ZERO;
    }

    /// Same rounding on all four corners.
    pub static fn same(radius: u8): CornerRadius {
        return CornerRadius{
            nw: radius,
            ne: radius,
            sw: radius,
            se: radius,
        };
    }

    /// Construct from individual corner radii.
    pub static fn init(nw: u8, ne: u8, sw: u8, se: u8): CornerRadius {
        return CornerRadius{
            nw: nw,
            ne: ne,
            sw: sw,
            se: se,
        };
    }

    /// Construct from a single u8 value.
    pub static fn fromU8(radius: u8): CornerRadius {
        return CornerRadius.same(radius);
    }

    /// Construct from a single f32 value (rounded and clamped to `[0, 255]`).
    pub static fn fromF32(radius: f32): CornerRadius {
        return CornerRadius.same(f32ToU8Clamped(radius));
    }

    /// Equality comparison.
    pub fn eq(other: CornerRadius): bool {
        return _.nw == other.nw && _.ne == other.ne && _.sw == other.sw && _.se == other.se;
    }

    /// Do all corners have the same rounding?
    pub fn isSame(): bool {
        return _.nw == _.ne && _.nw == _.sw && _.nw == _.se;
    }

    /// Make sure each corner has a rounding of at least `min_v`.
    pub fn atLeast(min_v: u8): CornerRadius {
        return CornerRadius{
            nw: @max(_.nw, min_v),
            ne: @max(_.ne, min_v),
            sw: @max(_.sw, min_v),
            se: @max(_.se, min_v),
        };
    }

    /// Make sure each corner has a rounding of at most `max_v`.
    pub fn atMost(max_v: u8): CornerRadius {
        return CornerRadius{
            nw: @min(_.nw, max_v),
            ne: @min(_.ne, max_v),
            sw: @min(_.sw, max_v),
            se: @min(_.se, max_v),
        };
    }

    /// Average rounding of the four corners.
    pub fn average(): f32 {
        return (f32(_.nw) + f32(_.ne) + f32(_.sw) + f32(_.se)) * 0.25;
    }

    /// Saturating addition with another `CornerRadius`.
    pub fn add(rhs: CornerRadius): CornerRadius {
        return CornerRadius{
            nw: _.nw +| rhs.nw,
            ne: _.ne +| rhs.ne,
            sw: _.sw +| rhs.sw,
            se: _.se +| rhs.se,
        };
    }

    /// Saturating addition with a scalar `u8`.
    pub fn addScalar(rhs: u8): CornerRadius {
        return CornerRadius{
            nw: _.nw +| rhs,
            ne: _.ne +| rhs,
            sw: _.sw +| rhs,
            se: _.se +| rhs,
        };
    }

    /// In-place saturating addition with another `CornerRadius`.
    pub fn addAssign(*_, rhs: CornerRadius) {
        _.nw = _.nw +| rhs.nw;
        _.ne = _.ne +| rhs.ne;
        _.sw = _.sw +| rhs.sw;
        _.se = _.se +| rhs.se;
    }

    /// In-place saturating addition with a scalar `u8`.
    pub fn addScalarAssign(*_, rhs: u8) {
        _.nw = _.nw +| rhs;
        _.ne = _.ne +| rhs;
        _.sw = _.sw +| rhs;
        _.se = _.se +| rhs;
    }

    /// Saturating subtraction with another `CornerRadius`.
    pub fn sub(rhs: CornerRadius): CornerRadius {
        return CornerRadius{
            nw: _.nw -| rhs.nw,
            ne: _.ne -| rhs.ne,
            sw: _.sw -| rhs.sw,
            se: _.se -| rhs.se,
        };
    }

    /// Saturating subtraction with a scalar `u8`.
    pub fn subScalar(rhs: u8): CornerRadius {
        return CornerRadius{
            nw: _.nw -| rhs,
            ne: _.ne -| rhs,
            sw: _.sw -| rhs,
            se: _.se -| rhs,
        };
    }

    /// In-place saturating subtraction with another `CornerRadius`.
    pub fn subAssign(*_, rhs: CornerRadius) {
        _.nw = _.nw -| rhs.nw;
        _.ne = _.ne -| rhs.ne;
        _.sw = _.sw -| rhs.sw;
        _.se = _.se -| rhs.se;
    }

    /// In-place saturating subtraction with a scalar `u8`.
    pub fn subScalarAssign(*_, rhs: u8) {
        _.nw = _.nw -| rhs;
        _.ne = _.ne -| rhs;
        _.sw = _.sw -| rhs;
        _.se = _.se -| rhs;
    }

    /// Divide all corners by a float factor.
    pub fn div(rhs: f32): CornerRadius {
        return CornerRadius{
            nw: f32ToU8Trunc(f32(_.nw) / rhs),
            ne: f32ToU8Trunc(f32(_.ne) / rhs),
            sw: f32ToU8Trunc(f32(_.sw) / rhs),
            se: f32ToU8Trunc(f32(_.se) / rhs),
        };
    }

    /// In-place divide by float factor.
    pub fn divAssign(*_, rhs: f32) {
        _.nw = f32ToU8Trunc(f32(_.nw) / rhs);
        _.ne = f32ToU8Trunc(f32(_.ne) / rhs);
        _.sw = f32ToU8Trunc(f32(_.sw) / rhs);
        _.se = f32ToU8Trunc(f32(_.se) / rhs);
    }

    /// Multiply all corners by a float factor.
    pub fn mul(rhs: f32): CornerRadius {
        return CornerRadius{
            nw: f32ToU8Trunc(f32(_.nw) * rhs),
            ne: f32ToU8Trunc(f32(_.ne) * rhs),
            sw: f32ToU8Trunc(f32(_.sw) * rhs),
            se: f32ToU8Trunc(f32(_.se) * rhs),
        };
    }

    /// In-place multiply by float factor.
    pub fn mulAssign(*_, rhs: f32) {
        _.nw = f32ToU8Trunc(f32(_.nw) * rhs);
        _.ne = f32ToU8Trunc(f32(_.ne) * rhs);
        _.sw = f32ToU8Trunc(f32(_.sw) * rhs);
        _.se = f32ToU8Trunc(f32(_.se) * rhs);
    }

    /// Set the rounding of the two east (right) corners.
    pub fn withEast(radius: u8): CornerRadius {
        return CornerRadius{ nw: _.nw, ne: radius, sw: _.sw, se: radius };
    }

    /// Set the rounding of the two north (top) corners.
    pub fn withNorth(radius: u8): CornerRadius {
        return CornerRadius{ nw: radius, ne: radius, sw: _.sw, se: _.se };
    }

    /// Set the rounding of the two south (bottom) corners.
    pub fn withSouth(radius: u8): CornerRadius {
        return CornerRadius{ nw: _.nw, ne: _.ne, sw: radius, se: radius };
    }

    /// Set the rounding of the two west (left) corners.
    pub fn withWest(radius: u8): CornerRadius {
        return CornerRadius{ nw: radius, ne: _.ne, sw: radius, se: _.se };
    }

    /// Compute a hash value for this corner radius.
    pub fn hash(): u64 {
        const bits: u32 = u32(_.nw) | (u32(_.ne) << 8) | (u32(_.sw) << 16) | (u32(_.se) << 24);
        return u64(bits);
    }
}

/// Helper: convert f32 to u8 with rounding and `[0, 255]` clamping.
pub fn f32ToU8Clamped(v: f32): u8 {
    if (std.math.isNan(v) || v <= 0.0) {
        return 0;
    }
    if (v >= 255.0) {
        return 255;
    }
    return @as(u8, @intFromFloat(@round(v)));
}

/// Helper: convert f32 to u8 with truncation and `[0, 255]` clamping.
pub fn f32ToU8Trunc(v: f32): u8 {
    if (std.math.isNan(v) || v <= 0.0) {
        return 0;
    }
    if (v >= 255.0) {
        return 255;
    }
    return @as(u8, @intFromFloat(v));
}
