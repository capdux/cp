// packages/epaint/src/tessellator_dashed.cp — Dashed/dotted lines, line caps & joins, arrows & geometric path builders (epaint::tessellator)
const std = @import("std");
import { Pos2, pos2, Rect, Vec2, vec2 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { Mesh, Vertex, WHITE_UV } from "./mesh.cp";
import { Stroke, PathStroke } from "./stroke.cp";
import { Shape } from "./shapes/shape.cp";
import { PathShape } from "./shapes/path_shape.cp";
import { CircleShape } from "./shapes/circle_shape.cp";

/// End-cap style for stroked open polylines.
pub enum LineCap {
    /// Flat cap ending exactly at the endpoint.
    Butt,
    /// Flat cap extended by half the stroke width past the endpoint.
    Square,
    /// Semicircular cap of radius `stroke_width / 2` around the endpoint.
    Round,
}

/// Corner join style between consecutive segments of a polyline.
pub enum LineJoin {
    /// Sharp miter join, falling back to bevel if `miter_ratio > miter_limit`.
    Miter,
    /// Chamfered flat bevel between segment outer corners.
    Bevel,
    /// Circular arc join around the vertex.
    Round,
}

/// Options controlling styled polyline tessellation (caps, joins, miter limit, AA feathering).
pub struct StyledStrokeOptions {
    width: f32 = 1.0,
    color: Color32 = Color32.WHITE,
    cap: LineCap = .Butt,
    join: LineJoin = .Miter,
    miter_limit: f32 = 4.0,
    round_segments: usize = 8,
    closed: bool = false,

    pub static fn default(): StyledStrokeOptions {
        return StyledStrokeOptions{};
    }

    pub static fn fromStroke(stroke: Stroke): StyledStrokeOptions {
        return StyledStrokeOptions{
            width: stroke.width,
            color: stroke.color,
        };
    }

    pub fn withCap(cap: LineCap): StyledStrokeOptions {
        return StyledStrokeOptions{
            width: _.width,
            color: _.color,
            cap: cap,
            join: _.join,
            miter_limit: _.miter_limit,
            round_segments: _.round_segments,
            closed: _.closed,
        };
    }

    pub fn withJoin(join: LineJoin): StyledStrokeOptions {
        return StyledStrokeOptions{
            width: _.width,
            color: _.color,
            cap: _.cap,
            join: join,
            miter_limit: _.miter_limit,
            round_segments: _.round_segments,
            closed: _.closed,
        };
    }

    pub fn withMiterLimit(limit: f32): StyledStrokeOptions {
        return StyledStrokeOptions{
            width: _.width,
            color: _.color,
            cap: _.cap,
            join: _.join,
            miter_limit: @max(1.0, limit),
            round_segments: _.round_segments,
            closed: _.closed,
        };
    }
}

/// A single dash segment `[start, end]` generated along a polyline.
pub struct DashSegment {
    start: Pos2 = Pos2.ZERO,
    end: Pos2 = Pos2.ZERO,
}

/// Generate dashed line segments along `points` matching upstream `epaint::Shape::dashed_line_with_offset`.
pub fn dashedLineSegments(
    alloc: std.mem.Allocator,
    points: []const Pos2,
    dash_length: f32,
    gap_length: f32,
    dash_offset: f32,
): std.ArrayListUnmanaged(DashSegment)! {
    let out: std.ArrayListUnmanaged(DashSegment) = .empty;
    errdefer out.deinit(alloc);

    if (points.len < 2 || dash_length <= 0.0) return out;
    const cycle = dash_length + @max(0.0, gap_length);
    if (cycle <= 0.0) return out;

    let phase = @mod(dash_offset, cycle);
    if (phase < 0.0) phase += cycle;

    for (i of 0..(points.len - 1)) {
        const a = points[i];
        const b = points[i + 1];
        const delta = b.subPos(a);
        const seg_len = delta.length();
        if (seg_len <= 1.0e-6) continue;
        const dir = delta.scale(1.0 / seg_len);

        let dist: f32 = 0.0;
        while (dist < seg_len) {
            if (phase < dash_length) {
                const remain_dash = dash_length - phase;
                const step = @min(remain_dash, seg_len - dist);
                const p0 = a.addVec(dir.scale(dist));
                const p1 = a.addVec(dir.scale(dist + step));
                try out.append(alloc, DashSegment{ start: p0, end: p1 });
                dist += step;
                phase += step;
                if (phase >= cycle) phase -= cycle;
            } else {
                const remain_gap = cycle - phase;
                const step = @min(remain_gap, seg_len - dist);
                dist += step;
                phase += step;
                if (phase >= cycle) phase -= cycle;
            }
        }
    }
    return out;
}

/// Build `Shape` line segments for a dashed polyline (`epaint::Shape::dashed_line`).
pub fn dashedLineShapes(
    alloc: std.mem.Allocator,
    points: []const Pos2,
    stroke: Stroke,
    dash_length: f32,
    gap_length: f32,
    dash_offset: f32,
): std.ArrayListUnmanaged(Shape)! {
    let out: std.ArrayListUnmanaged(Shape) = .empty;
    errdefer {
        for (*s of out.items) s.deinit(alloc);
        out.deinit(alloc);
    }
    let segs = try dashedLineSegments(alloc, points, dash_length, gap_length, dash_offset);
    defer segs.deinit(alloc);

    for (seg of segs.items) {
        const seg_pts: [2]Pos2 = [seg.start, seg.end];
        try out.append(alloc, Shape.lineSegment(seg_pts, stroke));
    }
    return out;
}

/// Build `Shape` circles for a dotted polyline (`epaint::Shape::dotted_line`).
pub fn dottedLineShapes(
    alloc: std.mem.Allocator,
    points: []const Pos2,
    color: Color32,
    spacing: f32,
    radius: f32,
): std.ArrayListUnmanaged(Shape)! {
    let out: std.ArrayListUnmanaged(Shape) = .empty;
    errdefer {
        for (*s of out.items) s.deinit(alloc);
        out.deinit(alloc);
    }
    if (points.len == 0 || spacing <= 0.0 || radius <= 0.0) return out;

    try out.append(alloc, Shape.circleFilled(points[0], radius, color));
    let carry: f32 = 0.0;

    for (i of 0..(points.len - 1)) {
        const a = points[i];
        const b = points[i + 1];
        const delta = b.subPos(a);
        const seg_len = delta.length();
        if (seg_len <= 1.0e-6) continue;
        const dir = delta.scale(1.0 / seg_len);

        let dist = spacing - carry;
        while (dist <= seg_len + 1.0e-5) {
            const p = a.addVec(dir.scale(@min(dist, seg_len)));
            try out.append(alloc, Shape.circleFilled(p, radius, color));
            dist += spacing;
        }
        carry = seg_len - (dist - spacing);
        if (carry < 0.0) carry = 0.0;
    }
    return out;
}

/// Dash a polyline using an arbitrary repeating pattern `[dash0, gap0, dash1, gap1, ...]`.
pub fn dashPolylinePattern(
    alloc: std.mem.Allocator,
    points: []const Pos2,
    pattern: []const f32,
    offset: f32,
): std.ArrayListUnmanaged(DashSegment)! {
    let out: std.ArrayListUnmanaged(DashSegment) = .empty;
    errdefer out.deinit(alloc);

    if (points.len < 2 || pattern.len == 0) return out;
    let total_cycle: f32 = 0.0;
    for (v of pattern) {
        if (v > 0.0) total_cycle += v;
    }
    if (total_cycle <= 1.0e-6) return out;

    let rem_off = @mod(offset, total_cycle);
    if (rem_off < 0.0) rem_off += total_cycle;

    let pat_idx: usize = 0;
    let pat_pos: f32 = 0.0;
    while (rem_off > 0.0) {
        const cur_len = @max(0.0, pattern[pat_idx]);
        if (rem_off < cur_len) {
            pat_pos = rem_off;
            rem_off = 0.0;
        } else {
            rem_off -= cur_len;
            pat_idx = (pat_idx + 1) % pattern.len;
        }
    }

    for (i of 0..(points.len - 1)) {
        const a = points[i];
        const b = points[i + 1];
        const delta = b.subPos(a);
        const seg_len = delta.length();
        if (seg_len <= 1.0e-6) continue;
        const dir = delta.scale(1.0 / seg_len);

        let dist: f32 = 0.0;
        while (dist < seg_len) {
            const cur_len = @max(0.0, pattern[pat_idx]);
            if (cur_len <= 1.0e-6) {
                pat_idx = (pat_idx + 1) % pattern.len;
                pat_pos = 0.0;
                continue;
            }
            const avail = cur_len - pat_pos;
            const step = @min(avail, seg_len - dist);
            const is_dash = (pat_idx % 2) == 0;
            if (is_dash && step > 1.0e-6) {
                try out.append(alloc, DashSegment{
                    start: a.addVec(dir.scale(dist)),
                    end: a.addVec(dir.scale(dist + step)),
                });
            }
            dist += step;
            pat_pos += step;
            if (pat_pos >= cur_len - 1.0e-6) {
                pat_idx = (pat_idx + 1) % pattern.len;
                pat_pos = 0.0;
            }
        }
    }
    return out;
}

/// Emit a filled semicircular cap centered at `center` from angle `start_angle` sweeping `sweep_angle`.
fn emitArcFan(
    alloc: std.mem.Allocator,
    center: Pos2,
    radius: f32,
    start_angle: f32,
    sweep_angle: f32,
    segments: usize,
    color: Color32,
    out: *Mesh,
): ! {
    const segs = @max(2, segments);
    const base_idx: u32 = u32(out.vertices.items.len);
    try out.coloredVertex(alloc, center, color);
    for (i of 0..(segs + 1)) {
        const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(segs));
        const ang = start_angle + sweep_angle * t;
        const p = pos2(center.x + @cos(ang) * radius, center.y + @sin(ang) * radius);
        try out.coloredVertex(alloc, p, color);
    }
    for (i of 0..segs) {
        const idx_i: u32 = u32(i);
        try out.addTriangle(alloc, base_idx, base_idx + 1 + idx_i, base_idx + 2 + idx_i);
    }
}

