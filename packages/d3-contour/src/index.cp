// Source: npm/d3-contour@4.0.3 (https://github.com/d3/d3-contour, ISC) | Upstream LOC: 413 -> CP LOC: 1197 (289.8%)

const std = @import("std");

/// Error set returned by `d3-contour` operations.
pub const ContourError = error{
    /// Raised when a threshold value is `NaN`.
    InvalidValue,
    /// Raised when grid dimensions are negative or invalid.
    InvalidSize,
    /// Raised when `cellSize` is less than `1`.
    InvalidCellSize,
    /// Raised when `bandwidth` is negative or `NaN`.
    InvalidBandwidth,
    /// Memory allocation failure.
    OutOfMemory,
};

/// 2D point `[x, y]` in contour or data coordinate space.
pub struct Point {
    x: f64,
    y: f64,

    /// Creates a `Point` from `(x, y)` coordinates.
    pub static fn init(x: f64, y: f64): Point {
        return Point{ x: x, y: y };
    }
}

/// Directed line segment used in the marching-squares lookup table.
pub struct Segment {
    p0: Point,
    p1: Point,

    pub static fn init(x0: f64, y0: f64, x1: f64, y1: f64): Segment {
        return Segment{
            p0: Point.init(x0, y0),
            p1: Point.init(x1, y1),
        };
    }
}

/// A closed ring of 2D points (GeoJSON linear ring).
pub struct Ring {
    points: std.ArrayListUnmanaged(Point) = .empty,

    /// Creates an empty `Ring`.
    pub static fn init(): Ring {
        return Ring{ points: .empty };
    }

    /// Releases memory owned by this ring.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.points.deinit(allocator);
    }
}

/// A GeoJSON polygon consisting of an exterior ring at index 0 followed by optional hole rings.
pub struct Polygon {
    rings: std.ArrayListUnmanaged(Ring) = .empty,

    /// Creates an empty `Polygon`.
    pub static fn init(): Polygon {
        return Polygon{ rings: .empty };
    }

    /// Releases all rings owned by this polygon.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*r of _.rings.items) {
            r.deinit(allocator);
        }
        _.rings.deinit(allocator);
    }
}

/// GeoJSON `MultiPolygon` contour geometry with associated threshold `value`.
pub struct ContourMultiPolygon {
    /// Always `"MultiPolygon"` per GeoJSON / `d3-contour` specification.
    geometry_type: []const u8 = "MultiPolygon",
    /// Threshold value for this contour level.
    value: f64,
    /// Array of polygons (each polygon is `[exterior, ...holes]`).
    coordinates: std.ArrayListUnmanaged(Polygon) = .empty,

    /// Creates an empty `ContourMultiPolygon` for threshold `val`.
    pub static fn init(val: f64): ContourMultiPolygon {
        return ContourMultiPolygon{
            geometry_type: "MultiPolygon",
            value: val,
            coordinates: .empty,
        };
    }

    /// Releases all polygons and rings owned by this contour geometry.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*poly of _.coordinates.items) {
            poly.deinit(allocator);
        }
        _.coordinates.deinit(allocator);
    }
}

/// Input datum for `ContourDensity` (x, y coordinates and optional weight).
pub struct DataPoint {
    x: f64,
    y: f64,
    weight: f64 = 1.0,

    /// Creates a unit-weight `DataPoint`.
    pub static fn init(x: f64, y: f64): DataPoint {
        return DataPoint{ x: x, y: y, weight: 1.0 };
    }

    /// Creates a weighted `DataPoint`.
    pub static fn initWeighted(x: f64, y: f64, weight: f64): DataPoint {
        return DataPoint{ x: x, y: y, weight: weight };
    }
}

/// Threshold configuration matching `d3-contour`'s `thresholds(...)` polymorphism:
/// Sturges' formula (default), a target tick count, or an explicit slice of threshold values.
pub const ThresholdSpec = union(enum) {
    sturges,
    count: usize,
    explicit: []const f64,
};

/// Signed twice-area of a closed ring (positive for exterior rings, negative for holes).
pub fn area(ring: []const Point): f64 {
    const n = ring.len;
    if (n == 0) {
        return 0.0;
    }
    let acc: f64 = ring[n - 1].y * ring[0].x - ring[n - 1].x * ring[0].y;
    let i: usize = 1;
    while (i < n) {
        acc += ring[i - 1].y * ring[i].x - ring[i - 1].x * ring[i].y;
        i += 1;
    }
    return acc;
}

/// Returns `true` if `q` lies between `p` and `r` (inclusive).
pub fn within(p: f64, q: f64, r: f64): bool {
    return (p <= q && q <= r) || (r <= q && q <= p);
}

/// Returns `true` if points `a`, `b`, and `c` are collinear.
pub fn collinear(a: Point, b: Point, c: Point): bool {
    return (b.x - a.x) * (c.y - a.y) == (c.x - a.x) * (b.y - a.y);
}

/// Returns `true` if point `c` lies on line segment `[a, b]`.
pub fn segmentContains(a: Point, b: Point, c: Point): bool {
    if (!collinear(a, b, c)) {
        return false;
    }
    if (a.x == b.x) {
        return within(a.y, c.y, b.y);
    }
    return within(a.x, c.x, b.x);
}

