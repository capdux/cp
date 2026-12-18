// Geometric types for fonts: `BoundingBox`, `Point`, and 3x2 affine `Matrix`.
//
// Ported 1:1 from `font_types::{bbox, point, matrix}` (crates.io/font-types@0.12.7).

const std = @import("std");
import { Fixed, F26Dot6 } from "./fixed.cp";

/// Minimum and maximum extents of a rectangular region (`BoundingBox<i32>`).
pub struct BoundingBoxI32 {
    pub xMin: i32;
    pub yMin: i32;
    pub xMax: i32;
    pub yMax: i32;

    pub static fn new(xMin: i32, yMin: i32, xMax: i32, yMax: i32): BoundingBoxI32 {
        return BoundingBoxI32 { xMin: xMin, yMin: yMin, xMax: xMax, yMax: yMax };
    }

    pub fn scale(factor: i32): BoundingBoxI32 {
        return BoundingBoxI32 {
            xMin: _.xMin * factor,
            yMin: _.yMin * factor,
            xMax: _.xMax * factor,
            yMax: _.yMax * factor,
        };
    }

    pub fn isNormalized(): bool {
        return _.xMin <= _.xMax && _.yMin <= _.yMax;
    }

    pub fn normalize(): BoundingBoxI32 {
        const nxMin = if (_.xMin <= _.xMax) _.xMin else _.xMax;
        const nxMax = if (_.xMin <= _.xMax) _.xMax else _.xMin;
        const nyMin = if (_.yMin <= _.yMax) _.yMin else _.yMax;
        const nyMax = if (_.yMin <= _.yMax) _.yMax else _.yMin;
        return BoundingBoxI32 { xMin: nxMin, yMin: nyMin, xMax: nxMax, yMax: nyMax };
    }

    pub fn eql(other: BoundingBoxI32): bool {
        return _.xMin == other.xMin && _.yMin == other.yMin &&
            _.xMax == other.xMax && _.yMax == other.yMax;
    }
}

/// Minimum and maximum extents of a rectangular region (`BoundingBox<f32>`).
pub struct BoundingBoxF32 {
    pub xMin: f32;
    pub yMin: f32;
    pub xMax: f32;
    pub yMax: f32;

    pub static fn new(xMin: f32, yMin: f32, xMax: f32, yMax: f32): BoundingBoxF32 {
        return BoundingBoxF32 { xMin: xMin, yMin: yMin, xMax: xMax, yMax: yMax };
    }

    pub fn scale(factor: f32): BoundingBoxF32 {
        return BoundingBoxF32 {
            xMin: _.xMin * factor,
            yMin: _.yMin * factor,
            xMax: _.xMax * factor,
            yMax: _.yMax * factor,
        };
    }

    pub fn isNormalized(): bool {
        return _.xMin <= _.xMax && _.yMin <= _.yMax;
    }

    pub fn normalize(): BoundingBoxF32 {
        const nxMin = if (_.xMin <= _.xMax) _.xMin else _.xMax;
        const nxMax = if (_.xMin <= _.xMax) _.xMax else _.xMin;
        const nyMin = if (_.yMin <= _.yMax) _.yMin else _.yMax;
        const nyMax = if (_.yMin <= _.yMax) _.yMax else _.yMin;
        return BoundingBoxF32 { xMin: nxMin, yMin: nyMin, xMax: nxMax, yMax: nyMax };
    }

    pub fn eql(other: BoundingBoxF32): bool {
        return _.xMin == other.xMin && _.yMin == other.yMin &&
            _.xMax == other.xMax && _.yMax == other.yMax;
    }
}

/// Minimum and maximum extents of a rectangular region (`BoundingBox<Fixed>`).
pub struct BoundingBoxFixed {
    pub xMin: Fixed;
    pub yMin: Fixed;
    pub xMax: Fixed;
    pub yMax: Fixed;

    pub static fn new(xMin: Fixed, yMin: Fixed, xMax: Fixed, yMax: Fixed): BoundingBoxFixed {
        return BoundingBoxFixed { xMin: xMin, yMin: yMin, xMax: xMax, yMax: yMax };
    }

    pub fn scale(factor: Fixed): BoundingBoxFixed {
        return BoundingBoxFixed {
            xMin: _.xMin.mul(factor),
            yMin: _.yMin.mul(factor),
            xMax: _.xMax.mul(factor),
            yMax: _.yMax.mul(factor),
        };
    }

    pub fn isNormalized(): bool {
        return _.xMin.bits <= _.xMax.bits && _.yMin.bits <= _.yMax.bits;
    }

