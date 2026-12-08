// packages/epaint/src/shapes/text_shape.cp — TextShape (epaint::shapes::TextShape)
const std = @import("std");
import { Align2, Pos2, Rect, Rot2, TSTransform } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { Stroke } from "../stroke.cp";
import { Galley } from "../text/galley.cp";

/// How to paint laid-out text (`Galley`) on screen.
pub struct TextShape {
    /// Origin of the `galley` (usually top-left corner of the first character).
    pos: Pos2 = Pos2.ZERO,
    /// Laid-out text galley.
    galley: Galley = Galley.default(),
    /// Optional underline across the whole text.
    underline: Stroke = Stroke.NONE,
    /// Replacement color for any `Color32.PLACEHOLDER` in the galley.
    fallback_color: Color32 = Color32.WHITE,
    /// Optional override color for all glyph vertices (does not replace backgrounds/underlines).
    override_text_color: Color32? = null,
    /// Gamma-space opacity multiplier applied to everything in the text shape.
    opacity_factor: f32 = 1.0,
    /// Clockwise rotation angle in radians around `pos`.
    angle: f32 = 0.0,

    pub static fn new(pos: Pos2, galley: Galley, fallback_color: Color32): TextShape {
        return TextShape{
            pos: pos,
            galley: galley,
            underline: Stroke.NONE,
            fallback_color: fallback_color,
            override_text_color: null,
            opacity_factor: 1.0,
            angle: 0.0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.galley.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): TextShape! {
        return TextShape{
            pos: _.pos,
            galley: _.galley.clone(alloc)?,
            underline: _.underline,
            fallback_color: _.fallback_color,
            override_text_color: _.override_text_color,
            opacity_factor: _.opacity_factor,
            angle: _.angle,
        };
    }

    /// Visual bounding rectangle including rotation.
    pub fn visualBoundingRect(): Rect {
        return _.galley.mesh_bounds
            .rotateBb(Rot2.fromAngle(_.angle))
            .translate(_.pos.toVec2());
    }

    pub fn withUnderline(*_, underline_in: Stroke) {
        _.underline = underline_in;
    }

    pub fn withOverrideTextColor(*_, color: Color32) {
        _.override_text_color = color;
    }

    pub fn withAngle(*_, angle_rad: f32) {
        _.angle = angle_rad;
    }

    /// Rotate by `angle_rad` clockwise around the given `anchor` point on `galley.rect`.
    pub fn withAngleAndAnchor(*_, angle_rad: f32, anchor: Align2) {
        _.angle = angle_rad;
        const a0 = anchor.posInRect(_.galley.rect).toVec2();
        const a1 = Rot2.fromAngle(angle_rad).mulVec(a0);
        _.pos = _.pos.addVec(a0.sub(a1));
    }

    pub fn withOpacityFactor(*_, factor: f32) {
        _.opacity_factor = factor;
    }

    /// Transform (translate & scale) this text shape in-place.
    pub fn transform(*_, xform: TSTransform) {
        _.pos = xform.mulPos(_.pos);
        _.underline.width *= xform.scaling;
        _.galley.rect = _.galley.rect.scaleFromOrigin(xform.scaling);
        _.galley.mesh_bounds = _.galley.mesh_bounds.scaleFromOrigin(xform.scaling);
        _.galley.intrinsic_size = _.galley.intrinsic_size.scale(xform.scaling);

        for (*pr of _.galley.rows.items) {
            pr.pos = pr.pos.scaleFromOrigin(xform.scaling);
            pr.row.size = pr.row.size.scale(xform.scaling);
            pr.row.visuals.mesh_bounds = pr.row.visuals.mesh_bounds.scaleFromOrigin(xform.scaling);
            for (*v of pr.row.visuals.mesh.vertices.items) {
                v.pos = v.pos.scaleFromOrigin(xform.scaling);
            }
        }
    }
}
