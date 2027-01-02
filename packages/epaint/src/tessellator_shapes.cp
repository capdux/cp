// packages/epaint/src/tessellator_shapes.cp — Tessellator struct & full shape-to-mesh tessellation pipeline (epaint::tessellator)
const std = @import("std");
import {
    Pos2,
    pos2,
    Rect,
    Rot2,
    TSTransform,
    Vec2,
    vec2,
    roundPosToPixels,
} from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { CornerRadiusF32 } from "./corner_radius_f32.cp";
import { RoundedRect } from "./rounded_rect.cp";
import { Mesh, TextureId, Vertex, WHITE_UV } from "./mesh.cp";
import { PathStroke, Stroke, StrokeKind } from "./stroke.cp";
import { PreparedDisc } from "./texture_atlas.cp";
import { CircleShape } from "./shapes/circle_shape.cp";
import { EllipseShape } from "./shapes/ellipse_shape.cp";
import { RectShape } from "./shapes/rect_shape.cp";
import { PathShape } from "./shapes/path_shape.cp";
import { BandShape } from "./shapes/band_shape.cp";
import { CubicBezierShape, QuadraticBezierShape } from "./shapes/bezier_shape.cp";
import { TextShape } from "./shapes/text_shape.cp";
import { Shape, ClippedShape, ClippedPrimitive, Primitive } from "./shapes/shape.cp";
import {
    TessellationOptions,
    Path,
    PathType,
    roundedRectanglePath,
} from "./tessellator_core.cp";
import {
    fillClosedPath,
    fillClosedPathWithUv,
    strokePath,
    strokeAndFillPath,
} from "./tessellator_path.cp";
import { OwnedList } from "./util.cp";

/// Converts high-level 2D `Shape`s into GPU-ready textured triangle `Mesh`es.
pub struct Tessellator {
    pixels_per_point: f32 = 1.0,
    options: TessellationOptions = TessellationOptions.default(),
    font_tex_size: [2]usize = [1024, 32],
    prepared_discs: OwnedList<PreparedDisc> = OwnedList<PreparedDisc>.init(),
    /// Feathering width in logical points (`0.0` when disabled).
    feathering: f32 = 1.0,
    /// Active culling clip rectangle.
    clip_rect: Rect = Rect.EVERYTHING,
    scratchpad_points: OwnedList<Pos2> = OwnedList<Pos2>.init(),
    scratchpad_path: Path = Path.default(),

