// packages/layout-base/src/geometry.cp
// 2D geometry primitives, coordinate transforms, math helpers, and intersection routines
// Faithful port of DimensionD.js, PointD.js, Point.js, RectangleD.js, Transform.js, IMath.js, IGeometry.js

const std = @import("std");
import { LayoutError } from "./constants.cp";

/// 2D floating-point dimensions matching util/DimensionD.js
pub struct DimensionD {
    pub width: f64 = 0.0,
    pub height: f64 = 0.0,

    pub static fn init(width: f64, height: f64): DimensionD {
        return DimensionD{ width: width, height: height };
    }

    pub static fn zero(): DimensionD {
        return DimensionD{ width: 0.0, height: 0.0 };
    }

    pub fn getWidth(): f64 {
        return _.width;
    }

    pub fn setWidth(*_, width: f64) {
        _.width = width;
    }

    pub fn getHeight(): f64 {
        return _.height;
    }

    pub fn setHeight(*_, height: f64) {
        _.height = height;
    }

    pub fn getCopy(): DimensionD {
        return DimensionD{ width: _.width, height: _.height };
    }

    pub fn area(): f64 {
        return _.width * _.height;
    }

    pub fn equals(other: DimensionD): bool {
        return _.width == other.width && _.height == other.height;
    }
}

/// 2D double-precision point matching util/PointD.js
pub struct PointD {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,

    pub static fn init(x: f64, y: f64): PointD {
        return PointD{ x: x, y: y };
    }

    pub static fn zero(): PointD {
        return PointD{ x: 0.0, y: 0.0 };
    }

    pub fn getX(): f64 {
        return _.x;
    }

    pub fn getY(): f64 {
        return _.y;
    }

    pub fn setX(*_, x: f64) {
        _.x = x;
    }

    pub fn setY(*_, y: f64) {
        _.y = y;
    }

    pub fn getDifference(pt: PointD): DimensionD {
        return DimensionD.init(_.x - pt.x, _.y - pt.y);
    }

    pub fn getCopy(): PointD {
        return PointD{ x: _.x, y: _.y };
    }

    pub fn translate(*_, dim: DimensionD): PointD {
        _.x += dim.width;
        _.y += dim.height;
        return PointD{ x: _.x, y: _.y };
    }

    pub fn translateXY(*_, dx: f64, dy: f64) {
        _.x += dx;
        _.y += dy;
    }

    pub fn distanceTo(other: PointD): f64 {
        const dx = _.x - other.x;
        const dy = _.y - other.y;
        return std.math.sqrt(dx * dx + dy * dy);
    }

    pub fn equals(other: PointD): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// 2D point matching util/Point.js (port of java.awt.Point)
pub struct Point {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,

    pub static fn init(x: f64, y: f64): Point {
        return Point{ x: x, y: y };
    }

    pub static fn zero(): Point {
        return Point{ x: 0.0, y: 0.0 };
    }

    pub static fn fromPoint(p: Point): Point {
        return Point{ x: p.x, y: p.y };
    }

    pub fn getX(): f64 {
        return _.x;
    }

    pub fn getY(): f64 {
        return _.y;
    }

    pub fn getLocation(): Point {
        return Point{ x: _.x, y: _.y };
    }

    pub fn setLocation(*_, x: f64, y: f64) {
        const tx = @trunc(x);
        const ty = @trunc(y);
        if (tx == x && ty == y) {
            _.move(x, y);
        } else {
            _.x = @floor(x + 0.5);
            _.y = @floor(y + 0.5);
        }
    }

    pub fn setLocationFromPoint(*_, p: Point) {
        _.setLocation(p.x, p.y);
    }

    pub fn move(*_, x: f64, y: f64) {
        _.x = x;
        _.y = y;
    }

    pub fn translate(*_, dx: f64, dy: f64) {
        _.x += dx;
        _.y += dy;
    }

    pub fn equals(other: Point): bool {
        return _.x == other.x && _.y == other.y;
    }

    pub fn toString(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(alloc, "Point[x={d},y={d}]", .{ _.x, _.y });
    }
}

/// 2D axis-aligned rectangle matching util/RectangleD.js
pub struct RectangleD {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub width: f64 = 0.0,
    pub height: f64 = 0.0,

    pub static fn init(x: f64, y: f64, width: f64, height: f64): RectangleD {
        return RectangleD{ x: x, y: y, width: width, height: height };
    }

