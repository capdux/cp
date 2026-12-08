// packages/epaint/src/shapes/circle_shape.cp — CircleShape (epaint::shapes::CircleShape)
import { Pos2, Rect, Vec2 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { Stroke } from "../stroke.cp";

/// How to paint a circle.
pub struct CircleShape {
    center: Pos2 = Pos2.ZERO,
    radius: f32 = 0.0,
    fill: Color32 = Color32.TRANSPARENT,
    stroke: Stroke = Stroke.NONE,

    /// Create a filled circle with no stroke.
    pub static fn filled(center: Pos2, radius: f32, fill_color: Color32): CircleShape {
        return CircleShape{
            center: center,
            radius: radius,
            fill: fill_color,
            stroke: Stroke.NONE,
        };
    }

    /// Create a stroked circle with transparent fill.
    pub static fn stroked(center: Pos2, radius: f32, stroke_in: Stroke): CircleShape {
        return CircleShape{
            center: center,
            radius: radius,
            fill: Color32.TRANSPARENT,
            stroke: stroke_in,
        };
    }

    /// Create a circle with both fill and stroke.
    pub static fn new(center: Pos2, radius: f32, fill_color: Color32, stroke_in: Stroke): CircleShape {
        return CircleShape{
            center: center,
            radius: radius,
            fill: fill_color,
            stroke: stroke_in,
        };
    }

    /// The visual bounding rectangle (includes stroke width).
    pub fn visualBoundingRect(): Rect {
        if (_.fill.eql(Color32.TRANSPARENT) && _.stroke.isEmpty()) {
            return Rect.NOTHING;
        }
        return Rect.fromCenterSize(
            _.center,
            Vec2.splat(_.radius * 2.0 + _.stroke.width),
        );
    }

    pub fn eq(other: CircleShape): bool {
        return _.center.eq(other.center)
            && _.radius == other.radius
            && _.fill.eql(other.fill)
            && _.stroke.eq(other.stroke);
    }
}
