// Source: npm/d3-delaunay@6.0.6 (d3/d3-delaunay, ISC) | Upstream LOC: 630 -> CP LOC: 745 (118.3%)
const std = @import("std");
import { Delaunator } from "../../delaunator/src/index.cp";

const EPSILON: f64 = 1e-6;

pub const D3DelaunayError = error { NegativeRadius, InvalidBounds, OutOfMemory };

pub struct Bounds {
    pub xmin: f64 = 0.0,
    pub ymin: f64 = 0.0,
    pub xmax: f64 = 960.0,
    pub ymax: f64 = 500.0,
}

pub struct Path {
    pub alloc: std.mem.Allocator,
    pub buf: std.ArrayList(u8),
    pub x0: f64? = null,
    pub y0: f64? = null,
    pub x1: f64? = null,
    pub y1: f64? = null,

    pub static fn init(alloc: std.mem.Allocator): Path { return Path { alloc: alloc, buf: .empty }; }
    pub fn deinit(*_) { _.buf.deinit(_.alloc); }

    pub fn moveTo(*_, x: f64, y: f64): void! { _.x0 = x; _.x1 = x; _.y0 = y; _.y1 = y; const s = try std.fmt.allocPrint(_.alloc, "M{d},{d}", .{ x, y }); defer unsafe { _.alloc.free(s); } try _.buf.appendSlice(_.alloc, s); }
    pub fn closePath(*_): void! { if (_.x1 != null) { _.x1 = _.x0; _.y1 = _.y0; try _.buf.append(_.alloc, 'Z'); } }
    pub fn lineTo(*_, x: f64, y: f64): void! { _.x1 = x; _.y1 = y; const s = try std.fmt.allocPrint(_.alloc, "L{d},{d}", .{ x, y }); defer unsafe { _.alloc.free(s); } try _.buf.appendSlice(_.alloc, s); }

    pub fn arc(*_, x: f64, y: f64, r: f64): void! {
        if (r < 0.0) return D3DelaunayError.NegativeRadius;
        const x0 = x + r;
        const y0 = y;
        if (_.x1 == null) {
            const s = try std.fmt.allocPrint(_.alloc, "M{d},{d}", .{ x0, y0 });
            defer { unsafe { _.alloc.free(s); } }
            try _.buf.appendSlice(_.alloc, s);
        } else if (@abs(_.x1.? - x0) > EPSILON || @abs(_.y1.? - y0) > EPSILON) {
            const s = try std.fmt.allocPrint(_.alloc, "L{d},{d}", .{ x0, y0 });
            defer { unsafe { _.alloc.free(s); } }
            try _.buf.appendSlice(_.alloc, s);
        }
        if (r == 0.0) return;
        _.x1 = x0; _.y1 = y0;
        const s = try std.fmt.allocPrint(_.alloc, "A{d},{d},0,1,1,{d},{d}A{d},{d},0,1,1,{d},{d}", .{ r, r, x - r, y, r, r, x0, y0 });
        defer { unsafe { _.alloc.free(s); } }
        try _.buf.appendSlice(_.alloc, s);
    }

    pub fn rect(*_, x: f64, y: f64, w: f64, h: f64): void! {
        _.x0 = x; _.x1 = x; _.y0 = y; _.y1 = y;
        const s = try std.fmt.allocPrint(_.alloc, "M{d},{d}h{d}v{d}h{d}Z", .{ x, y, w, h, -w });
        defer { unsafe { _.alloc.free(s); } }
        try _.buf.appendSlice(_.alloc, s);
    }

    pub fn value(): ([]const u8)? { return if (_.buf.items.len > 0) _.buf.items else null; }
    pub fn toOwnedValue(*_): (([]u8)?)! { return if (_.buf.items.len == 0) null else try _.buf.toOwnedSlice(_.alloc); }
}

pub struct Polygon {
    pub alloc: std.mem.Allocator,
    pub points: std.ArrayList([2]f64),

    pub static fn init(alloc: std.mem.Allocator): Polygon { return Polygon { alloc: alloc, points: .empty }; }
    pub fn deinit(*_) { _.points.deinit(_.alloc); }
    pub fn moveTo(*_, x: f64, y: f64): void! { const pt: [2]f64 = [x, y]; try _.points.append(_.alloc, pt); }
    pub fn closePath(*_): void! { if (_.points.items.len > 0) try _.points.append(_.alloc, _.points.items[0]); }
    pub fn lineTo(*_, x: f64, y: f64): void! { const pt: [2]f64 = [x, y]; try _.points.append(_.alloc, pt); }
    pub fn value(): ([]const [2]f64)? { return if (_.points.items.len > 0) _.points.items else null; }
    pub fn toOwnedValue(*_): (([][2]f64)?)! { return if (_.points.items.len == 0) null else try _.points.toOwnedSlice(_.alloc); }
}