    pub static fn zero(): RectangleD {
        return RectangleD{ x: 0.0, y: 0.0, width: 0.0, height: 0.0 };
    }

    pub fn getX(): f64 {
        return _.x;
    }

    pub fn setX(*_, x: f64) {
        _.x = x;
    }

    pub fn getY(): f64 {
        return _.y;
    }

    pub fn setY(*_, y: f64) {
        _.y = y;
    }

    pub fn getWidth(): f64 {
        return _.width;
    }

    pub fn setWidth(*_, width: f64) {
        _.width = width;
    }

    pub fn getHeight(): f64 {
        return _.height;
    }

    pub fn setHeight(*_, height: f64) {
        _.height = height;
    }

    pub fn getRight(): f64 {
        return _.x + _.width;
    }

    pub fn getBottom(): f64 {
        return _.y + _.height;
    }

    pub fn intersects(a: RectangleD): bool {
        if (_.getRight() < a.x) {
            return false;
        }
        if (_.getBottom() < a.y) {
            return false;
        }
        if (a.getRight() < _.x) {
            return false;
        }
        if (a.getBottom() < _.y) {
            return false;
        }
        return true;
    }

    pub fn getCenterX(): f64 {
        return _.x + _.width / 2.0;
    }

    pub fn getMinX(): f64 {
        return _.getX();
    }

    pub fn getMaxX(): f64 {
        return _.getX() + _.width;
    }

    pub fn getCenterY(): f64 {
        return _.y + _.height / 2.0;
    }

    pub fn getMinY(): f64 {
        return _.getY();
    }

    pub fn getMaxY(): f64 {
        return _.getY() + _.height;
    }

    pub fn getWidthHalf(): f64 {
        return _.width / 2.0;
    }

    pub fn getHeightHalf(): f64 {
        return _.height / 2.0;
    }

    pub fn getCenter(): PointD {
        return PointD.init(_.getCenterX(), _.getCenterY());
    }

    pub fn containsPoint(px: f64, py: f64): bool {
        return px >= _.x && px <= _.getRight() && py >= _.y && py <= _.getBottom();
    }

    pub fn getCopy(): RectangleD {
        return RectangleD{ x: _.x, y: _.y, width: _.width, height: _.height };
    }
}

/// World-to-device and inverse coordinate transformation matching util/Transform.js
pub struct Transform {
    pub lworldOrgX: f64 = 0.0,
    pub lworldOrgY: f64 = 0.0,
    pub ldeviceOrgX: f64 = 0.0,
    pub ldeviceOrgY: f64 = 0.0,
    pub lworldExtX: f64 = 1.0,
    pub lworldExtY: f64 = 1.0,
    pub ldeviceExtX: f64 = 1.0,
    pub ldeviceExtY: f64 = 1.0,

    pub static fn init(): Transform {
        return Transform{};
    }

    pub fn getWorldOrgX(): f64 {
        return _.lworldOrgX;
    }

    pub fn setWorldOrgX(*_, wox: f64) {
        _.lworldOrgX = wox;
    }

    pub fn getWorldOrgY(): f64 {
        return _.lworldOrgY;
    }

    pub fn setWorldOrgY(*_, woy: f64) {
        _.lworldOrgY = woy;
    }

    pub fn getWorldExtX(): f64 {
        return _.lworldExtX;
    }

    pub fn setWorldExtX(*_, wex: f64) {
        _.lworldExtX = wex;
    }

    pub fn getWorldExtY(): f64 {
        return _.lworldExtY;
    }

    pub fn setWorldExtY(*_, wey: f64) {
        _.lworldExtY = wey;
    }

    pub fn getDeviceOrgX(): f64 {
        return _.ldeviceOrgX;
    }

    pub fn setDeviceOrgX(*_, dox: f64) {
        _.ldeviceOrgX = dox;
    }

    pub fn getDeviceOrgY(): f64 {
        return _.ldeviceOrgY;
    }

    pub fn setDeviceOrgY(*_, doy: f64) {
        _.ldeviceOrgY = doy;
    }

    pub fn getDeviceExtX(): f64 {
        return _.ldeviceExtX;
    }

    pub fn setDeviceExtX(*_, dex: f64) {
        _.ldeviceExtX = dex;
    }

    pub fn getDeviceExtY(): f64 {
        return _.ldeviceExtY;
    }

    pub fn setDeviceExtY(*_, dey: f64) {
        _.ldeviceExtY = dey;
    }

