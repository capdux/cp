// packages/emath/src/ts_transform.cp — Uniform scale + translation 2D transform (emath::TSTransform)
const std = @import("std");
import { Vec2 } from "./vec2.cp";
import { Pos2 } from "./pos2.cp";
import { Rect } from "./rect.cp";

/// Linearly transforms positions via a uniform `scaling` followed by a `translation`:
/// `transform_pos(p) = scaling * p + translation`.
/// Matches `emath::TSTransform`.
pub struct TSTransform {
    /// Scaling applied first.
    pub scaling: f32 = 1.0,
    /// Translation applied after scaling.
    pub translation: Vec2 = Vec2.ZERO,

    pub const IDENTITY: TSTransform = TSTransform{
        .scaling = 1.0,
        .translation = Vec2.ZERO,
    };

    pub static fn init(translation_v: Vec2, scaling_v: f32): TSTransform {
        return TSTransform{
            .scaling = scaling_v,
            .translation = translation_v,
        };
    }

    pub static fn fromTranslation(translation_v: Vec2): TSTransform {
        return TSTransform{
            .scaling = 1.0,
            .translation = translation_v,
        };
    }

    pub static fn fromScaling(scaling_v: f32): TSTransform {
        return TSTransform{
            .scaling = scaling_v,
            .translation = Vec2.ZERO,
        };
    }

    pub fn eq(other: TSTransform): bool {
        return _.scaling == other.scaling and _.translation.eq(other.translation);
    }

    pub fn isValid(): bool {
        return std.math.isFinite(_.scaling) and _.scaling != 0.0 and _.translation.isFinite();
    }

    /// Invert the transform: `inv(y) = (y - translation) / scaling`.
    pub fn inverse(): TSTransform {
        const inv_s = 1.0 / _.scaling;
        return TSTransform{
            .scaling = inv_s,
            .translation = _.translation.neg().scale(inv_s),
        };
    }

    /// Compose `self * rhs`: applies `rhs` first, then `self`.
    pub fn mulTransform(rhs: TSTransform): TSTransform {
        return TSTransform{
            .scaling = _.scaling * rhs.scaling,
            .translation = _.translation.add(rhs.translation.scale(_.scaling)),
        };
    }

    /// Apply to a position: `scaling * p + translation`.
    pub fn mulPos(p: Pos2): Pos2 {
        return Pos2{
            .x = _.scaling * p.x + _.translation.x,
            .y = _.scaling * p.y + _.translation.y,
        };
    }

    /// Apply to a relative vector: `scaling * v`.
    pub fn mulVec(v: Vec2): Vec2 {
        return v.scale(_.scaling);
    }

    /// Apply to a `Rect`.
    pub fn mulRect(r: Rect): Rect {
        return Rect.fromMinMax(_.mulPos(r.min), _.mulPos(r.max));
    }

    /// Inverse-apply to a position.
    pub fn inverseMulPos(p: Pos2): Pos2 {
        return _.inverse().mulPos(p);
    }

    /// Inverse-apply to a vector.
    pub fn inverseMulVec(v: Vec2): Vec2 {
        return v.divScalar(_.scaling);
    }

    /// Inverse-apply to a `Rect`.
    pub fn inverseMulRect(r: Rect): Rect {
        return _.inverse().mulRect(r);
    }

    /// Approximate equality check.
    pub fn approxEq(other: TSTransform, eps: f32): bool {
        return @abs(_.scaling - other.scaling) <= eps and
            @abs(_.translation.x - other.translation.x) <= eps and
            @abs(_.translation.y - other.translation.y) <= eps;
    }

    /// Upstream alias for `init(translation_v, scaling_v)`.
    pub static fn new(translation_v: Vec2, scaling_v: f32): TSTransform {
        return TSTransform.init(translation_v, scaling_v);
    }

    /// Construct a transform that scales by `scaling_v` around anchor point `pivot`.
    pub static fn scaleAroundPos(pivot: Pos2, scaling_v: f32): TSTransform {
        const t = pivot.toVec2().scale(1.0 - scaling_v);
        return TSTransform{
            .scaling = scaling_v,
            .translation = t,
        };
    }

    /// Return a copy with `scaling` replaced.
    pub fn withScaling(scaling_v: f32): TSTransform {
        return TSTransform{
            .scaling = scaling_v,
            .translation = _.translation,
        };
    }

    /// Return a copy with `translation` replaced.
    pub fn withTranslation(translation_v: Vec2): TSTransform {
        return TSTransform{
            .scaling = _.scaling,
            .translation = translation_v,
        };
    }

    /// Linearly interpolate scaling and translation toward `other`.
    pub fn lerp(other: TSTransform, t: f32): TSTransform {
        return TSTransform{
            .scaling = _.scaling + (other.scaling - _.scaling) * t,
            .translation = _.translation.lerp(other.translation, t),
        };
    }

    /// True if this transform is the identity transform within `eps`.
    pub fn isIdentity(eps: f32): bool {
        return _.approxEq(TSTransform.IDENTITY, eps);
    }
}