/// Tessellate a polyline with configurable `LineCap` and `LineJoin` into `out` mesh.
pub fn tessellateStyledPolyline(
    alloc: std.mem.Allocator,
    points: []const Pos2,
    opts: StyledStrokeOptions,
    out: *Mesh,
): ! {
    if (points.len < 2 || opts.width <= 0.0 || opts.color.eql(Color32.TRANSPARENT)) return;
    const half_w = 0.5 * opts.width;
    const num_segs: usize = if (opts.closed) points.len else points.len - 1;

    // Emit each segment quad
    for (i of 0..num_segs) {
        const iu = usize(i);
        const p0 = points[iu];
        const p1 = points[(iu + 1) % points.len];
        const d = p1.subPos(p0);
        const len = d.length();
        if (len <= 1.0e-6) continue;
        const dir = d.scale(1.0 / len);
        const norm = vec2(-dir.y, dir.x).scale(half_w);

        let start_p = p0;
        let end_p = p1;
        if (!opts.closed && opts.cap == .Square) {
            if (i == 0) start_p = p0.subVec(dir.scale(half_w));
            if (i + 1 == num_segs) end_p = p1.addVec(dir.scale(half_w));
        }

        const base: u32 = u32(out.vertices.items.len);
        try out.coloredVertex(alloc, start_p.addVec(norm), opts.color);
        try out.coloredVertex(alloc, start_p.subVec(norm), opts.color);
        try out.coloredVertex(alloc, end_p.addVec(norm), opts.color);
        try out.coloredVertex(alloc, end_p.subVec(norm), opts.color);
        try out.addTriangle(alloc, base + 0, base + 1, base + 2);
        try out.addTriangle(alloc, base + 1, base + 3, base + 2);

        if (!opts.closed && opts.cap == .Round) {
            if (i == 0) {
                const start_ang = std.math.atan2(norm.y, norm.x);
                try emitArcFan(alloc, p0, half_w, start_ang, std.math.pi, opts.round_segments, opts.color, out);
            }
            if (i + 1 == num_segs) {
                const end_ang = std.math.atan2(-norm.y, -norm.x);
                try emitArcFan(alloc, p1, half_w, end_ang, std.math.pi, opts.round_segments, opts.color, out);
            }
        }
    }

    // Emit corner joins
    const join_count: usize = if (opts.closed) points.len else (if (points.len >= 3) points.len - 2 else 0);
    for (j of 0..join_count) {
        const ju = usize(j);
        const idx_curr = if (opts.closed) ju else ju + 1;
        const idx_prev = if (idx_curr == 0) points.len - 1 else idx_curr - 1;
        const idx_next = (idx_curr + 1) % points.len;

        const prev = points[idx_prev];
        const curr = points[idx_curr];
        const next = points[idx_next];

        const d0 = curr.subPos(prev);
        const d1 = next.subPos(curr);
        const l0 = d0.length();
        const l1 = d1.length();
        if (l0 <= 1.0e-6 || l1 <= 1.0e-6) continue;
        const dir0 = d0.scale(1.0 / l0);
        const dir1 = d1.scale(1.0 / l1);
        const cross = dir0.x * dir1.y - dir0.y * dir1.x;
        if (@abs(cross) <= 1.0e-5) continue;

        const sign: f32 = if (cross > 0.0) -1.0 else 1.0;
        const n0 = vec2(-dir0.y * sign, dir0.x * sign);
        const n1 = vec2(-dir1.y * sign, dir1.x * sign);
        const p_a = curr.addVec(n0.scale(half_w));
        const p_b = curr.addVec(n1.scale(half_w));

        switch (opts.join) {
            .Bevel => {
                const base: u32 = u32(out.vertices.items.len);
                try out.coloredVertex(alloc, curr, opts.color);
                try out.coloredVertex(alloc, p_a, opts.color);
                try out.coloredVertex(alloc, p_b, opts.color);
                try out.addTriangle(alloc, base, base + 1, base + 2);
            },
            .Miter => {
                const bisector = n0.add(n1);
                const blen = bisector.length();
                const dot_val = if (blen > 1.0e-6) bisector.scale(1.0 / blen).dot(n0) else 0.0;
                const miter_ratio = if (dot_val > 1.0e-4) 1.0 / dot_val else opts.miter_limit + 1.0;
                const base: u32 = u32(out.vertices.items.len);
                if (miter_ratio <= opts.miter_limit && blen > 1.0e-6) {
                    const miter_pt = curr.addVec(bisector.scale((half_w * miter_ratio) / blen));
                    try out.coloredVertex(alloc, curr, opts.color);
                    try out.coloredVertex(alloc, p_a, opts.color);
                    try out.coloredVertex(alloc, miter_pt, opts.color);
                    try out.coloredVertex(alloc, p_b, opts.color);
                    try out.addTriangle(alloc, base, base + 1, base + 2);
                    try out.addTriangle(alloc, base, base + 2, base + 3);
                } else {
                    try out.coloredVertex(alloc, curr, opts.color);
                    try out.coloredVertex(alloc, p_a, opts.color);
                    try out.coloredVertex(alloc, p_b, opts.color);
                    try out.addTriangle(alloc, base, base + 1, base + 2);
                }
            },
            .Round => {
                const a0 = std.math.atan2(n0.y, n0.x);
                let a1 = std.math.atan2(n1.y, n1.x);
                let sweep = a1 - a0;
                if (sweep > std.math.pi) sweep -= 2.0 * std.math.pi;
                if (sweep < -std.math.pi) sweep += 2.0 * std.math.pi;
                try emitArcFan(alloc, curr, half_w, a0, sweep, opts.round_segments, opts.color, out);
            },
        }
    }
}