    pub fn transformX(x: f64): f64 {
        let xDevice: f64 = 0.0;
        const worldExtX = _.lworldExtX;
        if (worldExtX != 0.0) {
            xDevice = _.ldeviceOrgX + ((x - _.lworldOrgX) * _.ldeviceExtX / worldExtX);
        }
        return xDevice;
    }

    pub fn transformY(y: f64): f64 {
        let yDevice: f64 = 0.0;
        const worldExtY = _.lworldExtY;
        if (worldExtY != 0.0) {
            yDevice = _.ldeviceOrgY + ((y - _.lworldOrgY) * _.ldeviceExtY / worldExtY);
        }
        return yDevice;
    }

    pub fn inverseTransformX(x: f64): f64 {
        let xWorld: f64 = 0.0;
        const deviceExtX = _.ldeviceExtX;
        if (deviceExtX != 0.0) {
            xWorld = _.lworldOrgX + ((x - _.ldeviceOrgX) * _.lworldExtX / deviceExtX);
        }
        return xWorld;
    }

    pub fn inverseTransformY(y: f64): f64 {
        let yWorld: f64 = 0.0;
        const deviceExtY = _.ldeviceExtY;
        if (deviceExtY != 0.0) {
            yWorld = _.lworldOrgY + ((y - _.ldeviceOrgY) * _.lworldExtY / deviceExtY);
        }
        return yWorld;
    }

    pub fn transformPoint(inPoint: PointD): PointD {
        return PointD.init(_.transformX(inPoint.x), _.transformY(inPoint.y));
    }

    pub fn inverseTransformPoint(inPoint: PointD): PointD {
        return PointD.init(_.inverseTransformX(inPoint.x), _.inverseTransformY(inPoint.y));
    }
}

/// Math utilities matching util/IMath.js
pub struct IMath {
    /// Returns the sign of the input value (-1, 0, or 1).
    pub static fn sign(value: f64): f64 {
        if (value > 0.0) {
            return 1.0;
        } else if (value < 0.0) {
            return -1.0;
        } else {
            return 0.0;
        }
    }

    /// Truncate toward zero (upstream IMath.floor: negative -> ceil, non-negative -> floor)
    pub static fn floor(value: f64): f64 {
        if (value < 0.0) {
            return @ceil(value);
        }
        return @floor(value);
    }

    /// Round away from zero (upstream IMath.ceil: negative -> floor, non-negative -> ceil)
    pub static fn ceil(value: f64): f64 {
        if (value < 0.0) {
            return @floor(value);
        }
        return @ceil(value);
    }

    pub static fn clamp(value: f64, min_val: f64, max_val: f64): f64 {
        if (value < min_val) return min_val;
        if (value > max_val) return max_val;
        return value;
    }

    pub static fn approxEq(a: f64, b: f64, eps: f64): bool {
        return @abs(a - b) <= eps;
    }
}

/// Static geometry utility methods matching util/IGeometry.js
pub struct IGeometry {
    pub const PI: f64 = std.math.pi;
    pub const HALF_PI: f64 = 0.5 * std.math.pi;
    pub const ONE_AND_HALF_PI: f64 = 1.5 * std.math.pi;
    pub const TWO_PI: f64 = 2.0 * std.math.pi;
    pub const THREE_PI: f64 = 3.0 * std.math.pi;

    /// Decides the separation direction of overlapping nodes:
    /// directions[0] = -1 -> rectA goes left,  1 -> rectA goes right
    /// directions[1] = -1 -> rectA goes up,    1 -> rectA goes down
    pub static fn decideDirectionsForOverlappingNodes(
        rectA: RectangleD,
        rectB: RectangleD,
        directions: *[2]f64,
    ) {
        if (rectA.getCenterX() < rectB.getCenterX()) {
            directions[0] = -1.0;
        } else {
            directions[0] = 1.0;
        }

        if (rectA.getCenterY() < rectB.getCenterY()) {
            directions[1] = -1.0;
        } else {
            directions[1] = 1.0;
        }
    }

