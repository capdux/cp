// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Static and dynamic column/row vectors (Vector1..Vector6, DVector, RowVector1..RowVector4,
// RowDVector, UnitVector2, UnitVector3) ported 1:1 from nalgebra::base::{alias, construction,
// componentwise, interpolation, min_max, conversion, unit}.

import {
    NA_EPSILON,
    na_abs,
    na_acos,
    na_clamp,
    na_cos,
    na_max,
    na_min,
    na_powf,
    na_sin,
    na_sqrt,
    Normed,
    Unit,
    UnitAndNorm,
} from "./scalar.cp";
import { XY, XYZ, XYZW } from "./coordinates.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// 1-dimensional column vector (`nalgebra::Vector1<f64>` / `SVector<f64, 1>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector1 {
    /// First component.
    pub x: f64;

    /// Construct a new `Vector1`.
    pub static fn new(x_val: f64): Vector1 {
        return Vector1{ x: x_val };
    }

    /// Zero vector `[0.0]`.
    pub static fn zeros(): Vector1 {
        return Vector1{ x: 0.0 };
    }

    /// Unit x-axis `[1.0]`.
    pub static fn x_axis(): Vector1 {
        return Vector1{ x: 1.0 };
    }

    /// Dot product with `other`.
    pub fn dot(other: Vector1): f64 {
        return _.x * other.x;
    }

    /// Euclidean norm `|x|`.
    pub fn norm(): f64 {
        return na_abs(_.x);
    }

    /// Squared norm `x^2`.
    pub fn norm_squared(): f64 {
        return _.x * _.x;
    }

    /// Componentwise addition.
    pub fn add(other: Vector1): Vector1 {
        return Vector1{ x: _.x + other.x };
    }

    /// Componentwise subtraction.
    pub fn sub(other: Vector1): Vector1 {
        return Vector1{ x: _.x - other.x };
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Vector1 {
        return Vector1{ x: _.x * s };
    }

    /// Negation.
    pub fn neg(): Vector1 {
        return Vector1{ x: -_.x };
    }
}

