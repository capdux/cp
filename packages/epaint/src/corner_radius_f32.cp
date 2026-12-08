// packages/epaint/src/corner_radius_f32.cp — Floating-point per-corner rounding (epaint::CornerRadiusF32)
const std = @import("std");
import { CornerRadius, f32ToU8Clamped } from "./corner_radius.cp";

/// How rounded the corners of things should be, in `f32`.
///
/// Used for tessellation and geometric calculations; compact storage uses `CornerRadius`.
pub struct CornerRadiusF32 {
    /// Radius of the rounding of the North-West (left top) corner.
    nw: f32 = 0.0,
    /// Radius of the rounding of the North-East (right top) corner.
    ne: f32 = 0.0,
    /// Radius of the rounding of the South-West (left bottom) corner.
    sw: f32 = 0.0,
    /// Radius of the rounding of the South-East (right bottom) corner.
    se: f32 = 0.0,

    /// No rounding on any corner.
    pub const ZERO: CornerRadiusF32 = CornerRadiusF32{
        nw: 0.0,
        ne: 0.0,
        sw: 0.0,
        se: 0.0,
    };

    /// Default corner radius (ZERO).
    pub static fn default(): CornerRadiusF32 {
        return CornerRadiusF32.ZERO;
    }

    /// Same rounding on all four corners.
    pub static fn same(radius: f32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: radius,
            ne: radius,
            sw: radius,
            se: radius,
        };
    }

    /// Construct from individual corner radii.
    pub static fn init(nw: f32, ne: f32, sw: f32, se: f32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: nw,
            ne: ne,
            sw: sw,
            se: se,
        };
    }

    /// Convert from compact `CornerRadius`.
    pub static fn fromCornerRadius(cr: CornerRadius): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: f32(cr.nw),
            ne: f32(cr.ne),
            sw: f32(cr.sw),
            se: f32(cr.se),
        };
    }

    /// Convert from a single `f32`.
    pub static fn fromF32(radius: f32): CornerRadiusF32 {
        return CornerRadiusF32.same(radius);
    }

    /// Convert to compact `CornerRadius` (rounded and clamped to `[0, 255]`).
    pub fn toCornerRadius(): CornerRadius {
        return CornerRadius{
            nw: f32ToU8Clamped(_.nw),
            ne: f32ToU8Clamped(_.ne),
            sw: f32ToU8Clamped(_.sw),
            se: f32ToU8Clamped(_.se),
        };
    }

    /// Equality comparison.
    pub fn eq(other: CornerRadiusF32): bool {
        return _.nw == other.nw && _.ne == other.ne && _.sw == other.sw && _.se == other.se;
    }

    /// Do all corners have the same rounding?
    pub fn isSame(): bool {
        return _.nw == _.ne && _.nw == _.sw && _.nw == _.se;
    }

    /// Make sure each corner has a rounding of at least `min_v`.
    pub fn atLeast(min_v: f32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: @max(_.nw, min_v),
            ne: @max(_.ne, min_v),
            sw: @max(_.sw, min_v),
            se: @max(_.se, min_v),
        };
    }

    /// Make sure each corner has a rounding of at most `max_v`.
    pub fn atMost(max_v: f32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: @min(_.nw, max_v),
            ne: @min(_.ne, max_v),
            sw: @min(_.sw, max_v),
            se: @min(_.se, max_v),
        };
    }

    /// Set the rounding of the two east (right) corners.
    pub fn withEast(radius: f32): CornerRadiusF32 {
        return CornerRadiusF32{ nw: _.nw, ne: radius, sw: _.sw, se: radius };
    }

    /// Set the rounding of the two north (top) corners.
    pub fn withNorth(radius: f32): CornerRadiusF32 {
        return CornerRadiusF32{ nw: radius, ne: radius, sw: _.sw, se: _.se };
    }

    /// Set the rounding of the two south (bottom) corners.
    pub fn withSouth(radius: f32): CornerRadiusF32 {
        return CornerRadiusF32{ nw: _.nw, ne: _.ne, sw: radius, se: radius };
    }

    /// Set the rounding of the two west (left) corners.
    pub fn withWest(radius: f32): CornerRadiusF32 {
        return CornerRadiusF32{ nw: radius, ne: _.ne, sw: radius, se: _.se };
    }

    /// Saturating addition at zero: no corner radius will go negative.
    pub fn add(rhs: CornerRadiusF32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: @max(_.nw + rhs.nw, 0.0),
            ne: @max(_.ne + rhs.ne, 0.0),
            sw: @max(_.sw + rhs.sw, 0.0),
            se: @max(_.se + rhs.se, 0.0),
        };
    }

    /// Saturating scalar addition at zero.
    pub fn addScalar(rhs: f32): CornerRadiusF32 {
        return _.add(CornerRadiusF32.same(rhs));
    }

    /// In-place saturating addition at zero.
    pub fn addAssign(*_, rhs: CornerRadiusF32) {
        _.nw = @max(_.nw + rhs.nw, 0.0);
        _.ne = @max(_.ne + rhs.ne, 0.0);
        _.sw = @max(_.sw + rhs.sw, 0.0);
        _.se = @max(_.se + rhs.se, 0.0);
    }

    /// In-place saturating scalar addition at zero.
    pub fn addScalarAssign(*_, rhs: f32) {
        _.addAssign(CornerRadiusF32.same(rhs));
    }

    /// Saturating subtraction at zero: no corner radius will go negative.
    pub fn sub(rhs: CornerRadiusF32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: @max(_.nw - rhs.nw, 0.0),
            ne: @max(_.ne - rhs.ne, 0.0),
            sw: @max(_.sw - rhs.sw, 0.0),
            se: @max(_.se - rhs.se, 0.0),
        };
    }

    /// Saturating scalar subtraction at zero.
    pub fn subScalar(rhs: f32): CornerRadiusF32 {
        return _.sub(CornerRadiusF32.same(rhs));
    }

    /// In-place saturating subtraction at zero.
    pub fn subAssign(*_, rhs: CornerRadiusF32) {
        _.nw = @max(_.nw - rhs.nw, 0.0);
        _.ne = @max(_.ne - rhs.ne, 0.0);
        _.sw = @max(_.sw - rhs.sw, 0.0);
        _.se = @max(_.se - rhs.se, 0.0);
    }

    /// In-place saturating scalar subtraction at zero.
    pub fn subScalarAssign(*_, rhs: f32) {
        _.subAssign(CornerRadiusF32.same(rhs));
    }

    /// Divide all corners by a scalar.
    pub fn div(rhs: f32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: _.nw / rhs,
            ne: _.ne / rhs,
            sw: _.sw / rhs,
            se: _.se / rhs,
        };
    }

    /// In-place divide all corners by a scalar.
    pub fn divAssign(*_, rhs: f32) {
        _.nw /= rhs;
        _.ne /= rhs;
        _.sw /= rhs;
        _.se /= rhs;
    }

    /// Multiply all corners by a scalar.
    pub fn mul(rhs: f32): CornerRadiusF32 {
        return CornerRadiusF32{
            nw: _.nw * rhs,
            ne: _.ne * rhs,
            sw: _.sw * rhs,
            se: _.se * rhs,
        };
    }

    /// In-place multiply all corners by a scalar.
    pub fn mulAssign(*_, rhs: f32) {
        _.nw *= rhs;
        _.ne *= rhs;
        _.sw *= rhs;
        _.se *= rhs;
    }

    /// Average corner radius across all four corners.
    pub fn average(): f32 {
        return (_.nw + _.ne + _.sw + _.se) * 0.25;
    }
}