/// Ray-casting point-in-ring test: returns `1` if strictly inside, `-1` if outside, `0` if on edge.
pub fn ringContains(ring: []const Point, point: Point): i32 {
    const x = point.x;
    const y = point.y;
    let inside: i32 = -1;
    const n = ring.len;
    if (n == 0) {
        return -1;
    }
    let i: usize = 0;
    let j: usize = n - 1;
    while (i < n) {
        const pi = ring[i];
        const pj = ring[j];
        if (segmentContains(pi, pj, point)) {
            return 0;
        }
        const yi = pi.y;
        const yj = pj.y;
        if ((yi > y) != (yj > y)) {
            const xi = pi.x;
            const xj = pj.x;
            if (x < (xj - xi) * (y - yi) / (yj - yi) + xi) {
                inside = -inside;
            }
        }
        j = i;
        i += 1;
    }
    return inside;
}

/// Tests whether `ring` contains `hole` (returns `1` inside, `-1` outside, `0` boundary).
pub fn contains(ring: []const Point, hole: []const Point): i32 {
    let i: usize = 0;
    while (i < hole.len) {
        const c = ringContains(ring, hole[i]);
        if (c != 0) {
            return c;
        }
        i += 1;
    }
    return 0;
}

/// Returns `x` if finite, otherwise `NaN` (used when computing finite extent).
pub fn finite(x: f64): f64 {
    return if (std.math.isFinite(x)) x else std.math.nan(f64);
}

/// Returns `true` if `x` is valid (non-NaN) and `>= value`.
pub fn above(x: f64, value: f64): bool {
    return !std.math.isNan(x) && x >= value;
}

/// During smoothing, treats any `NaN` value as `-Infinity`.
pub fn valid(v: f64): f64 {
    return if (std.math.isNan(v)) -std.math.inf(f64) else v;
}

/// Computes `Math.sign(x)` as `-1.0`, `0.0`, `1.0`, or `NaN`.
fn mathSign(x: f64): f64 {
    if (std.math.isNan(x)) {
        return x;
    }
    if (x > 0.0) {
        return 1.0;
    }
    if (x < 0.0) {
        return -1.0;
    }
    return 0.0;
}

/// Linear interpolation helper for contour vertex smoothing.
pub fn smooth1(x: f64, v0: f64, v1: f64, value: f64): f64 {
    const a = value - v0;
    const b = v1 - v0;
    const d: f64 = if (std.math.isFinite(a) || std.math.isFinite(b))
        a / b
    else
        mathSign(a) / mathSign(b);
    return if (std.math.isNan(d)) x else x + d - 0.5;
}

/// Sturges' formula from `d3-array`: `ceil(log2(n)) + 1`.
pub fn thresholdSturges(n: usize): usize {
    if (n == 0) {
        return 1;
    }
    const nf: f64 = @floatFromInt(n);
    const val = @ceil(@log(nf) / std.math.ln2) + 1.0;
    return @as(usize, @intFromFloat(@max(1.0, val)));
}

/// Computes the finite `[min, max]` extent of `values`.
pub fn extentFinite(values: []const f64): [2]f64 {
    let lo: f64 = std.math.inf(f64);
    let hi: f64 = -std.math.inf(f64);
    let found = false;
    for (v of values) {
        const fv = finite(v);
        if (!std.math.isNan(fv)) {
            if (!found) {
                lo = fv;
                hi = fv;
                found = true;
            } else {
                if (fv < lo) lo = fv;
                if (fv > hi) hi = fv;
            }
        }
    }
    if (!found) {
        return .{ std.math.nan(f64), std.math.nan(f64) };
    }
    return .{ lo, hi };
}

/// Returns the maximum non-NaN value in `values` (or `0.0` if empty/all-NaN).
pub fn maxValue(values: []const f64): f64 {
    let best: f64 = -std.math.inf(f64);
    let found = false;
    for (v of values) {
        if (!std.math.isNan(v)) {
            if (!found || v > best) {
                best = v;
                found = true;
            }
        }
    }
    return if (found) best else 0.0;
}

/// D3 `tickIncrement(start, stop, count)` helper for `nice` and `ticks`.
fn tickIncrement(start: f64, stop: f64, count: usize): f64 {
    if (count == 0) {
        return 1.0;
    }
    const countF: f64 = @floatFromInt(count);
    const step = (stop - start) / @max(0.0, countF);
    const power = @floor(@log10(step));
    const err = step / std.math.pow(f64, 10.0, power);
    const e10 = @sqrt(50.0);
    const e5 = @sqrt(10.0);
    const e2 = @sqrt(2.0);
    const factor: f64 = if (err >= e10) 10.0 else if (err >= e5) 5.0 else if (err >= e2) 2.0 else 1.0;
    if (power < 0.0) {
        const inc = std.math.pow(f64, 10.0, -power) / factor;
        return -inc;
    }
    return std.math.pow(f64, 10.0, power) * factor;
}

/// D3 `nice(start, stop, count)` interval rounding.
pub fn niceInterval(start: f64, stop: f64, count: usize): [2]f64 {
    if (start == stop || count == 0 || !std.math.isFinite(start) || !std.math.isFinite(stop)) {
        return .{ start, stop };
    }
    let s = start;
    let e = stop;
    let prestep: f64 = 0.0;
    let iter: usize = 0;
    while (iter < 10) {
        const step = tickIncrement(s, e, count);
        if (step == prestep || step == 0.0 || !std.math.isFinite(step)) {
            break;
        }
        if (step > 0.0) {
            s = @floor(s / step) * step;
            e = @ceil(e / step) * step;
        } else {
            s = @ceil(s * step) / step;
            e = @floor(e * step) / step;
        }
        prestep = step;
        iter += 1;
    }
    return .{ s, e };
}