/// Options for tessellating a 2D vector arrow.
pub struct ArrowOptions {
    shaft_width: f32 = 2.0,
    head_length: f32 = 10.0,
    head_width: f32 = 8.0,
    color: Color32 = Color32.WHITE,
    filled_head: bool = true,
}

/// Tessellate a 2D arrow from `origin` along `vec` into `out` mesh.
pub fn tessellateArrow(
    alloc: std.mem.Allocator,
    origin: Pos2,
    delta: Vec2,
    opts: ArrowOptions,
    out: *Mesh,
): ! {
    const total_len = delta.length();
    if (total_len <= 1.0e-5 || opts.color.eql(Color32.TRANSPARENT)) return;
    const dir = delta.scale(1.0 / total_len);
    const perp = vec2(-dir.y, dir.x);
    const tip = origin.addVec(delta);
    const eff_head_len = @min(opts.head_length, total_len * 0.8);
    const head_base = tip.subVec(dir.scale(eff_head_len));

    // Shaft quad
    const half_shaft = 0.5 * opts.shaft_width;
    const shaft_end = if (opts.filled_head) head_base else tip;
    if (half_shaft > 0.0) {
        const base: u32 = u32(out.vertices.items.len);
        try out.coloredVertex(alloc, origin.addVec(perp.scale(half_shaft)), opts.color);
        try out.coloredVertex(alloc, origin.subVec(perp.scale(half_shaft)), opts.color);
        try out.coloredVertex(alloc, shaft_end.addVec(perp.scale(half_shaft)), opts.color);
        try out.coloredVertex(alloc, shaft_end.subVec(perp.scale(half_shaft)), opts.color);
        try out.addTriangle(alloc, base + 0, base + 1, base + 2);
        try out.addTriangle(alloc, base + 1, base + 3, base + 2);
    }

    // Arrowhead
    const half_head = 0.5 * opts.head_width;
    const wing_l = head_base.addVec(perp.scale(half_head));
    const wing_r = head_base.subVec(perp.scale(half_head));
    if (opts.filled_head) {
        const base: u32 = u32(out.vertices.items.len);
        try out.coloredVertex(alloc, tip, opts.color);
        try out.coloredVertex(alloc, wing_l, opts.color);
        try out.coloredVertex(alloc, wing_r, opts.color);
        try out.addTriangle(alloc, base, base + 1, base + 2);
    } else {
        const wing_pts: [3]Pos2 = [wing_l, tip, wing_r];
        try tessellateStyledPolyline(
            alloc,
            &wing_pts,
            StyledStrokeOptions{ width: opts.shaft_width, color: opts.color, cap: .Round, join: .Miter },
            out,
        );
    }
}