    /// Create a new `Tessellator`.
    pub static fn new(
        alloc: std.mem.Allocator,
        pixels_per_point: f32,
        opts: TessellationOptions,
        font_tex_size: [2]usize,
        discs: []const PreparedDisc,
    ): Tessellator! {
        let discs_copy = OwnedList<PreparedDisc>.init();
        errdefer discs_copy.deinit(alloc);
        discs_copy.appendSlice(alloc, discs)?;

        const feather = if (opts.feathering && pixels_per_point > 0.0)
            opts.feathering_size_in_pixels / pixels_per_point
        else
            0.0;

        return Tessellator{
            pixels_per_point: pixels_per_point,
            options: opts,
            font_tex_size: font_tex_size,
            prepared_discs: discs_copy,
            feathering: feather,
            clip_rect: Rect.EVERYTHING,
            scratchpad_points: OwnedList<Pos2>.init(),
            scratchpad_path: Path.default(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.prepared_discs.deinit(alloc);
        _.scratchpad_points.deinit(alloc);
        _.scratchpad_path.deinit(alloc);
    }

    pub fn setClipRect(*_, clip_rect: Rect) {
        _.clip_rect = clip_rect;
    }

    /// Tessellate a slice of `ClippedShape`s into batched `ClippedPrimitive`s.
    pub fn tessellateShapes(
        *_,
        alloc: std.mem.Allocator,
        shapes: []const ClippedShape,
    ): OwnedList<ClippedPrimitive>! {
        let out = OwnedList<ClippedPrimitive>.init();
        errdefer {
            for (*p of out.items) p.deinit(alloc);
            out.deinit(alloc);
        }

        for (cs of shapes) {
            _.tessellateClippedShape(alloc, &cs, &out)?;
        }
        return out;
    }

    /// Tessellate a single `ClippedShape` and append/merge into `out_primitives`.
    pub fn tessellateClippedShape(
        *_,
        alloc: std.mem.Allocator,
        cs: *const ClippedShape,
        out_primitives: *OwnedList<ClippedPrimitive>,
    ): ! {
        const clip_rect = if (_.options.debug_ignore_clip_rects) Rect.EVERYTHING else cs.clip_rect;
        if (!clip_rect.isPositive() || !cs.transform_after_tessellation.isValid()) {
            return;
        }

        switch (cs.shape) {
            .Noop => { return; },
            .Vec list => {
                for (sub of list.items) {
                    const sub_cs = ClippedShape{
                        clip_rect: clip_rect,
                        shape: sub,
                        transform_after_tessellation: cs.transform_after_tessellation,
                    };
                    _.tessellateClippedShape(alloc, &sub_cs, out_primitives)?;
                }
                return;
            },
            .Callback cb => {
                out_primitives.append(alloc, ClippedPrimitive{
                    clip_rect: clip_rect,
                    primitive: Primitive{ Callback: cb },
                })?;
                return;
            },
            .Clear r => {
                out_primitives.append(alloc, ClippedPrimitive{
                    clip_rect: clip_rect,
                    primitive: Primitive{ Clear: r },
                })?;
                return;
            },
            else => {},
        }

        const tex_id = cs.shape.textureId();
        const xform = cs.transform_after_tessellation;
        const has_post_xform = !xform.eq(TSTransform.IDENTITY);

        // Reuse the last mesh primitive if clip_rect and texture_id match and no post-transform is needed.
        let can_merge = false;
        if (!has_post_xform && out_primitives.items.len > 0) {
            const last_idx = out_primitives.items.len - 1;
            if (out_primitives.items[last_idx].clip_rect.eq(clip_rect)) {
                switch (out_primitives.items[last_idx].primitive) {
                    .Mesh m => {
                        if (m.texture_id.eq(tex_id)) {
                            can_merge = true;
                        }
                    },
                    else => {},
                }
            }
        }

        _.clip_rect = if (has_post_xform) xform.inverseMulRect(clip_rect) else clip_rect;

        if (can_merge) {
            const last_idx = out_primitives.items.len - 1;
            switch (out_primitives.items[last_idx].primitive) {
                .Mesh *m => {
                    _.tessellateShape(alloc, &cs.shape, m)?;
                },
                else => {},
            }
        } else {
            let mesh = Mesh.withTexture(tex_id);
            errdefer mesh.deinit(alloc);
            _.tessellateShape(alloc, &cs.shape, &mesh)?;
            if (!mesh.isEmpty()) {
                if (has_post_xform) {
                    mesh.transform(xform);
                }
                out_primitives.append(alloc, ClippedPrimitive{
                    clip_rect: clip_rect,
                    primitive: Primitive{ Mesh: mesh },
                })?;
            } else {
                mesh.deinit(alloc);
            }
        }

        if (_.options.debug_paint_clip_rects) {
            let dbg = Mesh.default();
            errdefer dbg.deinit(alloc);
            const dbg_rect = RectShape.stroked(
                clip_rect,
                .{ nw: 0, ne: 0, sw: 0, se: 0 },
                Stroke.new(1.0, Color32.fromRgb(255, 0, 255)),
                .Inside,
            );
            _.clip_rect = Rect.EVERYTHING;
            _.tessellateRect(alloc, dbg_rect, &dbg)?;
            if (!dbg.isEmpty()) {
                out_primitives.append(alloc, ClippedPrimitive{
                    clip_rect: Rect.EVERYTHING,
                    primitive: Primitive{ Mesh: dbg },
                })?;
            } else {
                dbg.deinit(alloc);
            }
        }
    }

    /// Dispatch a single `Shape` into `out` mesh.
    pub fn tessellateShape(*_, alloc: std.mem.Allocator, shape: &Shape, out: *Mesh): ! {
        switch (shape.*) {
            .Noop, .Callback, .Clear => {},
            .Vec list => {
                for (s of list.items) {
                    _.tessellateShape(alloc, &s, out)?;
                }
            },
            .Circle c => _.tessellateCircle(alloc, c, out)?,
            .Ellipse e => _.tessellateEllipse(alloc, e, out)?,
            .LineSegment l => _.tessellateLine(alloc, l.points, l.stroke, out)?,
            .Path p => _.tessellatePath(alloc, &p, out)?,
            .Band b => _.tessellateBand(alloc, &b, out)?,
            .Rect r => _.tessellateRect(alloc, r, out)?,
            .Text t => _.tessellateText(alloc, &t, out)?,
            .Mesh m => _.tessellateMesh(alloc, &m, out)?,
            .QuadraticBezier q => _.tessellateQuadraticBezier(alloc, q, out)?,
            .CubicBezier c => _.tessellateCubicBezier(alloc, c, out)?,
        }
    }

    /// Tessellate a `CircleShape` (uses pre-rasterized disc from font atlas for small filled circles when available).
    pub fn tessellateCircle(*_, alloc: std.mem.Allocator, circle: CircleShape, out: *Mesh): ! {
        if (circle.radius <= 0.0) return;
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(circle.visualBoundingRect())) {
            return;
        }

        // Fast path: small filled circle with no stroke -> pre-rasterized disc quad.
        if (_.options.prerasterized_discs
            && circle.stroke.isEmpty()
            && !circle.fill.eql(Color32.TRANSPARENT)
            && out.texture_id.eq(TextureId.default())
            && _.prepared_discs.items.len > 0)
        {
            const radius_px = circle.radius * _.pixels_per_point;
            for (disc of _.prepared_discs.items) {
                if (radius_px <= disc.r * 1.15) {
                    const scale = radius_px / disc.r;
                    const half_w = 0.5 * disc.w * scale / _.pixels_per_point;
                    const quad = Rect.fromCenterSize(circle.center, Vec2.splat(2.0 * half_w));
                    out.addRectWithUv(alloc, quad, disc.uv, circle.fill)?;
                    return;
                }
            }
        }

        _.scratchpad_path.clear();
        _.scratchpad_path.addCircle(alloc, circle.center, circle.radius)?;
        strokeAndFillPath(
            alloc,
            _.feathering,
            _.scratchpad_path.points.items,
            .Closed,
            PathStroke.fromStroke(circle.stroke),
            circle.fill,
            out,
        )?;
    }

    /// Tessellate an `EllipseShape` with optional rotation.
    pub fn tessellateEllipse(*_, alloc: std.mem.Allocator, ellipse: EllipseShape, out: *Mesh): ! {
        if (ellipse.radius.x <= 0.0 || ellipse.radius.y <= 0.0) return;
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(ellipse.visualBoundingRect())) {
            return;
        }

        const max_r = @max(ellipse.radius.x, ellipse.radius.y);
        const segs: usize = if (max_r <= 4.0) 16 else if (max_r < 20.0) 32 else 64;
        const rot = Rot2.fromAngle(ellipse.angle);
        const tau: f32 = 2.0 * std.math.pi;

        _.scratchpad_points.clearRetainingCapacity();
        _.scratchpad_points.ensureUnusedCapacity(alloc, segs)?;
        for (i of 0..segs) {
            const a = tau * f32(i) / f32(segs);
            const local = vec2(ellipse.radius.x * @cos(a), ellipse.radius.y * @sin(a));
            _.scratchpad_points.appendAssumeCapacity(ellipse.center.addVec(rot.mulVec(local)));
        }

        _.scratchpad_path.clear();
        _.scratchpad_path.addLineLoop(alloc, _.scratchpad_points.items)?;
        strokeAndFillPath(
            alloc,
            _.feathering,
            _.scratchpad_path.points.items,
            .Closed,
            PathStroke.fromStroke(ellipse.stroke),
            ellipse.fill,
            out,
        )?;
    }