/// 2-dimensional column vector (`nalgebra::Vector2<f64>` / `SVector<f64, 2>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector2 {
    /// First component (`x`).
    pub x: f64;
    /// Second component (`y`).
    pub y: f64;

    /// Construct a new `Vector2(x, y)`.
    pub static fn new(x_val: f64, y_val: f64): Vector2 {
        return Vector2{ x: x_val, y: y_val };
    }

    /// Construct the zero vector `(0, 0)`.
    pub static fn zeros(): Vector2 {
        return Vector2{ x: 0.0, y: 0.0 };
    }

    /// Construct a vector with all components equal to `val`.
    pub static fn from_element(val: f64): Vector2 {
        return Vector2{ x: val, y: val };
    }

    /// Construct from a slice (padding missing entries with `0.0`).
    pub static fn from_row_slice(s: []f64): Vector2 {
        let xv = if (s.len > 0) { s[0] } else { 0.0 };
        let yv = if (s.len > 1) { s[1] } else { 0.0 };
        return Vector2{ x: xv, y: yv };
    }

    /// Construct from a 2-element array (`From<[f64; 2]>`).
    pub static fn from_array(a: [2]f64): Vector2 {
        return Vector2{ x: a[0], y: a[1] };
    }

    /// Unit vector along the +X axis `(1, 0)`.
    pub static fn x_axis(): Vector2 {
        return Vector2{ x: 1.0, y: 0.0 };
    }

    /// Unit vector along the +Y axis `(0, 1)`.
    pub static fn y_axis(): Vector2 {
        return Vector2{ x: 0.0, y: 1.0 };
    }

    /// Convert to 2-element array.
    pub fn as_array(): [2]f64 {
        let a: [2]f64 = [_.x, _.y];
        return a;
    }

    /// Convert to `XY` coordinate view.
    pub fn xy(): XY {
        return XY{ x: _.x, y: _.y };
    }

    /// Convert to `Vector3` by appending `z_val`.
    pub fn push(z_val: f64): Vector3 {
        return Vector3{ x: _.x, y: _.y, z: z_val };
    }

    /// Vector addition `self + rhs`.
    pub fn add(rhs: Vector2): Vector2 {
        return Vector2{ x: _.x + rhs.x, y: _.y + rhs.y };
    }

    /// Vector subtraction `self - rhs`.
    pub fn sub(rhs: Vector2): Vector2 {
        return Vector2{ x: _.x - rhs.x, y: _.y - rhs.y };
    }

    /// Negation `-self`.
    pub fn neg(): Vector2 {
        return Vector2{ x: -_.x, y: -_.y };
    }

    /// Scalar multiplication `self * s`.
    pub fn scale(s: f64): Vector2 {
        return Vector2{ x: _.x * s, y: _.y * s };
    }

    /// Scalar division `self / s`.
    pub fn unscale(s: f64): Vector2 {
        return Vector2{ x: _.x / s, y: _.y / s };
    }

    /// Componentwise multiplication (`component_mul`).
    pub fn component_mul(rhs: Vector2): Vector2 {
        return Vector2{ x: _.x * rhs.x, y: _.y * rhs.y };
    }

    /// Componentwise division (`component_div`).
    pub fn component_div(rhs: Vector2): Vector2 {
        return Vector2{ x: _.x / rhs.x, y: _.y / rhs.y };
    }

    /// Dot product `x1*x2 + y1*y2`.
    pub fn dot(rhs: Vector2): f64 {
        return _.x * rhs.x + _.y * rhs.y;
    }

    /// 2D perpendicular (wedge / determinant) product `x1*y2 - y1*x2`.
    pub fn perp(rhs: Vector2): f64 {
        return _.x * rhs.y - _.y * rhs.x;
    }

    /// Squared Euclidean norm `x^2 + y^2`.
    pub fn norm_squared(): f64 {
        return _.x * _.x + _.y * _.y;
    }

    /// Euclidean (L2) norm `sqrt(x^2 + y^2)`.
    pub fn norm(): f64 {
        return na_sqrt(_.norm_squared());
    }

    /// L1 (Manhattan) norm `|x| + |y|`.
    pub fn l1_norm(): f64 {
        return na_abs(_.x) + na_abs(_.y);
    }

    /// L-infinity norm `max(|x|, |y|)`.
    pub fn amax(): f64 {
        return na_max(na_abs(_.x), na_abs(_.y));
    }

    /// Minimum absolute component `min(|x|, |y|)`.
    pub fn amin(): f64 {
        return na_min(na_abs(_.x), na_abs(_.y));
    }

    /// Minimum component `min(x, y)`.
    pub fn min_elem(): f64 {
        return na_min(_.x, _.y);
    }

    /// Maximum component `max(x, y)`.
    pub fn max_elem(): f64 {
        return na_max(_.x, _.y);
    }

    /// Componentwise infimum (minimum).
    pub fn inf(rhs: Vector2): Vector2 {
        return Vector2{ x: na_min(_.x, rhs.x), y: na_min(_.y, rhs.y) };
    }

    /// Componentwise supremum (maximum).
    pub fn sup(rhs: Vector2): Vector2 {
        return Vector2{ x: na_max(_.x, rhs.x), y: na_max(_.y, rhs.y) };
    }

    /// Componentwise absolute value.
    pub fn abs(): Vector2 {
        return Vector2{ x: na_abs(_.x), y: na_abs(_.y) };
    }

    /// Return normalized unit vector, or `null` if norm `<= min_norm`.
    pub fn try_normalize(min_norm: f64): Vector2? {
        let n = _.norm();
        if (n <= min_norm) {
            return null;
        }
        return Vector2{ x: _.x / n, y: _.y / n };
    }

    /// Normalize vector (returns zero vector if norm is 0).
    pub fn normalize(): Vector2 {
        let n = _.norm();
        if (n == 0.0) {
            return Vector2.zeros();
        }
        return Vector2{ x: _.x / n, y: _.y / n };
    }

    /// Normalize in place and return the original norm.
    pub fn normalize_mut(*_): f64 {
        let n = _.norm();
        if (n > 0.0) {
            _.x = _.x / n;
            _.y = _.y / n;
        }
        return n;
    }

    /// Cap magnitude to at most `max_norm`.
    pub fn cap_magnitude(max_norm: f64): Vector2 {
        let n = _.norm();
        if (n > max_norm && n > 0.0) {
            let s = max_norm / n;
            return Vector2{ x: _.x * s, y: _.y * s };
        }
        return Vector2{ x: _.x, y: _.y };
    }

    /// Unsigned angle in `[0, pi]` between `self` and `other`.
    pub fn angle(other: Vector2): f64 {
        let denom = _.norm() * other.norm();
        if (denom <= NA_EPSILON) {
            return 0.0;
        }
        return na_acos(na_clamp(_.dot(other) / denom, -1.0, 1.0));
    }

    /// Linear interpolation `self * (1 - t) + rhs * t`.
    pub fn lerp(rhs: Vector2, t: f64): Vector2 {
        return Vector2{
            x: _.x + (rhs.x - _.x) * t,
            y: _.y + (rhs.y - _.y) * t,
        };
    }

    /// Sum of components `x + y`.
    pub fn sum(): f64 {
        return _.x + _.y;
    }

    /// Product of components `x * y`.
    pub fn product(): f64 {
        return _.x * _.y;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector2, eps: f64): bool {
        return na_abs(_.x - other.x) <= eps && na_abs(_.y - other.y) <= eps;
    }
}

impl Normed for Vector2 {
    fn norm(): f64 {
        return na_sqrt(_.x * _.x + _.y * _.y);
    }
    fn norm_squared(): f64 {
        return _.x * _.x + _.y * _.y;
    }
    fn scale_mut(*_, n: f64) {
        _.x = _.x * n;
        _.y = _.y * n;
    }
    fn unscale_mut(*_, n: f64) {
        _.x = _.x / n;
        _.y = _.y / n;
    }
}

