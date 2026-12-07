// Ported 1:1 from tiny-skia-path@0.12.0 `src/transform.rs`
const std = @import("std");
import { Point } from "./point.cp";
import { F32_EPSILON } from "./floating_point.cp";
import { SCALAR_NEARLY_ZERO, isFinite as isFiniteF32, isNearlyZeroWithinTolerance, invert as scalarInvert, toRadians } from "./scalar.cp";

/// Scale pair returned by `Transform.getScale()`.
pub struct ScalePair {
    pub sx: f32,
    pub sy: f32,
}

/// An affine transformation matrix.
///
/// Uses column-major-column-vector matrix notation (`sx, ky, kx, sy, tx, ty`).
pub struct Transform {
    pub sx: f32,
    pub kx: f32,
    pub ky: f32,
    pub sy: f32,
    pub tx: f32,
    pub ty: f32,

    /// Default identity transform.
    pub static fn default(): Transform {
        return Transform {
            sx: 1.0,
            kx: 0.0,
            ky: 0.0,
            sy: 1.0,
            tx: 0.0,
            ty: 0.0,
        };
    }

    /// Creates an identity transform.
    pub static fn identity(): Transform {
        return Transform.default();
    }

    /// Creates a new `Transform` from row parameters (`sx, ky, kx, sy, tx, ty`).
    pub static fn fromRow(sx: f32, ky: f32, kx: f32, sy: f32, tx: f32, ty: f32): Transform {
        return Transform {
            sx: sx,
            ky: ky,
            kx: kx,
            sy: sy,
            tx: tx,
            ty: ty,
        };
    }

    /// Creates a new translating `Transform`.
    pub static fn fromTranslate(tx: f32, ty: f32): Transform {
        return Transform.fromRow(1.0, 0.0, 0.0, 1.0, tx, ty);
    }

    /// Creates a new scaling `Transform`.
    pub static fn fromScale(sx: f32, sy: f32): Transform {
        return Transform.fromRow(sx, 0.0, 0.0, sy, 0.0, 0.0);
    }

    /// Creates a new skewing `Transform`.
    pub static fn fromSkew(kx: f32, ky: f32): Transform {
        return Transform.fromRow(1.0, ky, kx, 1.0, 0.0, 0.0);
    }

    /// Creates a new rotating `Transform` (`angle` in degrees).
    pub static fn fromRotate(angle: f32): Transform {
        const v = toRadians(angle);
        const a = @cos(v);
        const b = @sin(v);
        return Transform.fromRow(a, b, -b, a, 0.0, 0.0);
    }

    /// Creates a new rotating `Transform` at `(tx, ty)` (`angle` in degrees).
    pub static fn fromRotateAt(angle: f32, tx: f32, ty: f32): Transform {
        let ts = Transform.default();
        ts = ts.preTranslate(tx, ty);
        ts = ts.preConcat(Transform.fromRotate(angle));
        ts = ts.preTranslate(-tx, -ty);
        return ts;
    }

    /// Converts a `NonZeroRect` bounding box into a `Transform`.
    pub static fn fromBbox(bbox: anytype): Transform {
        return Transform.fromRow(bbox.width(), 0.0, 0.0, bbox.height(), bbox.x(), bbox.y());
    }

    /// Internal constructor from `(sin, cos)` pair.
    pub static fn fromSinCos(sin_v: f32, cos_v: f32): Transform {
        return Transform.fromRow(cos_v, sin_v, -sin_v, cos_v, 0.0, 0.0);
    }

    pub fn eql(other: Transform): bool {
        return _.sx == other.sx
            && _.kx == other.kx
            && _.ky == other.ky
            && _.sy == other.sy
            && _.tx == other.tx
            && _.ty == other.ty;
    }

    /// Checks that all components are finite.
    pub fn isFinite(): bool {
        return isFiniteF32(_.sx)
            && isFiniteF32(_.ky)
            && isFiniteF32(_.kx)
            && isFiniteF32(_.sy)
            && isFiniteF32(_.tx)
            && isFiniteF32(_.ty);
    }

    /// Checks that transform is finite and has non-zero scale.
    pub fn isValid(): bool {
        if (_.isFinite()) {
            const sc = _.getScale();
            return !(isNearlyZeroWithinTolerance(sc.sx, F32_EPSILON)
                || isNearlyZeroWithinTolerance(sc.sy, F32_EPSILON));
        }
        return false;
    }