    pub fn normalize(): BoundingBoxFixed {
        const nxMin = if (_.xMin.bits <= _.xMax.bits) _.xMin else _.xMax;
        const nxMax = if (_.xMin.bits <= _.xMax.bits) _.xMax else _.xMin;
        const nyMin = if (_.yMin.bits <= _.yMax.bits) _.yMin else _.yMax;
        const nyMax = if (_.yMin.bits <= _.yMax.bits) _.yMax else _.yMin;
        return BoundingBoxFixed { xMin: nxMin, yMin: nyMin, xMax: nxMax, yMax: nyMax };
    }

    pub fn eql(other: BoundingBoxFixed): bool {
        return _.xMin.eql(other.xMin) && _.yMin.eql(other.yMin) &&
            _.xMax.eql(other.xMax) && _.yMax.eql(other.yMax);
    }
}

/// Two-dimensional point with `i32` coordinates (`Point<i32>`).
pub struct PointI32 {
    pub x: i32;
    pub y: i32;
    pub const ZERO: PointI32 = PointI32 { x: 0, y: 0 };

    pub static fn new(x: i32, y: i32): PointI32 {
        return PointI32 { x: x, y: y };
    }

    pub static fn broadcast(xy: i32): PointI32 {
        return PointI32 { x: xy, y: xy };
    }

    pub fn add(rhs: PointI32): PointI32 {
        return PointI32 { x: _.x + rhs.x, y: _.y + rhs.y };
    }

    pub fn sub(rhs: PointI32): PointI32 {
        return PointI32 { x: _.x - rhs.x, y: _.y - rhs.y };
    }

    pub fn mul(rhs: PointI32): PointI32 {
        return PointI32 { x: _.x * rhs.x, y: _.y * rhs.y };
    }

    pub fn mulScalar(s: i32): PointI32 {
        return PointI32 { x: _.x * s, y: _.y * s };
    }

    pub fn neg(): PointI32 {
        return PointI32 { x: -_.x, y: -_.y };
    }

    pub fn eql(other: PointI32): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// Two-dimensional point with `f32` coordinates (`Point<f32>`).
pub struct PointF32 {
    pub x: f32;
    pub y: f32;

    pub static fn new(x: f32, y: f32): PointF32 {
        return PointF32 { x: x, y: y };
    }

    pub static fn broadcast(xy: f32): PointF32 {
        return PointF32 { x: xy, y: xy };
    }

    pub fn add(rhs: PointF32): PointF32 {
        return PointF32 { x: _.x + rhs.x, y: _.y + rhs.y };
    }

    pub fn sub(rhs: PointF32): PointF32 {
        return PointF32 { x: _.x - rhs.x, y: _.y - rhs.y };
    }

    pub fn mul(rhs: PointF32): PointF32 {
        return PointF32 { x: _.x * rhs.x, y: _.y * rhs.y };
    }

    pub fn mulScalar(s: f32): PointF32 {
        return PointF32 { x: _.x * s, y: _.y * s };
    }

    pub fn div(rhs: PointF32): PointF32 {
        return PointF32 { x: _.x / rhs.x, y: _.y / rhs.y };
    }

    pub fn divScalar(s: f32): PointF32 {
        return PointF32 { x: _.x / s, y: _.y / s };
    }

    pub fn neg(): PointF32 {
        return PointF32 { x: -_.x, y: -_.y };
    }

    pub fn eql(other: PointF32): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// Two-dimensional point with `f64` coordinates (`Point<f64>`).
pub struct PointF64 {
    pub x: f64;
    pub y: f64;

    pub static fn new(x: f64, y: f64): PointF64 {
        return PointF64 { x: x, y: y };
    }

    pub static fn broadcast(xy: f64): PointF64 {
        return PointF64 { x: xy, y: xy };
    }

    pub fn add(rhs: PointF64): PointF64 {
        return PointF64 { x: _.x + rhs.x, y: _.y + rhs.y };
    }

    pub fn sub(rhs: PointF64): PointF64 {
        return PointF64 { x: _.x - rhs.x, y: _.y - rhs.y };
    }

    pub fn mulScalar(s: f64): PointF64 {
        return PointF64 { x: _.x * s, y: _.y * s };
    }

    pub fn toF26Dot6(): PointF26Dot6 {
        return PointF26Dot6 {
            x: F26Dot6.fromF64(_.x),
            y: F26Dot6.fromF64(_.y),
        };
    }

    pub fn neg(): PointF64 {
        return PointF64 { x: -_.x, y: -_.y };
    }

