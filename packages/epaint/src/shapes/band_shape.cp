// packages/epaint/src/shapes/band_shape.cp — BandPoint and BandShape (epaint::shapes::band_shape)
const std = @import("std");
import { Pos2, pos2, Rangef, Rect, Rot2, TSTransform } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { Stroke, StrokeKind } from "../stroke.cp";
import { OwnedList } from "../util.cp";

/// A sample in a `BandShape`.
pub struct BandPoint {
    /// Horizontal position of this sample.
    x: f32 = 0.0,
    /// Vertical extent `[min, max]` of the band at `x`.
    y: Rangef = Rangef{ min: 0.0, max: 0.0 },

    pub static fn new(x: f32, y: Rangef): BandPoint {
        return BandPoint{ x: x, y: y };
    }

    pub static fn fromPosAndWidth(pos: Pos2, width: f32): BandPoint {
        const half_w = 0.5 * width;
        return BandPoint{
            x: pos.x,
            y: Rangef{ min: pos.y - half_w, max: pos.y + half_w },
        };
    }

    pub fn isFinite(): bool {
        return std.math.isFinite(_.x)
            && std.math.isFinite(_.y.min)
            && std.math.isFinite(_.y.max);
    }

    pub fn isValid(): bool {
        return _.isFinite() && _.y.min <= _.y.max;
    }

    pub fn eq(other: BandPoint): bool {
        return _.x == other.x && _.y.min == other.y.min && _.y.max == other.y.max;
    }
}

/// A varying-width band along an axis with optional fill, stroke, and rotation.
pub struct BandShape {
    /// Samples defining lower and upper boundaries, sorted by `x`.
    points: OwnedList<BandPoint> = OwnedList<BandPoint>.init(),
    /// Fill color of the band.
    fill: Color32 = Color32.TRANSPARENT,
    /// Optional stroke around the band outline (including end caps).
    stroke: Stroke = Stroke.NONE,
    /// Whether the stroke is inside, outside, or centered on the band edge.
    stroke_kind: StrokeKind = .Middle,
    /// Clockwise rotation in radians around the origin `(0, 0)`.
    angle: f32 = 0.0,

    pub static fn new(alloc: std.mem.Allocator, pts: []const BandPoint, fill_color: Color32, stroke_in: Stroke): BandShape! {
        let list = OwnedList<BandPoint>.init();
        errdefer list.deinit(alloc);
        list.appendSlice(alloc, pts)?;
        return BandShape{
            points: list,
            fill: fill_color,
            stroke: stroke_in,
            stroke_kind: .Middle,
            angle: 0.0,
        };
    }

    pub static fn filled(alloc: std.mem.Allocator, pts: []const BandPoint, fill_color: Color32): BandShape! {
        return BandShape.new(alloc, pts, fill_color, Stroke.NONE);
    }

    pub static fn stroked(alloc: std.mem.Allocator, pts: []const BandPoint, stroke_in: Stroke): BandShape! {
        return BandShape.new(alloc, pts, Color32.TRANSPARENT, stroke_in);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.points.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): BandShape! {
        let list = OwnedList<BandPoint>.init();
        errdefer list.deinit(alloc);
        list.appendSlice(alloc, _.points.items)?;
        return BandShape{
            points: list,
            fill: _.fill,
            stroke: _.stroke,
            stroke_kind: _.stroke_kind,
            angle: _.angle,
        };
    }

    pub fn withStrokeKind(*_, kind: StrokeKind) {
        _.stroke_kind = kind;
    }

    /// Rotate the band clockwise around `pivot` in-place, preserving its position at `pivot`.
    pub fn setAngleAndPivot(*_, angle_rad: f32, pivot: Pos2) {
        const pv = pivot.toVec2();
        const translation = Rot2.fromAngle(-angle_rad).mulVec(pv).sub(Rot2.fromAngle(-_.angle).mulVec(pv));
        _.angle = angle_rad;
        for (*pt of _.points.items) {
            pt.x += translation.x;
            pt.y.min += translation.y;
            pt.y.max += translation.y;
        }
    }

    /// Transform the band in-place.
    pub fn transform(*_, xform: TSTransform) {
        const translation = Rot2.fromAngle(-_.angle).mulVec(xform.translation);
        for (*pt of _.points.items) {
            pt.x = xform.scaling * pt.x + translation.x;
            pt.y.min = xform.scaling * pt.y.min + translation.y;
            pt.y.max = xform.scaling * pt.y.max + translation.y;
        }
        _.stroke.width *= xform.scaling;
    }

    /// Visual bounding rectangle including stroke width and rotation.
    pub fn visualBoundingRect(): Rect {
        if (!std.math.isFinite(_.angle) || (_.fill.eql(Color32.TRANSPARENT) && _.stroke.isEmpty())) {
            return Rect.NOTHING;
        }
        const local = _.localBoundingRect();
        if (local.eq(Rect.NOTHING)) {
            return Rect.NOTHING;
        }
        let stroke_w: f32 = 0.0;
        switch (_.stroke_kind) {
            .Inside, .Outside => stroke_w = _.stroke.width,
            .Middle => stroke_w = _.stroke.width * 0.5,
        }
        return local.expand(stroke_w).rotateBb(Rot2.fromAngle(_.angle));
    }

    fn localBoundingRect(): Rect {
        let rect = Rect.NOTHING;
        if (_.points.items.len < 2) return rect;
        for (i of 0..( _.points.items.len - 1 )) {
            const left = _.points.items[i];
            const right = _.points.items[i + 1];
            if (left.isValid() && right.isValid() && left.x < right.x) {
                rect.extendWith(pos2(left.x, left.y.min));
                rect.extendWith(pos2(left.x, left.y.max));
                rect.extendWith(pos2(right.x, right.y.min));
                rect.extendWith(pos2(right.x, right.y.max));
            }
        }
        return rect;
    }

    pub fn eq(other: *const BandShape): bool {
        if (!_.fill.eql(other.fill) || !_.stroke.eq(other.stroke) || _.stroke_kind != other.stroke_kind || _.angle != other.angle) {
            return false;
        }
        if (_.points.items.len != other.points.items.len) return false;
        for (i of 0.._.points.items.len) {
            if (!_.points.items[i].eq(other.points.items[i])) return false;
        }
        return true;
    }
}