/// D3 `ticks(start, stop, count)` uniform tick generator.
pub fn ticks(allocator: std.mem.Allocator, start: f64, stop: f64, count: usize): ContourError!std.ArrayListUnmanaged(f64) {
    let out: std.ArrayListUnmanaged(f64) = .empty;
    if (count == 0 || !std.math.isFinite(start) || !std.math.isFinite(stop)) {
        return out;
    }
    if (start == stop) {
        out.append(allocator, start) catch return ContourError.OutOfMemory;
        return out;
    }
    const reverse = stop < start;
    const lo = if (reverse) stop else start;
    const hi = if (reverse) start else stop;
    const inc = tickIncrement(lo, hi, count);
    if (inc == 0.0 || !std.math.isFinite(inc)) {
        return out;
    }
    let iStart: i64 = 0;
    let iStop: i64 = 0;
    if (inc > 0.0) {
        iStart = @as(i64, @intFromFloat(@ceil(lo / inc)));
        iStop = @as(i64, @intFromFloat(@floor(hi / inc)));
        let idx = iStart;
        while (idx <= iStop) {
            const idxF: f64 = @floatFromInt(idx);
            out.append(allocator, idxF * inc) catch {
                out.deinit(allocator);
                return ContourError.OutOfMemory;
            };
            idx += 1;
        }
    } else {
        const inv = -inc;
        iStart = @as(i64, @intFromFloat(@ceil(lo * inv)));
        iStop = @as(i64, @intFromFloat(@floor(hi * inv)));
        let idx = iStart;
        while (idx <= iStop) {
            const idxF: f64 = @floatFromInt(idx);
            out.append(allocator, idxF / inv) catch {
                out.deinit(allocator);
                return ContourError.OutOfMemory;
            };
            idx += 1;
        }
    }
    if (reverse && out.items.len > 1) {
        std.mem.reverse(f64, out.items);
    }
    return out;
}

/// 1D sliding-window box blur pass matching `d3-array`'s `blur` core.
fn blur1D(src: []const f64, dst: []f64, start: usize, stop: usize, step: usize, radius: f64) {
    const r: usize = @as(usize, @intFromFloat(@floor(radius)));
    const w: f64 = 2.0 * @as(f64, @floatFromInt(r)) + 1.0;
    const len = (stop - start) / step;
    if (len == 0) {
        return;
    }
    let sum: f64 = 0.0;
    // Initialize window centered at index 0 with clamped boundary replication.
    const rSigned: i64 = @as(i64, @intCast(r));
    const lenSigned: i64 = @as(i64, @intCast(len));
    let k: i64 = -rSigned;
    while (k <= rSigned) {
        const clamped: usize = if (k < 0)
            0
        else if (k >= lenSigned)
            len - 1
        else
            @as(usize, @intCast(k));
        sum += src[start + clamped * step];
        k += 1;
    }
    let i: usize = 0;
    while (i < len) {
        dst[start + i * step] = sum / w;
        const iSigned: i64 = @as(i64, @intCast(i));
        const removeIdx: usize = if (iSigned - rSigned < 0) 0 else @as(usize, @intCast(iSigned - rSigned));
        const addIdx: usize = if (iSigned + rSigned + 1 >= lenSigned) len - 1 else @as(usize, @intCast(iSigned + rSigned + 1));
        sum += src[start + addIdx * step] - src[start + removeIdx * step];
        i += 1;
    }
}

/// 2D Gaussian-approximating box blur (3 passes horizontal + 3 passes vertical),
/// matching `blur2({ data, width, height }, r)` from `d3-array`.
pub fn blur2(allocator: std.mem.Allocator, data: []f64, width: usize, height: usize, radius: f64): ContourError!void {
    if (radius <= 0.0 || width == 0 || height == 0) {
        return;
    }
    const total = width * height;
    const tmp = allocator.alloc(f64, total) catch return ContourError.OutOfMemory;
    defer allocator.free(tmp);

    // 3 horizontal passes
    let pass: usize = 0;
    while (pass < 3) {
        let y: usize = 0;
        while (y < height) {
            const rowStart = y * width;
            blur1D(data, tmp, rowStart, rowStart + width, 1, radius);
            y += 1;
        }
        @memcpy(data, tmp);
        pass += 1;
    }

    // 3 vertical passes
    pass = 0;
    while (pass < 3) {
        let x: usize = 0;
        while (x < width) {
            blur1D(data, tmp, x, x + height * width, width, radius);
            x += 1;
        }
        @memcpy(data, tmp);
        pass += 1;
    }
}

