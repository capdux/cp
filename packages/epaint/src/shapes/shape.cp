// packages/epaint/src/shapes/shape.cp — Shape, ClippedShape, ClippedPrimitive, Primitive (epaint::shapes::shape)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Align2, Pos2, pos2, Rangef, Rect, Rot2, TSTransform, Vec2 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { CornerRadius } from "../corner_radius.cp";
import { Direction } from "../direction.cp";
import { Mesh, TextureId, Vertex } from "../mesh.cp";
import { PathStroke, Stroke, StrokeKind } from "../stroke.cp";
import { FontId } from "../text/font_id.cp";
import { FontsView } from "../text/fonts.cp";
import { Galley } from "../text/galley.cp";
import { CircleShape } from "./circle_shape.cp";
import { EllipseShape } from "./ellipse_shape.cp";
import { RectShape } from "./rect_shape.cp";
import { PathShape } from "./path_shape.cp";
import { BandShape } from "./band_shape.cp";
import { CubicBezierShape, QuadraticBezierShape } from "./bezier_shape.cp";
import { PaintCallback } from "./paint_callback.cp";
import { TextShape } from "./text_shape.cp";

/// Line segment payload for `Shape.LineSegment`.
pub struct LineSegmentShape {
    points: [2]Pos2 = [Pos2.ZERO, Pos2.ZERO],
    stroke: Stroke = Stroke.NONE,
}

/// A 2D paint primitive in logical screen-space points.
pub enum Shape {
    /// Paint nothing (useful placeholder).
    Noop,
    /// Recursively nested shapes.
    Vec(std.ArrayListUnmanaged(Shape)),
    /// Circle with optional fill and stroke.
    Circle(CircleShape),
    /// Ellipse with optional fill, stroke, and rotation.
    Ellipse(EllipseShape),
    /// Line between two points.
    LineSegment(LineSegmentShape),
    /// Polyline or closed convex polygon.
    Path(PathShape),
    /// Varying-width band along an axis.
    Band(BandShape),
    /// Rectangle with optional rounded corners, stroke, blur, brush, and rotation.
    Rect(RectShape),
    /// Laid-out text.
    Text(TextShape),
    /// General triangle mesh.
    Mesh(Mesh),
    /// Quadratic Bézier curve.
    QuadraticBezier(QuadraticBezierShape),
    /// Cubic Bézier curve.
    CubicBezier(CubicBezierShape),
    /// Backend-specific custom paint callback.
    Callback(PaintCallback),
    /// Clear a rect to transparent black without blending.
    Clear(Rect),