/// Generate vertices of a regular convex polygon with `sides` sides centered at `center`.
pub fn regularPolygonPath(
    alloc: std.mem.Allocator,
    center: Pos2,
    radius: f32,
    sides: usize,
    rotation_rad: f32,
): std.ArrayListUnmanaged(Pos2)! {
    let out: std.ArrayListUnmanaged(Pos2) = .empty;
    errdefer out.deinit(alloc);
    if (sides < 3 || radius <= 0.0) return out;

    try out.ensureTotalCapacity(alloc, sides);
    const step = (2.0 * std.math.pi) / f32(sides);
    for (i of 0..sides) {
        const ang = rotation_rad + step * f32(i);
        try out.append(alloc, pos2(center.x + @cos(ang) * radius, center.y + @sin(ang) * radius));
    }
    return out;
}

/// Generate vertices of a star polygon alternating `outer_radius` and `inner_radius`.
pub fn starPolygonPath(
    alloc: std.mem.Allocator,
    center: Pos2,
    outer_radius: f32,
    inner_radius: f32,
    points_count: usize,
    rotation_rad: f32,
): std.ArrayListUnmanaged(Pos2)! {
    let out: std.ArrayListUnmanaged(Pos2) = .empty;
    errdefer out.deinit(alloc);
    if (points_count < 2 || outer_radius <= 0.0) return out;

    const total = points_count * 2;
    try out.ensureTotalCapacity(alloc, total);
    const step = std.math.pi / f32(points_count);
    for (i of 0..total) {
        const r = if ((i % 2) == 0) outer_radius else inner_radius;
        const ang = rotation_rad + step * f32(i);
        try out.append(alloc, pos2(center.x + @cos(ang) * r, center.y + @sin(ang) * r));
    }
    return out;
}

