// packages/epaint/src/margin_f32.cp — Floating-point four-sided margin (epaint::MarginF32)
import { Rect, Vec2, vec2 } from "../../emath/src/index.cp";
import { Margin, f32ToI8Clamped } from "./margin.cp";

/// A value for all four sides of a rectangle, often used to express padding or spacing.
///
/// For compact storage, use `Margin` instead.
pub struct MarginF32 {
    left: f32 = 0.0,
    right: f32 = 0.0,
    top: f32 = 0.0,
    bottom: f32 = 0.0,

    /// Zero margin on all sides.
    pub const ZERO: MarginF32 = MarginF32{
        left: 0.0,
        right: 0.0,
        top: 0.0,
        bottom: 0.0,
    };

    /// Default margin (ZERO).
    pub static fn default(): MarginF32 {
        return MarginF32.ZERO;
    }

    /// The same margin on every side.
    pub static fn same(margin: f32): MarginF32 {
        return MarginF32{
            left: margin,
            right: margin,
            top: margin,
            bottom: margin,
        };
    }

    /// Margins with the same size on opposing sides.
    pub static fn symmetric(x: f32, y: f32): MarginF32 {
        return MarginF32{
            left: x,
            right: x,
            top: y,
            bottom: y,
        };
    }

    /// Construct from explicit left, right, top, bottom.
    pub static fn init(left: f32, right: f32, top: f32, bottom: f32): MarginF32 {
        return MarginF32{
            left: left,
            right: right,
            top: top,
            bottom: bottom,
        };
    }

    /// Convert from compact `Margin`.
    pub static fn fromMargin(m: Margin): MarginF32 {
        return MarginF32{
            left: f32(m.left),
            right: f32(m.right),
            top: f32(m.top),
            bottom: f32(m.bottom),
        };
    }

    /// Convert from a single `f32`.
    pub static fn fromF32(v: f32): MarginF32 {
        return MarginF32.same(v);
    }

    /// Convert from `Vec2` symmetrically.
    pub static fn fromVec2(v: Vec2): MarginF32 {
        return MarginF32.symmetric(v.x, v.y);
    }

    /// Convert to compact `Margin`.
    pub fn toMargin(): Margin {
        return Margin{
            left: f32ToI8Clamped(_.left),
            right: f32ToI8Clamped(_.right),
            top: f32ToI8Clamped(_.top),
            bottom: f32ToI8Clamped(_.bottom),
        };
    }

    /// Equality comparison.
    pub fn eq(other: MarginF32): bool {
        return _.left == other.left && _.right == other.right && _.top == other.top && _.bottom == other.bottom;
    }

    /// Total margins on both axes.
    pub fn sum(): Vec2 {
        return vec2(_.left + _.right, _.top + _.bottom);
    }

    /// `(left, top)` as `Vec2`.
    pub fn leftTop(): Vec2 {
        return vec2(_.left, _.top);
    }

    /// `(right, bottom)` as `Vec2`.
    pub fn rightBottom(): Vec2 {
        return vec2(_.right, _.bottom);
    }

    /// Are the margins on every side the same?
    pub fn isSame(): bool {
        return _.left == _.right && _.left == _.top && _.left == _.bottom;
    }

    /// `MarginF32 + MarginF32`.
    pub fn add(other: MarginF32): MarginF32 {
        return MarginF32{
            left: _.left + other.left,
            right: _.right + other.right,
            top: _.top + other.top,
            bottom: _.bottom + other.bottom,
        };
    }

    /// `MarginF32 + f32`.
    pub fn addScalar(v: f32): MarginF32 {
        return MarginF32{
            left: _.left + v,
            right: _.right + v,
            top: _.top + v,
            bottom: _.bottom + v,
        };
    }

    /// In-place `MarginF32 += f32`.
    pub fn addScalarAssign(*_, v: f32) {
        _.left += v;
        _.right += v;
        _.top += v;
        _.bottom += v;
    }

    /// `MarginF32 * f32`.
    pub fn mul(v: f32): MarginF32 {
        return MarginF32{
            left: _.left * v,
            right: _.right * v,
            top: _.top * v,
            bottom: _.bottom * v,
        };
    }

    /// In-place `MarginF32 *= f32`.
    pub fn mulAssign(*_, v: f32) {
        _.left *= v;
        _.right *= v;
        _.top *= v;
        _.bottom *= v;
    }

    /// `MarginF32 / f32`.
    pub fn div(v: f32): MarginF32 {
        return MarginF32{
            left: _.left / v,
            right: _.right / v,
            top: _.top / v,
            bottom: _.bottom / v,
        };
    }

    /// In-place `MarginF32 /= f32`.
    pub fn divAssign(*_, v: f32) {
        _.left /= v;
        _.right /= v;
        _.top /= v;
        _.bottom /= v;
    }

    /// `MarginF32 - MarginF32`.
    pub fn sub(other: MarginF32): MarginF32 {
        return MarginF32{
            left: _.left - other.left,
            right: _.right - other.right,
            top: _.top - other.top,
            bottom: _.bottom - other.bottom,
        };
    }

    /// `MarginF32 - f32`.
    pub fn subScalar(v: f32): MarginF32 {
        return MarginF32{
            left: _.left - v,
            right: _.right - v,
            top: _.top - v,
            bottom: _.bottom - v,
        };
    }

    /// In-place `MarginF32 -= f32`.
    pub fn subScalarAssign(*_, v: f32) {
        _.left -= v;
        _.right -= v;
        _.top -= v;
        _.bottom -= v;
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

/// Expand a `Rect` by a `MarginF32` (`Rect + MarginF32`).
pub fn rectAddMarginF32(rect: Rect, margin: MarginF32): Rect {
    return margin.expandRect(rect);
}

/// Shrink a `Rect` by a `MarginF32` (`Rect - MarginF32`).
pub fn rectSubMarginF32(rect: Rect, margin: MarginF32): Rect {
    return margin.shrinkRect(rect);
}
