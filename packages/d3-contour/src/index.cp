// Source: npm/d3-contour@4.0.3 (https://github.com/d3/d3-contour, ISC) | Upstream LOC: 413 -> CP LOC: 478 (115.7%)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub const ContourError = error{ InvalidValue, InvalidSize, InvalidCellSize, InvalidBandwidth, OutOfMemory };
pub struct Point { x: f64, y: f64, pub static fn init(x: f64, y: f64): Point { return Point{ x: x, y: y }; } }
pub struct Segment { p0: Point, p1: Point, pub static fn init(x0: f64, y0: f64, x1: f64, y1: f64): Segment { return Segment{ p0: Point.init(x0, y0), p1: Point.init(x1, y1) }; } }
pub struct Ring { points: std.ArrayListUnmanaged(Point) = .empty, pub static fn init(): Ring { return Ring{ points: .empty }; } pub fn deinit(*_, allocator: std.mem.Allocator) { _.points.deinit(allocator); } }
pub struct Polygon { rings: std.ArrayListUnmanaged(Ring) = .empty, pub static fn init(): Polygon { return Polygon{ rings: .empty }; } pub fn deinit(*_, allocator: std.mem.Allocator) { for (*r of _.rings.items) r.deinit(allocator); _.rings.deinit(allocator); } }
pub struct ContourMultiPolygon {
    geometry_type: []const u8 = "MultiPolygon", value: f64, coordinates: std.ArrayListUnmanaged(Polygon) = .empty,
    pub static fn init(val: f64): ContourMultiPolygon { return ContourMultiPolygon{ geometry_type: "MultiPolygon", value: val, coordinates: .empty }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) { for (*p of _.coordinates.items) p.deinit(allocator); _.coordinates.deinit(allocator); }
}
pub struct DataPoint {
    x: f64, y: f64, weight: f64 = 1.0,
    pub static fn init(x: f64, y: f64): DataPoint { return DataPoint{ x: x, y: y, weight: 1.0 }; }
    pub static fn initWeighted(x: f64, y: f64, weight: f64): DataPoint { return DataPoint{ x: x, y: y, weight: weight }; }
}
pub const ThresholdSpec = union(enum) { sturges, count: usize, explicit: []const f64 };