/// Generate points along a circular arc from `start_angle` to `end_angle` (in radians).
pub fn arcPath(
    alloc: std.mem.Allocator,
    center: Pos2,
    radius: f32,
    start_angle: f32,
    end_angle: f32,
    segments: usize,
): std.ArrayListUnmanaged(Pos2)! {
    let out: std.ArrayListUnmanaged(Pos2) = .empty;
    errdefer out.deinit(alloc);
    if (radius <= 0.0) return out;
    const segs = @max(1, segments);
    try out.ensureTotalCapacity(alloc, segs + 1);
    const sweep = end_angle - start_angle;
    for (i of 0..(segs + 1)) {
        const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(segs));
        const ang = start_angle + sweep * t;
        try out.append(alloc, pos2(center.x + @cos(ang) * radius, center.y + @sin(ang) * radius));
    }
    return out;
}

/// Generate closed vertices for a pie sector (center -> arc -> center).
pub fn pieSectorPath(
    alloc: std.mem.Allocator,
    center: Pos2,
    radius: f32,
    start_angle: f32,
    end_angle: f32,
    segments: usize,
): std.ArrayListUnmanaged(Pos2)! {
    let out: std.ArrayListUnmanaged(Pos2) = .empty;
    errdefer out.deinit(alloc);
    if (radius <= 0.0) return out;
    const segs = @max(2, segments);
    try out.ensureTotalCapacity(alloc, segs + 2);
    try out.append(alloc, center);
    const sweep = end_angle - start_angle;
    for (i of 0..(segs + 1)) {
        const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(segs));
        const ang = start_angle + sweep * t;
        try out.append(alloc, pos2(center.x + @cos(ang) * radius, center.y + @sin(ang) * radius));
    }
    return out;
}