    /// Tessellate a two-point line segment with optional pixel rounding for horizontal/vertical lines.
    pub fn tessellateLine(*_, alloc: std.mem.Allocator, points_in: [2]Pos2, stroke_in: Stroke, out: *Mesh): ! {
        if (stroke_in.isEmpty()) return;
        let pts: [2]Pos2 = [points_in[0], points_in[1]];
        if (_.options.round_line_segments_to_pixels) {
            if (pts[0].x == pts[1].x) {
                let x = pts[0].x;
                stroke_in.roundCenterToPixel(_.pixels_per_point, &x);
                pts[0].x = x;
                pts[1].x = x;
            }
            if (pts[0].y == pts[1].y) {
                let y = pts[0].y;
                stroke_in.roundCenterToPixel(_.pixels_per_point, &y);
                pts[0].y = y;
                pts[1].y = y;
            }
        }
        _.scratchpad_path.clear();
        _.scratchpad_path.addLineSegment(alloc, pts)?;
        strokePath(alloc, _.feathering, _.scratchpad_path.points.items, .Open, PathStroke.fromStroke(stroke_in), out)?;
    }

    /// Tessellate a `RectShape` (supports corner radius, blur width, texture brush, stroke kind, and rotation).
    pub fn tessellateRect(*_, alloc: std.mem.Allocator, rect_shape: RectShape, out: *Mesh): ! {
        if (rect_shape.rect.isNegative()) return;
        if (rect_shape.fill.eql(Color32.TRANSPARENT) && rect_shape.stroke.isEmpty()) return;
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(rect_shape.visualBoundingRect())) {
            return;
        }