/// 3-dimensional column vector (`nalgebra::Vector3<f64>` / `SVector<f64, 3>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector3 {
    /// First component (`x`).
    pub x: f64;
    /// Second component (`y`).
    pub y: f64;
    /// Third component (`z`).
    pub z: f64;

    /// Construct a new `Vector3(x, y, z)`.
    pub static fn new(x_val: f64, y_val: f64, z_val: f64): Vector3 {
        return Vector3{ x: x_val, y: y_val, z: z_val };
    }

    /// Zero vector `(0, 0, 0)`.
    pub static fn zeros(): Vector3 {
        return Vector3{ x: 0.0, y: 0.0, z: 0.0 };
    }

    /// Constant vector `(val, val, val)`.
    pub static fn from_element(val: f64): Vector3 {
        return Vector3{ x: val, y: val, z: val };
    }

    /// Construct from a slice.
    pub static fn from_row_slice(s: []f64): Vector3 {
        let xv = if (s.len > 0) { s[0] } else { 0.0 };
        let yv = if (s.len > 1) { s[1] } else { 0.0 };
        let zv = if (s.len > 2) { s[2] } else { 0.0 };
        return Vector3{ x: xv, y: yv, z: zv };
    }

    /// Construct from a 3-element array.
    pub static fn from_array(a: [3]f64): Vector3 {
        return Vector3{ x: a[0], y: a[1], z: a[2] };
    }

    /// Unit vector along +X axis `(1, 0, 0)`.
    pub static fn x_axis(): Vector3 {
        return Vector3{ x: 1.0, y: 0.0, z: 0.0 };
    }

    /// Unit vector along +Y axis `(0, 1, 0)`.
    pub static fn y_axis(): Vector3 {
        return Vector3{ x: 0.0, y: 1.0, z: 0.0 };
    }

    /// Unit vector along +Z axis `(0, 0, 1)`.
    pub static fn z_axis(): Vector3 {
        return Vector3{ x: 0.0, y: 0.0, z: 1.0 };
    }

    /// Convert to 3-element array.
    pub fn as_array(): [3]f64 {
        let a: [3]f64 = [_.x, _.y, _.z];
        return a;
    }

    /// Convert to `XYZ` coordinate view.
    pub fn xyz(): XYZ {
        return XYZ{ x: _.x, y: _.y, z: _.z };
    }

    /// Drop `z` to obtain `Vector2`.
    pub fn xy(): Vector2 {
        return Vector2{ x: _.x, y: _.y };
    }

    /// Append `w_val` to obtain `Vector4`.
    pub fn push(w_val: f64): Vector4 {
        return Vector4{ x: _.x, y: _.y, z: _.z, w: w_val };
    }

    /// Vector addition.
    pub fn add(rhs: Vector3): Vector3 {
        return Vector3{ x: _.x + rhs.x, y: _.y + rhs.y, z: _.z + rhs.z };
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector3): Vector3 {
        return Vector3{ x: _.x - rhs.x, y: _.y - rhs.y, z: _.z - rhs.z };
    }

    /// Negation `-self`.
    pub fn neg(): Vector3 {
        return Vector3{ x: -_.x, y: -_.y, z: -_.z };
    }

    /// Scalar multiplication `self * s`.
    pub fn scale(s: f64): Vector3 {
        return Vector3{ x: _.x * s, y: _.y * s, z: _.z * s };
    }

    /// Scalar division `self / s`.
    pub fn unscale(s: f64): Vector3 {
        return Vector3{ x: _.x / s, y: _.y / s, z: _.z / s };
    }

    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector3): Vector3 {
        return Vector3{ x: _.x * rhs.x, y: _.y * rhs.y, z: _.z * rhs.z };
    }

    /// Componentwise division.
    pub fn component_div(rhs: Vector3): Vector3 {
        return Vector3{ x: _.x / rhs.x, y: _.y / rhs.y, z: _.z / rhs.z };
    }

    /// Dot product `x1*x2 + y1*y2 + z1*z2`.
    pub fn dot(rhs: Vector3): f64 {
        return _.x * rhs.x + _.y * rhs.y + _.z * rhs.z;
    }

    /// 3D cross product `self x rhs`.
    pub fn cross(rhs: Vector3): Vector3 {
        return Vector3{
            x: _.y * rhs.z - _.z * rhs.y,
            y: _.z * rhs.x - _.x * rhs.z,
            z: _.x * rhs.y - _.y * rhs.x,
        };
    }

    /// Squared Euclidean norm.
    pub fn norm_squared(): f64 {
        return _.x * _.x + _.y * _.y + _.z * _.z;
    }

    /// Euclidean norm.
    pub fn norm(): f64 {
        return na_sqrt(_.norm_squared());
    }

    /// L1 norm `|x| + |y| + |z|`.
    pub fn l1_norm(): f64 {
        return na_abs(_.x) + na_abs(_.y) + na_abs(_.z);
    }

    /// L-infinity norm.
    pub fn amax(): f64 {
        return na_max(na_abs(_.x), na_max(na_abs(_.y), na_abs(_.z)));
    }

    /// Minimum absolute component.
    pub fn amin(): f64 {
        return na_min(na_abs(_.x), na_min(na_abs(_.y), na_abs(_.z)));
    }

    /// Index of maximum absolute component (`iamax`).
    pub fn iamax(): usize {
        let ax = na_abs(_.x);
        let ay = na_abs(_.y);
        let az = na_abs(_.z);
        if (ax >= ay && ax >= az) {
            return 0;
        }
        if (ay >= az) {
            return 1;
        }
        return 2;
    }

    /// Index of minimum absolute component (`iamin`).
    pub fn iamin(): usize {
        let ax = na_abs(_.x);
        let ay = na_abs(_.y);
        let az = na_abs(_.z);
        if (ax <= ay && ax <= az) {
            return 0;
        }
        if (ay <= az) {
            return 1;
        }
        return 2;
    }

    /// Componentwise infimum.
    pub fn inf(rhs: Vector3): Vector3 {
        return Vector3{ x: na_min(_.x, rhs.x), y: na_min(_.y, rhs.y), z: na_min(_.z, rhs.z) };
    }

    /// Componentwise supremum.
    pub fn sup(rhs: Vector3): Vector3 {
        return Vector3{ x: na_max(_.x, rhs.x), y: na_max(_.y, rhs.y), z: na_max(_.z, rhs.z) };
    }

    /// Componentwise absolute value.
    pub fn abs(): Vector3 {
        return Vector3{ x: na_abs(_.x), y: na_abs(_.y), z: na_abs(_.z) };
    }

    /// Try to normalize if norm `> min_norm`.
    pub fn try_normalize(min_norm: f64): Vector3? {
        let n = _.norm();
        if (n <= min_norm) {
            return null;
        }
        return Vector3{ x: _.x / n, y: _.y / n, z: _.z / n };
    }

    /// Normalize vector (returns zero if norm is 0).
    pub fn normalize(): Vector3 {
        let n = _.norm();
        if (n == 0.0) {
            return Vector3.zeros();
        }
        return Vector3{ x: _.x / n, y: _.y / n, z: _.z / n };
    }

    /// Normalize in place and return the original norm.
    pub fn normalize_mut(*_): f64 {
        let n = _.norm();
        if (n > 0.0) {
            _.x = _.x / n;
            _.y = _.y / n;
            _.z = _.z / n;
        }
        return n;
    }

    /// Cap magnitude to at most `max_norm`.
    pub fn cap_magnitude(max_norm: f64): Vector3 {
        let n = _.norm();
        if (n > max_norm && n > 0.0) {
            let s = max_norm / n;
            return Vector3{ x: _.x * s, y: _.y * s, z: _.z * s };
        }
        return Vector3{ x: _.x, y: _.y, z: _.z };
    }

    /// Angle in `[0, pi]` between `self` and `other`.
    pub fn angle(other: Vector3): f64 {
        let denom = _.norm() * other.norm();
        if (denom <= NA_EPSILON) {
            return 0.0;
        }
        return na_acos(na_clamp(_.dot(other) / denom, -1.0, 1.0));
    }

    /// Linear interpolation between `self` and `rhs`.
    pub fn lerp(rhs: Vector3, t: f64): Vector3 {
        return Vector3{
            x: _.x + (rhs.x - _.x) * t,
            y: _.y + (rhs.y - _.y) * t,
            z: _.z + (rhs.z - _.z) * t,
        };
    }

    /// Spherical linear interpolation between two 3D vectors (`slerp`).
    pub fn slerp(rhs: Vector3, t: f64): Vector3 {
        let n1 = _.norm();
        let n2 = rhs.norm();
        if (n1 <= NA_EPSILON || n2 <= NA_EPSILON) {
            return _.lerp(rhs, t);
        }
        let ua = _.unscale(n1);
        let ub = rhs.unscale(n2);
        let d = na_clamp(ua.dot(ub), -1.0, 1.0);
        let theta = na_acos(d);
        let out_norm = n1 + (n2 - n1) * t;
        if (na_abs(theta) < 1.0e-6) {
            return ua.lerp(ub, t).normalize().scale(out_norm);
        }
        let sin_t = na_sin(theta);
        let w1 = na_sin((1.0 - t) * theta) / sin_t;
        let w2 = na_sin(t * theta) / sin_t;
        return ua.scale(w1).add(ub.scale(w2)).scale(out_norm);
    }

    /// Compute an arbitrary vector orthogonal to `self`.
    pub fn any_orthonormal_vector(): Vector3 {
        let ax = na_abs(_.x);
        let ay = na_abs(_.y);
        let az = na_abs(_.z);
        if (ax <= ay && ax <= az) {
            return Vector3.new(0.0, -_.z, _.y).normalize();
        }
        if (ay <= az) {
            return Vector3.new(-_.z, 0.0, _.x).normalize();
        }
        return Vector3.new(-_.y, _.x, 0.0).normalize();
    }

    /// Sum of components.
    pub fn sum(): f64 {
        return _.x + _.y + _.z;
    }

    /// Product of components.
    pub fn product(): f64 {
        return _.x * _.y * _.z;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector3, eps: f64): bool {
        return na_abs(_.x - other.x) <= eps
            && na_abs(_.y - other.y) <= eps
            && na_abs(_.z - other.z) <= eps;
    }
}