    pub fn eql(other: PointF64): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// Two-dimensional point with `F26Dot6` coordinates (`Point<F26Dot6>`).
pub struct PointF26Dot6 {
    pub x: F26Dot6;
    pub y: F26Dot6;
    pub const ZERO: PointF26Dot6 = PointF26Dot6 { x: F26Dot6.ZERO, y: F26Dot6.ZERO };

    pub static fn new(x: F26Dot6, y: F26Dot6): PointF26Dot6 {
        return PointF26Dot6 { x: x, y: y };
    }

    pub static fn broadcast(xy: F26Dot6): PointF26Dot6 {
        return PointF26Dot6 { x: xy, y: xy };
    }

    pub fn add(rhs: PointF26Dot6): PointF26Dot6 {
        return PointF26Dot6 { x: _.x.wrappingAdd(rhs.x), y: _.y.wrappingAdd(rhs.y) };
    }

    pub fn sub(rhs: PointF26Dot6): PointF26Dot6 {
        return PointF26Dot6 { x: _.x.wrappingSub(rhs.x), y: _.y.wrappingSub(rhs.y) };
    }

    pub fn mul(rhs: PointF26Dot6): PointF26Dot6 {
        return PointF26Dot6 { x: _.x.mul(rhs.x), y: _.y.mul(rhs.y) };
    }

    pub fn neg(): PointF26Dot6 {
        return PointF26Dot6 { x: _.x.neg(), y: _.y.neg() };
    }

    pub fn eql(other: PointF26Dot6): bool {
        return _.x.eql(other.x) && _.y.eql(other.y);
    }
}

/// Two-dimensional point with `Fixed` coordinates (`Point<Fixed>`).
pub struct PointFixed {
    pub x: Fixed;
    pub y: Fixed;

    pub static fn new(x: Fixed, y: Fixed): PointFixed {
        return PointFixed { x: x, y: y };
    }

    pub static fn broadcast(xy: Fixed): PointFixed {
        return PointFixed { x: xy, y: xy };
    }

    pub fn add(rhs: PointFixed): PointFixed {
        return PointFixed { x: _.x.wrappingAdd(rhs.x), y: _.y.wrappingAdd(rhs.y) };
    }

    pub fn sub(rhs: PointFixed): PointFixed {
        return PointFixed { x: _.x.wrappingSub(rhs.x), y: _.y.wrappingSub(rhs.y) };
    }

    pub fn mul(rhs: PointFixed): PointFixed {
        return PointFixed { x: _.x.mul(rhs.x), y: _.y.mul(rhs.y) };
    }

    pub fn neg(): PointFixed {
        return PointFixed { x: _.x.neg(), y: _.y.neg() };
    }

    pub fn eql(other: PointFixed): bool {
        return _.x.eql(other.x) && _.y.eql(other.y);
    }
}

/// Column-major 3x2 affine transformation matrix (`Matrix<f32>`).
///
/// ```text
/// | xx xy dx |
/// | yx yy dy |
/// ```
pub struct MatrixF32 {
    pub xx: f32;
    pub yx: f32;
    pub xy: f32;
    pub yy: f32;
    pub dx: f32;
    pub dy: f32;

    pub const IDENTITY: MatrixF32 = MatrixF32 {
        xx: 1.0,
        yx: 0.0,
        xy: 0.0,
        yy: 1.0,
        dx: 0.0,
        dy: 0.0,
    };

    pub static fn fromElements(elems: [6]f32): MatrixF32 {
        return MatrixF32 {
            xx: elems[0],
            yx: elems[1],
            xy: elems[2],
            yy: elems[3],
            dx: elems[4],
            dy: elems[5],
        };
    }

    pub fn elements(): [6]f32 {
        return [_.xx, _.yx, _.xy, _.yy, _.dx, _.dy];
    }

    pub fn transformPoint(p: PointF32): PointF32 {
        return PointF32 {
            x: _.xx * p.x + _.xy * p.y + _.dx,
            y: _.yx * p.x + _.yy * p.y + _.dy,
        };
    }

    pub fn mul(rhs: MatrixF32): MatrixF32 {
        return MatrixF32 {
            xx: _.xx * rhs.xx + _.xy * rhs.yx,
            yx: _.yx * rhs.xx + _.yy * rhs.yx,
            xy: _.xx * rhs.xy + _.xy * rhs.yy,
            yy: _.yx * rhs.xy + _.yy * rhs.yy,
            dx: _.xx * rhs.dx + _.xy * rhs.dy + _.dx,
            dy: _.yx * rhs.dx + _.yy * rhs.dy + _.dy,
        };
    }