pub fn area(ring: []const Point): f64 {
    const n = ring.len;
    if (n == 0) return 0.0;
    let acc: f64 = ring[n - 1].y * ring[0].x - ring[n - 1].x * ring[0].y;
    for (i of 1..n) acc += ring[i - 1].y * ring[i].x - ring[i - 1].x * ring[i].y;
    return acc;
}
pub fn within(p: f64, q: f64, r: f64): bool { return (p <= q && q <= r) || (r <= q && q <= p); }
pub fn collinear(a: Point, b: Point, c: Point): bool { return (b.x - a.x) * (c.y - a.y) == (c.x - a.x) * (b.y - a.y); }
pub fn segmentContains(a: Point, b: Point, c: Point): bool {
    if (!collinear(a, b, c)) return false;
    return if (a.x == b.x) within(a.y, c.y, b.y) else within(a.x, c.x, b.x);
}
pub fn ringContains(ring: []const Point, point: Point): i32 {
    const n = ring.len;
    if (n == 0) return -1;
    let inside: i32 = -1;
    let j: usize = n - 1;
    for (i of 0..n) {
        const pi = ring[i];
        const pj = ring[j];
        if (segmentContains(pi, pj, point)) return 0;
        if ((pi.y > point.y) != (pj.y > point.y) && point.x < (pj.x - pi.x) * (point.y - pi.y) / (pj.y - pi.y) + pi.x) inside = -inside;
        j = i;
    }
    return inside;
}
pub fn contains(ring: []const Point, hole: []const Point): i32 {
    for (pt of hole) { const c = ringContains(ring, pt); if (c != 0) return c; }
    return 0;
}
pub fn finite(x: f64): f64 { return if (std.math.isFinite(x)) x else std.math.nan(f64); }
pub fn above(x: f64, value: f64): bool { return !std.math.isNan(x) && x >= value; }
pub fn valid(v: f64): f64 { return if (std.math.isNan(v)) -std.math.inf(f64) else v; }
fn mathSign(x: f64): f64 { return if (std.math.isNan(x)) x else if (x > 0.0) 1.0 else if (x < 0.0) -1.0 else 0.0; }
pub fn smooth1(x: f64, v0: f64, v1: f64, value: f64): f64 {
    const a = value - v0;
    const b = v1 - v0;
    const d: f64 = if (std.math.isFinite(a) || std.math.isFinite(b)) a / b else mathSign(a) / mathSign(b);
    return if (std.math.isNan(d)) x else x + d - 0.5;
}
pub fn thresholdSturges(n: usize): usize {
    if (n == 0) return 1;
    const val = @ceil(@log(@as(f64, @floatFromInt(n))) / std.math.ln2) + 1.0;
    return @as(usize, @intFromFloat(@max(1.0, val)));
}
pub fn extentFinite(values: []const f64): [2]f64 {
    let lo: f64 = std.math.inf(f64);
    let hi: f64 = -std.math.inf(f64);
    let found = false;
    for (v of values) {
        const fv = finite(v);
        if (!std.math.isNan(fv)) {
            if (!found) { lo = fv; hi = fv; found = true; } else { if (fv < lo) lo = fv; if (fv > hi) hi = fv; }
        }
    }
    return if (found) .{ lo, hi } else .{ std.math.nan(f64), std.math.nan(f64) };
}
pub fn maxValue(values: []const f64): f64 {
    let best: f64 = -std.math.inf(f64);
    let found = false;
    for (v of values) if (!std.math.isNan(v) && (!found || v > best)) { best = v; found = true; }
    return if (found) best else 0.0;
}
fn tickIncrement(start: f64, stop: f64, count: usize): f64 {
    if (count == 0) return 1.0;
    const step = (stop - start) / @max(0.0, @as(f64, @floatFromInt(count)));
    const power = @floor(@log10(step));
    const err = step / std.math.pow(f64, 10.0, power);
    const factor: f64 = if (err >= @sqrt(50.0)) 10.0 else if (err >= @sqrt(10.0)) 5.0 else if (err >= @sqrt(2.0)) 2.0 else 1.0;
    return if (power < 0.0) -(std.math.pow(f64, 10.0, -power) / factor) else std.math.pow(f64, 10.0, power) * factor;
}
pub fn niceInterval(start: f64, stop: f64, count: usize): [2]f64 {
    if (start == stop || count == 0 || !std.math.isFinite(start) || !std.math.isFinite(stop)) return .{ start, stop };
    let s = start;
    let e = stop;
    let prestep: f64 = 0.0;
    for (_iter of 0..10) {
        const step = tickIncrement(s, e, count);
        if (step == prestep || step == 0.0 || !std.math.isFinite(step)) break;
        if (step > 0.0) { s = @floor(s / step) * step; e = @ceil(e / step) * step; } else { s = @ceil(s * step) / step; e = @floor(e * step) / step; }
        prestep = step;
    }
    return .{ s, e };
}
pub fn ticks(allocator: std.mem.Allocator, start: f64, stop: f64, count: usize): ContourError!std.ArrayListUnmanaged(f64) {
    let out: std.ArrayListUnmanaged(f64) = .empty;
    errdefer out.deinit(allocator);
    if (count == 0 || !std.math.isFinite(start) || !std.math.isFinite(stop)) return out;
    if (start == stop) { try out.append(allocator, start); return out; }
    const reverse = stop < start;
    const lo = if (reverse) stop else start;
    const hi = if (reverse) start else stop;
    const inc = tickIncrement(lo, hi, count);
    if (inc == 0.0 || !std.math.isFinite(inc)) return out;
    if (inc > 0.0) {
        let idx = @as(i64, @intFromFloat(@ceil(lo / inc)));
        const iStop = @as(i64, @intFromFloat(@floor(hi / inc)));
        while (idx <= iStop) : (idx += 1) try out.append(allocator, @as(f64, @floatFromInt(idx)) * inc);
    } else {
        const inv = -inc;
        let idx = @as(i64, @intFromFloat(@ceil(lo * inv)));
        const iStop = @as(i64, @intFromFloat(@floor(hi * inv)));
        while (idx <= iStop) : (idx += 1) try out.append(allocator, @as(f64, @floatFromInt(idx)) / inv);
    }
    if (reverse && out.items.len > 1) std.mem.reverse(f64, out.items);
    return out;
}
fn blur1D(src: []const f64, dst: []f64, start: usize, stop: usize, step: usize, radius: f64) {
    const r: usize = @as(usize, @intFromFloat(@floor(radius)));
    const w: f64 = 2.0 * @as(f64, @floatFromInt(r)) + 1.0;
    const len = (stop - start) / step;
    if (len == 0) return;
    let sum: f64 = 0.0;
    const rS: i64 = @as(i64, @intCast(r));
    const lenS: i64 = @as(i64, @intCast(len));
    let k: i64 = -rS;
    while (k <= rS) : (k += 1) {
        const c: usize = if (k < 0) 0 else if (k >= lenS) len - 1 else @as(usize, @intCast(k));
        sum += src[start + c * step];
    }
    for (i of 0..len) {
        dst[start + i * step] = sum / w;
        const iS: i64 = @as(i64, @intCast(i));
        const rem: usize = if (iS - rS < 0) 0 else @as(usize, @intCast(iS - rS));
        const add: usize = if (iS + rS + 1 >= lenS) len - 1 else @as(usize, @intCast(iS + rS + 1));
        sum += src[start + add * step] - src[start + rem * step];
    }
}
pub fn blur2(allocator: std.mem.Allocator, data: []f64, width: usize, height: usize, radius: f64): ContourError!void {
    if (radius <= 0.0 || width == 0 || height == 0) return;
    const tmp = try unsafe { allocator.alloc(f64, width * height) };
    defer { unsafe { allocator.free(tmp); } }
    for (_p of 0..3) {
        for (y of 0..height) blur1D(data, tmp, y * width, (y + 1) * width, 1, radius);
        @memcpy(data, tmp);
    }
    for (_p of 0..3) {
        for (x of 0..width) blur1D(data, tmp, x, x + height * width, width, radius);
        @memcpy(data, tmp);
    }
}
fn getMarchingCase(caseIdx: u4, outBuf: *[2]Segment): usize {
    switch (caseIdx) {
        0, 15 => return 0,
        1 => { outBuf[0] = Segment.init(1.0, 1.5, 0.5, 1.0); return 1; },
        2 => { outBuf[0] = Segment.init(1.5, 1.0, 1.0, 1.5); return 1; },
        3 => { outBuf[0] = Segment.init(1.5, 1.0, 0.5, 1.0); return 1; },
        4 => { outBuf[0] = Segment.init(1.0, 0.5, 1.5, 1.0); return 1; },
        5 => { outBuf[0] = Segment.init(1.0, 1.5, 0.5, 1.0); outBuf[1] = Segment.init(1.0, 0.5, 1.5, 1.0); return 2; },
        6 => { outBuf[0] = Segment.init(1.0, 0.5, 1.0, 1.5); return 1; },
        7 => { outBuf[0] = Segment.init(1.0, 0.5, 0.5, 1.0); return 1; },
        8 => { outBuf[0] = Segment.init(0.5, 1.0, 1.0, 0.5); return 1; },
        9 => { outBuf[0] = Segment.init(1.0, 1.5, 1.0, 0.5); return 1; },
        10 => { outBuf[0] = Segment.init(0.5, 1.0, 1.0, 0.5); outBuf[1] = Segment.init(1.5, 1.0, 1.0, 1.5); return 2; },
        11 => { outBuf[0] = Segment.init(1.5, 1.0, 1.0, 0.5); return 1; },
        12 => { outBuf[0] = Segment.init(0.5, 1.0, 1.5, 1.0); return 1; },
        13 => { outBuf[0] = Segment.init(1.0, 1.5, 1.5, 1.0); return 1; },
        14 => { outBuf[0] = Segment.init(0.5, 1.0, 1.0, 1.5); return 1; },
    }
}
struct Fragment { start: i64, end: i64, ring: std.ArrayListUnmanaged(Point) = .empty }
fn pointIndex(point: Point, dx: usize): i64 {
    return @as(i64, @intFromFloat(@round(point.x * 2.0 + point.y * @as(f64, @floatFromInt(dx + 1)) * 4.0)));
}
fn smoothLinear(ring: *Ring, values: []const f64, dx: usize, dy: usize, value: f64) {
    const dxF: f64 = @floatFromInt(dx);
    const dyF: f64 = @floatFromInt(dy);
    for (*pt of ring.points.items) {
        const x = pt.x;
        const y = pt.y;
        const xt = @as(i64, @intFromFloat(@trunc(x)));
        const yt = @as(i64, @intFromFloat(@trunc(y)));
        if (xt >= 0 && yt >= 0) {
            const xtu = @as(usize, @intCast(xt));
            const ytu = @as(usize, @intCast(yt));
            if (xtu < dx && ytu < dy) {
                const v1 = valid(values[ytu * dx + xtu]);
                if (x > 0.0 && x < dxF && @as(f64, @floatFromInt(xt)) == x && xtu > 0) pt.x = smooth1(x, valid(values[ytu * dx + xtu - 1]), v1, value);
                if (y > 0.0 && y < dyF && @as(f64, @floatFromInt(yt)) == y && ytu > 0) pt.y = smooth1(y, valid(values[(ytu - 1) * dx + xtu]), v1, value);
            }
        }
    }
}
fn stitchSegment(alloc: std.mem.Allocator, byStart: *std.AutoHashMapUnmanaged(i64, *Fragment), byEnd: *std.AutoHashMapUnmanaged(i64, *Fragment), done: *std.ArrayListUnmanaged(Ring), seg: Segment, cx: i64, cy: i64, dx: usize): ContourError!void {
    const start = Point.init(seg.p0.x + @as(f64, @floatFromInt(cx)), seg.p0.y + @as(f64, @floatFromInt(cy)));
    const end = Point.init(seg.p1.x + @as(f64, @floatFromInt(cx)), seg.p1.y + @as(f64, @floatFromInt(cy)));
    const si = pointIndex(start, dx);
    const ei = pointIndex(end, dx);
    if (f := byEnd.get(si)) {
        if (g := byStart.get(ei)) {
            * = byEnd.remove(f.end);
            * = byStart.remove(g.start);
            if (f == g) {
                try f.ring.append(alloc, end);
                try done.append(alloc, Ring{ points: f.ring });
                unsafe { alloc.destroy(f); }
            } else {
                try f.ring.appendSlice(alloc, g.ring.items);
                f.end = g.end;
                g.ring.deinit(alloc);
                unsafe { alloc.destroy(g); }
                try byStart.put(alloc, f.start, f);
                try byEnd.put(alloc, f.end, f);
            }
        } else {
            * = byEnd.remove(f.end);
            try f.ring.append(alloc, end);
            f.end = ei;
            try byEnd.put(alloc, ei, f);
        }
    } else if (f := byStart.get(ei)) {
        * = byStart.remove(f.start);
        try f.ring.insert(alloc, 0, start);
        f.start = si;
        try byStart.put(alloc, si, f);
    } else {
        let frag = try unsafe { alloc.create(Fragment) };
        frag.* = Fragment{ start: si, end: ei, ring: .empty };
        errdefer { frag.ring.deinit(alloc); unsafe { alloc.destroy(frag); } }
        try frag.ring.append(alloc, start);
        try frag.ring.append(alloc, end);
        try byStart.put(alloc, si, frag);
        try byEnd.put(alloc, ei, frag);
    }
}
fn stitchCase(alloc: std.mem.Allocator, byStart: *std.AutoHashMapUnmanaged(i64, *Fragment), byEnd: *std.AutoHashMapUnmanaged(i64, *Fragment), done: *std.ArrayListUnmanaged(Ring), caseIdx: u4, cx: i64, cy: i64, dx: usize): ContourError!void {
    let segs: [2]Segment = undefined;
    const count = getMarchingCase(caseIdx, &segs);
    for (i of 0..count) try stitchSegment(alloc, byStart, byEnd, done, segs[i], cx, cy, dx);
}
fn bit(flag: bool): u4 { return if (flag) 1 else 0; }
fn isorings(alloc: std.mem.Allocator, values: []const f64, dx: usize, dy: usize, value: f64, done: *std.ArrayListUnmanaged(Ring)): ContourError!void {
    if (dx == 0 || dy == 0 || values.len < dx * dy) return;
    let byStart: std.AutoHashMapUnmanaged(i64, *Fragment) = .empty;
    let byEnd: std.AutoHashMapUnmanaged(i64, *Fragment) = .empty;
    defer {
        let it = byStart.valueIterator();
        while (ptr := it.next()) { ptr.*.ring.deinit(alloc); unsafe { alloc.destroy(ptr.*); } }
        byStart.deinit(alloc);
        byEnd.deinit(alloc);
    }
    const dxS: i64 = @as(i64, @intCast(dx)); const dyS: i64 = @as(i64, @intCast(dy));
    let x: i64 = -1; let y: i64 = -1;
    let t1: u4 = bit(above(values[0], value));
    try stitchCase(alloc, &byStart, &byEnd, done, t1 << 1, x, y, dx);
    while (x + 1 < dxS - 1) {
        x += 1;
        const t0 = t1;
        t1 = bit(above(values[@as(usize, @intCast(x)) + 1], value));
        try stitchCase(alloc, &byStart, &byEnd, done, t0 | (t1 << 1), x, y, dx);
    }
    try stitchCase(alloc, &byStart, &byEnd, done, t1, x + 1, y, dx);
    while (y + 1 < dyS - 1) {
        y += 1;
        const yu = @as(usize, @intCast(y));
        x = -1;
        t1 = bit(above(values[yu * dx + dx], value));
        let t2: u4 = bit(above(values[yu * dx], value));
        try stitchCase(alloc, &byStart, &byEnd, done, (t1 << 1) | (t2 << 2), x, y, dx);
        while (x + 1 < dxS - 1) {
            x += 1;
            const xu = @as(usize, @intCast(x));
            const t0 = t1;
            t1 = bit(above(values[yu * dx + dx + xu + 1], value));
            const t3 = t2;
            t2 = bit(above(values[yu * dx + xu + 1], value));
            try stitchCase(alloc, &byStart, &byEnd, done, t0 | (t1 << 1) | (t2 << 2) | (t3 << 3), x, y, dx);
        }
        try stitchCase(alloc, &byStart, &byEnd, done, t1 | (t2 << 3), x + 1, y, dx);
    }
    y += 1;
    const yL = @as(usize, @intCast(y));
    x = -1;
    let t2L: u4 = bit(above(values[yL * dx], value));
    try stitchCase(alloc, &byStart, &byEnd, done, t2L << 2, x, y, dx);
    while (x + 1 < dxS - 1) {
        x += 1;
        const t3 = t2L;
        t2L = bit(above(values[yL * dx + @as(usize, @intCast(x)) + 1], value));
        try stitchCase(alloc, &byStart, &byEnd, done, (t2L << 2) | (t3 << 3), x, y, dx);
    }
    try stitchCase(alloc, &byStart, &byEnd, done, t2L << 3, x + 1, y, dx);
}