impl Normed for Vector3 {
    fn norm(): f64 {
        return na_sqrt(_.x * _.x + _.y * _.y + _.z * _.z);
    }
    fn norm_squared(): f64 {
        return _.x * _.x + _.y * _.y + _.z * _.z;
    }
    fn scale_mut(*_, n: f64) {
        _.x = _.x * n;
        _.y = _.y * n;
        _.z = _.z * n;
    }
    fn unscale_mut(*_, n: f64) {
        _.x = _.x / n;
        _.y = _.y / n;
        _.z = _.z / n;
    }
}

/// 4-dimensional column vector (`nalgebra::Vector4<f64>` / `SVector<f64, 4>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector4 {
    /// First component (`x`).
    pub x: f64;
    /// Second component (`y`).
    pub y: f64;
    /// Third component (`z`).
    pub z: f64;
    /// Fourth component (`w`).
    pub w: f64;

    /// Construct a new `Vector4(x, y, z, w)`.
    pub static fn new(x_val: f64, y_val: f64, z_val: f64, w_val: f64): Vector4 {
        return Vector4{ x: x_val, y: y_val, z: z_val, w: w_val };
    }

    /// Zero vector `(0, 0, 0, 0)`.
    pub static fn zeros(): Vector4 {
        return Vector4{ x: 0.0, y: 0.0, z: 0.0, w: 0.0 };
    }

    /// Constant vector `(val, val, val, val)`.
    pub static fn from_element(val: f64): Vector4 {
        return Vector4{ x: val, y: val, z: val, w: val };
    }

    /// Construct from a slice.
    pub static fn from_row_slice(s: []f64): Vector4 {
        let xv = if (s.len > 0) { s[0] } else { 0.0 };
        let yv = if (s.len > 1) { s[1] } else { 0.0 };
        let zv = if (s.len > 2) { s[2] } else { 0.0 };
        let wv = if (s.len > 3) { s[3] } else { 0.0 };
        return Vector4{ x: xv, y: yv, z: zv, w: wv };
    }

    /// Construct from a 4-element array.
    pub static fn from_array(a: [4]f64): Vector4 {
        return Vector4{ x: a[0], y: a[1], z: a[2], w: a[3] };
    }

    /// Unit vector along +X axis.
    pub static fn x_axis(): Vector4 { return Vector4{ x: 1.0, y: 0.0, z: 0.0, w: 0.0 }; }
    /// Unit vector along +Y axis.
    pub static fn y_axis(): Vector4 { return Vector4{ x: 0.0, y: 1.0, z: 0.0, w: 0.0 }; }
    /// Unit vector along +Z axis.
    pub static fn z_axis(): Vector4 { return Vector4{ x: 0.0, y: 0.0, z: 1.0, w: 0.0 }; }
    /// Unit vector along +W axis.
    pub static fn w_axis(): Vector4 { return Vector4{ x: 0.0, y: 0.0, z: 0.0, w: 1.0 }; }

    /// Convert to 4-element array.
    pub fn as_array(): [4]f64 {
        let a: [4]f64 = [_.x, _.y, _.z, _.w];
        return a;
    }

    /// Convert to `XYZW` coordinate view.
    pub fn xyzw(): XYZW {
        return XYZW{ x: _.x, y: _.y, z: _.z, w: _.w };
    }

    /// Truncate to `Vector3`.
    pub fn xyz(): Vector3 {
        return Vector3{ x: _.x, y: _.y, z: _.z };
    }

    /// Vector addition.
    pub fn add(rhs: Vector4): Vector4 {
        return Vector4{ x: _.x + rhs.x, y: _.y + rhs.y, z: _.z + rhs.z, w: _.w + rhs.w };
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector4): Vector4 {
        return Vector4{ x: _.x - rhs.x, y: _.y - rhs.y, z: _.z - rhs.z, w: _.w - rhs.w };
    }

    /// Negation.
    pub fn neg(): Vector4 {
        return Vector4{ x: -_.x, y: -_.y, z: -_.z, w: -_.w };
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Vector4 {
        return Vector4{ x: _.x * s, y: _.y * s, z: _.z * s, w: _.w * s };
    }

    /// Scalar division.
    pub fn unscale(s: f64): Vector4 {
        return Vector4{ x: _.x / s, y: _.y / s, z: _.z / s, w: _.w / s };
    }

    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector4): Vector4 {
        return Vector4{ x: _.x * rhs.x, y: _.y * rhs.y, z: _.z * rhs.z, w: _.w * rhs.w };
    }

    /// Componentwise division.
    pub fn component_div(rhs: Vector4): Vector4 {
        return Vector4{ x: _.x / rhs.x, y: _.y / rhs.y, z: _.z / rhs.z, w: _.w / rhs.w };
    }

    /// Dot product.
    pub fn dot(rhs: Vector4): f64 {
        return _.x * rhs.x + _.y * rhs.y + _.z * rhs.z + _.w * rhs.w;
    }

    /// Squared Euclidean norm.
    pub fn norm_squared(): f64 {
        return _.x * _.x + _.y * _.y + _.z * _.z + _.w * _.w;
    }

    /// Euclidean norm.
    pub fn norm(): f64 {
        return na_sqrt(_.norm_squared());
    }

    /// L1 norm.
    pub fn l1_norm(): f64 {
        return na_abs(_.x) + na_abs(_.y) + na_abs(_.z) + na_abs(_.w);
    }

    /// Try to normalize if norm `> min_norm`.
    pub fn try_normalize(min_norm: f64): Vector4? {
        let n = _.norm();
        if (n <= min_norm) {
            return null;
        }
        return Vector4{ x: _.x / n, y: _.y / n, z: _.z / n, w: _.w / n };
    }

    /// Normalize vector.
    pub fn normalize(): Vector4 {
        let n = _.norm();
        if (n == 0.0) {
            return Vector4.zeros();
        }
        return Vector4{ x: _.x / n, y: _.y / n, z: _.z / n, w: _.w / n };
    }

    /// Linear interpolation.
    pub fn lerp(rhs: Vector4, t: f64): Vector4 {
        return Vector4{
            x: _.x + (rhs.x - _.x) * t,
            y: _.y + (rhs.y - _.y) * t,
            z: _.z + (rhs.z - _.z) * t,
            w: _.w + (rhs.w - _.w) * t,
        };
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector4, eps: f64): bool {
        return na_abs(_.x - other.x) <= eps
            && na_abs(_.y - other.y) <= eps
            && na_abs(_.z - other.z) <= eps
            && na_abs(_.w - other.w) <= eps;
    }
}

