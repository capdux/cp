// packages/epaint/src/tessellator_path.cp — Path filling, stroking, AA feathering, and UV fill tessellation (epaint::tessellator)
const std = @import("std");
import { Pos2, Rect, Vec2 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { ColorMode } from "./color.cp";
import { Mesh, TextureId, Vertex } from "./mesh.cp";
import { PathStroke, StrokeKind } from "./stroke.cp";
import { PathPoint, PathType, ensureClockwise } from "./tessellator_core.cp";

/// Callback signature mapping a logical vertex position to a UV texture coordinate.
pub type UvFromPosFn = fn (pos: Pos2, ctx: Rect, uv_rect: Rect) Pos2;

/// Default linear UV mapper from `rect` to `uv_rect`.
pub fn linearUvFromPos(pos: Pos2, rect: Rect, uv_rect: Rect): Pos2 {
    const w = rect.width();
    const h = rect.height();
    const u = if (w > 0.0) (pos.x - rect.min.x) / w else 0.0;
    const v = if (h > 0.0) (pos.y - rect.min.y) / h else 0.0;
    return uv_rect.lerpInside(Vec2.new(u, v));
}

/// Triangulate a convex polygon of `n` vertices starting at `idx_start` using a triangle fan.
pub fn triangulateConvexPath(alloc: std.mem.Allocator, out: *Mesh, idx_start: u32, n: u32): ! {
    if (n < 3) return;
    out.reserveTriangles(alloc, usize(n - 2))?;
    for (i of 2..n) {
        const iu = u32(i);
        out.addTriangle(alloc, idx_start, idx_start + iu - 1, idx_start + iu)?;
    }
}

/// Fill a closed convex path with solid `color` and optional anti-aliasing `feathering`.
pub fn fillClosedPath(
    alloc: std.mem.Allocator,
    feathering: f32,
    path: *[]PathPoint,
    color: Color32,
    out: *Mesh,
): ! {
    if (color.eql(Color32.TRANSPARENT) || path.len < 3) return;
    ensureClockwise(path);

    const n: u32 = u32(path.len);
    const idx_start: u32 = u32(out.vertices.items.len);

    if (feathering > 0.0) {
        const half_f = 0.5 * feathering;
        const color_outer = Color32.TRANSPARENT;

        out.reserveVertices(alloc, usize(2 * n))?;
        out.reserveTriangles(alloc, usize(2 * n + (n - 2)))?;

        // Inner vertices (shrunk by half_f) and outer feathered vertices (expanded by half_f).
        for (i of 0..path.len) {
            const p = path[i];
            const inner_pos = p.pos.subVec(p.normal.scale(half_f));
            const outer_pos = p.pos.addVec(p.normal.scale(half_f));
            out.coloredVertex(alloc, inner_pos, color)?;
            out.coloredVertex(alloc, outer_pos, color_outer)?;
        }

        // Feather fringe quads around the perimeter.
        for (i of 0..n) {
            const iu = u32(i);
            const next_i = (iu + 1) % n;
            const in0 = idx_start + 2 * iu;
            const out0 = idx_start + 2 * iu + 1;
            const in1 = idx_start + 2 * next_i;
            const out1 = idx_start + 2 * next_i + 1;
            out.addTriangle(alloc, in0, out0, in1)?;
            out.addTriangle(alloc, out0, out1, in1)?;
        }

        // Interior fan over inner vertices (stride 2).
        for (i of 2..n) {
            const iu = u32(i);
            out.addTriangle(alloc, idx_start, idx_start + 2 * (iu - 1), idx_start + 2 * iu)?;
        }
    } else {
        out.reserveVertices(alloc, usize(n))?;
        for (p of path) {
            out.coloredVertex(alloc, p.pos, color)?;
        }
        triangulateConvexPath(alloc, out, idx_start, n)?;
    }
}

/// Fill a closed convex path with textured UV coordinates and optional anti-aliasing `feathering`.
pub fn fillClosedPathWithUv(
    alloc: std.mem.Allocator,
    feathering: f32,
    path: *[]PathPoint,
    color: Color32,
    texture_id: TextureId,
    rect: Rect,
    uv_rect: Rect,
    out: *Mesh,
): ! {
    if (color.eql(Color32.TRANSPARENT) || path.len < 3) return;
    ensureClockwise(path);
    if (out.isEmpty()) {
        out.texture_id = texture_id;
    }

    const n: u32 = u32(path.len);
    const idx_start: u32 = u32(out.vertices.items.len);

    if (feathering > 0.0) {
        const half_f = 0.5 * feathering;
        const color_outer = Color32.TRANSPARENT;

        out.reserveVertices(alloc, usize(2 * n))?;
        out.reserveTriangles(alloc, usize(2 * n + (n - 2)))?;

        for (p of path) {
            const inner_pos = p.pos.subVec(p.normal.scale(half_f));
            const outer_pos = p.pos.addVec(p.normal.scale(half_f));
            out.addVertex(alloc, Vertex{
                pos: inner_pos,
                uv: linearUvFromPos(inner_pos, rect, uv_rect),
                color: color,
            })?;
            out.addVertex(alloc, Vertex{
                pos: outer_pos,
                uv: linearUvFromPos(outer_pos, rect, uv_rect),
                color: color_outer,
            })?;
        }

        for (i of 0..n) {
            const iu = u32(i);
            const next_i = (iu + 1) % n;
            const in0 = idx_start + 2 * iu;
            const out0 = idx_start + 2 * iu + 1;
            const in1 = idx_start + 2 * next_i;
            const out1 = idx_start + 2 * next_i + 1;
            out.addTriangle(alloc, in0, out0, in1)?;
            out.addTriangle(alloc, out0, out1, in1)?;
        }

        for (i of 2..n) {
            const iu = u32(i);
            out.addTriangle(alloc, idx_start, idx_start + 2 * (iu - 1), idx_start + 2 * iu)?;
        }
    } else {
        out.reserveVertices(alloc, usize(n))?;
        for (p of path) {
            out.addVertex(alloc, Vertex{
                pos: p.pos,
                uv: linearUvFromPos(p.pos, rect, uv_rect),
                color: color,
            })?;
        }
        triangulateConvexPath(alloc, out, idx_start, n)?;
    }
}

/// Stroke an open or closed path with full AA feathering, thin-line opacity falloff, and UV color mode.
pub fn strokePath(
    alloc: std.mem.Allocator,
    feathering: f32,
    path: *[]PathPoint,
    path_type: PathType,
    stroke: PathStroke,
    out: *Mesh,
): ! {
    strokeAndFillPath(alloc, feathering, path, path_type, stroke, Color32.TRANSPARENT, out)?;
}

/// Combined fill + stroke tessellation for closed or open paths.
/// Handles `StrokeKind.Inside`, `Middle`, and `Outside`, feathered AA fringes, and thin-line fading.
pub fn strokeAndFillPath(
    alloc: std.mem.Allocator,
    feathering: f32,
    path: *[]PathPoint,
    path_type: PathType,
    stroke: PathStroke,
    fill_color: Color32,
    out: *Mesh,
): ! {
    const n: usize = path.len;
    if (n < 2) return;

    if (path_type == .Closed) {
        ensureClockwise(path);
    }

    if (stroke.isEmpty()) {
        if (path_type == .Closed && !fill_color.eql(Color32.TRANSPARENT)) {
            fillClosedPath(alloc, feathering, path, fill_color, out)?;
        }
        return;
    }

    // Apply StrokeKind offset for closed paths before stroking.
    if (path_type == .Closed) {
        if (!fill_color.eql(Color32.TRANSPARENT)) {
            fillClosedPath(alloc, feathering, path, fill_color, out)?;
        }
        let stroke_offset: f32 = 0.0;
        switch (stroke.kind) {
            .Inside => stroke_offset = -0.5 * stroke.width,
            .Middle => stroke_offset = 0.0,
            .Outside => stroke_offset = 0.5 * stroke.width,
        }
        if (stroke_offset != 0.0) {
            for (*p of path) {
                p.pos = p.pos.addVec(p.normal.scale(stroke_offset));
            }
        }
    }

    // Compute bounding box for ColorMode.UV callbacks.
    let bbox = Rect.NOTHING;
    for (p of path) {
        bbox.extendWith(p.pos);
    }
    bbox = bbox.expand(0.5 * stroke.width + feathering);

    const n_u32: u32 = u32(n);
    const idx: u32 = u32(out.vertices.items.len);

    if (feathering > 0.0) {
        const thin_line = stroke.width <= feathering;
        const color_outer = Color32.TRANSPARENT;

        if (thin_line) {
            // Thin line (<= 1px): 3-vertex ribbon (outer+, center with scaled opacity, outer-).
            const opacity = stroke.width / feathering;
            const outer_rad = feathering;
            out.reserveVertices(alloc, 3 * n)?;
            out.reserveTriangles(alloc, 4 * n)?;

            for (i of 0..n) {
                const p = path[i];
                let back_ext = Vec2.ZERO;
                if (path_type == .Open) {
                    if (i == 0) back_ext = p.normal.rot90().scale(feathering);
                    else if (i + 1 == n) back_ext = p.normal.rot90().scale(-feathering);
                }
                const c_mid = stroke.color.eval(bbox, p.pos).gammaMultiply(opacity);
                out.coloredVertex(alloc, p.pos.addVec(p.normal.scale(outer_rad)).addVec(back_ext), color_outer)?;
                out.coloredVertex(alloc, p.pos, c_mid)?;
                out.coloredVertex(alloc, p.pos.subVec(p.normal.scale(outer_rad)).addVec(back_ext), color_outer)?;
            }

            const last_seg: u32 = if (path_type == .Closed) n_u32 else n_u32 - 1;
            for (i of 0..last_seg) {
                const iu = u32(i);
                const next_i = (iu + 1) % n_u32;
                const a0 = idx + 3 * iu;
                const a1 = idx + 3 * next_i;
                out.addTriangle(alloc, a0 + 0, a0 + 1, a1 + 0)?;
                out.addTriangle(alloc, a0 + 1, a1 + 0, a1 + 1)?;
                out.addTriangle(alloc, a0 + 1, a0 + 2, a1 + 1)?;
                out.addTriangle(alloc, a0 + 2, a1 + 1, a1 + 2)?;
            }
        } else {
            // Thick line (> 1px): 4-vertex ribbon (outer+, inner+, inner-, outer-).
            const half_f = 0.5 * feathering;
            const inner_rad = 0.5 * stroke.width - half_f;
            const outer_rad = 0.5 * stroke.width + half_f;
            out.reserveVertices(alloc, 4 * n)?;
            out.reserveTriangles(alloc, 6 * n + 4)?;

            for (i of 0..n) {
                const p = path[i];
                let back_ext = Vec2.ZERO;
                if (path_type == .Open) {
                    if (i == 0) back_ext = p.normal.rot90().scale(feathering);
                    else if (i + 1 == n) back_ext = p.normal.rot90().scale(-feathering);
                }
                const p_in_plus = p.pos.addVec(p.normal.scale(inner_rad));
                const p_in_minus = p.pos.subVec(p.normal.scale(inner_rad));
                out.coloredVertex(alloc, p.pos.addVec(p.normal.scale(outer_rad)).addVec(back_ext), color_outer)?;
                out.coloredVertex(alloc, p_in_plus, stroke.color.eval(bbox, p_in_plus))?;
                out.coloredVertex(alloc, p_in_minus, stroke.color.eval(bbox, p_in_minus))?;
                out.coloredVertex(alloc, p.pos.subVec(p.normal.scale(outer_rad)).addVec(back_ext), color_outer)?;
            }

            if (path_type == .Open) {
                // Start cap feathering triangles.
                out.addTriangle(alloc, idx + 0, idx + 1, idx + 2)?;
                out.addTriangle(alloc, idx + 0, idx + 2, idx + 3)?;
            }

            const last_seg: u32 = if (path_type == .Closed) n_u32 else n_u32 - 1;
            for (i of 0..last_seg) {
                const iu = u32(i);
                const next_i = (iu + 1) % n_u32;
                const a0 = idx + 4 * iu;
                const a1 = idx + 4 * next_i;
                out.addTriangle(alloc, a0 + 0, a0 + 1, a1 + 0)?;
                out.addTriangle(alloc, a0 + 1, a1 + 0, a1 + 1)?;
                out.addTriangle(alloc, a0 + 1, a0 + 2, a1 + 1)?;
                out.addTriangle(alloc, a0 + 2, a1 + 1, a1 + 2)?;
                out.addTriangle(alloc, a0 + 2, a0 + 3, a1 + 2)?;
                out.addTriangle(alloc, a0 + 3, a1 + 2, a1 + 3)?;
            }

            if (path_type == .Open) {
                // End cap feathering triangles.
                const e = idx + 4 * (n_u32 - 1);
                out.addTriangle(alloc, e + 0, e + 1, e + 2)?;
                out.addTriangle(alloc, e + 0, e + 2, e + 3)?;
            }
        }
    } else {
        // Non-AA crisp stroke: 2-vertex ribbon.
        out.reserveVertices(alloc, 2 * n)?;
        out.reserveTriangles(alloc, 2 * n)?;
        const radius = 0.5 * stroke.width;

        for (p of path) {
            const p_plus = p.pos.addVec(p.normal.scale(radius));
            const p_minus = p.pos.subVec(p.normal.scale(radius));
            out.coloredVertex(alloc, p_plus, stroke.color.eval(bbox, p_plus))?;
            out.coloredVertex(alloc, p_minus, stroke.color.eval(bbox, p_minus))?;
        }

        const last_seg: u32 = if (path_type == .Closed) n_u32 else n_u32 - 1;
        for (i of 0..last_seg) {
            const iu = u32(i);
            const next_i = (iu + 1) % n_u32;
            const a0 = idx + 2 * iu;
            const a1 = idx + 2 * next_i;
            out.addTriangle(alloc, a0 + 0, a0 + 1, a1 + 0)?;
            out.addTriangle(alloc, a0 + 1, a1 + 0, a1 + 1)?;
        }
    }
}