/// Returns the marching-squares segments (0, 1, or 2) for a 4-bit cell mask `caseIdx` (`0..15`).
fn getMarchingCase(caseIdx: u4, outBuf: *[2]Segment): usize {
    return switch (caseIdx) {
        0 => 0,
        1 => blk: {
            outBuf[0] = Segment.init(1.0, 1.5, 0.5, 1.0);
            break :blk 1;
        },
        2 => blk: {
            outBuf[0] = Segment.init(1.5, 1.0, 1.0, 1.5);
            break :blk 1;
        },
        3 => blk: {
            outBuf[0] = Segment.init(1.5, 1.0, 0.5, 1.0);
            break :blk 1;
        },
        4 => blk: {
            outBuf[0] = Segment.init(1.0, 0.5, 1.5, 1.0);
            break :blk 1;
        },
        5 => blk: {
            outBuf[0] = Segment.init(1.0, 1.5, 0.5, 1.0);
            outBuf[1] = Segment.init(1.0, 0.5, 1.5, 1.0);
            break :blk 2;
        },
        6 => blk: {
            outBuf[0] = Segment.init(1.0, 0.5, 1.0, 1.5);
            break :blk 1;
        },
        7 => blk: {
            outBuf[0] = Segment.init(1.0, 0.5, 0.5, 1.0);
            break :blk 1;
        },
        8 => blk: {
            outBuf[0] = Segment.init(0.5, 1.0, 1.0, 0.5);
            break :blk 1;
        },
        9 => blk: {
            outBuf[0] = Segment.init(1.0, 1.5, 1.0, 0.5);
            break :blk 1;
        },
        10 => blk: {
            outBuf[0] = Segment.init(0.5, 1.0, 1.0, 0.5);
            outBuf[1] = Segment.init(1.5, 1.0, 1.0, 1.5);
            break :blk 2;
        },
        11 => blk: {
            outBuf[0] = Segment.init(1.5, 1.0, 1.0, 0.5);
            break :blk 1;
        },
        12 => blk: {
            outBuf[0] = Segment.init(0.5, 1.0, 1.5, 1.0);
            break :blk 1;
        },
        13 => blk: {
            outBuf[0] = Segment.init(1.0, 1.5, 1.5, 1.0);
            break :blk 1;
        },
        14 => blk: {
            outBuf[0] = Segment.init(0.5, 1.0, 1.0, 1.5);
            break :blk 1;
        },
        15 => 0,
    };
}

/// Internal open polyline fragment during marching-squares ring stitching.
struct Fragment {
    start: i64,
    end: i64,
    ring: std.ArrayListUnmanaged(Point) = .empty,
}

/// Computes the unique integer vertex key matching `point[0] * 2 + point[1] * (dx + 1) * 4`.
fn pointIndex(point: Point, dx: usize): i64 {
    const dxPlus1: f64 = @floatFromInt(dx + 1);
    const keyF = point.x * 2.0 + point.y * dxPlus1 * 4.0;
    return @as(i64, @intFromFloat(@round(keyF)));
}

/// Linearly smooths contour vertices along grid edges (`smoothLinear` in `d3-contour`).
fn smoothLinear(ring: *Ring, values: []const f64, dx: usize, dy: usize, value: f64) {
    const dxF: f64 = @floatFromInt(dx);
    const dyF: f64 = @floatFromInt(dy);
    let i: usize = 0;
    while (i < ring.points.items.len) {
        const x = ring.points.items[i].x;
        const y = ring.points.items[i].y;
        const xt: i64 = @as(i64, @intFromFloat(@trunc(x)));
        const yt: i64 = @as(i64, @intFromFloat(@trunc(y)));
        const xtF: f64 = @floatFromInt(xt);
        const ytF: f64 = @floatFromInt(yt);
        if (xt >= 0 && yt >= 0) {
            const xtu = @as(usize, @intCast(xt));
            const ytu = @as(usize, @intCast(yt));
            if (xtu < dx && ytu < dy) {
                const v1 = valid(values[ytu * dx + xtu]);
                if (x > 0.0 && x < dxF && xtF == x && xtu > 0) {
                    ring.points.items[i].x = smooth1(x, valid(values[ytu * dx + xtu - 1]), v1, value);
                }
                if (y > 0.0 && y < dyF && ytF == y && ytu > 0) {
                    ring.points.items[i].y = smooth1(y, valid(values[(ytu - 1) * dx + xtu]), v1, value);
                }
            }
        }
        i += 1;
    }
}