    /// Release heap memory owned by this shape (paths, bands, text galleys, meshes, nested vecs).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_) {
            .Vec *list => {
                for (*s of list.items) s.deinit(alloc);
                list.deinit(alloc);
            },
            .Path *p => p.deinit(alloc),
            .Band *b => b.deinit(alloc),
            .Text *t => t.deinit(alloc),
            .Mesh *m => m.deinit(alloc),
            else => {},
        }
    }

    /// Deep-clone this shape.
    pub fn clone(alloc: std.mem.Allocator): Shape! {
        switch (_) {
            .Noop => return .Noop,
            .Vec list => {
                let out = ManagedVec<Shape>.init(alloc);
                errdefer {
                    for (*s of out.items) s.deinit(alloc);
                    out.deinit();
                }
                out.reserve(list.items.len)?;
                for (s of list.items) {
                    out.appendAssumeCapacity(s.clone(alloc)?);
                }
                return Shape{ Vec: out };
            },
            .Circle c => return Shape{ Circle: c },
            .Ellipse e => return Shape{ Ellipse: e },
            .LineSegment l => return Shape{ LineSegment: l },
            .Path p => return Shape{ Path: p.clone(alloc)? },
            .Band b => return Shape{ Band: b.clone(alloc)? },
            .Rect r => return Shape{ Rect: r },
            .Text t => return Shape{ Text: t.clone(alloc)? },
            .Mesh m => return Shape{ Mesh: m.clone(alloc)? },
            .QuadraticBezier q => return Shape{ QuadraticBezier: q },
            .CubicBezier c => return Shape{ CubicBezier: c },
            .Callback cb => return Shape{ Callback: cb },
            .Clear r => return Shape{ Clear: r },
        }
    }

    // ------------------------------------------------------------------------
    // Constructors
    // ------------------------------------------------------------------------

    pub static fn lineSegment(points: [2]Pos2, stroke_in: Stroke): Shape {
        return Shape{ LineSegment: LineSegmentShape{ points: points, stroke: stroke_in } };
    }

    pub static fn hline(x: Rangef, y: f32, stroke_in: Stroke): Shape {
        return Shape.lineSegment([pos2(x.min, y), pos2(x.max, y)], stroke_in);
    }

    pub static fn vline(x: f32, y: Rangef, stroke_in: Stroke): Shape {
        return Shape.lineSegment([pos2(x, y.min), pos2(x, y.max)], stroke_in);
    }

    pub static fn line(alloc: std.mem.Allocator, pts: []const Pos2, stroke_in: PathStroke): Shape! {
        return Shape{ Path: PathShape.line(alloc, pts, stroke_in)? };
    }

    pub static fn closedLine(alloc: std.mem.Allocator, pts: []const Pos2, stroke_in: PathStroke): Shape! {
        return Shape{ Path: PathShape.closedLine(alloc, pts, stroke_in)? };
    }

    pub static fn convexPolygon(alloc: std.mem.Allocator, pts: []const Pos2, fill_color: Color32, stroke_in: PathStroke): Shape! {
        return Shape{ Path: PathShape.convexPolygon(alloc, pts, fill_color, stroke_in)? };
    }

    /// Filled triangle inscribed in `rect`, pointing down at `rotation == 0`.
    pub static fn rotatedTriangle(alloc: std.mem.Allocator, rect: Rect, rotation: f32, fill_color: Color32): Shape! {
        const rot = Rot2.fromAngle(rotation);
        const center = rect.center();
        const raw: [3]Pos2 = [rect.leftTop(), rect.rightTop(), rect.centerBottom()];
        let pts: [3]Pos2 = undefined;
        for (i of 0..3) {
            pts[i] = center.addVec(rot.mulVec(raw[i].subPos(center)));
        }
        return Shape.convexPolygon(alloc, &pts, fill_color, PathStroke.NONE);
    }

    pub static fn circleFilled(center: Pos2, radius: f32, fill_color: Color32): Shape {
        return Shape{ Circle: CircleShape.filled(center, radius, fill_color) };
    }

    pub static fn circleStroke(center: Pos2, radius: f32, stroke_in: Stroke): Shape {
        return Shape{ Circle: CircleShape.stroked(center, radius, stroke_in) };
    }

    pub static fn ellipseFilled(center: Pos2, radius: Vec2, fill_color: Color32): Shape {
        return Shape{ Ellipse: EllipseShape.filled(center, radius, fill_color) };
    }

    pub static fn ellipseStroke(center: Pos2, radius: Vec2, stroke_in: Stroke): Shape {
        return Shape{ Ellipse: EllipseShape.stroked(center, radius, stroke_in) };
    }

    pub static fn rectFilled(rect: Rect, corner_radius: CornerRadius, fill_color: Color32): Shape {
        return Shape{ Rect: RectShape.filled(rect, corner_radius, fill_color) };
    }

    pub static fn rectStroke(rect: Rect, corner_radius: CornerRadius, stroke_in: Stroke, kind: StrokeKind): Shape {
        return Shape{ Rect: RectShape.stroked(rect, corner_radius, stroke_in, kind) };
    }

    /// Paint a two-color linear gradient rectangle along `dir`.
    pub static fn gradientRect(alloc: std.mem.Allocator, rect: Rect, dir: Direction, from_c: Color32, to_c: Color32): Shape! {
        let lt = from_c;
        let rt = from_c;
        let lb = to_c;
        let rb = to_c;
        switch (dir) {
            .TopDown => { lt = from_c; rt = from_c; lb = to_c; rb = to_c; },
            .BottomUp => { lt = to_c; rt = to_c; lb = from_c; rb = from_c; },
            .LeftToRight => { lt = from_c; rt = to_c; lb = from_c; rb = to_c; },
            .RightToLeft => { lt = to_c; rt = from_c; lb = to_c; rb = from_c; },
        }
        let m = Mesh.default();
        errdefer m.deinit(alloc);
        m.addTriangle(alloc, 0, 1, 2)?;
        m.addTriangle(alloc, 2, 1, 3)?;
        m.addVertex(alloc, Vertex.untextured(rect.leftTop(), lt))?;
        m.addVertex(alloc, Vertex.untextured(rect.rightTop(), rt))?;
        m.addVertex(alloc, Vertex.untextured(rect.leftBottom(), lb))?;
        m.addVertex(alloc, Vertex.untextured(rect.rightBottom(), rb))?;
        return Shape{ Mesh: m };
    }

    /// Lay out and wrap single-line text at `pos` anchored by `anchor`.
    pub static fn text(
        alloc: std.mem.Allocator,
        fonts: *FontsView,
        pos: Pos2,
        anchor: Align2,
        text_in: []const u8,
        font_id: FontId,
        color: Color32,
    ): Shape! {
        const g_ptr = fonts.layoutNoWrap(alloc, text_in, font_id, color)?;
        const g_clone = g_ptr.clone(alloc)?;
        const r = anchor.anchorSize(pos, g_clone.size());
        return Shape.galley(r.min, g_clone, color);
    }

    pub static fn galley(pos: Pos2, g: Galley, fallback_color: Color32): Shape {
        return Shape{ Text: TextShape.new(pos, g, fallback_color) };
    }

    pub static fn galleyWithOverrideTextColor(pos: Pos2, g: Galley, text_color: Color32): Shape {
        let ts = TextShape.new(pos, g, text_color);
        ts.withOverrideTextColor(text_color);
        return Shape{ Text: ts };
    }

    pub static fn mesh(m: Mesh): Shape {
        return Shape{ Mesh: m };
    }

    pub static fn image(alloc: std.mem.Allocator, texture_id: TextureId, rect: Rect, uv: Rect, tint: Color32): Shape! {
        let m = Mesh.withTexture(texture_id);
        errdefer m.deinit(alloc);
        m.addRectWithUv(alloc, rect, uv, tint)?;
        return Shape{ Mesh: m };
    }

    /// Turn a polyline into equally spaced filled dots.
    pub static fn dottedLine(
        alloc: std.mem.Allocator,
        path: []const Pos2,
        color: Color32,
        spacing: f32,
        radius: f32,
    ): std.ArrayListUnmanaged(Shape)! {
        let shapes: std.ArrayListUnmanaged(Shape) = .empty;
        errdefer shapes.deinit(alloc);
        if (path.len < 2 || spacing <= 0.0) return shapes;

        let pos_on_seg: f32 = 0.0;
        for (i of 0..(path.len - 1)) {
            const start = path[i];
            const end = path[i + 1];
            const vec = end.subPos(start);
            const seg_len = vec.length();
            if (seg_len > 0.0) {
                while (pos_on_seg < seg_len) {
                    const pt = start.addVec(vec.scale(pos_on_seg / seg_len));
                    shapes.append(alloc, Shape.circleFilled(pt, radius, color))?;
                    pos_on_seg += spacing;
                }
            }
            pos_on_seg -= seg_len;
        }
        return shapes;
    }

    /// Turn a polyline into dashed line segments.
    pub static fn dashedLine(
        alloc: std.mem.Allocator,
        path: []const Pos2,
        stroke_in: Stroke,
        dash_length: f32,
        gap_length: f32,
    ): std.ArrayListUnmanaged(Shape)! {
        const dashes: [1]f32 = [dash_length];
        const gaps: [1]f32 = [gap_length];
        return Shape.dashedLineWithOffset(alloc, path, stroke_in, &dashes, &gaps, 0.0);
    }

    /// Turn a polyline into dashes with custom pattern and starting offset.
    pub static fn dashedLineWithOffset(
        alloc: std.mem.Allocator,
        path: []const Pos2,
        stroke_in: Stroke,
        dash_lengths: []const f32,
        gap_lengths: []const f32,
        dash_offset: f32,
    ): std.ArrayListUnmanaged(Shape)! {
        let shapes: std.ArrayListUnmanaged(Shape) = .empty;
        errdefer shapes.deinit(alloc);
        if (path.len < 2 || dash_lengths.len == 0 || dash_lengths.len != gap_lengths.len) {
            return shapes;
        }

        let pos_on_seg: f32 = dash_offset;
        let drawing_dash = false;
        let step: usize = 0;
        const steps = dash_lengths.len;

        for (i of 0..(path.len - 1)) {
            const start = path[i];
            const end = path[i + 1];
            const vec = end.subPos(start);
            const seg_len = vec.length();
            let start_pt = start;

            if (seg_len > 0.0) {
                while (pos_on_seg < seg_len) {
                    const new_pt = start.addVec(vec.scale(pos_on_seg / seg_len));
                    if (drawing_dash) {
                        shapes.append(alloc, Shape.lineSegment([start_pt, new_pt], stroke_in))?;
                        pos_on_seg += gap_lengths[step];
                        step = (step + 1) % steps;
                    } else {
                        start_pt = new_pt;
                        pos_on_seg += dash_lengths[step];
                    }
                    drawing_dash = !drawing_dash;
                }
                if (drawing_dash) {
                    shapes.append(alloc, Shape.lineSegment([start_pt, end], stroke_in))?;
                }
            }
            pos_on_seg -= seg_len;
        }
        return shapes;
    }

    // ------------------------------------------------------------------------
    // Inspection and transforms
    // ------------------------------------------------------------------------

    pub fn visualBoundingRect(): Rect {
        switch (_) {
            .Noop => return Rect.NOTHING,
            .Vec list => {
                let r = Rect.NOTHING;
                for (s of list.items) {
                    r = r.unionWith(s.visualBoundingRect());
                }
                return r;
            },
            .Circle c => return c.visualBoundingRect(),
            .Ellipse e => return e.visualBoundingRect(),
            .LineSegment l => {
                if (l.stroke.isEmpty()) return Rect.NOTHING;
                return Rect.fromTwoPos(l.points[0], l.points[1]).expand(l.stroke.width * 0.5);
            },
            .Path p => return p.visualBoundingRect(),
            .Band b => return b.visualBoundingRect(),
            .Rect r => return r.visualBoundingRect(),
            .Text t => return t.visualBoundingRect(),
            .Mesh m => return m.calcBounds(),
            .QuadraticBezier q => return q.visualBoundingRect(),
            .CubicBezier c => return c.visualBoundingRect(),
            .Callback cb => return cb.rect,
            .Clear r => return r,
        }
    }

    pub fn textureId(): TextureId {
        switch (_) {
            .Mesh m => return m.texture_id,
            .Rect r => return r.fillTextureId(),
            else => return TextureId.default(),
        }
    }

    pub fn scale(*_, factor: f32) {
        _.transform(TSTransform.fromScaling(factor));
    }

    pub fn translate(*_, delta: Vec2) {
        _.transform(TSTransform.fromTranslation(delta));
    }

    pub fn transform(*_, xform: TSTransform) {
        switch (*_) {
            .Noop => {},
            .Vec *list => {
                for (*s of list.items) s.transform(xform);
            },
            .Circle *c => {
                c.center = xform.mulPos(c.center);
                c.radius *= xform.scaling;
                c.stroke.width *= xform.scaling;
            },
            .Ellipse *e => {
                e.center = xform.mulPos(e.center);
                e.radius = e.radius.scale(xform.scaling);
                e.stroke.width *= xform.scaling;
            },
            .LineSegment *l => {
                l.points[0] = xform.mulPos(l.points[0]);
                l.points[1] = xform.mulPos(l.points[1]);
                l.stroke.width *= xform.scaling;
            },
            .Path *p => {
                for (*pt of p.points.items) pt.* = xform.mulPos(pt.*);
                p.stroke.width *= xform.scaling;
            },
            .Band *b => b.transform(xform),
            .Rect *r => {
                r.rect = xform.mulRect(r.rect);
                r.corner_radius.mulAssign(xform.scaling);
                r.stroke.width *= xform.scaling;
                r.blur_width *= xform.scaling;
            },
            .Text *t => t.transform(xform),
            .Mesh *m => m.transform(xform),
            .QuadraticBezier *q => {
                for (i of 0..3) q.points[i] = xform.mulPos(q.points[i]);
                q.stroke.width *= xform.scaling;
            },
            .CubicBezier *c => {
                for (i of 0..4) c.points[i] = xform.mulPos(c.points[i]);
                c.stroke.width *= xform.scaling;
            },
            .Callback *cb => {
                cb.rect = xform.mulRect(cb.rect);
            },
            .Clear *r => {
                r.* = xform.mulRect(r.*);
            },
        }
    }
}