impl Normed for Vector4 {
    fn norm(): f64 {
        return na_sqrt(_.x * _.x + _.y * _.y + _.z * _.z + _.w * _.w);
    }
    fn norm_squared(): f64 {
        return _.x * _.x + _.y * _.y + _.z * _.z + _.w * _.w;
    }
    fn scale_mut(*_, n: f64) {
        _.x = _.x * n;
        _.y = _.y * n;
        _.z = _.z * n;
        _.w = _.w * n;
    }
    fn unscale_mut(*_, n: f64) {
        _.x = _.x / n;
        _.y = _.y / n;
        _.z = _.z / n;
        _.w = _.w / n;
    }
}

/// 5-dimensional column vector (`nalgebra::Vector5<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector5 {
    /// Five contiguous components.
    pub data: [5]f64;

    /// Construct a new `Vector5`.
    pub static fn new(x: f64, y: f64, z: f64, w: f64, a: f64): Vector5 {
        let arr: [5]f64 = [x, y, z, w, a];
        return Vector5{ data: arr };
    }

    /// Zero vector.
    pub static fn zeros(): Vector5 {
        let arr: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        return Vector5{ data: arr };
    }

    /// Dot product.
    pub fn dot(rhs: Vector5): f64 {
        return _.data[0] * rhs.data[0]
            + _.data[1] * rhs.data[1]
            + _.data[2] * rhs.data[2]
            + _.data[3] * rhs.data[3]
            + _.data[4] * rhs.data[4];
    }

    /// Euclidean norm.
    pub fn norm(): f64 {
        return na_sqrt(_.dot(_));
    }

    /// Vector addition.
    pub fn add(rhs: Vector5): Vector5 {
        return Vector5.new(
            _.data[0] + rhs.data[0],
            _.data[1] + rhs.data[1],
            _.data[2] + rhs.data[2],
            _.data[3] + rhs.data[3],
            _.data[4] + rhs.data[4],
        );
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Vector5 {
        return Vector5.new(
            _.data[0] * s,
            _.data[1] * s,
            _.data[2] * s,
            _.data[3] * s,
            _.data[4] * s,
        );
    }
}

