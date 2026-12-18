// Implements the Cohen-Sutherland line clipping algorithm.
//
// Returns the clipped line if the original line intersects the clipping window, or `null` if the
// original line is completely outside the clipping window.
//
// Reference: Cohen-Sutherland algorithm (https://en.wikipedia.org/wiki/Cohen%E2%80%93Sutherland_algorithm)
//
// The Cohen-Sutherland algorithm divides the 2D plane into 9 regions using a 4-bit outcode:
//
//   1001 | 1000 | 1010
//   -----|------|-----
//   0001 | 0000 | 0010
//   -----|------|-----
//   0101 | 0100 | 0110
//
// Algorithm steps:
// 1. Determine the outcode region in which the line's starting point lies.
// 2. Determine the outcode region in which the line's ending point lies.
// 3. If both points lie in region 0000, the line is completely inside and is accepted.
// 4. If both points share a non-zero outcode bit, the line is completely outside and rejected.
// 5. Otherwise, pick an endpoint outside the window, clip it against the corresponding boundary,
//    recompute its outcode, and repeat until accepted or rejected.

const std = @import("std");
import { LineSegment, Point, Window } from "./index.cp";

/// Represents the 4-bit outcode regions in the Cohen-Sutherland algorithm.
pub struct Region {
    bits: u8,

    pub const EMPTY = Region { bits: 0b0000 };
    pub const LEFT = Region { bits: 0b0001 };
    pub const RIGHT = Region { bits: 0b0010 };
    pub const BOTTOM = Region { bits: 0b0100 };
    pub const TOP = Region { bits: 0b1000 };

    /// Returns true if no region bits are set (point is inside the window).
    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Returns true if any region bit is set (point is outside the window).
    pub fn isOutside(): bool {
        return _.bits != 0;
    }

    /// Returns true if all bits of `flag` are present in this region.
    pub fn contains(flag: Region): bool {
        return (_.bits & flag.bits) == flag.bits;
    }

    /// Returns true if this region shares any set bit with `other`.
    pub fn intersects(other: Region): bool {
        return (_.bits & other.bits) != 0;
    }

    /// Combines two region bitmasks via bitwise OR.
    pub fn merge(other: Region): Region {
        return Region { bits: _.bits | other.bits };
    }

    /// Determines the Cohen-Sutherland outcode region in which `point` lies relative to `window`.
    pub static fn fromPoint(point: Point, window: Window): Region {
        let bits: u8 = 0;
        if (point.x < window.x_min) {
            bits |= Region.LEFT.bits;
        } else if (point.x > window.x_max) {
            bits |= Region.RIGHT.bits;
        }
        if (point.y < window.y_min) {
            bits |= Region.BOTTOM.bits;
        } else if (point.y > window.y_max) {
            bits |= Region.TOP.bits;
        }
        return Region { bits: bits };
    }
}

/// Clips a line segment against a rectangular window using the Cohen-Sutherland algorithm.
///
/// Returns the clipped `LineSegment` if the segment intersects or lies inside `window`,
/// or `null` if it lies completely outside `window`.
pub fn clipLine(segment: LineSegment, window: Window): LineSegment? {
    let line = LineSegment { p1: segment.p1, p2: segment.p2 };
    let region_1 = Region.fromPoint(line.p1, window);
    let region_2 = Region.fromPoint(line.p2, window);

    while (true) {
        if (region_1.intersects(region_2)) {
            // Both endpoints share an outside half-plane: trivially reject.
            return null;
        } else if (region_1.isOutside()) {
            line.p1 = calculateIntersection(line.p1, line.p2, region_1, window);
            region_1 = Region.fromPoint(line.p1, window);
        } else if (region_2.isOutside()) {
            line.p2 = calculateIntersection(line.p2, line.p1, region_2, window);
            region_2 = Region.fromPoint(line.p2, window);
        } else {
            // Both endpoints lie inside the clipping window: trivially accept.
            return line;
        }
    }
}

/// Calculates the intersection between the line segment `(p1, p2)` and the clipping window boundary
/// identified by `region`.
///
/// Precondition: `region.isOutside()` must be true.
fn calculateIntersection(p1: Point, p2: Point, region: Region, window: Window): Point {
    const dx = p2.x - p1.x;
    const dy = p2.y - p1.y;

    if (region.contains(Region.LEFT)) {
        const y = p1.y + (window.x_min - p1.x) * dy / dx;
        return Point.init(window.x_min, y);
    }
    if (region.contains(Region.RIGHT)) {
        const y = p1.y + (window.x_max - p1.x) * dy / dx;
        return Point.init(window.x_max, y);
    }
    if (region.contains(Region.BOTTOM)) {
        const x = p1.x + (window.y_min - p1.y) * dx / dy;
        return Point.init(x, window.y_min);
    }

    std.debug.assert(region.contains(Region.TOP));
    const x = p1.x + (window.y_max - p1.y) * dx / dy;
    return Point.init(x, window.y_max);
}