    /// Checks that transform is identity.
    pub fn isIdentity(): bool {
        return _.eql(Transform.default());
    }

    /// Checks that transform is scale-only.
    pub fn isScale(): bool {
        return _.hasScale() && !_.hasSkew() && !_.hasTranslate();
    }

    /// Checks that transform is skew-only.
    pub fn isSkew(): bool {
        return !_.hasScale() && _.hasSkew() && !_.hasTranslate();
    }

    /// Checks that transform is translate-only.
    pub fn isTranslate(): bool {
        return !_.hasScale() && !_.hasSkew() && _.hasTranslate();
    }

    /// Checks that transform contains only scale and translate.
    pub fn isScaleTranslate(): bool {
        return (_.hasScale() || _.hasTranslate()) && !_.hasSkew();
    }

    /// Checks that transform contains a scale part.
    pub fn hasScale(): bool {
        return _.sx != 1.0 || _.sy != 1.0;
    }

    /// Checks that transform contains a skew part.
    pub fn hasSkew(): bool {
        return _.kx != 0.0 || _.ky != 0.0;
    }

    /// Checks that transform contains a translate part.
    pub fn hasTranslate(): bool {
        return _.tx != 0.0 || _.ty != 0.0;
    }

    /// Returns transform's `(x_scale, y_scale)` part.
    pub fn getScale(): ScalePair {
        const x_scale = @sqrt(_.sx * _.sx + _.kx * _.kx);
        const y_scale = @sqrt(_.ky * _.ky + _.sy * _.sy);
        return ScalePair { sx: x_scale, sy: y_scale };
    }

    /// Pre-scales the current transform.
    pub fn preScale(sx: f32, sy: f32): Transform {
        return _.preConcat(Transform.fromScale(sx, sy));
    }

    /// Post-scales the current transform.
    pub fn postScale(sx: f32, sy: f32): Transform {
        return _.postConcat(Transform.fromScale(sx, sy));
    }

    /// Pre-translates the current transform.
    pub fn preTranslate(tx: f32, ty: f32): Transform {
        return _.preConcat(Transform.fromTranslate(tx, ty));
    }

    /// Post-translates the current transform.
    pub fn postTranslate(tx: f32, ty: f32): Transform {
        return _.postConcat(Transform.fromTranslate(tx, ty));
    }

    /// Pre-rotates the current transform (`angle` in degrees).
    pub fn preRotate(angle: f32): Transform {
        return _.preConcat(Transform.fromRotate(angle));
    }

    /// Post-rotates the current transform (`angle` in degrees).
    pub fn postRotate(angle: f32): Transform {
        return _.postConcat(Transform.fromRotate(angle));
    }

    /// Pre-rotates the current transform around `(tx, ty)`.
    pub fn preRotateAt(angle: f32, tx: f32, ty: f32): Transform {
        return _.preConcat(Transform.fromRotateAt(angle, tx, ty));
    }

    /// Post-rotates the current transform around `(tx, ty)`.
    pub fn postRotateAt(angle: f32, tx: f32, ty: f32): Transform {
        return _.postConcat(Transform.fromRotateAt(angle, tx, ty));
    }

    /// Pre-concats `other` onto the current transform.
    pub fn preConcat(other: Transform): Transform {
        return concat(_.*, other);
    }

    /// Post-concats `other` onto the current transform.
    pub fn postConcat(other: Transform): Transform {
        return concat(other, _.*);
    }

    /// Transforms a single `Point` in-place.
    pub fn mapPoint(point: *Point) {
        if (_.isIdentity()) {
            return;
        } else if (_.isTranslate()) {
            point.x += _.tx;
            point.y += _.ty;
        } else if (_.isScaleTranslate()) {
            point.x = point.x * _.sx + _.tx;
            point.y = point.y * _.sy + _.ty;
        } else {
            const nx = point.x * _.sx + point.y * _.kx + _.tx;
            const ny = point.x * _.ky + point.y * _.sy + _.ty;
            point.x = nx;
            point.y = ny;
        }
    }