/// 6-dimensional column vector (`nalgebra::Vector6<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector6 {
    /// Six contiguous components.
    pub data: [6]f64;

    /// Construct a new `Vector6`.
    pub static fn new(x: f64, y: f64, z: f64, w: f64, a: f64, b: f64): Vector6 {
        let arr: [6]f64 = [x, y, z, w, a, b];
        return Vector6{ data: arr };
    }

    /// Zero vector.
    pub static fn zeros(): Vector6 {
        let arr: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Vector6{ data: arr };
    }

    /// Dot product.
    pub fn dot(rhs: Vector6): f64 {
        return _.data[0] * rhs.data[0]
            + _.data[1] * rhs.data[1]
            + _.data[2] * rhs.data[2]
            + _.data[3] * rhs.data[3]
            + _.data[4] * rhs.data[4]
            + _.data[5] * rhs.data[5];
    }

    /// Euclidean norm.
    pub fn norm(): f64 {
        return na_sqrt(_.dot(_));
    }

    /// Vector addition.
    pub fn add(rhs: Vector6): Vector6 {
        return Vector6.new(
            _.data[0] + rhs.data[0],
            _.data[1] + rhs.data[1],
            _.data[2] + rhs.data[2],
            _.data[3] + rhs.data[3],
            _.data[4] + rhs.data[4],
            _.data[5] + rhs.data[5],
        );
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Vector6 {
        return Vector6.new(
            _.data[0] * s,
            _.data[1] * s,
            _.data[2] * s,
            _.data[3] * s,
            _.data[4] * s,
            _.data[5] * s,
        );
    }
}

