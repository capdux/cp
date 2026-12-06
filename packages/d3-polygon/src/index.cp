// Source: npm/d3-polygon@3.0.2 (https://github.com/d3/d3-polygon, ISC) | Upstream LOC: 136 -> CP LOC: 278 (204.4%)

const std = @import("std");

/// Error set returned by `d3-polygon` allocating operations.
pub const PolygonError = error{
    /// Memory allocation failure while computing a convex hull.
    OutOfMemory,
};

/// A two-dimensional point `[x, y]` in Cartesian coordinate space.
pub struct Point {
    x: f64,
    y: f64,

    /// Creates a `Point` from `(x, y)` coordinates.
    pub static fn init(px: f64, py: f64): Point {
        return Point{ x: px, y: py };
    }

    /// Creates a `Point` from a two-element `[2]f64` array.
    pub static fn fromArray(coords: [2]f64): Point {
        return Point{ x: coords[0], y: coords[1] };
    }

    /// Converts this `Point` to a two-element `[2]f64` array.
    pub fn toArray(): [2]f64 {
        return [_.x, _.y];
    }
}

/// Internal indexed point used during lexicographic sorting for convex hull.
struct IndexedPoint {
    x: f64,
    y: f64,
    index: usize,
}

/// Returns the signed area of the specified `polygon`.
///
/// If the vertices of the polygon are in counterclockwise order (assuming a
/// coordinate system where the origin `(0, 0)` is in the top-left corner),
/// the returned area is positive; otherwise it is negative, or zero.
pub fn polygonArea(polygon: []const Point): f64 {
    const n = polygon.len;
    if (n == 0) {
        return 0.0;
    }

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

/// Returns the centroid `[x, y]` of the specified `polygon`.
///
/// If `polygon` is empty, returns a `Point` with `NaN` coordinates matching
/// JavaScript `0 / 0` division semantics.
pub fn polygonCentroid(polygon: []const Point): Point {
    const n = polygon.len;
    if (n == 0) {
        const nanVal = std.math.nan(f64);
        return Point{ x: nanVal, y: nanVal };
    }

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

/// Returns the 2D cross product of `AB` and `AC` vectors, i.e., the z-component
/// of the 3D cross product in a quadrant I Cartesian coordinate system (`+x` is
/// right, `+y` is up). Returns a positive value if `ABC` is counter-clockwise,
/// negative if clockwise, and zero if the points are collinear.
pub fn cross(a: Point, b: Point, c: Point): f64 {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

/// Lexicographic comparator ordering two points by `x`, then by `y`.
pub fn lexicographicOrder(a: Point, b: Point): f64 {
    const dx = a.x - b.x;
    if (dx != 0.0) {
        return dx;
    }
    return a.y - b.y;
}

/// Internal sort predicate for `IndexedPoint` in lexicographic `(x, y)` order.
fn indexedLessThan(_ctx: u8, a: IndexedPoint, b: IndexedPoint): bool {
    if (a.x != b.x) {
        return a.x < b.x;
    }
    return a.y < b.y;
}

/// Computes the upper convex hull per Andrew's monotone chain algorithm.
///
/// Assumes `points.len >= 3`, sorted by `x` (and `y` on ties).
/// Returns a newly allocated slice of indices into `points` in left-to-right order.
fn computeUpperHullIndexes(allocator: std.mem.Allocator, points: []const Point): ![]usize {
    const n = points.len;
    let indexes = try allocator.alloc(usize, n);
    indexes[0] = 0;
    indexes[1] = 1;
    let size: usize = 2;

    let i: usize = 2;
    while (i < n) {
        while (size > 1 && cross(points[indexes[size - 2]], points[indexes[size - 1]], points[i]) <= 0.0) {
            size -= 1;
        }
        indexes[size] = i;
        size += 1;
        i += 1;
    }

    const result = try allocator.alloc(usize, size);
    @memcpy(result, indexes[0..size]);
    allocator.free(indexes);
    return result;
}

/// Returns the convex hull of the specified `points` using Andrew's monotone
/// chain algorithm.
///
/// The returned hull is represented as an array containing a subset of the
/// input `points` arranged in counterclockwise order. Returns `null` if `points`
/// has fewer than three elements. Caller owns the returned slice and must free
/// it with `allocator.free`.
pub fn polygonHull(allocator: std.mem.Allocator, points: []const Point): !(([]Point)?) {
    const n = points.len;
    if (n < 3) {
        return null;
    }

    let sortedPoints = try allocator.alloc(IndexedPoint, n);
    defer allocator.free(sortedPoints);

    let i: usize = 0;
    while (i < n) {
        sortedPoints[i] = IndexedPoint{
            x: points[i].x,
            y: points[i].y,
            index: i,
        };
        i += 1;
    }

    std.mem.sort(IndexedPoint, sortedPoints, @as(u8, 0), indexedLessThan);

    let upperPts = try allocator.alloc(Point, n);
    defer allocator.free(upperPts);
    let flippedPoints = try allocator.alloc(Point, n);
    defer allocator.free(flippedPoints);

    i = 0;
    while (i < n) {
        upperPts[i] = Point{ x: sortedPoints[i].x, y: sortedPoints[i].y };
        flippedPoints[i] = Point{ x: sortedPoints[i].x, y: -sortedPoints[i].y };
        i += 1;
    }

    const upperIndexes = try computeUpperHullIndexes(allocator, upperPts);
    defer allocator.free(upperIndexes);
    const lowerIndexes = try computeUpperHullIndexes(allocator, flippedPoints);
    defer allocator.free(lowerIndexes);

    // Construct the hull polygon, removing possible duplicate endpoints.
    const skipLeft: usize = if (lowerIndexes[0] == upperIndexes[0]) 1 else 0;
    const skipRight: usize = if (lowerIndexes[lowerIndexes.len - 1] == upperIndexes[upperIndexes.len - 1]) 1 else 0;

    const lowerCount: usize = if (lowerIndexes.len > skipLeft + skipRight) lowerIndexes.len - skipLeft - skipRight else 0;
    const totalCount = upperIndexes.len + lowerCount;
    let hull = try allocator.alloc(Point, totalCount);
    let outIdx: usize = 0;

    // Add upper hull in right-to-left order.
    let ui: usize = upperIndexes.len;
    while (ui > 0) {
        ui -= 1;
        hull[outIdx] = points[sortedPoints[upperIndexes[ui]].index];
        outIdx += 1;
    }

    // Then add lower hull in left-to-right order.
    let li: usize = skipLeft;
    const liEnd = lowerIndexes.len - skipRight;
    while (li < liEnd) {
        hull[outIdx] = points[sortedPoints[lowerIndexes[li]].index];
        outIdx += 1;
        li += 1;
    }

    return hull;
}

/// Returns `true` if and only if the specified `point` is inside the specified
/// `polygon`, using the ray-casting (even-odd) rule.
pub fn polygonContains(polygon: []const Point, point: Point): bool {
    const n = polygon.len;
    if (n == 0) {
        return false;
    }

    let p = polygon[n - 1];
    const x = point.x;
    const y = point.y;
    let x0 = p.x;
    let y0 = p.y;
    let inside = false;

    let i: usize = 0;
    while (i < n) {
        p = polygon[i];
        const x1 = p.x;
        const y1 = p.y;
        if (((y1 > y) != (y0 > y)) && (x < (x0 - x1) * (y - y1) / (y0 - y1) + x1)) {
            inside = !inside;
        }
        x0 = x1;
        y0 = y1;
        i += 1;
    }

    return inside;
}

/// Returns the length of the perimeter of the specified `polygon`.
pub fn polygonLength(polygon: []const Point): f64 {
    const n = polygon.len;
    if (n == 0) {
        return 0.0;
    }

    let b = polygon[n - 1];
    let xb = b.x;
    let yb = b.y;
    let perimeter: f64 = 0.0;
    let i: usize = 0;

    while (i < n) {
        const xa = xb;
        const ya = yb;
        b = polygon[i];
        xb = b.x;
        yb = b.y;
        const dx = xa - xb;
        const dy = ya - yb;
        perimeter += std.math.hypot(dx, dy);
        i += 1;
    }

    return perimeter;
}