/// Stitches a single marching-squares segment at grid cell `(cx, cy)` into active fragments,
/// appending any completed closed ring to `completedRings`.
fn stitchSegment(
    allocator: std.mem.Allocator,
    fragmentByStart: *std.AutoHashMapUnmanaged(i64, *Fragment),
    fragmentByEnd: *std.AutoHashMapUnmanaged(i64, *Fragment),
    completedRings: *std.ArrayListUnmanaged(Ring),
    seg: Segment,
    cx: i64,
    cy: i64,
    dx: usize,
): ContourError!void {
    const cxF: f64 = @floatFromInt(cx);
    const cyF: f64 = @floatFromInt(cy);
    const start = Point.init(seg.p0.x + cxF, seg.p0.y + cyF);
    const end = Point.init(seg.p1.x + cxF, seg.p1.y + cyF);
    const startIndex = pointIndex(start, dx);
    const endIndex = pointIndex(end, dx);

    if (f := fragmentByEnd.get(startIndex)) {
        if (g := fragmentByStart.get(endIndex)) {
            * = fragmentByEnd.remove(f.end);
            * = fragmentByStart.remove(g.start);
            if (f == g) {
                f.ring.append(allocator, end) catch return ContourError.OutOfMemory;
                completedRings.append(allocator, Ring{ points: f.ring }) catch return ContourError.OutOfMemory;
                allocator.destroy(f);
            } else {
                f.ring.appendSlice(allocator, g.ring.items) catch return ContourError.OutOfMemory;
                f.end = g.end;
                g.ring.deinit(allocator);
                allocator.destroy(g);
                fragmentByStart.put(allocator, f.start, f) catch return ContourError.OutOfMemory;
                fragmentByEnd.put(allocator, f.end, f) catch return ContourError.OutOfMemory;
            }
        } else {
            * = fragmentByEnd.remove(f.end);
            f.ring.append(allocator, end) catch return ContourError.OutOfMemory;
            f.end = endIndex;
            fragmentByEnd.put(allocator, endIndex, f) catch return ContourError.OutOfMemory;
        }
    } else if (f := fragmentByStart.get(endIndex)) {
        if (g := fragmentByEnd.get(startIndex)) {
            * = fragmentByStart.remove(f.start);
            * = fragmentByEnd.remove(g.end);
            if (f == g) {
                f.ring.append(allocator, end) catch return ContourError.OutOfMemory;
                completedRings.append(allocator, Ring{ points: f.ring }) catch return ContourError.OutOfMemory;
                allocator.destroy(f);
            } else {
                g.ring.appendSlice(allocator, f.ring.items) catch return ContourError.OutOfMemory;
                g.end = f.end;
                f.ring.deinit(allocator);
                allocator.destroy(f);
                fragmentByStart.put(allocator, g.start, g) catch return ContourError.OutOfMemory;
                fragmentByEnd.put(allocator, g.end, g) catch return ContourError.OutOfMemory;
            }
        } else {
            * = fragmentByStart.remove(f.start);
            f.ring.insert(allocator, 0, start) catch return ContourError.OutOfMemory;
            f.start = startIndex;
            fragmentByStart.put(allocator, startIndex, f) catch return ContourError.OutOfMemory;
        }
    } else {
        let frag = allocator.create(Fragment) catch return ContourError.OutOfMemory;
        frag.* = Fragment{
            start: startIndex,
            end: endIndex,
            ring: .empty,
        };
        frag.ring.append(allocator, start) catch {
            frag.ring.deinit(allocator);
            allocator.destroy(frag);
            return ContourError.OutOfMemory;
        };
        frag.ring.append(allocator, end) catch {
            frag.ring.deinit(allocator);
            allocator.destroy(frag);
            return ContourError.OutOfMemory;
        };
        fragmentByStart.put(allocator, startIndex, frag) catch return ContourError.OutOfMemory;
        fragmentByEnd.put(allocator, endIndex, frag) catch return ContourError.OutOfMemory;
    }
}

/// Applies marching squares for a cell case index and stitches all resulting segments.
fn stitchCase(
    allocator: std.mem.Allocator,
    fragmentByStart: *std.AutoHashMapUnmanaged(i64, *Fragment),
    fragmentByEnd: *std.AutoHashMapUnmanaged(i64, *Fragment),
    completedRings: *std.ArrayListUnmanaged(Ring),
    caseIdx: u4,
    cx: i64,
    cy: i64,
    dx: usize,
): ContourError!void {
    let segs: [2]Segment = undefined;
    const count = getMarchingCase(caseIdx, &segs);
    let i: usize = 0;
    while (i < count) {
        try stitchSegment(allocator, fragmentByStart, fragmentByEnd, completedRings, segs[i], cx, cy, dx);
        i += 1;
    }
}

/// Converts a `bool` to a 4-bit mask bit (`0` or `1`).
fn bit(flag: bool): u4 {
    return if (flag) 1 else 0;
}

/// Marching squares isoline extractor (`isorings` in `d3-contour`).
fn isorings(
    allocator: std.mem.Allocator,
    values: []const f64,
    dx: usize,
    dy: usize,
    value: f64,
    completedRings: *std.ArrayListUnmanaged(Ring),
): ContourError!void {
    if (dx == 0 || dy == 0 || values.len < dx * dy) {
        return;
    }
    let fragmentByStart: std.AutoHashMapUnmanaged(i64, *Fragment) = .empty;
    let fragmentByEnd: std.AutoHashMapUnmanaged(i64, *Fragment) = .empty;
    defer {
        // Free any unclosed fragments on error paths.
        let it = fragmentByStart.valueIterator();
        while (ptr := it.next()) {
            const frag = ptr.*;
            frag.ring.deinit(allocator);
            allocator.destroy(frag);
        }
        fragmentByStart.deinit(allocator);
        fragmentByEnd.deinit(allocator);
    }

    // Special case for the first row (y = -1, t2 = t3 = 0).
    let x: i64 = -1;
    let y: i64 = -1;
    let t1: u4 = bit(above(values[0], value));
    try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, t1 << 1, x, y, dx);
    while (x + 1 < @as(i64, @intCast(dx)) - 1) {
        x += 1;
        const xu = @as(usize, @intCast(x));
        const t0 = t1;
        t1 = bit(above(values[xu + 1], value));
        try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, t0 | (t1 << 1), x, y, dx);
    }
    x += 1;
    try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, t1, x, y, dx);

    // General case for intermediate rows.
    while (y + 1 < @as(i64, @intCast(dy)) - 1) {
        y += 1;
        const yu = @as(usize, @intCast(y));
        x = -1;
        t1 = bit(above(values[yu * dx + dx], value));
        let t2: u4 = bit(above(values[yu * dx], value));
        try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, (t1 << 1) | (t2 << 2), x, y, dx);
        while (x + 1 < @as(i64, @intCast(dx)) - 1) {
            x += 1;
            const xu = @as(usize, @intCast(x));
            const t0 = t1;
            t1 = bit(above(values[yu * dx + dx + xu + 1], value));
            const t3 = t2;
            t2 = bit(above(values[yu * dx + xu + 1], value));
            try stitchCase(
                allocator,
                &fragmentByStart,
                &fragmentByEnd,
                completedRings,
                t0 | (t1 << 1) | (t2 << 2) | (t3 << 3),
                x,
                y,
                dx,
            );
        }
        x += 1;
        try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, t1 | (t2 << 3), x, y, dx);
    }

    // Special case for the last row (y = dy - 1, t0 = t1 = 0).
    y += 1;
    const yLast = @as(usize, @intCast(y));
    x = -1;
    let t2Last: u4 = bit(above(values[yLast * dx], value));
    try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, t2Last << 2, x, y, dx);
    while (x + 1 < @as(i64, @intCast(dx)) - 1) {
        x += 1;
        const xu = @as(usize, @intCast(x));
        const t3 = t2Last;
        t2Last = bit(above(values[yLast * dx + xu + 1], value));
        try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, (t2Last << 2) | (t3 << 3), x, y, dx);
    }
    x += 1;
    try stitchCase(allocator, &fragmentByStart, &fragmentByEnd, completedRings, t2Last << 3, x, y, dx);
}