fn isCollinear(d: Delaunator): bool {
    let i: usize = 0;
    while (i < d.triangles.len) {
        const a: usize = @as(usize, d.triangles[i]) * 2;
        const b: usize = @as(usize, d.triangles[i + 1]) * 2;
        const c: usize = @as(usize, d.triangles[i + 2]) * 2;
        const cross = (d.coords[c] - d.coords[a]) * (d.coords[b + 1] - d.coords[a + 1]) -
            (d.coords[b] - d.coords[a]) * (d.coords[c + 1] - d.coords[a + 1]);
        if (cross > 1e-10) return false;
        i += 3;
    }
    return true;
}

fn sortCollinearIndices(indices: []i32, points: []const f64) {
    let i: usize = 1;
    while (i < indices.len) {
        const key = indices[i];
        const kx = points[@as(usize, @intCast(key)) * 2];
        const ky = points[@as(usize, @intCast(key)) * 2 + 1];
        let j = i;
        while (j > 0) {
            const prev = indices[j - 1];
            const px = points[@as(usize, @intCast(prev)) * 2];
            const py = points[@as(usize, @intCast(prev)) * 2 + 1];
            if (px < kx || (px == kx && py <= ky)) break;
            indices[j] = prev;
            j -= 1;
        }
        indices[j] = key;
        i += 1;
    }
}

pub struct Delaunay {
    pub alloc: std.mem.Allocator,
    pub delaunator: Delaunator,
    pub points: []f64,
    pub owns_points: bool,
    pub inedges: []i32,
    pub hull_index: []i32,
    pub triangles: []i32,
    pub halfedges: []i32,
    pub hull: []u32,
    pub collinear: ([]i32)? = null,
    pub owns_degenerate: bool = false,

    pub static fn from(alloc: std.mem.Allocator, pts: []const [2]f64): Delaunay! {
        let coords = try unsafe { alloc.alloc(f64, pts.len * 2) };
        errdefer { unsafe { alloc.free(coords); } }
        for (i of 0..pts.len) { coords[i * 2] = pts[i][0]; coords[i * 2 + 1] = pts[i][1]; }
        return Delaunay.initInternal(alloc, coords, true);
    }

    pub static fn init(alloc: std.mem.Allocator, coords: []f64): Delaunay! {
        return Delaunay.initInternal(alloc, coords, false);
    }

    static fn initInternal(alloc: std.mem.Allocator, coords: []f64, owns_points: bool): Delaunay! {
        const n = coords.len >> 1;
        let del = try Delaunator.init(alloc, coords);
        errdefer del.deinit();
        let inedges = try unsafe { alloc.alloc(i32, n) };
        errdefer { unsafe { alloc.free(inedges); } }
        let hull_index = try unsafe { alloc.alloc(i32, n) };
        errdefer { unsafe { alloc.free(hull_index); } }
        let self = Delaunay {
            alloc: alloc, delaunator: del, points: coords, owns_points: owns_points,
            inedges: inedges, hull_index: hull_index, triangles: &.{}, halfedges: &.{}, hull: del.hull,
        };
        try self.rebuild();
        return self;
    }

    pub fn deinit(*_) {
        if (_.owns_degenerate) { unsafe { _.alloc.free(_.triangles); } unsafe { _.alloc.free(_.halfedges); } }
        else if (_.triangles.len > 0) { unsafe { _.alloc.free(_.triangles); } }
        if (col := _.collinear) unsafe { _.alloc.free(col); }
        unsafe { _.alloc.free(_.inedges); }
        unsafe { _.alloc.free(_.hull_index); }
        _.delaunator.deinit();
        if (_.owns_points) unsafe { _.alloc.free(_.points); }
    }

    pub fn update(*_): void! {
        _.delaunator.update();
        try _.rebuild();
    }