/// Dynamically-sized column vector (`nalgebra::DVector<f64>`).
@[Clone, Debug, PartialEq]
pub struct DVector {
    /// Contiguous elements.
    pub data: []f64;

    /// Construct a `DVector` from a slice.
    pub static fn from_vec(v: []f64): DVector {
        return DVector{ data: v };
    }

    /// Construct a `DVector` by copying a slice.
    pub static fn from_column_slice(s: []f64): DVector {
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < s.len) {
            out.push(s[idx]);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// Construct a zero `DVector` of length `n`.
    pub static fn zeros(n: usize): DVector {
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(0.0);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// Construct a `DVector` of length `n` filled with `val`.
    pub static fn from_element(n: usize, val: f64): DVector {
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(val);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// Return the vector length (`len`).
    pub fn len(): usize {
        return _.data.len;
    }

    /// Return `true` if empty.
    pub fn is_empty(): bool {
        return _.data.len == 0;
    }

    /// Read element at `idx`.
    pub fn get(idx: usize): f64? {
        if (idx >= _.data.len) {
            return null;
        }
        return _.data[idx];
    }

    /// Read element at `idx` or `0.0` if out of bounds.
    pub fn at(idx: usize): f64 {
        if (idx < _.data.len) {
            return _.data[idx];
        }
        return 0.0;
    }

    /// Write element at `idx`.
    pub fn set(*_, idx: usize, val: f64): bool {
        if (idx >= _.data.len) {
            return false;
        }
        _.data[idx] = val;
        return true;
    }

    /// Clone this `DVector`.
    pub fn clone_vec(): DVector {
        return DVector.from_column_slice(_.data);
    }

    /// Dot product with `rhs`.
    pub fn dot(rhs: DVector): f64 {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < n) {
            acc = acc + _.data[idx] * rhs.data[idx];
            idx = idx + 1;
        }
        return acc;
    }

    /// Squared Euclidean norm.
    pub fn norm_squared(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            let v = _.data[idx];
            acc = acc + v * v;
            idx = idx + 1;
        }
        return acc;
    }

    /// Euclidean norm.
    pub fn norm(): f64 {
        return na_sqrt(_.norm_squared());
    }

    /// Lp norm for real exponent `p`.
    pub fn lp_norm(p: i32): f64 {
        if (p <= 0) {
            return 0.0;
        }
        if (p == 1) {
            let acc: f64 = 0.0;
            let idx: usize = 0;
            while (idx < _.data.len) {
                acc = acc + na_abs(_.data[idx]);
                idx = idx + 1;
            }
            return acc;
        }
        if (p == 2) {
            return _.norm();
        }
        let pf = p as f64;
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            acc = acc + na_powf(na_abs(_.data[idx]), pf);
            idx = idx + 1;
        }
        return na_powf(acc, 1.0 / pf);
    }

    /// Vector addition.
    pub fn add(rhs: DVector): DVector {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx] + rhs.data[idx]);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// Vector subtraction.
    pub fn sub(rhs: DVector): DVector {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx] - rhs.data[idx]);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): DVector {
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx] * s);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// Componentwise multiplication (`component_mul`).
    pub fn component_mul(rhs: DVector): DVector {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx] * rhs.data[idx]);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// Componentwise division (`component_div`).
    pub fn component_div(rhs: DVector): DVector {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx] / rhs.data[idx]);
            idx = idx + 1;
        }
        return DVector{ data: out };
    }

    /// AXPY in place: `self = alpha * x + beta * self`.
    pub fn axpy(*_, alpha: f64, x_vec: DVector, beta: f64) {
        let n = if (_.data.len < x_vec.data.len) { _.data.len } else { x_vec.data.len };
        let idx: usize = 0;
        while (idx < n) {
            _.data[idx] = alpha * x_vec.data[idx] + beta * _.data[idx];
            idx = idx + 1;
        }
    }

    /// Normalize vector.
    pub fn normalize(): DVector {
        let n = _.norm();
        if (n == 0.0) {
            return _.clone_vec();
        }
        return _.scale(1.0 / n);
    }

    /// Sum of elements.
    pub fn sum(): f64 {
        let s: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            s = s + _.data[idx];
            idx = idx + 1;
        }
        return s;
    }

    /// Mean of elements.
    pub fn mean(): f64 {
        if (_.data.len == 0) {
            return 0.0;
        }
        return _.sum() / (_.data.len as f64);
    }

    /// Index of maximum absolute element (`iamax`).
    pub fn iamax(): usize {
        let best_idx: usize = 0;
        let best_val: f64 = -1.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            let av = na_abs(_.data[idx]);
            if (av > best_val) {
                best_val = av;
                best_idx = idx;
            }
            idx = idx + 1;
        }
        return best_idx;
    }

    /// Maximum absolute element (`amax`).
    pub fn amax(): f64 {
        let best: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            let av = na_abs(_.data[idx]);
            if (av > best) {
                best = av;
            }
            idx = idx + 1;
        }
        return best;
    }

    /// Resize vector to `new_len`, filling new slots with `val`.
    pub fn resize(*_, new_len: usize, val: f64) {
        while (_.data.len < new_len) {
            _.data.push(val);
        }
        if (_.data.len > new_len) {
            let trimmed: []f64 = [];
            let idx: usize = 0;
            while (idx < new_len) {
                trimmed.push(_.data[idx]);
                idx = idx + 1;
            }
            _.data = trimmed;
        }
    }
}