        let rect = rect_shape.rect;
        const should_round = rect_shape.round_to_pixels ?? _.options.round_rects_to_pixels;
        if (should_round && rect_shape.angle == 0.0) {
            rect_shape.stroke.roundRectToPixel(_.pixels_per_point, &rect);
        }

        const rr = RoundedRect.fromCornerRadius(rect, rect_shape.corner_radius);
        roundedRectanglePath(alloc, &_.scratchpad_points, rr)?;

        if (rect_shape.angle != 0.0) {
            const center = rect.center();
            const rot = Rot2.fromAngle(rect_shape.angle);
            for (*p of _.scratchpad_points.items) {
                p = center.addVec(rot.mulVec(p.subPos(center)));
            }
        }

        _.scratchpad_path.clear();
        _.scratchpad_path.addLineLoop(alloc, _.scratchpad_points.items)?;

        const effective_feather = @max(_.feathering, rect_shape.blur_width);
        const path_stroke = PathStroke.fromStroke(rect_shape.stroke).withKind(rect_shape.stroke_kind);

        if (brush := rect_shape.brush) {
            if (!brush.uv.eq(Rect.ZERO) && !rect_shape.fill.eql(Color32.TRANSPARENT)) {
                fillClosedPathWithUv(
                    alloc,
                    effective_feather,
                    _.scratchpad_path.points.items,
                    rect_shape.fill,
                    brush.fill_texture_id,
                    rect,
                    brush.uv,
                    out,
                )?;
                if (!path_stroke.isEmpty()) {
                    strokePath(alloc, effective_feather, _.scratchpad_path.points.items, .Closed, path_stroke, out)?;
                }
                return;
            }
        }