    /// Transforms a slice of `Point`s in-place.
    pub fn mapPoints(points: []Point) {
        if (points.len == 0) {
            return;
        }
        if (_.isIdentity()) {
            return;
        } else if (_.isTranslate()) {
            for (i of 0..points.len) {
                const p = points[i];
                points[i] = Point.fromXy(p.x + _.tx, p.y + _.ty);
            }
        } else if (_.isScaleTranslate()) {
            for (i of 0..points.len) {
                const p = points[i];
                points[i] = Point.fromXy(p.x * _.sx + _.tx, p.y * _.sy + _.ty);
            }
        } else {
            for (i of 0..points.len) {
                const p = points[i];
                const nx = p.x * _.sx + p.y * _.kx + _.tx;
                const ny = p.x * _.ky + p.y * _.sy + _.ty;
                points[i] = Point.fromXy(nx, ny);
            }
        }
    }

    /// Returns an inverted transform, or `null` if singular/non-finite.
    pub fn invert(): Transform? {
        if (_.isIdentity()) {
            return _.*;
        }
        return invertTransform(_.*);
    }
}

fn invertTransform(ts: Transform): Transform? {
    if (ts.isScaleTranslate()) {
        if (ts.hasScale()) {
            const inv_x = scalarInvert(ts.sx);
            const inv_y = scalarInvert(ts.sy);
            return Transform.fromRow(
                inv_x,
                0.0,
                0.0,
                inv_y,
                -ts.tx * inv_x,
                -ts.ty * inv_y,
            );
        }
        return Transform.fromTranslate(-ts.tx, -ts.ty);
    }

    const inv_det = invDeterminant(ts) orelse return null;
    const inv_ts = computeInv(ts, inv_det);
    if (inv_ts.isFinite()) {
        return inv_ts;
    }
    return null;
}

fn invDeterminant(ts: Transform): f64? {
    const det = dcross(
        @floatCast(ts.sx),
        @floatCast(ts.sy),
        @floatCast(ts.kx),
        @floatCast(ts.ky),
    );
    const tolerance = SCALAR_NEARLY_ZERO * SCALAR_NEARLY_ZERO * SCALAR_NEARLY_ZERO;
    if (isNearlyZeroWithinTolerance(@floatCast(det), tolerance)) {
        return null;
    }
    return 1.0 / det;
}

fn computeInv(ts: Transform, inv_det: f64): Transform {
    return Transform.fromRow(
        ((ts.sy as f64) * inv_det) as f32,
        ((-ts.ky as f64) * inv_det) as f32,
        ((-ts.kx as f64) * inv_det) as f32,
        ((ts.sx as f64) * inv_det) as f32,
        dcrossDscale(ts.kx, ts.ty, ts.sy, ts.tx, inv_det),
        dcrossDscale(ts.ky, ts.tx, ts.sx, ts.ty, inv_det),
    );
}

fn dcross(a: f64, b: f64, c: f64, d: f64): f64 {
    return a * b - c * d;
}

fn dcrossDscale(a: f32, b: f32, c: f32, d: f32, sc: f64): f32 {
    return @floatCast(dcross(@floatCast(a), @floatCast(b), @floatCast(c), @floatCast(d)) * sc);
}

fn concat(a: Transform, b: Transform): Transform {
    if (a.isIdentity()) {
        return b;
    } else if (b.isIdentity()) {
        return a;
    } else if (!a.hasSkew() && !b.hasSkew()) {
        return Transform.fromRow(
            a.sx * b.sx,
            0.0,
            0.0,
            a.sy * b.sy,
            a.sx * b.tx + a.tx,
            a.sy * b.ty + a.ty,
        );
    } else {
        return Transform.fromRow(
            mulAddMul(a.sx, b.sx, a.kx, b.ky),
            mulAddMul(a.ky, b.sx, a.sy, b.ky),
            mulAddMul(a.sx, b.kx, a.kx, b.sy),
            mulAddMul(a.ky, b.kx, a.sy, b.sy),
            mulAddMul(a.sx, b.tx, a.kx, b.ty) + a.tx,
            mulAddMul(a.ky, b.tx, a.sy, b.ty) + a.ty,
        );
    }
}

fn mulAddMul(a: f32, b: f32, c: f32, d: f32): f32 {
    return ((a as f64) * (b as f64) + (c as f64) * (d as f64)) as f32;
}