    /// Calculates *half* the amount in x and y directions of the two input rectangles
    /// needed to separate them keeping their respective positioning.
    /// Assumes rectA intersects rectB; returns error.AssertFailed otherwise.
    pub static fn calcSeparationAmount(
        rectA: RectangleD,
        rectB: RectangleD,
        overlapAmount: *[2]f64,
        separationBuffer: f64,
    ): void! {
        if (!rectA.intersects(rectB)) {
            return LayoutError.AssertFailed;
        }

        let directions: [2]f64 = [0.0, 0.0];
        IGeometry.decideDirectionsForOverlappingNodes(rectA, rectB, *directions);

        overlapAmount[0] = @min(rectA.getRight(), rectB.getRight()) - @max(rectA.x, rectB.x);
        overlapAmount[1] = @min(rectA.getBottom(), rectB.getBottom()) - @max(rectA.y, rectB.y);

        // Case x.1: rectA horizontally contains rectB
        if (rectA.getX() <= rectB.getX() && rectA.getRight() >= rectB.getRight()) {
            overlapAmount[0] += @min(rectB.getX() - rectA.getX(), rectA.getRight() - rectB.getRight());
        } else if (rectB.getX() <= rectA.getX() && rectB.getRight() >= rectA.getRight()) {
            // Case x.2: rectB horizontally contains rectA
            overlapAmount[0] += @min(rectA.getX() - rectB.getX(), rectB.getRight() - rectA.getRight());
        }

        // Case y.1: rectA vertically contains rectB
        if (rectA.getY() <= rectB.getY() && rectA.getBottom() >= rectB.getBottom()) {
            overlapAmount[1] += @min(rectB.getY() - rectA.getY(), rectA.getBottom() - rectB.getBottom());
        } else if (rectB.getY() <= rectA.getY() && rectB.getBottom() >= rectA.getBottom()) {
            // Case y.2: rectB vertically contains rectA
            overlapAmount[1] += @min(rectA.getY() - rectB.getY(), rectB.getBottom() - rectA.getBottom());
        }

        // Slope of the line passing through the two centers
        let slope: f64 = 1.0;
        const centerDx = rectB.getCenterX() - rectA.getCenterX();
        const centerDy = rectB.getCenterY() - rectA.getCenterY();
        if (centerDy == 0.0 && centerDx == 0.0) {
            slope = 1.0;
        } else if (centerDx == 0.0) {
            slope = std.math.inf(f64);
        } else {
            slope = @abs(centerDy / centerDx);
        }

        let moveByY = slope * overlapAmount[0];
        let moveByX = if (slope == 0.0) std.math.inf(f64) else overlapAmount[1] / slope;
        if (overlapAmount[0] < moveByX) {
            moveByX = overlapAmount[0];
        } else {
            moveByY = overlapAmount[1];
        }

        overlapAmount[0] = -1.0 * directions[0] * ((moveByX / 2.0) + separationBuffer);
        overlapAmount[1] = -1.0 * directions[1] * ((moveByY / 2.0) + separationBuffer);
    }

    /// Returns which cardinal direction an input point stays in:
    /// 1: North, 2: East, 3: South, 4: West
    pub static fn getCardinalDirection(slope: f64, slopePrime: f64, line: i32): i32 {
        if (slope > slopePrime) {
            return line;
        } else {
            return 1 + @mod(line, 4);
        }
    }