    fn rebuild(*_): void! {
        if (_.owns_degenerate) { unsafe { _.alloc.free(_.triangles); } unsafe { _.alloc.free(_.halfedges); } _.owns_degenerate = false; }
        else if (_.triangles.len > 0) { unsafe { _.alloc.free(_.triangles); } }
        _.triangles = &.{};
        if (col := _.collinear) { unsafe { _.alloc.free(col); } _.collinear = null; }

        const n = _.points.len >> 1;
        if (_.delaunator.hull.len > 2 && isCollinear(_.delaunator)) {
            let col = try unsafe { _.alloc.alloc(i32, n) };
            for (i of 0..n) col[i] = @intCast(i);
            sortCollinearIndices(col, _.points);
            _.collinear = col;
            const e: usize = @intCast(col[0]);
            const f: usize = @intCast(col[col.len - 1]);
            const r = 1e-8 * @sqrt((_.points[2 * f] - _.points[2 * e]) * (_.points[2 * f] - _.points[2 * e]) +
                (_.points[2 * f + 1] - _.points[2 * e + 1]) * (_.points[2 * f + 1] - _.points[2 * e + 1]));
            for (i of 0..n) {
                const x = _.points[2 * i]; const y = _.points[2 * i + 1];
                _.points[2 * i] = x + @sin(x + y) * r;
                _.points[2 * i + 1] = y + @cos(x - y) * r;
            }
            _.delaunator.deinit();
            _.delaunator = try Delaunator.init(_.alloc, _.points);
        }

        _.hull = _.delaunator.hull;
        @memset(_.inedges, -1);
        @memset(_.hull_index, -1);

        if (_.hull.len <= 2 && _.hull.len > 0) {
            let tris = try unsafe { _.alloc.alloc(i32, 3) };
            let hes = try unsafe { _.alloc.alloc(i32, 3) };
            @memset(tris, -1); @memset(hes, -1);
            tris[0] = @intCast(_.hull[0]);
            _.inedges[_.hull[0]] = 1;
            if (_.hull.len == 2) {
                _.inedges[_.hull[1]] = 0;
                tris[1] = @intCast(_.hull[1]);
                tris[2] = @intCast(_.hull[1]);
            }
            _.triangles = tris; _.halfedges = hes; _.owns_degenerate = true;
        } else {
            let tris = try unsafe { _.alloc.alloc(i32, _.delaunator.triangles.len) };
            for (i of 0.._.delaunator.triangles.len) tris[i] = @intCast(_.delaunator.triangles[i]);
            _.triangles = tris;
            _.halfedges = _.delaunator.halfedges;
            for (e of 0.._.halfedges.len) {
                const p: usize = @intCast(_.triangles[if (e % 3 == 2) e - 2 else e + 1]);
                if (_.halfedges[e] == -1 || _.inedges[p] == -1) _.inedges[p] = @intCast(e);
            }
        }
        for (i of 0.._.hull.len) _.hull_index[_.hull[i]] = @intCast(i);
    }

    pub fn voronoi(*_, alloc: std.mem.Allocator, bounds: Bounds): Voronoi! {
        return Voronoi.init(alloc, _, bounds);
    }

