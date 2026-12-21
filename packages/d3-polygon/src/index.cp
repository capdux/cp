// Source: npm/d3-polygon@3.0.2 (https://github.com/d3/d3-polygon, ISC) | Upstream LOC: 136 -> CP LOC: 143 (105.1%)
const std = @import("std");

pub struct Point {
    x: f64,
    y: f64,
    pub static fn init(px: f64, py: f64): Point { return Point{ x: px, y: py }; }
    pub static fn fromArray(coords: [2]f64): Point { return Point{ x: coords[0], y: coords[1] }; }
    pub fn toArray(): [2]f64 { return [_.x, _.y]; }
}

struct IndexedPoint { x: f64, y: f64, index: usize }

pub fn polygonArea(polygon: []const Point): f64 {
    const n = polygon.len;
    if (n == 0) { return 0.0; }
    let b = polygon[n - 1];
    let total: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        const a = b;
        b = polygon[i];
        total += a.y * b.x - a.x * b.y;
        i += 1;
    }
    return total / 2.0;
}

pub fn polygonCentroid(polygon: []const Point): Point {
    const n = polygon.len;
    if (n == 0) { const nan = std.math.nan(f64); return Point{ x: nan, y: nan }; }
    let x: f64 = 0.0;
    let y: f64 = 0.0;
    let b = polygon[n - 1];
    let k: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        const a = b;
        b = polygon[i];
        const c = a.x * b.y - b.x * a.y;
        k += c;
        x += (a.x + b.x) * c;
        y += (a.y + b.y) * c;
        i += 1;
    }
    k *= 3.0;
    return Point{ x: x / k, y: y / k };
}

pub fn cross(a: Point, b: Point, c: Point): f64 { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
pub fn lexicographicOrder(a: Point, b: Point): f64 { const dx = a.x - b.x; return if (dx != 0.0) dx else a.y - b.y; }
fn indexedLessThan(_ctx: u8, a: IndexedPoint, b: IndexedPoint): bool { return if (a.x != b.x) a.x < b.x else a.y < b.y; }

fn computeUpperHullIndexes(allocator: std.mem.Allocator, points: []const Point): ![]usize {
    let indexes = try unsafe { allocator.alloc(usize, points.len) };
    indexes[0] = 0;
    indexes[1] = 1;
    let size: usize = 2;
    let i: usize = 2;
    while (i < points.len) {
        while (size > 1 && cross(points[indexes[size - 2]], points[indexes[size - 1]], points[i]) <= 0.0) { size -= 1; }
        indexes[size] = i;
        size += 1;
        i += 1;
    }
    const result = try unsafe { allocator.alloc(usize, size) };
    @memcpy(result, indexes[0..size]);
    unsafe { allocator.free(indexes); }
    return result;
}

pub fn polygonHull(allocator: std.mem.Allocator, points: []const Point): !(([]Point)?) {
    const n = points.len;
    if (n < 3) { return null; }
    let sorted = try unsafe { allocator.alloc(IndexedPoint, n) };
    defer { unsafe { allocator.free(sorted); } }
    let i: usize = 0;
    while (i < n) { sorted[i] = IndexedPoint{ x: points[i].x, y: points[i].y, index: i }; i += 1; }
    std.mem.sort(IndexedPoint, sorted, @as(u8, 0), indexedLessThan);

    let upperPts = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(upperPts); } }
    let flipped = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(flipped); } }
    i = 0;
    while (i < n) {
        upperPts[i] = Point{ x: sorted[i].x, y: sorted[i].y };
        flipped[i] = Point{ x: sorted[i].x, y: -sorted[i].y };
        i += 1;
    }

    const upper = try computeUpperHullIndexes(allocator, upperPts);
    defer { unsafe { allocator.free(upper); } }
    const lower = try computeUpperHullIndexes(allocator, flipped);
    defer { unsafe { allocator.free(lower); } }

    const skipLeft: usize = if (lower[0] == upper[0]) 1 else 0;
    const skipRight: usize = if (lower[lower.len - 1] == upper[upper.len - 1]) 1 else 0;
    const lowerCount: usize = if (lower.len > skipLeft + skipRight) lower.len - skipLeft - skipRight else 0;
    let hull = try unsafe { allocator.alloc(Point, upper.len + lowerCount) };
    let outIdx: usize = 0;
    let ui: usize = upper.len;
    while (ui > 0) { ui -= 1; hull[outIdx] = points[sorted[upper[ui]].index]; outIdx += 1; }
    let li: usize = skipLeft;
    while (li < lower.len - skipRight) { hull[outIdx] = points[sorted[lower[li]].index]; outIdx += 1; li += 1; }
    return hull;
}

pub fn polygonContains(polygon: []const Point, point: Point): bool {
    const n = polygon.len;
    if (n == 0) { return false; }
    let x0 = polygon[n - 1].x;
    let y0 = polygon[n - 1].y;
    let inside = false;
    let i: usize = 0;
    while (i < n) {
        const x1 = polygon[i].x;
        const y1 = polygon[i].y;
        if (((y1 > point.y) != (y0 > point.y)) && (point.x < (x0 - x1) * (point.y - y1) / (y0 - y1) + x1)) { inside = !inside; }
        x0 = x1;
        y0 = y1;
        i += 1;
    }
    return inside;
}

pub fn polygonLength(polygon: []const Point): f64 {
    const n = polygon.len;
    if (n == 0) { return 0.0; }
    let xb = polygon[n - 1].x;
    let yb = polygon[n - 1].y;
    let perimeter: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        const xa = xb;
        const ya = yb;
        xb = polygon[i].x;
        yb = polygon[i].y;
        perimeter += std.math.hypot(xa - xb, ya - yb);
        i += 1;
    }
    return perimeter;
}