    pub fn eql(other: MatrixF32): bool {
        return _.xx == other.xx && _.yx == other.yx &&
            _.xy == other.xy && _.yy == other.yy &&
            _.dx == other.dx && _.dy == other.dy;
    }
}

/// Column-major 3x2 affine transformation matrix (`Matrix<f64>`).
pub struct MatrixF64 {
    pub xx: f64;
    pub yx: f64;
    pub xy: f64;
    pub yy: f64;
    pub dx: f64;
    pub dy: f64;

    pub const IDENTITY: MatrixF64 = MatrixF64 {
        xx: 1.0,
        yx: 0.0,
        xy: 0.0,
        yy: 1.0,
        dx: 0.0,
        dy: 0.0,
    };

    pub static fn fromElements(elems: [6]f64): MatrixF64 {
        return MatrixF64 {
            xx: elems[0],
            yx: elems[1],
            xy: elems[2],
            yy: elems[3],
            dx: elems[4],
            dy: elems[5],
        };
    }

    pub fn elements(): [6]f64 {
        return [_.xx, _.yx, _.xy, _.yy, _.dx, _.dy];
    }

    pub fn transformPoint(p: PointF64): PointF64 {
        return PointF64 {
            x: _.xx * p.x + _.xy * p.y + _.dx,
            y: _.yx * p.x + _.yy * p.y + _.dy,
        };
    }

    pub fn mul(rhs: MatrixF64): MatrixF64 {
        return MatrixF64 {
            xx: _.xx * rhs.xx + _.xy * rhs.yx,
            yx: _.yx * rhs.xx + _.yy * rhs.yx,
            xy: _.xx * rhs.xy + _.xy * rhs.yy,
            yy: _.yx * rhs.xy + _.yy * rhs.yy,
            dx: _.xx * rhs.dx + _.xy * rhs.dy + _.dx,
            dy: _.yx * rhs.dx + _.yy * rhs.dy + _.dy,
        };
    }

    pub fn eql(other: MatrixF64): bool {
        return _.xx == other.xx && _.yx == other.yx &&
            _.xy == other.xy && _.yy == other.yy &&
            _.dx == other.dx && _.dy == other.dy;
    }
}

/// Column-major 3x2 affine transformation matrix (`Matrix<Fixed>`).
pub struct MatrixFixed {
    pub xx: Fixed;
    pub yx: Fixed;
    pub xy: Fixed;
    pub yy: Fixed;
    pub dx: Fixed;
    pub dy: Fixed;

    pub const IDENTITY: MatrixFixed = MatrixFixed {
        xx: Fixed.ONE,
        yx: Fixed.ZERO,
        xy: Fixed.ZERO,
        yy: Fixed.ONE,
        dx: Fixed.ZERO,
        dy: Fixed.ZERO,
    };

    pub static fn fromElements(elems: [6]Fixed): MatrixFixed {
        return MatrixFixed {
            xx: elems[0],
            yx: elems[1],
            xy: elems[2],
            yy: elems[3],
            dx: elems[4],
            dy: elems[5],
        };
    }

    pub fn elements(): [6]Fixed {
        return [_.xx, _.yx, _.xy, _.yy, _.dx, _.dy];
    }

    pub fn transformPoint(p: PointFixed): PointFixed {
        return PointFixed {
            x: _.xx.mul(p.x).wrappingAdd(_.xy.mul(p.y)).wrappingAdd(_.dx),
            y: _.yx.mul(p.x).wrappingAdd(_.yy.mul(p.y)).wrappingAdd(_.dy),
        };
    }

    pub fn mul(rhs: MatrixFixed): MatrixFixed {
        return MatrixFixed {
            xx: _.xx.mul(rhs.xx).wrappingAdd(_.xy.mul(rhs.yx)),
            yx: _.yx.mul(rhs.xx).wrappingAdd(_.yy.mul(rhs.yx)),
            xy: _.xx.mul(rhs.xy).wrappingAdd(_.xy.mul(rhs.yy)),
            yy: _.yx.mul(rhs.xy).wrappingAdd(_.yy.mul(rhs.yy)),
            dx: _.xx.mul(rhs.dx).wrappingAdd(_.xy.mul(rhs.dy)).wrappingAdd(_.dx),
            dy: _.yx.mul(rhs.dx).wrappingAdd(_.yy.mul(rhs.dy)).wrappingAdd(_.dy),
        };
    }

    pub fn eql(other: MatrixFixed): bool {
        return _.xx.eql(other.xx) && _.yx.eql(other.yx) &&
            _.xy.eql(other.xy) && _.yy.eql(other.yy) &&
            _.dx.eql(other.dx) && _.dy.eql(other.dy);
    }
}
