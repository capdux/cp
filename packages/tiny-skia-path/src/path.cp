// Ported 1:1 from tiny-skia-path@0.12.0 `src/path.rs` + `src/path_builder.rs`
const std = @import("std");
import { Point } from "./point.cp";
import { Rect } from "./rect.cp";
import { Transform } from "./transform.cp";
import { SCALAR_ROOT_2_OVER_2, half, f32Min, f32Max, isFinite } from "./scalar.cp";
import {
    AutoConicToQuads,
    newTValues,
    findQuadExtrema,
    evalQuadAt,
    findCubicExtrema,
    evalCubicPosAt,
} from "./path_geometry.cp";

// ============================================================================
// PathVerb & PathSegment (mirrors `src/path.rs`)
// ============================================================================

/// A path verb.
pub enum PathVerb {
    Move,
    Line,
    Quad,
    Cubic,
    Close,
}

/// A path segment yielded by `PathSegmentsIter`.
pub union(enum) PathSegment {
    MoveTo: Point,
    LineTo: Point,
    QuadTo: struct { p0: Point, p1: Point },
    CubicTo: struct { p0: Point, p1: Point, p2: Point },
    Close: void,

    pub fn eql(other: PathSegment): bool {
        switch (_.*) {
            .MoveTo => |a| switch (other) {
                .MoveTo => |b| return a.eql(b),
                else => return false,
            },
            .LineTo => |a| switch (other) {
                .LineTo => |b| return a.eql(b),
                else => return false,
            },
            .QuadTo => |a| switch (other) {
                .QuadTo => |b| return a.p0.eql(b.p0) && a.p1.eql(b.p1),
                else => return false,
            },
            .CubicTo => |a| switch (other) {
                .CubicTo => |b| return a.p0.eql(b.p0) && a.p1.eql(b.p1) && a.p2.eql(b.p2),
                else => return false,
            },
            .Close => switch (other) {
                .Close => return true,
                else => return false,
            },
        }
    }
}

// ============================================================================
// Internal Growable Buffer Helper
// ============================================================================