/// Contour polygon generator using marching squares (`d3.contours()`).
pub struct Contours {
    dx: usize = 1,
    dy: usize = 1,
    smooth_enabled: bool = true,
    threshold_spec: ThresholdSpec = ThresholdSpec{ .sturges = {} },

    /// Constructs a new `Contours` generator with default size `[1, 1]`,
    /// Sturges' thresholds, and linear smoothing enabled.
    pub static fn init(): Contours {
        return Contours{
            dx: 1,
            dy: 1,
            smooth_enabled: true,
            threshold_spec: ThresholdSpec{ .sturges = {} },
        };
    }

    /// Sets the expected grid size `[width, height]` (`contours.size([dx, dy])`).
    pub fn size(*_, width: usize, height: usize): *Contours {
        _.dx = width;
        _.dy = height;
        return _;
    }

    /// Returns the current grid size `[dx, dy]`.
    pub fn getSize(): [2]usize {
        return .{ _.dx, _.dy };
    }

    /// Enables or disables linear interpolation smoothing (`contours.smooth(flag)`).
    pub fn smooth(*_, enabled: bool): *Contours {
        _.smooth_enabled = enabled;
        return _;
    }

    /// Returns whether linear smoothing is enabled.
    pub fn getSmooth(): bool {
        return _.smooth_enabled;
    }

    /// Sets the threshold generator to a target count of uniform thresholds.
    pub fn thresholdsCount(*_, count: usize): *Contours {
        _.threshold_spec = ThresholdSpec{ .count = count };
        return _;
    }

    /// Sets explicit threshold values (sorted ascending during computation).
    pub fn thresholdsValues(*_, values: []const f64): *Contours {
        _.threshold_spec = ThresholdSpec{ .explicit = values };
        return _;
    }

    /// Resets the threshold generator to Sturges' formula (`thresholdSturges`).
    pub fn thresholdsSturges(*_): *Contours {
        _.threshold_spec = ThresholdSpec{ .sturges = {} };
        return _;
    }

    /// Computes a single GeoJSON `MultiPolygon` contour at threshold `value`
    /// (`contours.contour(values, value)`).
    pub fn contour(allocator: std.mem.Allocator, values: []const f64, value: f64): ContourError!ContourMultiPolygon {
        if (std.math.isNan(value)) {
            return ContourError.InvalidValue;
        }
        let rings: std.ArrayListUnmanaged(Ring) = .empty;
        defer {
            // Note: rings moved into `polygons` or `holes` are zeroed before cleanup.
            rings.deinit(allocator);
        }

        try isorings(allocator, values, _.dx, _.dy, value, &rings);

        let result = ContourMultiPolygon.init(value);
        let holes: std.ArrayListUnmanaged(Ring) = .empty;
        defer {
            for (*h of holes.items) {
                h.deinit(allocator);
            }
            holes.deinit(allocator);
        }

        for (*r of rings.items) {
            if (_.smooth_enabled) {
                smoothLinear(r, values, _.dx, _.dy, value);
            }
            if (area(r.points.items) > 0.0) {
                let poly = Polygon.init();
                poly.rings.append(allocator, r.*) catch {
                    poly.deinit(allocator);
                    result.deinit(allocator);
                    return ContourError.OutOfMemory;
                };
                result.coordinates.append(allocator, poly) catch {
                    poly.deinit(allocator);
                    result.deinit(allocator);
                    return ContourError.OutOfMemory;
                };
            } else {
                holes.append(allocator, r.*) catch {
                    result.deinit(allocator);
                    return ContourError.OutOfMemory;
                };
            }
        }

        // Assign each hole to the first exterior polygon that contains it.
        let hi: usize = 0;
        while (hi < holes.items.len) {
            let assigned = false;
            let pi: usize = 0;
            while (pi < result.coordinates.items.len) {
                if (contains(result.coordinates.items[pi].rings.items[0].points.items, holes.items[hi].points.items) != -1) {
                    result.coordinates.items[pi].rings.append(allocator, holes.items[hi]) catch {
                        result.deinit(allocator);
                        return ContourError.OutOfMemory;
                    };
                    holes.items[hi] = Ring.init();
                    assigned = true;
                    break;
                }
                pi += 1;
            }
            * = assigned;
            hi += 1;
        }

        return result;
    }