pub struct Contours {
    dx: usize = 1, dy: usize = 1, smooth_enabled: bool = true,
    threshold_spec: ThresholdSpec = ThresholdSpec.sturges,
    pub static fn init(): Contours { return Contours{}; }
    pub fn size(*_, width: usize, height: usize): *Contours { _.dx = width; _.dy = height; return _; }
    pub fn getSize(): [2]usize { return .{ _.dx, _.dy }; }
    pub fn smooth(*_, enabled: bool): *Contours { _.smooth_enabled = enabled; return _; }
    pub fn getSmooth(): bool { return _.smooth_enabled; }
    pub fn thresholdsCount(*_, count: usize): *Contours { _.threshold_spec = ThresholdSpec{ .count = count }; return _; }
    pub fn thresholdsValues(*_, values: []const f64): *Contours { _.threshold_spec = ThresholdSpec{ .explicit = values }; return _; }
    pub fn thresholdsSturges(*_): *Contours { _.threshold_spec = ThresholdSpec.sturges; return _; }

    pub fn contour(allocator: std.mem.Allocator, values: []const f64, value: f64): ContourError!ContourMultiPolygon {
        if (std.math.isNan(value)) return ContourError.InvalidValue;
        let rings: std.ArrayListUnmanaged(Ring) = .empty;
        defer rings.deinit(allocator);
        try isorings(allocator, values, _.dx, _.dy, value, &rings);
        let result = ContourMultiPolygon.init(value);
        errdefer result.deinit(allocator);
        let holes = ManagedVec<Ring>.init(allocator);
        defer { for (*h of holes.items) h.deinit(allocator); holes.deinit(); }
        for (*r of rings.items) {
            if (_.smooth_enabled) smoothLinear(r, values, _.dx, _.dy, value);
            if (area(r.points.items) > 0.0) {
                let poly = Polygon.init();
                errdefer poly.deinit(allocator);
                try poly.rings.append(allocator, r);
                try result.coordinates.append(allocator, poly);
            } else try holes.push(r);
        }
        for (hi of 0..holes.items.len) {
            for (pi of 0..result.coordinates.items.len) {
                if (contains(result.coordinates.items[pi].rings.items[0].points.items, holes.items[hi].points.items) != -1) {
                    try result.coordinates.items[pi].rings.append(allocator, holes.items[hi]);
                    holes.items[hi] = Ring.init();
                    break;
                }
            }
        }
        return result;
    }