    pub fn neighbors(alloc: std.mem.Allocator, idx: usize): []usize! {
        let out: std.ArrayList(usize) = .empty;
        errdefer out.deinit(alloc);
        if (col := _.collinear) {
            for (l of 0..col.len) {
                if (@as(usize, @intCast(col[l])) == idx) {
                    if (l > 0) try out.append(alloc, @intCast(col[l - 1]));
                    if (l + 1 < col.len) try out.append(alloc, @intCast(col[l + 1]));
                    break;
                }
            }
            return out.toOwnedSlice(alloc);
        }
        const e0 = _.inedges[idx];
        if (e0 == -1) return out.toOwnedSlice(alloc);
        let e = e0;
        let p0: i32 = -1;
        while (true) {
            const eu: usize = @intCast(e);
            p0 = _.triangles[eu];
            try out.append(alloc, @intCast(p0));
            const next_e: usize = if (eu % 3 == 2) eu - 2 else eu + 1;
            if (@as(usize, @intCast(_.triangles[next_e])) != idx) break;
            e = _.halfedges[next_e];
            if (e == -1) {
                const p: i32 = @intCast(_.hull[(@as(usize, @intCast(_.hull_index[idx])) + 1) % _.hull.len]);
                if (p != p0) try out.append(alloc, @intCast(p));
                break;
            }
            if (e == e0) break;
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn step(idx: usize, x: f64, y: f64): i32 {
        if (_.points.len < 2) return -1;
        if (_.inedges[idx] == -1) return @intCast((idx + 1) % (_.points.len >> 1));
        let c: usize = idx;
        let dc = (x - _.points[idx * 2]) * (x - _.points[idx * 2]) + (y - _.points[idx * 2 + 1]) * (y - _.points[idx * 2 + 1]);
        const e0 = _.inedges[idx];
        let e = e0;
        while (true) {
            const eu: usize = @intCast(e);
            const t: usize = @intCast(_.triangles[eu]);
            const dt = (x - _.points[t * 2]) * (x - _.points[t * 2]) + (y - _.points[t * 2 + 1]) * (y - _.points[t * 2 + 1]);
            if (dt < dc) { dc = dt; c = t; }
            const next_e: usize = if (eu % 3 == 2) eu - 2 else eu + 1;
            if (@as(usize, @intCast(_.triangles[next_e])) != idx) break;
            e = _.halfedges[next_e];
            if (e == -1) {
                const he: usize = @intCast(_.hull[(@as(usize, @intCast(_.hull_index[idx])) + 1) % _.hull.len]);
                if (he != t) {
                    const dh = (x - _.points[he * 2]) * (x - _.points[he * 2]) + (y - _.points[he * 2 + 1]) * (y - _.points[he * 2 + 1]);
                    if (dh < dc) return @intCast(he);
                }
                break;
            }
            if (e == e0) break;
        }
        return @intCast(c);
    }

    pub fn find(x: f64, y: f64, start_i: usize): i32 {
        if (std.math.isNan(x) || std.math.isNan(y)) return -1;
        let i = start_i;
        const init_i = i;
        let c = _.step(i, x, y);
        while (c >= 0 && @as(usize, @intCast(c)) != i && @as(usize, @intCast(c)) != init_i) {
            i = @intCast(c);
            c = _.step(i, x, y);
        }
        return c;
    }

    pub fn render(alloc: std.mem.Allocator): (([]u8)?)! {
        let p = Path.init(alloc);
        defer p.deinit();
        for (i of 0.._.halfedges.len) {
            const j = _.halfedges[i];
            if (j < @as(i32, @intCast(i))) continue;
            const ti: usize = @as(usize, @intCast(_.triangles[i])) * 2;
            const tj: usize = @as(usize, @intCast(_.triangles[@as(usize, @intCast(j))])) * 2;
            try p.moveTo(_.points[ti], _.points[ti + 1]);
            try p.lineTo(_.points[tj], _.points[tj + 1]);
        }
        try _.renderHullToPath(&p);
        return p.toOwnedValue();
    }

    pub fn renderPoints(alloc: std.mem.Allocator, r: f64): (([]u8)?)! {
        let p = Path.init(alloc);
        defer p.deinit();
        const n = _.points.len & ~@as(usize, 1);
        let i: usize = 0;
        while (i < n) {
            const x = _.points[i]; const y = _.points[i + 1];
            try p.moveTo(x + r, y);
            try p.arc(x, y, r);
            i += 2;
        }
        return p.toOwnedValue();
    }

    pub fn renderHullToPath(p: *Path): void! {
        if (_.hull.len == 0) return;
        const h0: usize = @as(usize, _.hull[0]) * 2;
        try p.moveTo(_.points[h0], _.points[h0 + 1]);
        for (i of 1.._.hull.len) {
            const hi: usize = @as(usize, _.hull[i]) * 2;
            try p.lineTo(_.points[hi], _.points[hi + 1]);
        }
        try p.closePath();
    }

    pub fn renderHull(alloc: std.mem.Allocator): (([]u8)?)! {
        let p = Path.init(alloc);
        defer p.deinit();
        try _.renderHullToPath(&p);
        return p.toOwnedValue();
    }

    pub fn hullPolygon(alloc: std.mem.Allocator): (([][2]f64)?)! {
        if (_.hull.len == 0) return null;
        let poly = Polygon.init(alloc);
        defer poly.deinit();
        const h0: usize = @as(usize, _.hull[0]) * 2;
        try poly.moveTo(_.points[h0], _.points[h0 + 1]);
        for (i of 1.._.hull.len) {
            const hi: usize = @as(usize, _.hull[i]) * 2;
            try poly.lineTo(_.points[hi], _.points[hi + 1]);
        }
        try poly.closePath();
        return poly.toOwnedValue();
    }

    pub fn renderTriangle(alloc: std.mem.Allocator, tri_idx: usize): (([]u8)?)! {
        let p = Path.init(alloc); defer p.deinit();
        const b = tri_idx * 3;
        const t0: usize = @as(usize, @intCast(_.triangles[b])) * 2;
        const t1: usize = @as(usize, @intCast(_.triangles[b + 1])) * 2;
        const t2: usize = @as(usize, @intCast(_.triangles[b + 2])) * 2;
        try p.moveTo(_.points[t0], _.points[t0 + 1]); try p.lineTo(_.points[t1], _.points[t1 + 1]); try p.lineTo(_.points[t2], _.points[t2 + 1]); try p.closePath();
        return p.toOwnedValue();
    }

    pub fn trianglePolygon(alloc: std.mem.Allocator, tri_idx: usize): (([][2]f64)?)! {
        let poly = Polygon.init(alloc); defer poly.deinit();
        const b = tri_idx * 3;
        const t0: usize = @as(usize, @intCast(_.triangles[b])) * 2;
        const t1: usize = @as(usize, @intCast(_.triangles[b + 1])) * 2;
        const t2: usize = @as(usize, @intCast(_.triangles[b + 2])) * 2;
        try poly.moveTo(_.points[t0], _.points[t0 + 1]); try poly.lineTo(_.points[t1], _.points[t1 + 1]); try poly.lineTo(_.points[t2], _.points[t2 + 1]); try poly.closePath();
        return poly.toOwnedValue();
    }
}

pub struct Voronoi {
    pub alloc: std.mem.Allocator,
    pub delaunay: *const Delaunay,
    pub circumcenters_buf: []f64,
    pub circumcenters: []f64,
    pub vectors: []f64,
    pub xmin: f64,
    pub ymin: f64,
    pub xmax: f64,
    pub ymax: f64,

    pub static fn init(alloc: std.mem.Allocator, delaunay: *const Delaunay, bounds: Bounds): Voronoi! {
        if (!(bounds.xmax >= bounds.xmin) || !(bounds.ymax >= bounds.ymin)) return D3DelaunayError.InvalidBounds;
        let cc = try unsafe { alloc.alloc(f64, delaunay.points.len * 2) };
        errdefer { unsafe { alloc.free(cc); } }
        let vecs = try unsafe { alloc.alloc(f64, delaunay.points.len * 2) };
        errdefer { unsafe { alloc.free(vecs); } }
        let self = Voronoi {
            alloc: alloc, delaunay: delaunay, circumcenters_buf: cc, circumcenters: cc[0..0],
            vectors: vecs, xmin: bounds.xmin, ymin: bounds.ymin, xmax: bounds.xmax, ymax: bounds.ymax,
        };
        self.compute();
        return self;
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.circumcenters_buf); }
        unsafe { _.alloc.free(_.vectors); }
    }