fn GrowBuf(comptime T: type): type {
    return struct {
        const Self = @This();

        items_ptr: [*]T,
        len_val: usize,
        cap_val: usize,
        alloc: std.mem.Allocator,

        pub static fn init(alloc: std.mem.Allocator): Self {
            return Self {
                items_ptr: undefined,
                len_val: 0,
                cap_val: 0,
                alloc: alloc,
            };
        }

        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): Self {
            if (cap == 0) {
                return Self.init(alloc);
            }
            const buf = unsafe { alloc.alloc(T, cap) } catch return Self.init(alloc);
            return Self {
                items_ptr: buf.ptr,
                len_val: 0,
                cap_val: cap,
                alloc: alloc,
            };
        }

        pub fn ensureUnused(*_, additional: usize) {
            const need = _.len_val + additional;
            if (need <= _.cap_val) {
                return;
            }
            let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            while (new_cap < need) {
                new_cap *= 2;
            }
            const new_buf = unsafe { _.alloc.alloc(T, new_cap) } catch @panic("tiny-skia-path: out of memory");
            if (_.cap_val > 0) {
                if (_.len_val > 0) {
                    @memcpy(new_buf[0.._.len_val], _.items_ptr[0.._.len_val]);
                }
                unsafe { _.alloc.free(_.items_ptr[0.._.cap_val]); }
            }
            _.items_ptr = new_buf.ptr;
            _.cap_val = new_cap;
        }

        pub fn push(*_, item: T) {
            _.ensureUnused(1);
            _.items_ptr[_.len_val] = item;
            _.len_val += 1;
        }

        pub fn extendFromSlice(*_, items: []const T) {
            if (items.len == 0) {
                return;
            }
            _.ensureUnused(items.len);
            @memcpy(_.items_ptr[_.len_val .. _.len_val + items.len], items);
            _.len_val += items.len;
        }

        pub fn clearRetainingCapacity(*_) {
            _.len_val = 0;
        }

        pub fn len(): usize { return _.len_val; }
        pub fn isEmpty(): bool { return _.len_val == 0; }

        pub fn slice(): []const T {
            if (_.len_val == 0) { return &.{}; }
            return _.items_ptr[0.._.len_val];
        }

        pub fn sliceMut(*_): []T {
            if (_.len_val == 0) { return &.{}; }
            return _.items_ptr[0.._.len_val];
        }

        pub fn last(): T? {
            if (_.len_val == 0) { return null; }
            return _.items_ptr[_.len_val - 1];
        }

        pub fn clone(alloc: std.mem.Allocator): Self {
            let out = Self.withCapacity(alloc, _.len_val);
            out.extendFromSlice(_.slice());
            return out;
        }

        pub fn deinit(*_) {
            if (_.cap_val > 0) {
                unsafe { _.alloc.free(_.items_ptr[0.._.cap_val]); }
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    };
}

// ============================================================================
// Path & PathSegmentsIter (mirrors `src/path.rs`)
// ============================================================================

/// A Bezier path with compact verb/point storage and precomputed bounds.
pub struct Path {
    pub verbs_buf: GrowBuf(PathVerb),
    pub points_buf: GrowBuf(Point),
    pub bounds_rect: Rect,

    /// Returns the number of segments in the path.
    pub fn len(): usize {
        return _.verbs_buf.len();
    }

    /// Returns `true` if the path is empty.
    pub fn isEmpty(): bool {
        return _.verbs_buf.isEmpty();
    }

    /// Returns the precomputed bounds of the path's control points.
    pub fn bounds(): Rect {
        return _.bounds_rect;
    }

    /// Returns the internal slice of verbs.
    pub fn verbs(): []const PathVerb {
        return _.verbs_buf.slice();
    }

    /// Returns the internal slice of points.
    pub fn points(): []const Point {
        return _.points_buf.slice();
    }

    /// Deep-clone the path with `alloc`.
    pub fn clone(alloc: std.mem.Allocator): Path {
        return Path {
            verbs_buf: _.verbs_buf.clone(alloc),
            points_buf: _.points_buf.clone(alloc),
            bounds_rect: _.bounds_rect,
        };
    }

    /// Free the path's heap buffers.
    pub fn deinit(*_) {
        _.verbs_buf.deinit();
        _.points_buf.deinit();
    }

    /// Equality comparison against another `Path`.
    pub fn eql(other: Path): bool {
        if (!_.bounds_rect.eql(other.bounds_rect)) {
            return false;
        }
        const v1 = _.verbs();
        const v2 = other.verbs();
        if (v1.len != v2.len) { return false; }
        for (i of 0..v1.len) {
            if (v1[i] != v2[i]) { return false; }
        }
        const p1 = _.points();
        const p2 = other.points();
        if (p1.len != p2.len) { return false; }
        for (i of 0..p1.len) {
            if (!p1[i].eql(p2[i])) { return false; }
        }
        return true;
    }

    /// Calculates path's tight bounds (accounting for curve extrema).
    pub fn computeTightBounds(): Rect? {
        const pts = _.points();
        if (pts.len == 0) {
            return null;
        }
        let extremas: [5]Point = [Point.zero(); 5];
        let min_pt = pts[0];
        let max_pt = pts[0];
        let it = _.segments();
        let last_point = Point.zero();

        while (seg := it.next()) {
            let count: usize = 0;
            switch (seg) {
                .MoveTo => |p| {
                    extremas[0] = p;
                    count = 1;
                },
                .LineTo => |p| {
                    extremas[0] = p;
                    count = 1;
                },
                .QuadTo => |q| {
                    count = computeQuadExtremas(last_point, q.p0, q.p1, &extremas);
                },
                .CubicTo => |c| {
                    count = computeCubicExtremas(last_point, c.p0, c.p1, c.p2, &extremas);
                },
                .Close => {},
            }

            last_point = it.last_point;
            for (i of 0..count) {
                const tmp = extremas[i];
                min_pt.x = f32Min(min_pt.x, tmp.x);
                min_pt.y = f32Min(min_pt.y, tmp.y);
                max_pt.x = f32Max(max_pt.x, tmp.x);
                max_pt.y = f32Max(max_pt.y, tmp.y);
            }
        }

        return Rect.fromLtrb(min_pt.x, min_pt.y, max_pt.x, max_pt.y);
    }

    /// Transforms this path in-place; returns `false` if bounds become invalid.
    pub fn transformInPlace(*_, ts: Transform): bool {
        if (ts.isIdentity()) {
            return true;
        }
        ts.mapPoints(_.points_buf.sliceMut());
        const new_bounds = Rect.fromPoints(_.points()) orelse return false;
        _.bounds_rect = new_bounds;
        return true;
    }

    /// Consumes and returns a transformed path, or `null` if points become non-finite.
    pub fn transform(*_, ts: Transform): Path? {
        if (!_.transformInPlace(ts)) {
            _.deinit();
            return null;
        }
        return _.*;
    }

    /// Returns an iterator over path's segments.
    pub fn segments(): PathSegmentsIter {
        return PathSegmentsIter {
            verbs: _.verbs(),
            points: _.points(),
            verb_index: 0,
            points_index: 0,
            is_auto_close: false,
            last_move_to: Point.zero(),
            last_point: Point.zero(),
        };
    }

    /// Clears the path and returns a `PathBuilder` reusing the allocated memory.
    pub fn clear(*_): PathBuilder {
        _.verbs_buf.clearRetainingCapacity();
        _.points_buf.clearRetainingCapacity();
        return PathBuilder {
            verbs_buf: _.verbs_buf,
            points_buf: _.points_buf,
            last_move_to_index: 0,
            move_to_required: true,
        };
    }
}

fn computeQuadExtremas(p0: Point, p1: Point, p2: Point, extremas: *[5]Point): usize {
    const src: [3]Point = [p0, p1, p2];
    let idx: usize = 0;
    if (t := findQuadExtrema(p0.x, p1.x, p2.x)) {
        extremas[idx] = evalQuadAt(&src, t.toNormalized());
        idx += 1;
    }
    if (t := findQuadExtrema(p0.y, p1.y, p2.y)) {
        extremas[idx] = evalQuadAt(&src, t.toNormalized());
        idx += 1;
    }
    extremas[idx] = p2;
    return idx + 1;
}

fn computeCubicExtremas(p0: Point, p1: Point, p2: Point, p3: Point, extremas: *[5]Point): usize {
    let ts0 = newTValues();
    let ts1 = newTValues();
    const n0 = findCubicExtrema(p0.x, p1.x, p2.x, p3.x, &ts0);
    const n1 = findCubicExtrema(p0.y, p1.y, p2.y, p3.y, &ts1);
    const total_len = n0 + n1;

    const src: [4]Point = [p0, p1, p2, p3];
    let idx: usize = 0;
    for (i of 0..n0) {
        extremas[idx] = evalCubicPosAt(&src, ts0[i].toNormalized());
        idx += 1;
    }
    for (i of 0..n1) {
        extremas[idx] = evalCubicPosAt(&src, ts1[i].toNormalized());
        idx += 1;
    }
    extremas[total_len] = p3;
    return total_len + 1;
}

/// Iterator over a `Path`'s segments.
pub struct PathSegmentsIter {
    verbs: []const PathVerb,
    points: []const Point,
    verb_index: usize,
    points_index: usize,
    is_auto_close: bool,
    pub last_move_to: Point,
    pub last_point: Point,

    /// Sets the auto-closing mode (off by default).
    pub fn setAutoClose(*_, flag: bool) {
        _.is_auto_close = flag;
    }

    pub fn autoClose(*_): PathSegment {
        if (_.is_auto_close && !_.last_point.eql(_.last_move_to)) {
            _.verb_index -= 1;
            return PathSegment { LineTo: _.last_move_to };
        }
        return PathSegment { Close: {} };
    }

    pub fn hasValidTangent(): bool {
        let iter = PathSegmentsIter {
            verbs: _.verbs,
            points: _.points,
            verb_index: _.verb_index,
            points_index: _.points_index,
            is_auto_close: _.is_auto_close,
            last_move_to: _.last_move_to,
            last_point: _.last_point,
        };
        while (seg := iter.next()) {
            switch (seg) {
                .MoveTo => return false,
                .LineTo => |p| {
                    if (iter.last_point.eql(p)) { continue; }
                    return true;
                },
                .QuadTo => |q| {
                    if (iter.last_point.eql(q.p0) && iter.last_point.eql(q.p1)) { continue; }
                    return true;
                },
                .CubicTo => |c| {
                    if (iter.last_point.eql(c.p0) && iter.last_point.eql(c.p1) && iter.last_point.eql(c.p2)) { continue; }
                    return true;
                },
                .Close => return false,
            }
        }
        return false;
    }

    /// Returns the current verb.
    pub fn currVerb(): PathVerb {
        return _.verbs[_.verb_index - 1];
    }

    /// Returns the next verb, if any.
    pub fn nextVerb(): PathVerb? {
        if (_.verb_index < _.verbs.len) {
            return _.verbs[_.verb_index];
        }
        return null;
    }

    /// Advance the iterator and return the next `PathSegment`.
    pub fn next(*_): PathSegment? {
        if (_.verb_index >= _.verbs.len) {
            return null;
        }
        const verb = _.verbs[_.verb_index];
        _.verb_index += 1;

        switch (verb) {
            PathVerb.Move => {
                _.points_index += 1;
                _.last_move_to = _.points[_.points_index - 1];
                _.last_point = _.last_move_to;
                return PathSegment { MoveTo: _.last_move_to };
            },
            PathVerb.Line => {
                _.points_index += 1;
                _.last_point = _.points[_.points_index - 1];
                return PathSegment { LineTo: _.last_point };
            },
            PathVerb.Quad => {
                _.points_index += 2;
                _.last_point = _.points[_.points_index - 1];
                return PathSegment {
                    QuadTo: .{
                        .p0 = _.points[_.points_index - 2],
                        .p1 = _.last_point,
                    },
                };
            },
            PathVerb.Cubic => {
                _.points_index += 3;
                _.last_point = _.points[_.points_index - 1];
                return PathSegment {
                    CubicTo: .{
                        .p0 = _.points[_.points_index - 3],
                        .p1 = _.points[_.points_index - 2],
                        .p2 = _.last_point,
                    },
                };
            },
            PathVerb.Close => {
                const seg = _.autoClose();
                _.last_point = _.last_move_to;
                return seg;
            },
        }
    }
}

// ============================================================================
// PathBuilder (mirrors `src/path_builder.rs`)
// ============================================================================

/// A Bezier path builder.
pub struct PathBuilder {
    pub verbs_buf: GrowBuf(PathVerb),
    pub points_buf: GrowBuf(Point),
    pub last_move_to_index: usize,
    pub move_to_required: bool,

    /// Creates a new builder backed by `alloc`.
    pub static fn init(alloc: std.mem.Allocator): PathBuilder {
        return PathBuilder {
            verbs_buf: GrowBuf(PathVerb).init(alloc),
            points_buf: GrowBuf(Point).init(alloc),
            last_move_to_index: 0,
            move_to_required: true,
        };
    }

    pub static fn new(alloc: std.mem.Allocator): PathBuilder {
        return PathBuilder.init(alloc);
    }

    /// Creates a new builder with preallocated capacities.
    pub static fn withCapacity(alloc: std.mem.Allocator, verbs_cap: usize, points_cap: usize): PathBuilder {
        return PathBuilder {
            verbs_buf: GrowBuf(PathVerb).withCapacity(alloc, verbs_cap),
            points_buf: GrowBuf(Point).withCapacity(alloc, points_cap),
            last_move_to_index: 0,
            move_to_required: true,
        };
    }

    /// Creates a new closed clockwise `Path` from `rect`.
    pub static fn fromRect(alloc: std.mem.Allocator, rect: Rect): Path {
        let verbs_buf = GrowBuf(PathVerb).withCapacity(alloc, 5);
        verbs_buf.push(PathVerb.Move);
        verbs_buf.push(PathVerb.Line);
        verbs_buf.push(PathVerb.Line);
        verbs_buf.push(PathVerb.Line);
        verbs_buf.push(PathVerb.Close);

        let points_buf = GrowBuf(Point).withCapacity(alloc, 4);
        points_buf.push(Point.fromXy(rect.left(), rect.top()));
        points_buf.push(Point.fromXy(rect.right(), rect.top()));
        points_buf.push(Point.fromXy(rect.right(), rect.bottom()));
        points_buf.push(Point.fromXy(rect.left(), rect.bottom()));

        return Path {
            verbs_buf: verbs_buf,
            points_buf: points_buf,
            bounds_rect: rect,
        };
    }

    /// Creates a new `Path` from a circle.
    pub static fn fromCircle(alloc: std.mem.Allocator, cx: f32, cy: f32, radius: f32): Path? {
        let b = PathBuilder.init(alloc);
        b.pushCircle(cx, cy, radius);
        return b.finish();
    }

    /// Creates a new `Path` from an oval bounded by `oval`.
    pub static fn fromOval(alloc: std.mem.Allocator, oval: Rect): Path? {
        let b = PathBuilder.init(alloc);
        b.pushOval(oval);
        return b.finish();
    }

    pub fn reserve(*_, additional_verbs: usize, additional_points: usize) {
        _.verbs_buf.ensureUnused(additional_verbs);
        _.points_buf.ensureUnused(additional_points);
    }

    pub fn len(): usize { return _.verbs_buf.len(); }
    pub fn isEmpty(): bool { return _.verbs_buf.isEmpty(); }
    pub fn verbs(): []const PathVerb { return _.verbs_buf.slice(); }
    pub fn points(): []const Point { return _.points_buf.slice(); }

    /// Adds the beginning of a contour (overwrites consecutive MoveTo).
    pub fn moveTo(*_, x: f32, y: f32) {
        if (last_v := _.verbs_buf.last()) {
            if (last_v == PathVerb.Move) {
                let pts = _.points_buf.sliceMut();
                pts[pts.len - 1] = Point.fromXy(x, y);
                return;
            }
        }
        _.last_move_to_index = _.points_buf.len();
        _.move_to_required = false;
        _.verbs_buf.push(PathVerb.Move);
        _.points_buf.push(Point.fromXy(x, y));
    }

    fn injectMoveToIfNeeded(*_) {
        if (_.move_to_required) {
            const pts = _.points_buf.slice();
            if (_.last_move_to_index < pts.len) {
                const p = pts[_.last_move_to_index];
                _.moveTo(p.x, p.y);
            } else {
                _.moveTo(0.0, 0.0);
            }
        }
    }

    /// Adds a line segment from the last point to `(x, y)`.
    pub fn lineTo(*_, x: f32, y: f32) {
        _.injectMoveToIfNeeded();
        _.verbs_buf.push(PathVerb.Line);
        _.points_buf.push(Point.fromXy(x, y));
    }

    /// Adds a quadratic Bezier segment.
    pub fn quadTo(*_, x1: f32, y1: f32, x: f32, y: f32) {
        _.injectMoveToIfNeeded();
        _.verbs_buf.push(PathVerb.Quad);
        _.points_buf.push(Point.fromXy(x1, y1));
        _.points_buf.push(Point.fromXy(x, y));
    }

    pub fn quadToPt(*_, p1: Point, p: Point) {
        _.quadTo(p1.x, p1.y, p.x, p.y);
    }

    /// Adds a conic segment by subdividing into quadratic Bezier segments.
    pub fn conicTo(*_, x1: f32, y1: f32, x: f32, y: f32, weight: f32) {
        if (!(weight > 0.0)) {
            _.lineTo(x, y);
        } else if (!isFinite(weight)) {
            _.lineTo(x1, y1);
            _.lineTo(x, y);
        } else if (weight == 1.0) {
            _.quadTo(x1, y1, x, y);
        } else {
            _.injectMoveToIfNeeded();
            const last = _.lastPoint().?;
            if (quadder := AutoConicToQuads.compute(last, Point.fromXy(x1, y1), Point.fromXy(x, y), weight)) {
                let offset: usize = 1;
                for (i of 0..quadder.len) {
                    * = i;
                    const pt1 = quadder.points[offset];
                    const pt2 = quadder.points[offset + 1];
                    _.quadTo(pt1.x, pt1.y, pt2.x, pt2.y);
                    offset += 2;
                }
            }
        }
    }

    pub fn conicPointsTo(*_, pt1: Point, pt2: Point, weight: f32) {
        _.conicTo(pt1.x, pt1.y, pt2.x, pt2.y, weight);
    }

    /// Adds a cubic Bezier segment.
    pub fn cubicTo(*_, x1: f32, y1: f32, x2: f32, y2: f32, x: f32, y: f32) {
        _.injectMoveToIfNeeded();
        _.verbs_buf.push(PathVerb.Cubic);
        _.points_buf.push(Point.fromXy(x1, y1));
        _.points_buf.push(Point.fromXy(x2, y2));
        _.points_buf.push(Point.fromXy(x, y));
    }

    pub fn cubicToPt(*_, p1: Point, p2: Point, p: Point) {
        _.cubicTo(p1.x, p1.y, p2.x, p2.y, p.x, p.y);
    }

    /// Closes the current contour.
    pub fn close(*_) {
        if (!_.verbs_buf.isEmpty()) {
            if (last_v := _.verbs_buf.last()) {
                if (last_v != PathVerb.Close) {
                    _.verbs_buf.push(PathVerb.Close);
                }
            }
        }
        _.move_to_required = true;
    }

    /// Returns the last point if any.
    pub fn lastPoint(): Point? {
        return _.points_buf.last();
    }

    pub fn setLastPoint(*_, pt: Point) {
        let pts = _.points_buf.sliceMut();
        if (pts.len > 0) {
            pts[pts.len - 1] = pt;
        } else {
            _.moveTo(pt.x, pt.y);
        }
    }

    pub fn isZeroLengthSincePoint(start_pt_index: usize): bool {
        const pts = _.points_buf.slice();
        if (start_pt_index >= pts.len) {
            return true;
        }
        const count = pts.len - start_pt_index;
        if (count < 2) {
            return true;
        }
        const first = pts[start_pt_index];
        for (i of 1..count) {
            if (!first.eql(pts[start_pt_index + i])) {
                return false;
            }
        }
        return true;
    }

    /// Adds a closed clockwise rectangle contour.
    pub fn pushRect(*_, rect: Rect) {
        _.moveTo(rect.left(), rect.top());
        _.lineTo(rect.right(), rect.top());
        _.lineTo(rect.right(), rect.bottom());
        _.lineTo(rect.left(), rect.bottom());
        _.close();
    }

    /// Adds a closed clockwise oval contour.
    pub fn pushOval(*_, oval: Rect) {
        const cx = half(oval.left()) + half(oval.right());
        const cy = half(oval.top()) + half(oval.bottom());

        const oval_points: [4]Point = [
            Point.fromXy(cx, oval.bottom()),
            Point.fromXy(oval.left(), cy),
            Point.fromXy(cx, oval.top()),
            Point.fromXy(oval.right(), cy),
        ];

        const rect_points: [4]Point = [
            Point.fromXy(oval.right(), oval.bottom()),
            Point.fromXy(oval.left(), oval.bottom()),
            Point.fromXy(oval.left(), oval.top()),
            Point.fromXy(oval.right(), oval.top()),
        ];

        const weight = SCALAR_ROOT_2_OVER_2;
        _.moveTo(oval_points[3].x, oval_points[3].y);
        for (i of 0..4) {
            _.conicPointsTo(rect_points[i], oval_points[i], weight);
        }
        _.close();
    }

    /// Adds a closed clockwise circle contour.
    pub fn pushCircle(*_, x: f32, y: f32, r: f32) {
        if (rect := Rect.fromXywh(x - r, y - r, r + r, r + r)) {
            _.pushOval(rect);
        }
    }

    /// Appends all segments of `other` `Path`.
    pub fn pushPath(*_, other: Path) {
        _.last_move_to_index = _.points_buf.len();
        _.verbs_buf.extendFromSlice(other.verbs());
        _.points_buf.extendFromSlice(other.points());
    }

    /// Appends all segments of `other` `PathBuilder`.
    pub fn pushPathBuilder(*_, other: PathBuilder) {
        if (other.isEmpty()) {
            return;
        }
        if (_.last_move_to_index != 0) {
            _.last_move_to_index = _.points_buf.len() + other.last_move_to_index;
        }
        _.verbs_buf.extendFromSlice(other.verbs());
        _.points_buf.extendFromSlice(other.points());
    }

    /// Appends, in reverse order, the last contour of `other`, ignoring its last point.
    pub fn reversePathTo(*_, other: PathBuilder) {
        if (other.isEmpty()) {
            return;
        }
        const other_verbs = other.verbs();
        const other_pts = other.points();
        let points_offset = other_pts.len - 1;
        let vi = other_verbs.len;
        while (vi > 0) {
            vi -= 1;
            const verb = other_verbs[vi];
            switch (verb) {
                PathVerb.Move => break,
                PathVerb.Line => {
                    const pt = other_pts[points_offset - 1];
                    points_offset -= 1;
                    _.lineTo(pt.x, pt.y);
                },
                PathVerb.Quad => {
                    const pt1 = other_pts[points_offset - 1];
                    const pt2 = other_pts[points_offset - 2];
                    points_offset -= 2;
                    _.quadTo(pt1.x, pt1.y, pt2.x, pt2.y);
                },
                PathVerb.Cubic => {
                    const pt1 = other_pts[points_offset - 1];
                    const pt2 = other_pts[points_offset - 2];
                    const pt3 = other_pts[points_offset - 3];
                    points_offset -= 3;
                    _.cubicTo(pt1.x, pt1.y, pt2.x, pt2.y, pt3.x, pt3.y);
                },
                PathVerb.Close => {},
            }
        }
    }

    /// Resets the builder without deallocating memory.
    pub fn clear(*_) {
        _.verbs_buf.clearRetainingCapacity();
        _.points_buf.clearRetainingCapacity();
        _.last_move_to_index = 0;
        _.move_to_required = true;
    }

    /// Frees the builder's memory (call if not calling `finish()`).
    pub fn deinit(*_) {
        _.verbs_buf.deinit();
        _.points_buf.deinit();
    }

    /// Finishes the builder and returns a `Path`, or `null` if empty/invalid (freeing buffers on `null`).
    pub fn finish(*_): Path? {
        if (_.isEmpty() || _.verbs_buf.len() == 1) {
            _.deinit();
            return null;
        }
        const b = Rect.fromPoints(_.points()) orelse {
            _.deinit();
            return null;
        };
        const vbuf = _.verbs_buf;
        const pbuf = _.points_buf;
        _.verbs_buf = GrowBuf(PathVerb).init(vbuf.alloc);
        _.points_buf = GrowBuf(Point).init(pbuf.alloc);
        return Path {
            verbs_buf: vbuf,
            points_buf: pbuf,
            bounds_rect: b,
        };
    }
}
