// packages/epaint/src/rounded_rect.cp — Rounded rectangle geometry (epaint::RoundedRect)
import { Pos2, Rect, Vec2, vec2 } from "../../emath/src/index.cp";
import { CornerRadius } from "./corner_radius.cp";
import { CornerRadiusF32 } from "./corner_radius_f32.cp";

/// Parts returned when splitting a `RoundedRect`.
pub struct RoundedRectParts {
    rect: Rect,
    corner_radius: CornerRadiusF32,
}

/// A rectangle geometry with rounded corners.
///
/// Not a painting primitive; for that, see `RectShape`.
pub struct RoundedRect {
    rect: Rect = Rect.ZERO,
    corner_radius: CornerRadiusF32 = CornerRadiusF32.ZERO,

    /// The corner radius is clamped to half the size of the rectangle.
    pub static fn new(rect: Rect, corner_radius: CornerRadiusF32): RoundedRect {
        const max_radius = 0.5 * rect.size().minElem();
        return RoundedRect{
            rect: rect,
            corner_radius: corner_radius.atMost(max_radius).atLeast(0.0),
        };
    }

    /// Construct from `Rect` and compact `CornerRadius`.
    pub static fn fromCornerRadius(rect: Rect, cr: CornerRadius): RoundedRect {
        return RoundedRect.new(rect, CornerRadiusF32.fromCornerRadius(cr));
    }

    /// Construct from `Rect` with zero corner radius.
    pub static fn fromRect(rect: Rect): RoundedRect {
        return RoundedRect{
            rect: rect,
            corner_radius: CornerRadiusF32.ZERO,
        };
    }

    /// Access the underlying `Rect`.
    pub fn getRect(): Rect {
        return _.rect;
    }

    /// Access the clamped `CornerRadiusF32`.
    pub fn getCornerRadius(): CornerRadiusF32 {
        return _.corner_radius;
    }

    /// Split into the rectangle and the corner radius.
    pub fn intoParts(): RoundedRectParts {
        return RoundedRectParts{
            rect: _.rect,
            corner_radius: _.corner_radius,
        };
    }

    /// Expand the rectangle and the corner radii by the given amount.
    pub fn expand(amount: f32): RoundedRect {
        return RoundedRect.new(
            _.rect.expand(amount),
            _.corner_radius.add(CornerRadiusF32.same(amount)),
        );
    }

    /// Shrink the rectangle and the corner radii by the given amount.
    pub fn shrink(amount: f32): RoundedRect {
        return _.expand(-amount);
    }

    /// Equality comparison.
    pub fn eq(other: RoundedRect): bool {
        return _.rect.eq(other.rect) && _.corner_radius.eq(other.corner_radius);
    }

    /// Clamp the given position to lie within this rounded rectangle.
    ///
    /// Positions in the corner regions are projected onto the corner arcs.
    pub fn clampPos(pos_in: Pos2): Pos2 {
        const pos = _.rect.clamp(pos_in);
        const half_size = _.rect.size().scale(0.5);
        const center = _.rect.center();

        const radii: [4]f32 = [_.corner_radius.nw, _.corner_radius.ne, _.corner_radius.sw, _.corner_radius.se];
        const dirs: [4]Vec2 = [
            vec2(-1.0, -1.0),
            vec2(1.0, -1.0),
            vec2(-1.0, 1.0),
            vec2(1.0, 1.0),
        ];

        for (i of 0..4) {
            const radius = radii[i];
            const dir = dirs[i];
            const arc_center = center.addVec(dir.mul(half_size.sub(Vec2.splat(radius))));
            const offset = pos.subPos(arc_center);
            const len = offset.length();
            if (0.0 < offset.x * dir.x && 0.0 < offset.y * dir.y && radius < len) {
                return arc_center.addVec(offset.scale(radius / len));
            }
        }
        return pos;
    }
}