    pub fn compute(*_) {
        const points = _.delaunay.points;
        const hull = _.delaunay.hull;
        const triangles = _.delaunay.triangles;
        let has_bary = false;
        let bx: f64 = 0.0;
        let by: f64 = 0.0;

        _.circumcenters = _.circumcenters_buf[0..((triangles.len / 3) * 2)];
        let i: usize = 0;
        let j: usize = 0;
        while (i < triangles.len) {
            if (triangles[i] >= 0 && triangles[i + 1] >= 0 && triangles[i + 2] >= 0) {
                const t1: usize = @as(usize, @intCast(triangles[i])) * 2;
                const t2: usize = @as(usize, @intCast(triangles[i + 1])) * 2;
                const t3: usize = @as(usize, @intCast(triangles[i + 2])) * 2;
                const x1 = points[t1]; const y1 = points[t1 + 1];
                const dx = points[t2] - x1; const dy = points[t2 + 1] - y1;
                const ex = points[t3] - x1; const ey = points[t3 + 1] - y1;
                const ab = (dx * ey - dy * ex) * 2.0;
                if (@abs(ab) < 1e-9) {
                    if (!has_bary) {
                        for (hi of 0..hull.len) { bx += points[@as(usize, hull[hi]) * 2]; by += points[@as(usize, hull[hi]) * 2 + 1]; }
                        const hl: f64 = @floatFromInt(hull.len);
                        bx /= hl; by /= hl; has_bary = true;
                    }
                    const cross = (bx - x1) * ey - (by - y1) * ex;
                    const a = 1e9 * (if (cross > 0.0) @as(f64, 1.0) else if (cross < 0.0) @as(f64, -1.0) else @as(f64, 0.0));
                    _.circumcenters[j] = (x1 + points[t3]) / 2.0 - a * ey;
                    _.circumcenters[j + 1] = (y1 + points[t3 + 1]) / 2.0 + a * ex;
                } else {
                    const d = 1.0 / ab;
                    const bl = dx * dx + dy * dy;
                    const cl = ex * ex + ey * ey;
                    _.circumcenters[j] = x1 + (ey * bl - dy * cl) * d;
                    _.circumcenters[j + 1] = y1 + (dx * cl - ex * bl) * d;
                }
            }
            i += 3;
            j += 2;
        }

        @memset(_.vectors, 0.0);
        if (hull.len == 0) return;
        let h: usize = hull[hull.len - 1];
        let p1: usize = h * 4;
        let x1: f64 = points[2 * h];
        let y1: f64 = points[2 * h + 1];
        for (hi of 0..hull.len) {
            h = hull[hi];
            const p0 = p1; const x0 = x1; const y0 = y1;
            p1 = h * 4; x1 = points[2 * h]; y1 = points[2 * h + 1];
            _.vectors[p0 + 2] = y0 - y1; _.vectors[p1] = y0 - y1;
            _.vectors[p0 + 3] = x1 - x0; _.vectors[p1 + 1] = x1 - x0;
        }
    }

    pub fn contains(idx: usize, x: f64, y: f64): bool {
        if (std.math.isNan(x) || std.math.isNan(y)) return false;
        return _.delaunay.step(idx, x, y) == @as(i32, @intCast(idx));
    }

    pub fn regioncode(x: f64, y: f64): u4 {
        const rx: u4 = if (x < _.xmin) 0b0001 else if (x > _.xmax) 0b0010 else 0;
        const ry: u4 = if (y < _.ymin) 0b0100 else if (y > _.ymax) 0b1000 else 0;
        return rx | ry;
    }

    pub fn edgecode(x: f64, y: f64): u4 {
        const ex: u4 = if (x == _.xmin) 0b0001 else if (x == _.xmax) 0b0010 else 0;
        const ey: u4 = if (y == _.ymin) 0b0100 else if (y == _.ymax) 0b1000 else 0;
        return ex | ey;
    }