    pub fn compute(allocator: std.mem.Allocator, values: []const f64): ContourError!std.ArrayListUnmanaged(ContourMultiPolygon) {
        let tz: std.ArrayListUnmanaged(f64) = .empty;
        defer tz.deinit(allocator);
        switch (_.threshold_spec) {
            .explicit => |vals| { try tz.appendSlice(allocator, vals); std.mem.sort(f64, tz.items, {}, std.sort.asc(f64)); },
            .sturges, .count => {
                const count: usize = switch (_.threshold_spec) { .sturges => thresholdSturges(values.len), .count => |c| c, .explicit => 0 };
                const e = extentFinite(values);
                if (!std.math.isNan(e[0]) && !std.math.isNan(e[1])) {
                    const niced = niceInterval(e[0], e[1], count);
                    tz = try ticks(allocator, niced[0], niced[1], count);
                    while (tz.items.len > 0 && tz.items[tz.items.len - 1] >= e[1]) * = tz.pop();
                    while (tz.items.len > 1 && tz.items[1] < e[0]) * = tz.orderedRemove(0);
                }
            },
        }
        let out: std.ArrayListUnmanaged(ContourMultiPolygon) = .empty;
        errdefer { for (*item of out.items) item.deinit(allocator); out.deinit(allocator); }
        for (v of tz.items) try out.append(allocator, try _.contour(allocator, values, v));
        return out;
    }
}