    /// Computes contour polygons for all configured thresholds (`contours(values)`).
    pub fn compute(allocator: std.mem.Allocator, values: []const f64): ContourError!std.ArrayListUnmanaged(ContourMultiPolygon) {
        let tz: std.ArrayListUnmanaged(f64) = .empty;
        defer tz.deinit(allocator);

        switch (_.threshold_spec) {
            .explicit => |vals| {
                tz.appendSlice(allocator, vals) catch return ContourError.OutOfMemory;
                std.mem.sort(f64, tz.items, {}, std.sort.asc(f64));
            },
            .sturges, .count => {
                const count: usize = switch (_.threshold_spec) {
                    .sturges => thresholdSturges(values.len),
                    .count => |c| c,
                    .explicit => 0,
                };
                const e = extentFinite(values);
                if (!std.math.isNan(e[0]) && !std.math.isNan(e[1])) {
                    const niced = niceInterval(e[0], e[1], count);
                    tz = try ticks(allocator, niced[0], niced[1], count);
                    while (tz.items.len > 0 && tz.items[tz.items.len - 1] >= e[1]) {
                        * = tz.pop();
                    }
                    while (tz.items.len > 1 && tz.items[1] < e[0]) {
                        * = tz.orderedRemove(0);
                    }
                }
            },
        }

        let out: std.ArrayListUnmanaged(ContourMultiPolygon) = .empty;
        for (v of tz.items) {
            const poly = try _.contour(allocator, values, v);
            out.append(allocator, poly) catch {
                for (*item of out.items) {
                    item.deinit(allocator);
                }
                out.deinit(allocator);
                return ContourError.OutOfMemory;
            };
        }
        return out;
    }
}

/// Transforms a contour geometry from blurred grid space back into data space.
fn transformGeometry(geometry: *ContourMultiPolygon, k: u5, offset: f64) {
    const scale: f64 = @floatFromInt(@as(usize, 1) << k);
    for (*poly of geometry.coordinates.items) {
        for (*ring of poly.rings.items) {
            for (*pt of ring.points.items) {
                pt.x = pt.x * scale - offset;
                pt.y = pt.y * scale - offset;
            }
        }
    }
}

/// Reusable density contour evaluator returned by `ContourDensity.contoursFor(allocator, data)`,
/// mirroring `density.contours(data)` with `.max` property and single-threshold evaluation.
pub struct DensityContours {
    values: []f64,
    n: usize,
    m: usize,
    k: u5,
    offset: f64,
    pow4k: f64,

    /// Releases the precomputed blurred density grid.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.values);
    }

    /// Returns the maximum density value (`contour.max` getter in `d3-contour`).
    pub fn maxDensity(): f64 {
        return maxValue(_.values) / _.pow4k;
    }

    /// Evaluates a single density contour at exact threshold `value`.
    pub fn contour(allocator: std.mem.Allocator, value: f64): ContourError!ContourMultiPolygon {
        let gen = Contours.init();
        * = gen.size(_.n, _.m);
        let c = try gen.contour(allocator, _.values, value * _.pow4k);
        transformGeometry(&c, _.k, _.offset);
        c.value = value;
        return c;
    }
}

/// Kernel density contour estimator (`d3.contourDensity()`).
pub struct ContourDensity {
    dx: f64 = 960.0,
    dy: f64 = 500.0,
    r: f64 = 20.0,
    k: u5 = 2,
    o: f64 = 60.0,
    n: usize = 270,
    m: usize = 155,
    threshold_spec: ThresholdSpec = ThresholdSpec{ .count = 20 },

    /// Constructs a new `ContourDensity` estimator with D3 defaults:
    /// `size = [960, 500]`, `cellSize = 4` (`k = 2`), `bandwidth ≈ 20.49` (`r = 20`), `thresholds = 20`.
    pub static fn init(): ContourDensity {
        let d = ContourDensity{
            dx: 960.0,
            dy: 500.0,
            r: 20.0,
            k: 2,
            o: 60.0,
            n: 270,
            m: 155,
            threshold_spec: ThresholdSpec{ .count = 20 },
        };
        d.recomputeGridDims();
        return d;
    }

    fn recomputeGridDims(*_) {
        _.o = _.r * 3.0;
        const wRaw: i64 = @as(i64, @intFromFloat(@trunc(_.dx + _.o * 2.0)));
        const hRaw: i64 = @as(i64, @intFromFloat(@trunc(_.dy + _.o * 2.0)));
        _.n = if (wRaw > 0) @as(usize, @intCast(wRaw)) >> _.k else 0;
        _.m = if (hRaw > 0) @as(usize, @intCast(hRaw)) >> _.k else 0;
    }

    /// Sets the viewport size `[width, height]` (`density.size([dx, dy])`).
    pub fn size(*_, width: f64, height: f64): ContourError!*ContourDensity {
        if (!(width >= 0.0 && height >= 0.0)) {
            return ContourError.InvalidSize;
        }
        _.dx = width;
        _.dy = height;
        _.recomputeGridDims();
        return _;
    }