        strokeAndFillPath(
            alloc,
            effective_feather,
            _.scratchpad_path.points.items,
            .Closed,
            path_stroke,
            rect_shape.fill,
            out,
        )?;
    }

    /// Tessellate a `PathShape` (open polyline or closed convex polygon).
    pub fn tessellatePath(*_, alloc: std.mem.Allocator, path_shape: *const PathShape, out: *Mesh): ! {
        if (path_shape.points.items.len < 2) return;
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(path_shape.visualBoundingRect())) {
            return;
        }

        _.scratchpad_path.clear();
        if (path_shape.closed) {
            _.scratchpad_path.addLineLoop(alloc, path_shape.points.items)?;
            strokeAndFillPath(
                alloc,
                _.feathering,
                _.scratchpad_path.points.items,
                .Closed,
                path_shape.stroke,
                path_shape.fill,
                out,
            )?;
        } else {
            _.scratchpad_path.addOpenPoints(alloc, path_shape.points.items)?;
            strokePath(alloc, _.feathering, _.scratchpad_path.points.items, .Open, path_shape.stroke, out)?;
        }
    }

    /// Tessellate a varying-width `BandShape`.
    pub fn tessellateBand(*_, alloc: std.mem.Allocator, band: *const BandShape, out: *Mesh): ! {
        if (band.points.items.len < 2) return;
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(band.visualBoundingRect())) {
            return;
        }

        const rot = Rot2.fromAngle(band.angle);

        // Build closed perimeter polygon: top edge left-to-right, then bottom edge right-to-left.
        _.scratchpad_points.clearRetainingCapacity();
        _.scratchpad_points.ensureUnusedCapacity(alloc, band.points.items.len * 2)?;

        for (pt of band.points.items) {
            if (!pt.isValid()) continue;
            const p = Pos2.fromVec2(rot.mulVec(vec2(pt.x, pt.y.min)));
            _.scratchpad_points.appendAssumeCapacity(p);
        }
        let i: usize = band.points.items.len;
        while (i > 0) {
            i -= 1;
            const pt = band.points.items[i];
            if (!pt.isValid()) continue;
            const p = Pos2.fromVec2(rot.mulVec(vec2(pt.x, pt.y.max)));
            _.scratchpad_points.appendAssumeCapacity(p);
        }

        if (_.scratchpad_points.items.len < 3) return;
        _.scratchpad_path.clear();
        _.scratchpad_path.addLineLoop(alloc, _.scratchpad_points.items)?;
        const ps = PathStroke.fromStroke(band.stroke).withKind(band.stroke_kind);
        strokeAndFillPath(alloc, _.feathering, _.scratchpad_path.points.items, .Closed, ps, band.fill, out)?;
    }

    /// Tessellate a `QuadraticBezierShape` by flattening to a polyline.
    pub fn tessellateQuadraticBezier(*_, alloc: std.mem.Allocator, bezier: QuadraticBezierShape, out: *Mesh): ! {
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(bezier.visualBoundingRect())) {
            return;
        }
        let ps = bezier.toPathShape(alloc, _.options.bezier_tolerance)?;
        defer ps.deinit(alloc);
        _.tessellatePath(alloc, &ps, out)?;
    }

    /// Tessellate a `CubicBezierShape` by flattening (and splitting at baseline crossings if closed).
    pub fn tessellateCubicBezier(*_, alloc: std.mem.Allocator, bezier: CubicBezierShape, out: *Mesh): ! {
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(bezier.visualBoundingRect())) {
            return;
        }
        let shapes = bezier.toPathShapes(alloc, _.options.bezier_tolerance, _.options.epsilon)?;
        defer {
            for (*s of shapes.items) s.deinit(alloc);
            shapes.deinit(alloc);
        }
        for (s of shapes.items) {
            _.tessellatePath(alloc, &s, out)?;
        }
    }

    /// Tessellate a `TextShape` by copying each row mesh, normalizing texel UVs, applying color overrides, opacity, and rotation.
    pub fn tessellateText(*_, alloc: std.mem.Allocator, text_shape: *const TextShape, out: *Mesh): ! {
        if (text_shape.galley.rows.items.len == 0) return;
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(text_shape.visualBoundingRect())) {
            return;
        }

        const inv_w = if (_.font_tex_size[0] > 0) 1.0 / f32(_.font_tex_size[0]) else 1.0;
        const inv_h = if (_.font_tex_size[1] > 0) 1.0 / f32(_.font_tex_size[1]) else 1.0;
        const rot = Rot2.fromAngle(text_shape.angle);
        const has_rot = text_shape.angle != 0.0;
        const base_pos = if (_.options.round_text_to_pixels && !has_rot)
            roundPosToPixels(text_shape.pos, _.pixels_per_point)
        else
            text_shape.pos;

        for (pr of text_shape.galley.rows.items) {
            const row_mesh = pr.row.visuals.mesh;
            if (row_mesh.isEmpty()) continue;

            const v_offset: u32 = u32(out.vertices.items.len);
            out.indices.ensureUnusedCapacity(alloc, row_mesh.indices.items.len)?;
            for (idx of row_mesh.indices.items) {
                out.indices.appendAssumeCapacity(idx + v_offset);
            }

            out.vertices.ensureUnusedCapacity(alloc, row_mesh.vertices.items.len)?;
            const gv_range = pr.row.visuals.glyph_vertex_range;

            for (vi of 0..row_mesh.vertices.items.len) {
                let v = row_mesh.vertices.items[vi];
                const rel = pr.pos.toVec2().add(v.pos.toVec2());
                v.pos = if (has_rot) base_pos.addVec(rot.mulVec(rel)) else base_pos.addVec(rel);

                // Normalize non-WHITE_UV texel coordinates to [0, 1].
                if (!v.uv.eq(WHITE_UV)) {
                    v.uv = pos2(v.uv.x * inv_w, v.uv.y * inv_h);
                }

                // Apply fallback/override color and opacity factor.
                if (v.color.eql(Color32.PLACEHOLDER)) {
                    v.color = text_shape.fallback_color;
                }
                if (vi >= gv_range.start && vi < gv_range.end) {
                    if (ov := text_shape.override_text_color) {
                        v.color = ov;
                    }
                }
                if (text_shape.opacity_factor != 1.0) {
                    v.color = v.color.gammaMultiply(text_shape.opacity_factor);
                }

                out.vertices.appendAssumeCapacity(v);
            }
        }

        if (!text_shape.underline.isEmpty()) {
            const r = text_shape.galley.rect.translate(base_pos.toVec2());
            const ul_pts: [2]Pos2 = [r.leftBottom(), r.rightBottom()];
            _.tessellateLine(alloc, ul_pts, text_shape.underline, out)?;
        }

        if (_.options.debug_paint_text_rects) {
            const dbg = RectShape.stroked(
                text_shape.visualBoundingRect(),
                .{ nw: 0, ne: 0, sw: 0, se: 0 },
                Stroke.new(1.0, Color32.GREEN),
                .Outside,
            );
            _.tessellateRect(alloc, dbg, out)?;
        }
    }

    /// Append a raw `Mesh` into `out` if its bounds intersect `clip_rect`.
    pub fn tessellateMesh(*_, alloc: std.mem.Allocator, mesh: *const Mesh, out: *Mesh): ! {
        if (mesh.isEmpty()) return;
        if (_.options.coarse_tessellation_culling && !_.clip_rect.intersects(mesh.calcBounds())) {
            return;
        }
        out.appendRef(alloc, mesh)?;
    }
}
