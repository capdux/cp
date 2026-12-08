// packages/epaint/src/shapes/ellipse_shape.cp — EllipseShape (epaint::shapes::EllipseShape)
import { Pos2, Rect, Rot2, Vec2 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { Stroke } from "../stroke.cp";

/// How to paint an ellipse.
pub struct EllipseShape {
    center: Pos2 = Pos2.ZERO,
    /// Semi-axes `(a, b)` where width = `2a` and height = `2b`.
    radius: Vec2 = Vec2.ZERO,
    fill: Color32 = Color32.TRANSPARENT,
    stroke: Stroke = Stroke.NONE,
    /// Rotation in radians clockwise around `center`.
    angle: f32 = 0.0,

    pub static fn filled(center: Pos2, radius: Vec2, fill_color: Color32): EllipseShape {
        return EllipseShape{
            center: center,
            radius: radius,
            fill: fill_color,
            stroke: Stroke.NONE,
            angle: 0.0,
        };
    }

    pub static fn stroked(center: Pos2, radius: Vec2, stroke_in: Stroke): EllipseShape {
        return EllipseShape{
            center: center,
            radius: radius,
            fill: Color32.TRANSPARENT,
            stroke: stroke_in,
            angle: 0.0,
        };
    }

    pub static fn new(center: Pos2, radius: Vec2, fill_color: Color32, stroke_in: Stroke): EllipseShape {
        return EllipseShape{
            center: center,
            radius: radius,
            fill: fill_color,
            stroke: stroke_in,
            angle: 0.0,
        };
    }

    /// Set rotation in radians clockwise around `center`.
    pub fn withAngle(angle_rad: f32): EllipseShape {
        return EllipseShape{
            center: _.center,
            radius: _.radius,
            fill: _.fill,
            stroke: _.stroke,
            angle: angle_rad,
        };
    }

    /// Set rotation in radians clockwise around a custom `pivot` point.
    pub fn withAngleAndPivot(angle_rad: f32, pivot: Pos2): EllipseShape {
        const rot = Rot2.fromAngle(angle_rad);
        return EllipseShape{
            center: pivot.addVec(rot.mulVec(_.center.subPos(pivot))),
            radius: _.radius,
            fill: _.fill,
            stroke: _.stroke,
            angle: angle_rad,
        };
    }

    /// Visual bounding rectangle including stroke width and rotation.
    pub fn visualBoundingRect(): Rect {
        if (_.fill.eql(Color32.TRANSPARENT) && _.stroke.isEmpty()) {
            return Rect.NOTHING;
        }
        const rect = Rect.fromCenterSize(
            Pos2.ZERO,
            _.radius.scale(2.0).add(Vec2.splat(_.stroke.width)),
        );
        return rect.rotateBb(Rot2.fromAngle(_.angle)).translate(_.center.toVec2());
    }

    pub fn eq(other: EllipseShape): bool {
        return _.center.eq(other.center)
            && _.radius.eq(other.radius)
            && _.fill.eql(other.fill)
            && _.stroke.eq(other.stroke)
            && _.angle == other.angle;
    }
}