/// A `Shape` paired with its scissor clip rectangle and optional post-tessellation transform.
pub struct ClippedShape {
    clip_rect: Rect = Rect.EVERYTHING,
    shape: Shape = .Noop,
    transform_after_tessellation: TSTransform = TSTransform.IDENTITY,

    pub static fn new(clip_rect: Rect, shape: Shape): ClippedShape {
        return ClippedShape{
            clip_rect: clip_rect,
            shape: shape,
            transform_after_tessellation: TSTransform.IDENTITY,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.shape.deinit(alloc);
    }

    pub fn transform(*_, xform: TSTransform) {
        _.clip_rect = xform.mulRect(_.clip_rect);
        if (_.transform_after_tessellation.eq(TSTransform.IDENTITY)) {
            _.shape.transform(xform);
        } else {
            _.transform_after_tessellation = xform.mulTransform(_.transform_after_tessellation);
        }
    }
}

/// A rendering primitive: a `Mesh`, a `PaintCallback`, or a `Clear` rect.
pub enum Primitive {
    Mesh(Mesh),
    Callback(PaintCallback),
    Clear(Rect),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_) {
            .Mesh *m => m.deinit(alloc),
            else => {},
        }
    }
}

/// A tessellated `Primitive` paired with its scissor clip rectangle.
pub struct ClippedPrimitive {
    clip_rect: Rect = Rect.EVERYTHING,
    primitive: Primitive = Primitive{ Clear: Rect.ZERO },

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.primitive.deinit(alloc);
    }
}