fn transformGeometry(geometry: *ContourMultiPolygon, k: u5, offset: f64) {
    const scale: f64 = @floatFromInt(@as(usize, 1) << k);
    for (*poly of geometry.coordinates.items) for (*ring of poly.rings.items) for (*pt of ring.points.items) {
        pt.x = pt.x * scale - offset;
        pt.y = pt.y * scale - offset;
    }
}

pub struct DensityContours {
    values: []f64, n: usize, m: usize, k: u5, offset: f64, pow4k: f64,
    pub fn deinit(*_, allocator: std.mem.Allocator) { unsafe { allocator.free(_.values); } }
    pub fn maxDensity(): f64 { return maxValue(_.values) / _.pow4k; }
    pub fn contour(allocator: std.mem.Allocator, value: f64): ContourError!ContourMultiPolygon {
        let gen = Contours.init();
        * = gen.size(_.n, _.m);
        let c = try gen.contour(allocator, _.values, value * _.pow4k);
        transformGeometry(&c, _.k, _.offset);
        c.value = value;
        return c;
    }
}

pub struct ContourDensity {
    dx: f64 = 960.0, dy: f64 = 500.0, r: f64 = 20.0, k: u5 = 2, o: f64 = 60.0, n: usize = 270, m: usize = 155,
    threshold_spec: ThresholdSpec = ThresholdSpec{ .count = 20 },
    pub static fn init(): ContourDensity { let d = ContourDensity{}; d.recomputeGridDims(); return d; }
    fn recomputeGridDims(*_) {
        _.o = _.r * 3.0;
        const wRaw = @as(i64, @intFromFloat(@trunc(_.dx + _.o * 2.0)));
        const hRaw = @as(i64, @intFromFloat(@trunc(_.dy + _.o * 2.0)));
        _.n = if (wRaw > 0) @as(usize, @intCast(wRaw)) >> _.k else 0;
        _.m = if (hRaw > 0) @as(usize, @intCast(hRaw)) >> _.k else 0;
    }
    pub fn size(*_, width: f64, height: f64): ContourError!*ContourDensity {
        if (!(width >= 0.0 && height >= 0.0)) return ContourError.InvalidSize;
        _.dx = width; _.dy = height; _.recomputeGridDims(); return _;
    }
    pub fn getSize(): [2]f64 { return .{ _.dx, _.dy }; }
    pub fn cellSize(*_, cell: f64): ContourError!*ContourDensity {
        if (!(cell >= 1.0)) return ContourError.InvalidCellSize;
        _.k = @as(u5, @intFromFloat(@min(30.0, @max(0.0, @floor(@log(cell) / std.math.ln2)))));
        _.recomputeGridDims(); return _;
    }
    pub fn getCellSize(): usize { return @as(usize, 1) << _.k; }
    pub fn bandwidth(*_, bw: f64): ContourError!*ContourDensity {
        if (!(bw >= 0.0)) return ContourError.InvalidBandwidth;
        _.r = (@sqrt(4.0 * bw * bw + 1.0) - 1.0) / 2.0;
        _.recomputeGridDims(); return _;
    }
    pub fn getBandwidth(): f64 { return @sqrt(_.r * (_.r + 1.0)); }
    pub fn thresholdsCount(*_, count: usize): *ContourDensity { _.threshold_spec = ThresholdSpec{ .count = count }; return _; }
    pub fn thresholdsValues(*_, values: []const f64): *ContourDensity { _.threshold_spec = ThresholdSpec{ .explicit = values }; return _; }

