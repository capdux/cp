// packages/emath/src/rect_transform.cp — Linearly transforms positions/rects from one Rect to another (emath::RectTransform)
import { remapF32 } from "./math_ext.cp";
import { Vec2 } from "./vec2.cp";
import { Pos2 } from "./pos2.cp";
import { Rect } from "./rect.cp";

/// Linearly transforms positions from one `Rect` to another.
/// Store this on the stack or in a struct to map between screen coordinates and plot/canvas coordinates.
pub struct RectTransform {
    pub from_rect: Rect,
    pub to_rect: Rect,

    /// Construct a transform mapping `from_r` linearly onto `to_r`.
    pub static fn fromTo(from_r: Rect, to_r: Rect): RectTransform {
        return RectTransform{
            .from_rect = from_r,
            .to_rect = to_r,
        };
    }

    /// Construct the identity transform over `r`.
    pub static fn identity(r: Rect): RectTransform {
        return RectTransform{
            .from_rect = r,
            .to_rect = r,
        };
    }

    pub fn from(): Rect { return _.from_rect; }
    pub fn to(): Rect { return _.to_rect; }

    /// Return the inverse transform (`to -> from`).
    pub fn inverse(): RectTransform {
        return RectTransform{
            .from_rect = _.to_rect,
            .to_rect = _.from_rect,
        };
    }

    /// Scale factor `(to.width / from.width, to.height / from.height)`.
    pub fn scale(): Vec2 {
        return _.to_rect.size().div(_.from_rect.size());
    }

    /// Transform a relative vector (scales without translating).
    pub fn transformVec(v: Vec2): Vec2 {
        return v.mul(_.scale());
    }

    /// Transform a point from `from_rect` coordinates into `to_rect` coordinates.
    pub fn transformPos(p: Pos2): Pos2 {
        return Pos2{
            .x = remapF32(p.x, _.from_rect.min.x, _.from_rect.max.x, _.to_rect.min.x, _.to_rect.max.x),
            .y = remapF32(p.y, _.from_rect.min.y, _.from_rect.max.y, _.to_rect.min.y, _.to_rect.max.y),
        };
    }

    /// Transform a `Rect` from `from_rect` coordinates into `to_rect` coordinates.
    pub fn transformRect(r: Rect): Rect {
        return Rect.fromTwoPos(_.transformPos(r.min), _.transformPos(r.max));
    }

    /// Transform a point in the inverse direction (`to -> from`).
    pub fn inverseTransformPos(p: Pos2): Pos2 {
        return _.inverse().transformPos(p);
    }

    /// Transform a vector in the inverse direction (`to -> from`).
    pub fn inverseTransformVec(v: Vec2): Vec2 {
        return _.inverse().transformVec(v);
    }

    /// Transform a rect in the inverse direction (`to -> from`).
    pub fn inverseTransformRect(r: Rect): Rect {
        return _.inverse().transformRect(r);
    }

    pub fn eq(other: RectTransform): bool {
        return _.from_rect.eq(other.from_rect) and _.to_rect.eq(other.to_rect);
    }

    /// Upstream alias for `fromTo`.
    pub static fn new(from_r: Rect, to_r: Rect): RectTransform {
        return RectTransform.fromTo(from_r, to_r);
    }

    /// Transform a single X coordinate from `from_rect` to `to_rect`.
    pub fn transformX(x: f32): f32 {
        return remapF32(x, _.from_rect.min.x, _.from_rect.max.x, _.to_rect.min.x, _.to_rect.max.x);
    }

    /// Transform a single Y coordinate from `from_rect` to `to_rect`.
    pub fn transformY(y: f32): f32 {
        return remapF32(y, _.from_rect.min.y, _.from_rect.max.y, _.to_rect.min.y, _.to_rect.max.y);
    }

    /// Transform a point and clamp the result inside `to_rect`.
    pub fn transformPosClamped(p: Pos2): Pos2 {
        return _.to_rect.clamp(_.transformPos(p));
    }

    /// Inverse-transform a single X coordinate (`to_rect -> from_rect`).
    pub fn inverseTransformX(x: f32): f32 {
        return _.inverse().transformX(x);
    }

    /// Inverse-transform a single Y coordinate (`to_rect -> from_rect`).
    pub fn inverseTransformY(y: f32): f32 {
        return _.inverse().transformY(y);
    }

    /// True if both `from_rect` and `to_rect` have finite coordinates.
    pub fn isFinite(): bool {
        return _.from_rect.isFinite() and _.to_rect.isFinite();
    }
}