    /// Returns the current viewport size `[dx, dy]`.
    pub fn getSize(): [2]f64 {
        return .{ _.dx, _.dy };
    }

    /// Sets the grid cell size (rounded down to a power of two, `>= 1`) (`density.cellSize(v)`).
    pub fn cellSize(*_, cell: f64): ContourError!*ContourDensity {
        if (!(cell >= 1.0)) {
            return ContourError.InvalidCellSize;
        }
        const kFloat = @floor(@log(cell) / std.math.ln2);
        const kClamped = @min(30.0, @max(0.0, kFloat));
        _.k = @as(u5, @intFromFloat(kClamped));
        _.recomputeGridDims();
        return _;
    }

    /// Returns the current grid cell size (`1 << k`).
    pub fn getCellSize(): usize {
        return @as(usize, 1) << _.k;
    }

    /// Sets the Gaussian kernel bandwidth (standard deviation `>= 0`) (`density.bandwidth(bw)`).
    pub fn bandwidth(*_, bw: f64): ContourError!*ContourDensity {
        if (!(bw >= 0.0)) {
            return ContourError.InvalidBandwidth;
        }
        _.r = (@sqrt(4.0 * bw * bw + 1.0) - 1.0) / 2.0;
        _.recomputeGridDims();
        return _;
    }

    /// Returns the current kernel bandwidth (`sqrt(r * (r + 1))`).
    pub fn getBandwidth(): f64 {
        return @sqrt(_.r * (_.r + 1.0));
    }

    /// Sets the target number of density contour thresholds.
    pub fn thresholdsCount(*_, count: usize): *ContourDensity {
        _.threshold_spec = ThresholdSpec{ .count = count };
        return _;
    }

    /// Sets explicit density contour threshold values.
    pub fn thresholdsValues(*_, values: []const f64): *ContourDensity {
        _.threshold_spec = ThresholdSpec{ .explicit = values };
        return _;
    }

    /// Rasterizes `data` into the padded density grid with bilinear splatting and 2D blur.
    pub fn grid(allocator: std.mem.Allocator, data: []const DataPoint): ContourError![]f64 {
        const total = _.n * _.m;
        let values = allocator.alloc(f64, total) catch return ContourError.OutOfMemory;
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
                if (y0 + 1 < _.m && x0 + 1 < _.n) {
                    const idx11 = x0 + 1 + (y0 + 1) * _.n;
                    if (idx11 < total) values[idx11] += xt * yt * wi;
                }
                if (y0 + 1 < _.m) {
                    const idx01 = x0 + (y0 + 1) * _.n;
                    if (idx01 < total) values[idx01] += (1.0 - xt) * yt * wi;
                }
            }
        }

        try blur2(allocator, values, _.n, _.m, _.r * pow2k);
        return values;
    }

    /// Precomputes the density grid and returns a reusable `DensityContours` handle
    /// (`density.contours(data)`).
    pub fn contoursFor(allocator: std.mem.Allocator, data: []const DataPoint): ContourError!DensityContours {
        const values = try _.grid(allocator, data);
        const pow4k = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(@as(usize, _.k) * 2)));
        return DensityContours{
            values: values,
            n: _.n,
            m: _.m,
            k: _.k,
            offset: _.o,
            pow4k: pow4k,
        };
    }

    /// Computes density contour polygons for `data` (`density(data)`).
    pub fn compute(allocator: std.mem.Allocator, data: []const DataPoint): ContourError!std.ArrayListUnmanaged(ContourMultiPolygon) {
        const values = try _.grid(allocator, data);
        defer allocator.free(values);

        const pow4k = std.math.pow(f64, 2.0, @as(f64, @floatFromInt(@as(usize, _.k) * 2)));
        let tz: std.ArrayListUnmanaged(f64) = .empty;
        defer tz.deinit(allocator);

        switch (_.threshold_spec) {
            .explicit => |vals| {
                tz.appendSlice(allocator, vals) catch return ContourError.OutOfMemory;
            },
            .sturges, .count => {
                const count: usize = switch (_.threshold_spec) {
                    .sturges => thresholdSturges(values.len),
                    .count => |c| c,
                    .explicit => 0,
                };
                const maxDens = maxValue(values) / pow4k;
                if (maxDens > 0.0) {
                    tz = try ticks(allocator, std.math.floatMin(f64), maxDens, count);
                }
            },
        }

        let scaledTz: std.ArrayListUnmanaged(f64) = .empty;
        defer scaledTz.deinit(allocator);
        for (v of tz.items) {
            scaledTz.append(allocator, v * pow4k) catch return ContourError.OutOfMemory;
        }

        let gen = Contours.init();
        * = gen.size(_.n, _.m);
        * = gen.thresholdsValues(scaledTz.items);
        let results = try gen.compute(allocator, values);

        let i: usize = 0;
        while (i < results.items.len) {
            if (i < tz.items.len) {
                results.items[i].value = tz.items[i];
            }
            transformGeometry(&results.items[i], _.k, _.o);
            i += 1;
        }
        return results;
    }
}

/// Top-level factory matching `import { contours } from 'd3-contour'`.
pub fn contours(): Contours {
    return Contours.init();
}

/// Top-level factory matching `import { contourDensity } from 'd3-contour'`.
pub fn contourDensity(): ContourDensity {
    return ContourDensity.init();
}