    pub fn grid(allocator: std.mem.Allocator, data: []const DataPoint): ContourError![]f64 {
        const total = _.n * _.m;
        let values = try unsafe { allocator.alloc(f64, total) };
        @memset(values, 0.0);
        const pow2k = std.math.pow(f64, 2.0, -@as(f64, @floatFromInt(_.k)));
        const nF: f64 = @floatFromInt(_.n);
        const mF: f64 = @floatFromInt(_.m);
        for (d of data) {
            const xi = (d.x + _.o) * pow2k;
            const yi = (d.y + _.o) * pow2k;
            const wi = d.weight;
            if (wi != 0.0 && xi >= 0.0 && xi < nF && yi >= 0.0 && yi < mF) {
                const x0 = @as(usize, @intFromFloat(@floor(xi)));
                const y0 = @as(usize, @intFromFloat(@floor(yi)));
                const xt = xi - @as(f64, @floatFromInt(x0)) - 0.5;
                const yt = yi - @as(f64, @floatFromInt(y0)) - 0.5;
                const idx00 = x0 + y0 * _.n;
                if (idx00 < total) values[idx00] += (1.0 - xt) * (1.0 - yt) * wi;
                if (x0 + 1 < _.n && idx00 + 1 < total) values[idx00 + 1] += xt * (1.0 - yt) * wi;
                if (y0 + 1 < _.m && x0 + 1 < _.n && idx00 + _.n + 1 < total) values[idx00 + _.n + 1] += xt * yt * wi;
                if (y0 + 1 < _.m && idx00 + _.n < total) values[idx00 + _.n] += (1.0 - xt) * yt * wi;
            }
        }
        try blur2(allocator, values, _.n, _.m, _.r * pow2k);
        return values;
    }

