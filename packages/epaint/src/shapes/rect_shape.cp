// packages/epaint/src/shapes/rect_shape.cp — RectShape (epaint::shapes::RectShape)
import { Pos2, Rect, Rot2 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { CornerRadius } from "../corner_radius.cp";
import { Stroke, StrokeKind } from "../stroke.cp";
import { TextureId } from "../mesh.cp";
import { Brush } from "../brush.cp";

/// How to paint a rectangle with optional rounded corners, stroke, blur, texture brush, and rotation.
pub struct RectShape {
    rect: Rect = Rect.ZERO,
    corner_radius: CornerRadius = CornerRadius.ZERO,
    fill: Color32 = Color32.TRANSPARENT,
    stroke: Stroke = Stroke.NONE,
    stroke_kind: StrokeKind = .Middle,
    /// Snap rectangle to pixel grid (`null` = use `TessellationOptions.round_rects_to_pixels`).
    round_to_pixels: bool? = null,
    /// Blur width in logical points (>0 produces soft shadow/glow penumbra).
    blur_width: f32 = 0.0,
    /// Optional texture brush.
    brush: Brush? = null,
    /// Clockwise rotation in radians around `rect.center()`.
    angle: f32 = 0.0,

    pub static fn new(
        rect: Rect,
        corner_radius: CornerRadius,
        fill_color: Color32,
        stroke_in: Stroke,
        stroke_kind: StrokeKind,
    ): RectShape {
        return RectShape{
            rect: rect,
            corner_radius: corner_radius,
            fill: fill_color,
            stroke: stroke_in,
            stroke_kind: stroke_kind,
            round_to_pixels: null,
            blur_width: 0.0,
            brush: null,
            angle: 0.0,
        };
    }

    pub static fn filled(rect: Rect, corner_radius: CornerRadius, fill_color: Color32): RectShape {
        return RectShape.new(rect, corner_radius, fill_color, Stroke.NONE, .Outside);
    }

    pub static fn stroked(
        rect: Rect,
        corner_radius: CornerRadius,
        stroke_in: Stroke,
        stroke_kind: StrokeKind,
    ): RectShape {
        return RectShape.new(rect, corner_radius, Color32.TRANSPARENT, stroke_in, stroke_kind);
    }

    pub fn withStrokeKind(kind: StrokeKind): RectShape {
        return RectShape{
            rect: _.rect,
            corner_radius: _.corner_radius,
            fill: _.fill,
            stroke: _.stroke,
            stroke_kind: kind,
            round_to_pixels: _.round_to_pixels,
            blur_width: _.blur_width,
            brush: _.brush,
            angle: _.angle,
        };
    }

    pub fn withRoundToPixels(round_px: bool): RectShape {
        return RectShape{
            rect: _.rect,
            corner_radius: _.corner_radius,
            fill: _.fill,
            stroke: _.stroke,
            stroke_kind: _.stroke_kind,
            round_to_pixels: round_px,
            blur_width: _.blur_width,
            brush: _.brush,
            angle: _.angle,
        };
    }

    pub fn withBlurWidth(blur: f32): RectShape {
        return RectShape{
            rect: _.rect,
            corner_radius: _.corner_radius,
            fill: _.fill,
            stroke: _.stroke,
            stroke_kind: _.stroke_kind,
            round_to_pixels: _.round_to_pixels,
            blur_width: blur,
            brush: _.brush,
            angle: _.angle,
        };
    }

    pub fn withTexture(texture_id: TextureId, uv: Rect): RectShape {
        return RectShape{
            rect: _.rect,
            corner_radius: _.corner_radius,
            fill: _.fill,
            stroke: _.stroke,
            stroke_kind: _.stroke_kind,
            round_to_pixels: _.round_to_pixels,
            blur_width: _.blur_width,
            brush: Brush{ fill_texture_id: texture_id, uv: uv },
            angle: _.angle,
        };
    }

    pub fn withAngle(angle_rad: f32): RectShape {
        return RectShape{
            rect: _.rect,
            corner_radius: _.corner_radius,
            fill: _.fill,
            stroke: _.stroke,
            stroke_kind: _.stroke_kind,
            round_to_pixels: _.round_to_pixels,
            blur_width: _.blur_width,
            brush: _.brush,
            angle: angle_rad,
        };
    }

    pub fn withAngleAndPivot(angle_rad: f32, pivot: Pos2): RectShape {
        const rot = Rot2.fromAngle(angle_rad);
        const center = _.rect.center();
        const new_center = pivot.addVec(rot.mulVec(center.subPos(pivot)));
        return RectShape{
            rect: _.rect.translate(new_center.subPos(center)),
            corner_radius: _.corner_radius,
            fill: _.fill,
            stroke: _.stroke,
            stroke_kind: _.stroke_kind,
            round_to_pixels: _.round_to_pixels,
            blur_width: _.blur_width,
            brush: _.brush,
            angle: angle_rad,
        };
    }

    /// Visual bounding rectangle including stroke width, blur width, and rotation.
    pub fn visualBoundingRect(): Rect {
        if (_.fill.eql(Color32.TRANSPARENT) && _.stroke.isEmpty()) {
            return Rect.NOTHING;
        }
        let expand: f32 = 0.0;
        switch (_.stroke_kind) {
            .Inside => expand = 0.0,
            .Middle => expand = _.stroke.width * 0.5,
            .Outside => expand = _.stroke.width,
        }
        const expanded = _.rect.expand(expand + _.blur_width * 0.5);
        if (_.angle == 0.0) {
            return expanded;
        }
        const center = _.rect.center();
        const rel = Rect.fromCenterSize(Pos2.ZERO, expanded.size());
        return rel.rotateBb(Rot2.fromAngle(_.angle)).translate(center.toVec2());
    }

    /// Texture ID to use when painting this rectangle (`TextureId.default()` if no brush).
    pub fn fillTextureId(): TextureId {
        if (b := _.brush) {
            return b.fill_texture_id;
        }
        return TextureId.default();
    }

    pub fn eq(other: RectShape): bool {
        const brush_eq = if (_.brush != null && other.brush != null)
            _.brush.?.eq(other.brush.?)
        else
            (_.brush == null && other.brush == null);
        return _.rect.eq(other.rect)
            && _.corner_radius.eq(other.corner_radius)
            && _.fill.eql(other.fill)
            && _.stroke.eq(other.stroke)
            && _.stroke_kind == other.stroke_kind
            && _.blur_width == other.blur_width
            && brush_eq
            && _.angle == other.angle;
    }
}