    /// Calculates the intersection (clipping) points of two rectangles with the
    /// line segment defined by their centers.
    /// result[0..1] = clipPoint of rectA, result[2..3] = clipPoint of rectB.
    /// Returns true if the two rectangles overlap, false otherwise.
    pub static fn getIntersection2(rectA: RectangleD, rectB: RectangleD, result: *[4]f64): bool {
        const p1x = rectA.getCenterX();
        const p1y = rectA.getCenterY();
        const p2x = rectB.getCenterX();
        const p2y = rectB.getCenterY();

        // If two rectangles intersect, clipping points are their centers
        if (rectA.intersects(rectB)) {
            result[0] = p1x;
            result[1] = p1y;
            result[2] = p2x;
            result[3] = p2y;
            return true;
        }

        const topLeftAx = rectA.getX();
        const topLeftAy = rectA.getY();
        const topRightAx = rectA.getRight();
        const bottomLeftAx = rectA.getX();
        const bottomLeftAy = rectA.getBottom();
        const bottomRightAx = rectA.getRight();
        const halfWidthA = rectA.getWidthHalf();
        const halfHeightA = rectA.getHeightHalf();

        const topLeftBx = rectB.getX();
        const topLeftBy = rectB.getY();
        const topRightBx = rectB.getRight();
        const bottomLeftBx = rectB.getX();
        const bottomLeftBy = rectB.getBottom();
        const bottomRightBx = rectB.getRight();
        const halfWidthB = rectB.getWidthHalf();
        const halfHeightB = rectB.getHeightHalf();

        let clipPointAFound = false;
        let clipPointBFound = false;

        // Vertical line
        if (p1x == p2x) {
            if (p1y > p2y) {
                result[0] = p1x;
                result[1] = topLeftAy;
                result[2] = p2x;
                result[3] = bottomLeftBy;
                return false;
            } else if (p1y < p2y) {
                result[0] = p1x;
                result[1] = bottomLeftAy;
                result[2] = p2x;
                result[3] = topLeftBy;
                return false;
            }
            return false;
        } else if (p1y == p2y) {
            // Horizontal line
            if (p1x > p2x) {
                result[0] = topLeftAx;
                result[1] = p1y;
                result[2] = topRightBx;
                result[3] = p2y;
                return false;
            } else if (p1x < p2x) {
                result[0] = topRightAx;
                result[1] = p1y;
                result[2] = topLeftBx;
                result[3] = p2y;
                return false;
            }
            return false;
        } else {
            const slopeA = if (rectA.width != 0.0) rectA.height / rectA.width else std.math.inf(f64);
            const slopeB = if (rectB.width != 0.0) rectB.height / rectB.width else std.math.inf(f64);
            const slopePrime = (p2y - p1y) / (p2x - p1x);

            // Check corner of rectA
            if ((-slopeA) == slopePrime) {
                if (p1x > p2x) {
                    result[0] = bottomLeftAx;
                    result[1] = bottomLeftAy;
                    clipPointAFound = true;
                } else {
                    result[0] = topRightAx;
                    result[1] = topLeftAy;
                    clipPointAFound = true;
                }
            } else if (slopeA == slopePrime) {
                if (p1x > p2x) {
                    result[0] = topLeftAx;
                    result[1] = topLeftAy;
                    clipPointAFound = true;
                } else {
                    result[0] = bottomRightAx;
                    result[1] = bottomLeftAy;
                    clipPointAFound = true;
                }
            }

            // Check corner of rectB
            if ((-slopeB) == slopePrime) {
                if (p2x > p1x) {
                    result[2] = bottomLeftBx;
                    result[3] = bottomLeftBy;
                    clipPointBFound = true;
                } else {
                    result[2] = topRightBx;
                    result[3] = topLeftBy;
                    clipPointBFound = true;
                }
            } else if (slopeB == slopePrime) {
                if (p2x > p1x) {
                    result[2] = topLeftBx;
                    result[3] = topLeftBy;
                    clipPointBFound = true;
                } else {
                    result[2] = bottomRightBx;
                    result[3] = bottomLeftBy;
                    clipPointBFound = true;
                }
            }

            if (clipPointAFound && clipPointBFound) {
                return false;
            }

            let cardinalDirectionA: i32 = 1;
            let cardinalDirectionB: i32 = 1;

            if (p1x > p2x) {
                if (p1y > p2y) {
                    cardinalDirectionA = IGeometry.getCardinalDirection(slopeA, slopePrime, 4);
                    cardinalDirectionB = IGeometry.getCardinalDirection(slopeB, slopePrime, 2);
                } else {
                    cardinalDirectionA = IGeometry.getCardinalDirection(-slopeA, slopePrime, 3);
                    cardinalDirectionB = IGeometry.getCardinalDirection(-slopeB, slopePrime, 1);
                }
            } else {
                if (p1y > p2y) {
                    cardinalDirectionA = IGeometry.getCardinalDirection(-slopeA, slopePrime, 1);
                    cardinalDirectionB = IGeometry.getCardinalDirection(-slopeB, slopePrime, 3);
                } else {
                    cardinalDirectionA = IGeometry.getCardinalDirection(slopeA, slopePrime, 2);
                    cardinalDirectionB = IGeometry.getCardinalDirection(slopeB, slopePrime, 4);
                }
            }

            if (!clipPointAFound) {
                if (cardinalDirectionA == 1) {
                    result[0] = p1x + (-halfHeightA) / slopePrime;
                    result[1] = topLeftAy;
                } else if (cardinalDirectionA == 2) {
                    result[0] = bottomRightAx;
                    result[1] = p1y + halfWidthA * slopePrime;
                } else if (cardinalDirectionA == 3) {
                    result[0] = p1x + halfHeightA / slopePrime;
                    result[1] = bottomLeftAy;
                } else if (cardinalDirectionA == 4) {
                    result[0] = bottomLeftAx;
                    result[1] = p1y + (-halfWidthA) * slopePrime;
                }
            }

            if (!clipPointBFound) {
                if (cardinalDirectionB == 1) {
                    result[2] = p2x + (-halfHeightB) / slopePrime;
                    result[3] = topLeftBy;
                } else if (cardinalDirectionB == 2) {
                    result[2] = bottomRightBx;
                    result[3] = p2y + halfWidthB * slopePrime;
                } else if (cardinalDirectionB == 3) {
                    result[2] = p2x + halfHeightB / slopePrime;
                    result[3] = bottomLeftBy;
                } else if (cardinalDirectionB == 4) {
                    result[2] = bottomLeftBx;
                    result[3] = p2y + (-halfWidthB) * slopePrime;
                }
            }
        }

        return false;
    }