/// Row vector type aliases matching `nalgebra::RowVector1..6` and `RowDVector`.
pub type RowVector1 = Vector1;
/// 2D row vector (`nalgebra::RowVector2<f64>`).
pub type RowVector2 = Vector2;
/// 3D row vector (`nalgebra::RowVector3<f64>`).
pub type RowVector3 = Vector3;
/// 4D row vector (`nalgebra::RowVector4<f64>`).
pub type RowVector4 = Vector4;
/// 5D row vector (`nalgebra::RowVector5<f64>`).
pub type RowVector5 = Vector5;
/// 6D row vector (`nalgebra::RowVector6<f64>`).
pub type RowVector6 = Vector6;
/// Dynamic row vector (`nalgebra::RowDVector<f64>`).
pub type RowDVector = DVector;

/// Unit 2D vector (`nalgebra::UnitVector2<f64>`).
pub type UnitVector2 = Unit<Vector2>;
/// Unit 3D vector (`nalgebra::UnitVector3<f64>`).
pub type UnitVector3 = Unit<Vector3>;
/// Unit 4D vector (`nalgebra::UnitVector4<f64>`).
pub type UnitVector4 = Unit<Vector4>;

/// Normalize a `Vector2` into a `UnitVector2`.
pub fn unit_vector2_new_normalize(v: Vector2): UnitVector2 {
    return Unit<Vector2>.new_unchecked(v.normalize());
}

/// Try to normalize a `Vector2` into a `UnitVector2`.
pub fn unit_vector2_try_new(v: Vector2, min_norm: f64): UnitVector2? {
    if (u := v.try_normalize(min_norm)) {
        return Unit<Vector2>.new_unchecked(u);
    }
    return null;
}

/// Normalize a `Vector3` into a `UnitVector3`.
pub fn unit_vector3_new_normalize(v: Vector3): UnitVector3 {
    return Unit<Vector3>.new_unchecked(v.normalize());
}

/// Try to normalize a `Vector3` into a `UnitVector3`.
pub fn unit_vector3_try_new(v: Vector3, min_norm: f64): UnitVector3? {
    if (u := v.try_normalize(min_norm)) {
        return Unit<Vector3>.new_unchecked(u);
    }
    return null;
}

/// Normalize a `Vector3` and return both unit vector and original norm.
pub fn unit_vector3_try_new_and_get(v: Vector3, min_norm: f64): UnitAndNorm<Vector3>? {
    let n = v.norm();
    if (n <= min_norm) {
        return null;
    }
    return UnitAndNorm<Vector3>{
        unit: Unit<Vector3>.new_unchecked(v.unscale(n)),
        norm: n,
    };
}

/// Migrated `component_binop_impl!` macro helper: componentwise binary op on two slices.
pub fn macro_component_binop_mul(a: []f64, b: []f64): []f64 {
    let n = if (a.len < b.len) { a.len } else { b.len };
    let out: []f64 = [];
    let idx: usize = 0;
    while (idx < n) {
        out.push(a[idx] * b[idx]);
        idx = idx + 1;
    }
    return out;
}

/// Migrated `component_binop_impl!` macro helper: componentwise division on two slices.
pub fn macro_component_binop_div(a: []f64, b: []f64): []f64 {
    let n = if (a.len < b.len) { a.len } else { b.len };
    let out: []f64 = [];
    let idx: usize = 0;
    while (idx < n) {
        out.push(a[idx] / b[idx]);
        idx = idx + 1;
    }
    return out;
}

/// Migrated `componentwise_constructors_impl!` macro helper: build `Vector3` from components.
pub fn macro_vec3_new(x: f64, y: f64, z: f64): Vector3 {
    return Vector3.new(x, y, z);
}

/// Migrated `impl_from_into_asref_1D!` macro helper: convert `[3]f64` to `Vector3`.
pub fn macro_from_array_1d_3(arr: [3]f64): Vector3 {
    return Vector3.from_array(arr);
}
