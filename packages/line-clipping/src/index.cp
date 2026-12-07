// Source: crates.io/line-clipping@0.3.8 (https://github.com/ratatui/line-clipping, MIT OR Apache-2.0) | Upstream LOC: 510 -> CP LOC: 446 (87.5%)
// 2D line and polygon clipping algorithms:
//   - Cohen-Sutherland line segment clipping against an axis-aligned rectangular window.
//   - Sutherland-Hodgman polygon clipping against an axis-aligned rectangular window.
//
// Reference:
//   Matthes D, Drakopoulos V. "Line Clipping in 2D: Overview, Techniques and Algorithms".
//   J Imaging. 2022 Oct 17;8(10):286. doi: 10.3390/jimaging8100286.
//
// Example:
//   const line = LineSegment.init(Point.init(-10.0, -10.0), Point.init(20.0, 20.0));
//   const window = Window.init(0.0, 10.0, 0.0, 10.0);
//   const clipped = clipLine(line, window);

const std = @import("std");

pub const cohen_sutherland = @import("./cohen_sutherland.cp");
pub const sutherland_hodgman = @import("./sutherland_hodgman.cp");

pub const clipLine = cohen_sutherland.clipLine;
pub const clipPolygon = sutherland_hodgman.clipPolygon;
pub const clipPolygonSlice = sutherland_hodgman.clipPolygonSlice;

/// A point in 2D Euclidean space.
pub struct Point {
    /// The x coordinate of the point.
    x: f64,

    /// The y coordinate of the point.
    y: f64,

    /// A point at the origin (0.0, 0.0).
    pub const ORIGIN = Point { x: 0.0, y: 0.0 };

    /// Creates a new 2D point.
    pub static fn init(x: f64, y: f64): Point {
        return Point { x: x, y: y };
    }

    /// Exact coordinate equality comparison.
    pub fn eql(other: Point): bool {
        return _.x == other.x && _.y == other.y;
    }

    /// Approximate coordinate equality within an absolute tolerance `eps`.
    pub fn approxEql(other: Point, eps: f64): bool {
        return @abs(_.x - other.x) <= eps && @abs(_.y - other.y) <= eps;
    }
}

/// A line segment in 2D space defined by two endpoints.
pub struct LineSegment {
    /// The first endpoint of the line segment.
    p1: Point,

    /// The second endpoint of the line segment.
    p2: Point,

    /// Creates a new line segment from two endpoints.
    pub static fn init(p1: Point, p2: Point): LineSegment {
        return LineSegment { p1: p1, p2: p2 };
    }

    /// Exact endpoint equality comparison.
    pub fn eql(other: LineSegment): bool {
        return _.p1.eql(other.p1) && _.p2.eql(other.p2);
    }
}

/// A polygon represented by an ordered sequence of boundary vertices.
///
/// Vertices must occur consecutively around the polygon boundary, either clockwise or
/// counter-clockwise. The final edge back to the first vertex is implicit, so the first vertex
/// should not be repeated at the end.
///
/// A polygon can be concave or self-intersecting, though some algorithms may return degenerate
/// boundaries for those inputs. This type represents one boundary only; it cannot represent holes
/// or multiple disconnected polygons.
pub struct Polygon {
    /// Allocator owning the backing vertex list.
    allocator: std.mem.Allocator,

    /// Ordered boundary vertices of the polygon.
    vertices: std.ArrayList(Point),

    /// Creates an empty polygon backed by `allocator`.
    pub static fn initEmpty(allocator: std.mem.Allocator): Polygon {
        return Polygon {
            allocator: allocator,
            vertices: .empty,
        };
    }

    /// Creates a polygon by copying an ordered slice of boundary vertices.
    pub static fn init(allocator: std.mem.Allocator, verts: []const Point): !Polygon {
        let list: std.ArrayList(Point) = .empty;
        errdefer list.deinit(allocator);
        try list.appendSlice(allocator, verts);
        return Polygon {
            allocator: allocator,
            vertices: list,
        };
    }

    /// Creates a polygon by taking ownership of an existing vertex list.
    pub static fn fromList(allocator: std.mem.Allocator, list: std.ArrayList(Point)): Polygon {
        return Polygon {
            allocator: allocator,
            vertices: list,
        };
    }

    /// Releases the memory owned by this polygon.
    pub fn deinit(*_) {
        _.vertices.deinit(_.allocator);
    }

    /// Returns a read-only slice of the polygon vertices.
    pub fn slice(): []const Point {
        return _.vertices.items;
    }

    /// Returns the number of vertices in this polygon.
    pub fn len(): usize {
        return _.vertices.items.len;
    }

    /// Returns true if the polygon has no vertices.
    pub fn isEmpty(): bool {
        return _.vertices.items.len == 0;
    }

    /// Exact vertex-by-vertex equality comparison.
    pub fn eql(other: *const Polygon): bool {
        if (_.vertices.items.len != other.vertices.items.len) return false;
        for (i of 0.._.vertices.items.len) {
            if (!_.vertices.items[i].eql(other.vertices.items[i])) return false;
        }
        return true;
    }
}

/// An axis-aligned rectangular region to clip geometry against.
pub struct Window {
    /// The minimum x coordinate of the window.
    x_min: f64,

    /// The maximum x coordinate of the window.
    x_max: f64,

    /// The minimum y coordinate of the window.
    y_min: f64,

    /// The maximum y coordinate of the window.
    y_max: f64,

    /// Creates a new clipping window from its bounds.
    pub static fn init(x_min: f64, x_max: f64, y_min: f64, y_max: f64): Window {
        return Window {
            x_min: x_min,
            x_max: x_max,
            y_min: y_min,
            y_max: y_max,
        };
    }

    /// Returns true if `point` lies inside or on the boundary of this window.
    pub fn contains(point: Point): bool {
        return point.x >= _.x_min && point.x <= _.x_max && point.y >= _.y_min && point.y <= _.y_max;
    }
}