    /// Calculates the intersection of the two infinite lines defined by point pairs
    /// (s1, s2) and (f1, f2). Returns null if parallel.
    pub static fn getIntersection(s1: Point, s2: Point, f1: Point, f2: Point): Point? {
        const x1 = s1.x;
        const y1 = s1.y;
        const x2 = s2.x;
        const y2 = s2.y;
        const x3 = f1.x;
        const y3 = f1.y;
        const x4 = f2.x;
        const y4 = f2.y;

        const a1 = y2 - y1;
        const b1 = x1 - x2;
        const c1 = x2 * y1 - x1 * y2;

        const a2 = y4 - y3;
        const b2 = x3 - x4;
        const c2 = x4 * y3 - x3 * y4;

        const denom = a1 * b2 - a2 * b1;
        if (denom == 0.0) {
            return null;
        }

        const x = (b1 * c2 - b2 * c1) / denom;
        const y = (a2 * c1 - a1 * c2) / denom;
        return Point.init(x, y);
    }

    /// Angle of vector from +x-axis in clockwise direction (screen/Java coordinates).
    pub static fn angleOfVector(cx: f64, cy: f64, nx: f64, ny: f64): f64 {
        let c_angle: f64 = 0.0;

        if (cx != nx) {
            c_angle = std.math.atan((ny - cy) / (nx - cx));
            if (nx < cx) {
                c_angle += IGeometry.PI;
            } else if (ny < cy) {
                c_angle += IGeometry.TWO_PI;
            }
        } else if (ny < cy) {
            c_angle = IGeometry.ONE_AND_HALF_PI;
        } else {
            c_angle = IGeometry.HALF_PI;
        }

        return c_angle;
    }

    /// Checks whether two open line segments (p1, p2) and (p3, p4) strictly intersect.
    pub static fn doIntersect(p1: Point, p2: Point, p3: Point, p4: Point): bool {
        const a = p1.x;
        const b = p1.y;
        const c = p2.x;
        const d = p2.y;
        const p = p3.x;
        const q = p3.y;
        const r = p4.x;
        const s = p4.y;
        const det = (c - a) * (s - q) - (r - p) * (d - b);

        if (det == 0.0) {
            return false;
        }
        const lambda = ((s - q) * (r - a) + (p - r) * (s - b)) / det;
        const gamma = ((b - d) * (r - a) + (c - a) * (s - b)) / det;
        return (0.0 < lambda && lambda < 1.0) && (0.0 < gamma && gamma < 1.0);
    }

    /// Checks and calculates the intersection parameter t in [0, 1] of a line segment
    /// (Ex, Ey) -> (Lx, Ly) and a circle centered at (Cx, Cy) with radius r.
    pub static fn findCircleLineIntersections(
        ex: f64,
        ey: f64,
        lx: f64,
        ly: f64,
        cx: f64,
        cy: f64,
        r: f64,
    ): f64? {
        const dx = lx - ex;
        const dy = ly - ey;
        const a = dx * dx + dy * dy;
        if (a == 0.0) return null;

        const b = 2.0 * ((ex - cx) * dx + (ey - cy) * dy);
        const c = (ex - cx) * (ex - cx) + (ey - cy) * (ey - cy) - r * r;

        const disc = b * b - 4.0 * a * c;
        if (disc >= 0.0) {
            const sqrt_disc = std.math.sqrt(disc);
            const t1 = (-b + sqrt_disc) / (2.0 * a);
            const t2 = (-b - sqrt_disc) / (2.0 * a);
            if (t1 >= 0.0 && t1 <= 1.0) {
                return t1;
            }
            if (t2 >= 0.0 && t2 <= 1.0) {
                return t2;
            }
            return null;
        }
        return null;
    }
}