    pub fn project(x0: f64, y0: f64, vx: f64, vy: f64): ([2]f64)? {
        let t = std.math.inf(f64);
        let x: f64 = 0.0; let y: f64 = 0.0;
        if (vy < 0.0) {
            if (y0 <= _.ymin) return null;
            const c = (_.ymin - y0) / vy;
            if (c < t) { t = c; y = _.ymin; x = x0 + t * vx; }
        } else if (vy > 0.0) {
            if (y0 >= _.ymax) return null;
            const c = (_.ymax - y0) / vy;
            if (c < t) { t = c; y = _.ymax; x = x0 + t * vx; }
        }
        if (vx > 0.0) {
            if (x0 >= _.xmax) return null;
            const c = (_.xmax - x0) / vx;
            if (c < t) { t = c; x = _.xmax; y = y0 + t * vy; }
        } else if (vx < 0.0) {
            if (x0 <= _.xmin) return null;
            const c = (_.xmin - x0) / vx;
            if (c < t) { t = c; x = _.xmin; y = y0 + t * vy; }
        }
        return [x, y];
    }

    pub fn clipSegment(x0_in: f64, y0_in: f64, x1_in: f64, y1_in: f64, c0_in: u4, c1_in: u4): ([4]f64)? {
        const flip = c0_in < c1_in;
        let x0 = if (flip) x1_in else x0_in; let y0 = if (flip) y1_in else y0_in;
        let x1 = if (flip) x0_in else x1_in; let y1 = if (flip) y0_in else y1_in;
        let c0 = if (flip) c1_in else c0_in; let c1 = if (flip) c0_in else c1_in;
        while (true) {
            if (c0 == 0 && c1 == 0) {
            const res: [4]f64 = if (flip) [x1, y1, x0, y0] else [x0, y0, x1, y1];
            return res;
        }
            if ((c0 & c1) != 0) return null;
            const c = if (c0 != 0) c0 else c1;
            let x: f64 = 0.0; let y: f64 = 0.0;
            if ((c & 0b1000) != 0) { x = x0 + (x1 - x0) * (_.ymax - y0) / (y1 - y0); y = _.ymax; }
            else if ((c & 0b0100) != 0) { x = x0 + (x1 - x0) * (_.ymin - y0) / (y1 - y0); y = _.ymin; }
            else if ((c & 0b0010) != 0) { y = y0 + (y1 - y0) * (_.xmax - x0) / (x1 - x0); x = _.xmax; }
            else { y = y0 + (y1 - y0) * (_.xmin - x0) / (x1 - x0); x = _.xmin; }
            if (c0 != 0) { x0 = x; y0 = y; c0 = _.regioncode(x0, y0); }
            else { x1 = x; y1 = y; c1 = _.regioncode(x1, y1); }
        }
    }

    fn insertEdge(alloc: std.mem.Allocator, idx: usize, e0_in: u4, e1: u4, pts: *std.ArrayList(f64), j_in: usize): usize! {
        let e0 = e0_in; let j = j_in;
        while (e0 != e1) {
            let x: f64 = 0.0; let y: f64 = 0.0;
            if (e0 == 0b0101) { e0 = 0b0100; continue; }
            else if (e0 == 0b0100) { e0 = 0b0110; x = _.xmax; y = _.ymin; }
            else if (e0 == 0b0110) { e0 = 0b0010; continue; }
            else if (e0 == 0b0010) { e0 = 0b1010; x = _.xmax; y = _.ymax; }
            else if (e0 == 0b1010) { e0 = 0b1000; continue; }
            else if (e0 == 0b1000) { e0 = 0b1001; x = _.xmin; y = _.ymax; }
            else if (e0 == 0b1001) { e0 = 0b0001; continue; }
            else if (e0 == 0b0001) { e0 = 0b0101; x = _.xmin; y = _.ymin; }
            else break;
            if ((j + 1 >= pts.items.len || pts.items[j] != x || pts.items[j + 1] != y) && _.contains(idx, x, y)) {
                try pts.insert(alloc, j, y);
                try pts.insert(alloc, j, x);
                j += 2;
            }
        }
        return j;
    }

    fn cellRaw(alloc: std.mem.Allocator, idx: usize): (([]f64)?)! {
        const e0 = _.delaunay.inedges[idx];
        if (e0 == -1) return null;
        let pts: std.ArrayList(f64) = .empty;
        errdefer pts.deinit(alloc);
        let e = e0;
        while (true) {
            const eu: usize = @intCast(e);
            const t = eu / 3;
            try pts.append(alloc, _.circumcenters[t * 2]);
            try pts.append(alloc, _.circumcenters[t * 2 + 1]);
            const next_e: usize = if (eu % 3 == 2) eu - 2 else eu + 1;
            if (@as(usize, @intCast(_.delaunay.triangles[next_e])) != idx) break;
            e = _.delaunay.halfedges[next_e];
            if (e == e0 || e == -1) break;
        }
        return try pts.toOwnedSlice(alloc);
    }