    pub fn contoursFor(allocator: std.mem.Allocator, data: []const DataPoint): ContourError!DensityContours {
        const values = try _.grid(allocator, data);
        const pow4k = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(@as(usize, _.k) * 2)));
        return DensityContours{ values: values, n: _.n, m: _.m, k: _.k, offset: _.o, pow4k: pow4k };
    }

    pub fn compute(allocator: std.mem.Allocator, data: []const DataPoint): ContourError!std.ArrayListUnmanaged(ContourMultiPolygon) {
        const values = try _.grid(allocator, data); defer unsafe { allocator.free(values); }
        const pow4k = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(@as(usize, _.k) * 2)));
        let tz: std.ArrayListUnmanaged(f64) = .empty; defer tz.deinit(allocator);
        switch (_.threshold_spec) {
            .explicit => |vals| try tz.appendSlice(allocator, vals),
            .sturges, .count => {
                const count: usize = switch (_.threshold_spec) { .sturges => thresholdSturges(values.len), .count => |c| c, .explicit => 0 };
                const maxDens = maxValue(values) / pow4k;
                if (maxDens > 0.0) tz = try ticks(allocator, std.math.floatMin(f64), maxDens, count);
            },
        }
        let scaledTz: std.ArrayListUnmanaged(f64) = .empty; defer scaledTz.deinit(allocator);
        for (v of tz.items) try scaledTz.append(allocator, v * pow4k);
        let gen = Contours.init(); * = gen.size(_.n, _.m); * = gen.thresholdsValues(scaledTz.items);
        let results = try gen.compute(allocator, values);
        for (i of 0..results.items.len) { if (i < tz.items.len) results.items[i].value = tz.items[i]; transformGeometry(&results.items[i], _.k, _.o); }
        return results;
    }
}

pub fn contours(): Contours { return Contours.init(); }
pub fn contourDensity(): ContourDensity { return ContourDensity.init(); }
