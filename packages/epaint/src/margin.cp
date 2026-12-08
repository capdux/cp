// packages/epaint/src/margin.cp — Compact i8 four-sided margin (epaint::Margin)
const std = @import("std");
import { Rect, Vec2, Vec2b, vec2 } from "../../emath/src/index.cp";

/// A value for all four sides of a rectangle, often used to express padding or spacing.
///
/// All values are stored as `i8` to keep the size of `Margin` small.
/// If you want floats, use `MarginF32` instead.
pub struct Margin {
    left: i8 = 0,
    right: i8 = 0,
    top: i8 = 0,
    bottom: i8 = 0,

    /// Zero margin on all sides.
    pub const ZERO: Margin = Margin{
        left: 0,
        right: 0,
        top: 0,
        bottom: 0,
    };

    /// Default margin (ZERO).
    pub static fn default(): Margin {
        return Margin.ZERO;
    }

    /// The same margin on every side.
    pub static fn same(margin: i8): Margin {
        return Margin{
            left: margin,
            right: margin,
            top: margin,
            bottom: margin,
        };
    }

    /// Margins with the same size on opposing sides.
    pub static fn symmetric(x: i8, y: i8): Margin {
        return Margin{
            left: x,
            right: x,
            top: y,
            bottom: y,
        };
    }

    /// Construct from explicit left, right, top, bottom.
    pub static fn init(left: i8, right: i8, top: i8, bottom: i8): Margin {
        return Margin{
            left: left,
            right: right,
            top: top,
            bottom: bottom,
        };
    }

    /// Construct from `[x, y]` symmetric pair.
    pub static fn fromArray(xy: [2]i8): Margin {
        return Margin.symmetric(xy[0], xy[1]);
    }

    /// Construct from float (rounded and clamped to `i8`).
    pub static fn fromF32(v: f32): Margin {
        return Margin.same(f32ToI8Clamped(v));
    }

    /// Construct from `Vec2` (rounded and clamped to `i8`).
    pub static fn fromVec2(v: Vec2): Margin {
        return Margin.symmetric(f32ToI8Clamped(v.x), f32ToI8Clamped(v.y));
    }

    /// Equality comparison.
    pub fn eq(other: Margin): bool {
        return _.left == other.left && _.right == other.right && _.top == other.top && _.bottom == other.bottom;
    }

    /// Left margin as `f32`.
    pub fn leftf(): f32 {
        return f32(_.left);
    }

    /// Right margin as `f32`.
    pub fn rightf(): f32 {
        return f32(_.right);
    }

    /// Top margin as `f32`.
    pub fn topf(): f32 {
        return f32(_.top);
    }

    /// Bottom margin as `f32`.
    pub fn bottomf(): f32 {
        return f32(_.bottom);
    }

    /// Total margins on both axes: `(left + right, top + bottom)`.
    pub fn sum(): Vec2 {
        return vec2(_.leftf() + _.rightf(), _.topf() + _.bottomf());
    }

    /// `(left, top)` as `Vec2`.
    pub fn leftTop(): Vec2 {
        return vec2(_.leftf(), _.topf());
    }

    /// `(right, bottom)` as `Vec2`.
    pub fn rightBottom(): Vec2 {
        return vec2(_.rightf(), _.bottomf());
    }

    /// Keep the margins on the axes where `gate` is true, and zero them on the others.
    pub fn gateXY(gate: Vec2b): Margin {
        return Margin{
            left: if (gate.x) _.left else 0,
            right: if (gate.x) _.right else 0,
            top: if (gate.y) _.top else 0,
            bottom: if (gate.y) _.bottom else 0,
        };
    }

    /// Are the margins on every side the same?
    pub fn isSame(): bool {
        return _.left == _.right && _.left == _.top && _.left == _.bottom;
    }

    /// Saturating `Margin + Margin`.
    pub fn add(other: Margin): Margin {
        return Margin{
            left: _.left +| other.left,
            right: _.right +| other.right,
            top: _.top +| other.top,
            bottom: _.bottom +| other.bottom,
        };
    }

    /// Saturating `Margin + i8`.
    pub fn addScalar(v: i8): Margin {
        return Margin{
            left: _.left +| v,
            right: _.right +| v,
            top: _.top +| v,
            bottom: _.bottom +| v,
        };
    }

    /// In-place saturating `Margin += i8`.
    pub fn addScalarAssign(*_, v: i8) {
        _.left = _.left +| v;
        _.right = _.right +| v;
        _.top = _.top +| v;
        _.bottom = _.bottom +| v;
    }

    /// `Margin * f32`.
    pub fn mul(v: f32): Margin {
        return Margin{
            left: f32ToI8Clamped(_.leftf() * v),
            right: f32ToI8Clamped(_.rightf() * v),
            top: f32ToI8Clamped(_.topf() * v),
            bottom: f32ToI8Clamped(_.bottomf() * v),
        };
    }

    /// In-place `Margin *= f32`.
    pub fn mulAssign(*_, v: f32) {
        const res = _.mul(v);
        _.left = res.left;
        _.right = res.right;
        _.top = res.top;
        _.bottom = res.bottom;
    }

    /// `Margin / f32`.
    pub fn div(v: f32): Margin {
        return _.mul(1.0 / v);
    }

    /// In-place `Margin /= f32`.
    pub fn divAssign(*_, v: f32) {
        _.mulAssign(1.0 / v);
    }

    /// Saturating `Margin - Margin`.
    pub fn sub(other: Margin): Margin {
        return Margin{
            left: _.left -| other.left,
            right: _.right -| other.right,
            top: _.top -| other.top,
            bottom: _.bottom -| other.bottom,
        };
    }

    /// Saturating `Margin - i8`.
    pub fn subScalar(v: i8): Margin {
        return Margin{
            left: _.left -| v,
            right: _.right -| v,
            top: _.top -| v,
            bottom: _.bottom -| v,
        };
    }

    /// In-place saturating `Margin -= i8`.
    pub fn subScalarAssign(*_, v: i8) {
        _.left = _.left -| v;
        _.right = _.right -| v;
        _.top = _.top -| v;
        _.bottom = _.bottom -| v;
    }

    /// Expand a `Rect` outward by this margin (`rect + margin`).
    pub fn expandRect(rect: Rect): Rect {
        return Rect.fromMinMax(
            rect.min.subVec(_.leftTop()),
            rect.max.addVec(_.rightBottom()),
        );
    }

    /// Shrink a `Rect` inward by this margin (`rect - margin`).
    pub fn shrinkRect(rect: Rect): Rect {
        return Rect.fromMinMax(
            rect.min.addVec(_.leftTop()),
            rect.max.subVec(_.rightBottom()),
        );
    }
}

/// Expand a `Rect` by a `Margin` (`Rect + Margin`).
pub fn rectAddMargin(rect: Rect, margin: Margin): Rect {
    return margin.expandRect(rect);
}

/// Shrink a `Rect` by a `Margin` (`Rect - Margin`).
pub fn rectSubMargin(rect: Rect, margin: Margin): Rect {
    return margin.shrinkRect(rect);
}

/// Helper: convert f32 to i8 with rounding and `[-128, 127]` clamping.
pub fn f32ToI8Clamped(v: f32): i8 {
    if (std.math.isNan(v)) {
        return 0;
    }
    if (v <= -128.0) {
        return -128;
    }
    if (v >= 127.0) {
        return 127;
    }
    return @as(i8, @intFromFloat(@round(v)));
}