    fn clipFinite(alloc: std.mem.Allocator, idx: usize, points: []const f64): (([]f64)?)! {
        let out: std.ArrayList(f64) = .empty;
        errdefer out.deinit(alloc);
        let x1 = points[points.len - 2]; let y1 = points[points.len - 1];
        let c1 = _.regioncode(x1, y1);
        let e0: u4 = 0; let e1: u4 = 0;
        let j: usize = 0;
        while (j < points.len) {
            const x0 = x1; const y0 = y1;
            x1 = points[j]; y1 = points[j + 1];
            j += 2;
            const c0 = c1; c1 = _.regioncode(x1, y1);
            if (c0 == 0 && c1 == 0) {
                e0 = e1; e1 = 0;
                try out.append(alloc, x1); try out.append(alloc, y1);
            } else {
                let sx0: f64 = 0.0; let sy0: f64 = 0.0; let sx1: f64 = 0.0; let sy1: f64 = 0.0;
                if (c0 == 0) {
                    const seg = _.clipSegment(x0, y0, x1, y1, c0, c1) ?? continue;
                    sx0 = seg[0]; sy0 = seg[1]; sx1 = seg[2]; sy1 = seg[3];
                } else {
                    const seg = _.clipSegment(x1, y1, x0, y0, c1, c0) ?? continue;
                    sx1 = seg[0]; sy1 = seg[1]; sx0 = seg[2]; sy0 = seg[3];
                    e0 = e1; e1 = _.edgecode(sx0, sy0);
                    if (e0 != 0 && e1 != 0) * = try _.insertEdge(alloc, idx, e0, e1, &out, out.items.len);
                    try out.append(alloc, sx0); try out.append(alloc, sy0);
                }
                e0 = e1; e1 = _.edgecode(sx1, sy1);
                if (e0 != 0 && e1 != 0) * = try _.insertEdge(alloc, idx, e0, e1, &out, out.items.len);
                try out.append(alloc, sx1); try out.append(alloc, sy1);
            }
        }
        if (out.items.len > 0) {
            e0 = e1; e1 = _.edgecode(out.items[0], out.items[1]);
            if (e0 != 0 && e1 != 0) * = try _.insertEdge(alloc, idx, e0, e1, &out, out.items.len);
            return try out.toOwnedSlice(alloc);
        }
        out.deinit(alloc);
        if (_.contains(idx, (_.xmin + _.xmax) / 2.0, (_.ymin + _.ymax) / 2.0)) {
            const box: [8]f64 = [_.xmax, _.ymin, _.xmax, _.ymax, _.xmin, _.ymax, _.xmin, _.ymin];
            return try unsafe { alloc.dupe(f64, box[0..]) };
        }
        return null;
    }

    fn clipInfinite(alloc: std.mem.Allocator, idx: usize, points: []const f64, vx0: f64, vy0: f64, vxn: f64, vyn: f64): (([]f64)?)! {
        let buf: std.ArrayList(f64) = .empty;
        defer buf.deinit(alloc);
        if (p := _.project(points[0], points[1], vx0, vy0)) { try buf.append(alloc, p[0]); try buf.append(alloc, p[1]); }
        try buf.appendSlice(alloc, points);
        if (p := _.project(points[points.len - 2], points[points.len - 1], vxn, vyn)) { try buf.append(alloc, p[0]); try buf.append(alloc, p[1]); }
        if (clipped := try _.clipFinite(alloc, idx, buf.items)) {
            let out: std.ArrayList(f64) = .empty;
            errdefer out.deinit(alloc);
            try out.appendSlice(alloc, clipped);
            unsafe { alloc.free(clipped); }
            let c1 = _.edgecode(out.items[out.items.len - 2], out.items[out.items.len - 1]);
            let j: usize = 0;
            while (j < out.items.len) {
                const c0 = c1; c1 = _.edgecode(out.items[j], out.items[j + 1]);
                if (c0 != 0 && c1 != 0) j = try _.insertEdge(alloc, idx, c0, c1, &out, j);
                j += 2;
            }
            return try out.toOwnedSlice(alloc);
        }
        if (_.contains(idx, (_.xmin + _.xmax) / 2.0, (_.ymin + _.ymax) / 2.0)) {
            const box: [8]f64 = [_.xmin, _.ymin, _.xmax, _.ymin, _.xmax, _.ymax, _.xmin, _.ymax];
            return try unsafe { alloc.dupe(f64, box[0..]) };
        }
        return null;
    }

    static fn simplify(alloc: std.mem.Allocator, pts_opt: ([]f64)?): (([]f64)?)! {
        const pts_slice = pts_opt ?? return null;
        if (pts_slice.len <= 4) return pts_slice;
        let buf: std.ArrayList(f64) = .empty;
        errdefer buf.deinit(alloc);
        try buf.appendSlice(alloc, pts_slice);
        unsafe { alloc.free(pts_slice); }
        let i: usize = 0;
        while (i < buf.items.len && buf.items.len >= 6) {
            const j = (i + 2) % buf.items.len;
            const k = (i + 4) % buf.items.len;
            if ((buf.items[i] == buf.items[j] && buf.items[j] == buf.items[k]) ||
                (buf.items[i + 1] == buf.items[j + 1] && buf.items[j + 1] == buf.items[k + 1]))
            {
                * = buf.orderedRemove(j);
                * = buf.orderedRemove(j);
                i = if (i >= 2) i - 2 else 0;
            } else { i += 2; }
        }
        if (buf.items.len == 0) { buf.deinit(alloc); return null; }
        return try buf.toOwnedSlice(alloc);
    }

