// packages/epaint/src/tessellator_blur.cp — Multi-ring soft-blur shadow tessellator, Sutherland-Hodgman mesh clipping & mesh diagnostics
const std = @import("std");
import { Pos2, pos2, Rect, Vec2, vec2, clampF32, lerpF32 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { CornerRadius } from "./corner_radius.cp";
import { CornerRadiusF32 } from "./corner_radius_f32.cp";
import { RoundedRect } from "./rounded_rect.cp";
import { Shadow } from "./shadow.cp";
import { Mesh, TextureId, Vertex, WHITE_UV } from "./mesh.cp";
import { Path, roundedRectanglePath } from "./tessellator_core.cp";
import { fillClosedPath } from "./tessellator_path.cp";
import { OwnedList } from "./util.cp";

/// Quality configuration for multi-ring Gaussian-approximated soft shadow tessellation.
pub struct BlurShadowOptions {
    /// Number of concentric alpha rings across the blur penumbra (default 4).
    num_rings: usize = 4,
    /// Smoothstep falloff exponent (default 2.0 for perceptual Gaussian-like softness).
    falloff_power: f32 = 2.0,

    pub static fn default(): BlurShadowOptions {
        return BlurShadowOptions{
            num_rings: 4,
            falloff_power: 2.0,
        };
    }
}

/// Evaluate perceptual Gaussian-like alpha falloff for normalized radial distance `t` in `[0, 1]`.
pub fn blurFalloffAlpha(t_in: f32, power: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    // Smoothstep S(1 - t)^power
    const u = 1.0 - t;
    const smooth = u * u * (3.0 - 2.0 * u);
    if (power == 1.0) return smooth;
    if (power == 2.0) return smooth * smooth;
    return std.math.pow(f32, smooth, power);
}

/// Tessellate a soft-blurred rounded rectangle (such as a `Shadow`) using concentric feathered rings
/// for smooth penumbra gradients without banding.
pub fn tessellateBlurredRoundedRect(
    alloc: std.mem.Allocator,
    rr: RoundedRect,
    blur_width: f32,
    color: Color32,
    opts: BlurShadowOptions,
    out: *Mesh,
): ! {
    if (color.eql(Color32.TRANSPARENT)) return;
    if (blur_width <= 0.0) {
        let pts = OwnedList<Pos2>.init();
        defer pts.deinit(alloc);
        roundedRectanglePath(alloc, &pts, rr)?;
        let path = Path.default();
        defer path.deinit(alloc);
        path.addLineLoop(alloc, pts.items)?;
        fillClosedPath(alloc, 1.0, path.points.items, color, out)?;
        return;
    }

    const rings = @max(opts.num_rings, 1);
    const half_blur = 0.5 * blur_width;

    // Build base perimeter at the inner core (shrunk by half_blur, clamped so rect stays non-negative).
    const parts = rr.intoParts();
    const max_shrink = 0.5 * parts.rect.size().minElem();
    const core_shrink = @min(half_blur, max_shrink);
    const core_rr = rr.shrink(core_shrink);

    let base_pts = OwnedList<Pos2>.init();
    defer base_pts.deinit(alloc);
    roundedRectanglePath(alloc, &base_pts, core_rr)?;
    if (base_pts.items.len < 3) return;

    let base_path = Path.default();
    defer base_path.deinit(alloc);
    base_path.addLineLoop(alloc, base_pts.items)?;
    const n: usize = base_path.points.items.len;
    const n_u32: u32 = u32(n);

    // Emit core solid fill + `rings` concentric extruded rings out to `+half_blur`.
    const total_layers = rings + 1;
    const base_vtx: u32 = u32(out.vertices.items.len);
    out.reserveVertices(alloc, total_layers * n)?;
    out.reserveTriangles(alloc, (n - 2) + 2 * rings * n)?;

    for (layer of 0..total_layers) {
        const t = @as(f32, @floatFromInt(layer)) / @as(f32, @floatFromInt(rings));
        const expand_dist = t * (core_shrink + half_blur);
        const alpha_factor = blurFalloffAlpha(t, opts.falloff_power);
        const layer_color = if (layer == rings) Color32.TRANSPARENT else color.gammaMultiply(alpha_factor);

        for (pt of base_path.points.items) {
            const p = pt.pos.addVec(pt.normal.scale(expand_dist));
            out.coloredVertex(alloc, p, layer_color)?;
        }
    }

    // Core interior triangle fan (layer 0).
    for (i of 2..n_u32) {
        const iu = u32(i);
        out.addTriangle(alloc, base_vtx, base_vtx + iu - 1, base_vtx + iu)?;
    }

    // Connect consecutive concentric rings with quad strips.
    for (layer of 0..rings) {
        const inner_base = base_vtx + u32(layer) * n_u32;
        const outer_base = base_vtx + u32(layer + 1) * n_u32;
        for (i of 0..n_u32) {
            const iu = u32(i);
            const next_i = (iu + 1) % n_u32;
            out.addTriangle(alloc, inner_base + iu, outer_base + iu, inner_base + next_i)?;
            out.addTriangle(alloc, outer_base + iu, outer_base + next_i, inner_base + next_i)?;
        }
    }
}

/// Tessellate a `Shadow` for a given `rect` and `corner_radius` using concentric soft-blur rings.
pub fn tessellateShadow(
    alloc: std.mem.Allocator,
    shadow: Shadow,
    rect: Rect,
    corner_radius: CornerRadius,
    opts: BlurShadowOptions,
    out: *Mesh,
): ! {
    if (shadow.color.eql(Color32.TRANSPARENT)) return;
    const shape = shadow.asShape(rect, corner_radius);
    const rr = RoundedRect.fromCornerRadius(shape.rect, shape.corner_radius);
    tessellateBlurredRoundedRect(alloc, rr, shape.blur_width, shape.fill, opts, out)?;
}

// ----------------------------------------------------------------------------
// Sutherland-Hodgman 2D Triangle-vs-Rect Software Clipping
// ----------------------------------------------------------------------------

enum ClipEdge {
    Left,
    Right,
    Top,
    Bottom,
}

fn isVertexInsideEdge(v: Vertex, rect: Rect, edge: ClipEdge): bool {
    switch (edge) {
        .Left => return v.pos.x >= rect.min.x,
        .Right => return v.pos.x <= rect.max.x,
        .Top => return v.pos.y >= rect.min.y,
        .Bottom => return v.pos.y <= rect.max.y,
    }
}

fn intersectVertexEdge(a: Vertex, b: Vertex, rect: Rect, edge: ClipEdge): Vertex {
    let t: f32 = 0.0;
    switch (edge) {
        .Left => {
            const denom = b.pos.x - a.pos.x;
            t = if (@abs(denom) > 1e-9) (rect.min.x - a.pos.x) / denom else 0.0;
        },
        .Right => {
            const denom = b.pos.x - a.pos.x;
            t = if (@abs(denom) > 1e-9) (rect.max.x - a.pos.x) / denom else 0.0;
        },
        .Top => {
            const denom = b.pos.y - a.pos.y;
            t = if (@abs(denom) > 1e-9) (rect.min.y - a.pos.y) / denom else 0.0;
        },
        .Bottom => {
            const denom = b.pos.y - a.pos.y;
            t = if (@abs(denom) > 1e-9) (rect.max.y - a.pos.y) / denom else 0.0;
        },
    }
    const tc = clampF32(t, 0.0, 1.0);
    return Vertex{
        pos: a.pos.lerp(b.pos, tc),
        uv: a.uv.lerp(b.uv, tc),
        color: a.color.lerpToGamma(b.color, tc),
    };
}

fn clipPolygonAgainstEdge(in_verts: []const Vertex, out_buf: *[8]Vertex, rect: Rect, edge: ClipEdge): usize {
    if (in_verts.len == 0) return 0;
    let out_len: usize = 0;
    let prev = in_verts[in_verts.len - 1];
    let prev_in = isVertexInsideEdge(prev, rect, edge);

    for (curr of in_verts) {
        const curr_in = isVertexInsideEdge(curr, rect, edge);
        if (curr_in) {
            if (!prev_in && out_len < 8) {
                out_buf[out_len] = intersectVertexEdge(prev, curr, rect, edge);
                out_len += 1;
            }
            if (out_len < 8) {
                out_buf[out_len] = curr;
                out_len += 1;
            }
        } else if (prev_in && out_len < 8) {
            out_buf[out_len] = intersectVertexEdge(prev, curr, rect, edge);
            out_len += 1;
        }
        prev = curr;
        prev_in = curr_in;
    }
    return out_len;
}

/// Clip a single triangle `(v0, v1, v2)` against an axis-aligned `clip_rect` in software
/// and append the resulting clipped triangles to `out`.
pub fn clipTriangleToRect(alloc: std.mem.Allocator, v0: Vertex, v1: Vertex, v2: Vertex, clip_rect: Rect, out: *Mesh): ! {
    // Fast accept if all 3 vertices are inside.
    if (clip_rect.contains(v0.pos) && clip_rect.contains(v1.pos) && clip_rect.contains(v2.pos)) {
        const idx = u32(out.vertices.items.len);
        out.addVertex(alloc, v0)?;
        out.addVertex(alloc, v1)?;
        out.addVertex(alloc, v2)?;
        out.addTriangle(alloc, idx, idx + 1, idx + 2)?;
        return;
    }

    // Fast reject if bounding box doesn't intersect clip_rect.
    const tri_min = v0.pos.min(v1.pos).min(v2.pos);
    const tri_max = v0.pos.max(v1.pos).max(v2.pos);
    if (!Rect.fromMinMax(tri_min, tri_max).intersects(clip_rect)) {
        return;
    }

    let buf_a: [8]Vertex = undefined;
    let buf_b: [8]Vertex = undefined;
    buf_a[0] = v0;
    buf_a[1] = v1;
    buf_a[2] = v2;
    let len: usize = 3;

    len = clipPolygonAgainstEdge(buf_a[0..len], &buf_b, clip_rect, .Left);
    if (len < 3) return;
    len = clipPolygonAgainstEdge(buf_b[0..len], &buf_a, clip_rect, .Right);
    if (len < 3) return;
    len = clipPolygonAgainstEdge(buf_a[0..len], &buf_b, clip_rect, .Top);
    if (len < 3) return;
    len = clipPolygonAgainstEdge(buf_b[0..len], &buf_a, clip_rect, .Bottom);
    if (len < 3) return;

    const base_idx: u32 = u32(out.vertices.items.len);
    for (i of 0..len) {
        out.addVertex(alloc, buf_a[i])?;
    }
    for (i of 2..len) {
        out.addTriangle(alloc, base_idx, base_idx + u32(i - 1), base_idx + u32(i))?;
    }
}

/// Clip an entire `Mesh` against `clip_rect` in software, returning a new clipped `Mesh`.
pub fn clipMeshToRect(alloc: std.mem.Allocator, mesh: *const Mesh, clip_rect: Rect): Mesh! {
    let out = Mesh.withTexture(mesh.texture_id);
    errdefer out.deinit(alloc);
    if (mesh.isEmpty() || !clip_rect.isPositive()) return out;

    const tris = mesh.triangleCount();
    for (ti of 0..tris) {
        const tri = mesh.triangleAt(usize(ti));
        if (usize(tri[0]) >= mesh.vertices.items.len
            || usize(tri[1]) >= mesh.vertices.items.len
            || usize(tri[2]) >= mesh.vertices.items.len)
        {
            continue;
        }
        clipTriangleToRect(
            alloc,
            mesh.vertices.items[usize(tri[0])],
            mesh.vertices.items[usize(tri[1])],
            mesh.vertices.items[usize(tri[2])],
            clip_rect,
            &out,
        )?;
    }
    return out;
}

/// Summary of mesh geometry validation & diagnostics.
pub struct MeshReport {
    num_vertices: usize = 0,
    num_triangles: usize = 0,
    degenerate_triangles: usize = 0,
    out_of_bounds_indices: usize = 0,
    non_finite_vertices: usize = 0,
    total_area: f32 = 0.0,
    bounds: Rect = Rect.NOTHING,

    pub fn isHealthy(): bool {
        return _.out_of_bounds_indices == 0 && _.non_finite_vertices == 0;
    }
}

/// Inspect a `Mesh` and compute geometric validation statistics.
pub fn inspectMesh(mesh: *const Mesh): MeshReport {
    let rep = MeshReport{
        num_vertices: mesh.vertices.items.len,
        num_triangles: mesh.triangleCount(),
        degenerate_triangles: 0,
        out_of_bounds_indices: 0,
        non_finite_vertices: 0,
        total_area: 0.0,
        bounds: Rect.NOTHING,
    };

    for (v of mesh.vertices.items) {
        if (!v.pos.isFinite() || !v.uv.isFinite()) {
            rep.non_finite_vertices += 1;
        } else {
            rep.bounds.extendWith(v.pos);
        }
    }

    const n_verts = mesh.vertices.items.len;
    for (ti of 0..rep.num_triangles) {
        const tri = mesh.triangleAt(usize(ti));
        if (usize(tri[0]) >= n_verts || usize(tri[1]) >= n_verts || usize(tri[2]) >= n_verts) {
            rep.out_of_bounds_indices += 1;
            continue;
        }
        const a = mesh.vertices.items[usize(tri[0])].pos;
        const b = mesh.vertices.items[usize(tri[1])].pos;
        const c = mesh.vertices.items[usize(tri[2])].pos;
        const area2 = @abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y));
        if (area2 < 1e-8) {
            rep.degenerate_triangles += 1;
        } else {
            rep.total_area += 0.5 * area2;
        }
    }
    return rep;
}