    pub fn clip(alloc: std.mem.Allocator, idx: usize): (([]f64)?)! {
        if (idx == 0 && _.delaunay.hull.len == 1) {
            const box: [8]f64 = [_.xmax, _.ymin, _.xmax, _.ymax, _.xmin, _.ymax, _.xmin, _.ymin];
            return try unsafe { alloc.dupe(f64, box[0..]) };
        }
        const raw = (try _.cellRaw(alloc, idx)) ?? return null;
        defer { unsafe { alloc.free(raw); } }
        const v = idx * 4;
        const clipped = if (_.vectors[v] != 0.0 || _.vectors[v + 1] != 0.0)
            try _.clipInfinite(alloc, idx, raw, _.vectors[v], _.vectors[v + 1], _.vectors[v + 2], _.vectors[v + 3])
        else
            try _.clipFinite(alloc, idx, raw);
        return Voronoi.simplify(alloc, clipped);
    }

    pub fn renderBounds(alloc: std.mem.Allocator): (([]u8)?)! {
        let p = Path.init(alloc);
        defer p.deinit();
        try p.rect(_.xmin, _.ymin, _.xmax - _.xmin, _.ymax - _.ymin);
        return p.toOwnedValue();
    }

    pub fn renderCell(alloc: std.mem.Allocator, idx: usize): (([]u8)?)! {
        const pts = (try _.clip(alloc, idx)) ?? return null;
        defer { unsafe { alloc.free(pts); } }
        if (pts.len == 0) return null;
        let p = Path.init(alloc); defer p.deinit();
        try p.moveTo(pts[0], pts[1]);
        let n = pts.len;
        while (n > 2 && pts[0] == pts[n - 2] && pts[1] == pts[n - 1]) n -= 2;
        let k: usize = 2;
        while (k < n) { if (pts[k] != pts[k - 2] || pts[k + 1] != pts[k - 1]) try p.lineTo(pts[k], pts[k + 1]); k += 2; }
        try p.closePath();
        return p.toOwnedValue();
    }

    pub fn cellPolygon(alloc: std.mem.Allocator, idx: usize): (([][2]f64)?)! {
        const pts = (try _.clip(alloc, idx)) ?? return null;
        defer { unsafe { alloc.free(pts); } }
        if (pts.len == 0) return null;
        let poly = Polygon.init(alloc); defer poly.deinit();
        try poly.moveTo(pts[0], pts[1]);
        let n = pts.len;
        while (n > 2 && pts[0] == pts[n - 2] && pts[1] == pts[n - 1]) n -= 2;
        let k: usize = 2;
        while (k < n) { if (pts[k] != pts[k - 2] || pts[k + 1] != pts[k - 1]) try poly.lineTo(pts[k], pts[k + 1]); k += 2; }
        try poly.closePath();
        return poly.toOwnedValue();
    }

    pub fn render(alloc: std.mem.Allocator): (([]u8)?)! {
        if (_.delaunay.hull.len <= 1) return null;
        let p = Path.init(alloc);
        defer p.deinit();
        for (i of 0.._.delaunay.halfedges.len) {
            const j = _.delaunay.halfedges[i];
            if (j < @as(i32, @intCast(i))) continue;
            const ti = (i / 3) * 2;
            const tj = (@as(usize, @intCast(j)) / 3) * 2;
            try _.renderSegmentToPath(&p, _.circumcenters[ti], _.circumcenters[ti + 1], _.circumcenters[tj], _.circumcenters[tj + 1]);
        }
        let h1: usize = _.delaunay.hull[_.delaunay.hull.len - 1];
        for (hi of 0.._.delaunay.hull.len) {
            const h0 = h1;
            h1 = _.delaunay.hull[hi];
            const t = (@as(usize, @intCast(_.delaunay.inedges[h1])) / 3) * 2;
            const x = _.circumcenters[t]; const y = _.circumcenters[t + 1];
            const v = h0 * 4;
            if (proj := _.project(x, y, _.vectors[v + 2], _.vectors[v + 3])) {
                try _.renderSegmentToPath(&p, x, y, proj[0], proj[1]);
            }
        }
        return p.toOwnedValue();
    }

    fn renderSegmentToPath(p: *Path, x0: f64, y0: f64, x1: f64, y1: f64): void! {
        const c0 = _.regioncode(x0, y0);
        const c1 = _.regioncode(x1, y1);
        if (c0 == 0 && c1 == 0) {
            try p.moveTo(x0, y0); try p.lineTo(x1, y1);
        } else if (seg := _.clipSegment(x0, y0, x1, y1, c0, c1)) {
            try p.moveTo(seg[0], seg[1]); try p.lineTo(seg[2], seg[3]);
        }
    }
}
