// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Single-precision (f32) static and dynamic vectors (Vector1f32..Vector6f32,
// DVector32, RowVector*f32, UnitVector2f32, UnitVector3f32) ported 1:1 from
// nalgebra::base::{alias, construction, componentwise, interpolation, min_max}.

import {
    NA_EPSILON_F32,
    na_abs,
    na_acos,
    na_clamp,
    na_sin,
    na_sqrt,
    Unit,
} from "./scalar.cp";
import { Vector2, Vector3, Vector4 } from "./vector.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Single-precision absolute value helper.
pub fn f32_abs(x: f32): f32 {
    if (x < (0.0 as f32)) {
        return -x;
    }
    return x;
}

/// Single-precision minimum helper.
pub fn f32_min(a: f32, b: f32): f32 {
    if (a <= b) {
        return a;
    }
    return b;
}

/// Single-precision maximum helper.
pub fn f32_max(a: f32, b: f32): f32 {
    if (a >= b) {
        return a;
    }
    return b;
}

/// Single-precision square root via `na_sqrt`.
pub fn f32_sqrt(x: f32): f32 {
    return na_sqrt(x as f64) as f32;
}

/// Single-precision clamp to `[lo, hi]`.
pub fn f32_clamp(x: f32, lo: f32, hi: f32): f32 {
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

/// 1D single-precision column vector (`nalgebra::Vector1<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector1f32 {
    /// First component.
    pub x: f32;

    /// Construct a `Vector1f32`.
    pub static fn new(x_val: f32): Vector1f32 {
        return Vector1f32{ x: x_val };
    }

    /// Zero vector.
    pub static fn zeros(): Vector1f32 {
        return Vector1f32{ x: 0.0 as f32 };
    }

    /// Unit X axis.
    pub static fn x_axis(): Vector1f32 {
        return Vector1f32{ x: 1.0 as f32 };
    }

    /// Vector addition.
    pub fn add(rhs: Vector1f32): Vector1f32 {
        return Vector1f32{ x: _.x + rhs.x };
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector1f32): Vector1f32 {
        return Vector1f32{ x: _.x - rhs.x };
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Vector1f32 {
        return Vector1f32{ x: _.x * s };
    }

    /// Dot product.
    pub fn dot(rhs: Vector1f32): f32 {
        return _.x * rhs.x;
    }

    /// Euclidean norm.
    pub fn norm(): f32 {
        return f32_abs(_.x);
    }
}

/// 2D single-precision column vector (`nalgebra::Vector2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector2f32 {
    /// First component.
    pub x: f32;
    /// Second component.
    pub y: f32;

    /// Construct a `Vector2f32(x, y)`.
    pub static fn new(x_val: f32, y_val: f32): Vector2f32 {
        return Vector2f32{ x: x_val, y: y_val };
    }

    /// Zero vector `(0, 0)`.
    pub static fn zeros(): Vector2f32 {
        return Vector2f32{ x: 0.0 as f32, y: 0.0 as f32 };
    }

    /// Constant vector `(val, val)`.
    pub static fn from_element(val: f32): Vector2f32 {
        return Vector2f32{ x: val, y: val };
    }

    /// Construct from 2-element array.
    pub static fn from_array(a: [2]f32): Vector2f32 {
        return Vector2f32{ x: a[0], y: a[1] };
    }

    /// Construct from `Vector2` (f64 -> f32).
    pub static fn from_f64(v: Vector2): Vector2f32 {
        return Vector2f32{ x: v.x as f32, y: v.y as f32 };
    }

    /// Unit +X axis `(1, 0)`.
    pub static fn x_axis(): Vector2f32 {
        return Vector2f32{ x: 1.0 as f32, y: 0.0 as f32 };
    }

    /// Unit +Y axis `(0, 1)`.
    pub static fn y_axis(): Vector2f32 {
        return Vector2f32{ x: 0.0 as f32, y: 1.0 as f32 };
    }

    /// Convert to double-precision `Vector2`.
    pub fn to_f64(): Vector2 {
        return Vector2.new(_.x as f64, _.y as f64);
    }

    /// Convert to `[2]f32` array.
    pub fn as_array(): [2]f32 {
        let a: [2]f32 = [_.x, _.y];
        return a;
    }

    /// Append `z_val` producing `Vector3f32`.
    pub fn push(z_val: f32): Vector3f32 {
        return Vector3f32{ x: _.x, y: _.y, z: z_val };
    }

    /// Vector addition.
    pub fn add(rhs: Vector2f32): Vector2f32 {
        return Vector2f32{ x: _.x + rhs.x, y: _.y + rhs.y };
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector2f32): Vector2f32 {
        return Vector2f32{ x: _.x - rhs.x, y: _.y - rhs.y };
    }

    /// Negation.
    pub fn neg(): Vector2f32 {
        return Vector2f32{ x: -_.x, y: -_.y };
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Vector2f32 {
        return Vector2f32{ x: _.x * s, y: _.y * s };
    }

    /// Scalar division.
    pub fn unscale(s: f32): Vector2f32 {
        return Vector2f32{ x: _.x / s, y: _.y / s };
    }

    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector2f32): Vector2f32 {
        return Vector2f32{ x: _.x * rhs.x, y: _.y * rhs.y };
    }

    /// Componentwise division.
    pub fn component_div(rhs: Vector2f32): Vector2f32 {
        return Vector2f32{ x: _.x / rhs.x, y: _.y / rhs.y };
    }

    /// Dot product.
    pub fn dot(rhs: Vector2f32): f32 {
        return _.x * rhs.x + _.y * rhs.y;
    }

    /// 2D perpendicular (wedge) product.
    pub fn perp(rhs: Vector2f32): f32 {
        return _.x * rhs.y - _.y * rhs.x;
    }

    /// Squared Euclidean norm.
    pub fn norm_squared(): f32 {
        return _.x * _.x + _.y * _.y;
    }

    /// Euclidean norm.
    pub fn norm(): f32 {
        return f32_sqrt(_.norm_squared());
    }

    /// L1 norm.
    pub fn l1_norm(): f32 {
        return f32_abs(_.x) + f32_abs(_.y);
    }

    /// Maximum absolute component.
    pub fn amax(): f32 {
        return f32_max(f32_abs(_.x), f32_abs(_.y));
    }

    /// Componentwise minimum (`inf`).
    pub fn inf(rhs: Vector2f32): Vector2f32 {
        return Vector2f32{ x: f32_min(_.x, rhs.x), y: f32_min(_.y, rhs.y) };
    }

    /// Componentwise maximum (`sup`).
    pub fn sup(rhs: Vector2f32): Vector2f32 {
        return Vector2f32{ x: f32_max(_.x, rhs.x), y: f32_max(_.y, rhs.y) };
    }

    /// Componentwise absolute value.
    pub fn abs(): Vector2f32 {
        return Vector2f32{ x: f32_abs(_.x), y: f32_abs(_.y) };
    }

    /// Try to normalize if norm `> min_norm`.
    pub fn try_normalize(min_norm: f32): Vector2f32? {
        let n = _.norm();
        if (n <= min_norm) {
            return null;
        }
        return Vector2f32{ x: _.x / n, y: _.y / n };
    }

    /// Normalize vector.
    pub fn normalize(): Vector2f32 {
        let n = _.norm();
        if (n == (0.0 as f32)) {
            return Vector2f32.zeros();
        }
        return Vector2f32{ x: _.x / n, y: _.y / n };
    }

    /// Normalize in place and return original norm.
    pub fn normalize_mut(*_): f32 {
        let n = _.norm();
        if (n > (0.0 as f32)) {
            _.x = _.x / n;
            _.y = _.y / n;
        }
        return n;
    }

    /// Linear interpolation.
    pub fn lerp(rhs: Vector2f32, t: f32): Vector2f32 {
        return Vector2f32{
            x: _.x + (rhs.x - _.x) * t,
            y: _.y + (rhs.y - _.y) * t,
        };
    }

    /// Cap magnitude to at most `max_norm`.
    pub fn cap_magnitude(max_norm: f32): Vector2f32 {
        let n = _.norm();
        if (n > max_norm && n > (0.0 as f32)) {
            return _.scale(max_norm / n);
        }
        return Vector2f32{ x: _.x, y: _.y };
    }

    /// Unsigned angle between `self` and `other`.
    pub fn angle(other: Vector2f32): f32 {
        let denom = (_.norm() * other.norm()) as f64;
        if (denom <= 1.0e-12) {
            return 0.0 as f32;
        }
        return na_acos(na_clamp((_.dot(other) as f64) / denom, -1.0, 1.0)) as f32;
    }

    /// Sum of components.
    pub fn sum(): f32 { return _.x + _.y; }

    /// Product of components.
    pub fn product(): f32 { return _.x * _.y; }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector2f32, eps: f32): bool {
        return f32_abs(_.x - other.x) <= eps && f32_abs(_.y - other.y) <= eps;
    }
}

/// 3D single-precision column vector (`nalgebra::Vector3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector3f32 {
    /// First component.
    pub x: f32;
    /// Second component.
    pub y: f32;
    /// Third component.
    pub z: f32;

    /// Construct a `Vector3f32(x, y, z)`.
    pub static fn new(x_val: f32, y_val: f32, z_val: f32): Vector3f32 {
        return Vector3f32{ x: x_val, y: y_val, z: z_val };
    }

    /// Zero vector `(0, 0, 0)`.
    pub static fn zeros(): Vector3f32 {
        return Vector3f32{ x: 0.0 as f32, y: 0.0 as f32, z: 0.0 as f32 };
    }

    /// Constant vector `(val, val, val)`.
    pub static fn from_element(val: f32): Vector3f32 {
        return Vector3f32{ x: val, y: val, z: val };
    }

    /// Construct from `[3]f32` array.
    pub static fn from_array(a: [3]f32): Vector3f32 {
        return Vector3f32{ x: a[0], y: a[1], z: a[2] };
    }

    /// Construct from `Vector3` (f64 -> f32).
    pub static fn from_f64(v: Vector3): Vector3f32 {
        return Vector3f32{ x: v.x as f32, y: v.y as f32, z: v.z as f32 };
    }

    /// Unit +X axis `(1, 0, 0)`.
    pub static fn x_axis(): Vector3f32 {
        return Vector3f32{ x: 1.0 as f32, y: 0.0 as f32, z: 0.0 as f32 };
    }

    /// Unit +Y axis `(0, 1, 0)`.
    pub static fn y_axis(): Vector3f32 {
        return Vector3f32{ x: 0.0 as f32, y: 1.0 as f32, z: 0.0 as f32 };
    }

    /// Unit +Z axis `(0, 0, 1)`.
    pub static fn z_axis(): Vector3f32 {
        return Vector3f32{ x: 0.0 as f32, y: 0.0 as f32, z: 1.0 as f32 };
    }

    /// Convert to double-precision `Vector3`.
    pub fn to_f64(): Vector3 {
        return Vector3.new(_.x as f64, _.y as f64, _.z as f64);
    }

    /// Convert to `[3]f32` array.
    pub fn as_array(): [3]f32 {
        let a: [3]f32 = [_.x, _.y, _.z];
        return a;
    }

    /// Drop `z` to `Vector2f32`.
    pub fn xy(): Vector2f32 {
        return Vector2f32{ x: _.x, y: _.y };
    }

    /// Append `w_val` to `Vector4f32`.
    pub fn push(w_val: f32): Vector4f32 {
        return Vector4f32{ x: _.x, y: _.y, z: _.z, w: w_val };
    }

    /// Vector addition.
    pub fn add(rhs: Vector3f32): Vector3f32 {
        return Vector3f32{ x: _.x + rhs.x, y: _.y + rhs.y, z: _.z + rhs.z };
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector3f32): Vector3f32 {
        return Vector3f32{ x: _.x - rhs.x, y: _.y - rhs.y, z: _.z - rhs.z };
    }

    /// Negation.
    pub fn neg(): Vector3f32 {
        return Vector3f32{ x: -_.x, y: -_.y, z: -_.z };
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Vector3f32 {
        return Vector3f32{ x: _.x * s, y: _.y * s, z: _.z * s };
    }

    /// Scalar division.
    pub fn unscale(s: f32): Vector3f32 {
        return Vector3f32{ x: _.x / s, y: _.y / s, z: _.z / s };
    }

    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector3f32): Vector3f32 {
        return Vector3f32{ x: _.x * rhs.x, y: _.y * rhs.y, z: _.z * rhs.z };
    }

    /// Componentwise division.
    pub fn component_div(rhs: Vector3f32): Vector3f32 {
        return Vector3f32{ x: _.x / rhs.x, y: _.y / rhs.y, z: _.z / rhs.z };
    }

    /// Dot product.
    pub fn dot(rhs: Vector3f32): f32 {
        return _.x * rhs.x + _.y * rhs.y + _.z * rhs.z;
    }

    /// 3D cross product `self x rhs`.
    pub fn cross(rhs: Vector3f32): Vector3f32 {
        return Vector3f32{
            x: _.y * rhs.z - _.z * rhs.y,
            y: _.z * rhs.x - _.x * rhs.z,
            z: _.x * rhs.y - _.y * rhs.x,
        };
    }

    /// Squared Euclidean norm.
    pub fn norm_squared(): f32 {
        return _.x * _.x + _.y * _.y + _.z * _.z;
    }

    /// Euclidean norm.
    pub fn norm(): f32 {
        return f32_sqrt(_.norm_squared());
    }

    /// L1 norm.
    pub fn l1_norm(): f32 {
        return f32_abs(_.x) + f32_abs(_.y) + f32_abs(_.z);
    }

    /// Maximum absolute component.
    pub fn amax(): f32 {
        return f32_max(f32_abs(_.x), f32_max(f32_abs(_.y), f32_abs(_.z)));
    }

    /// Componentwise infimum.
    pub fn inf(rhs: Vector3f32): Vector3f32 {
        return Vector3f32{
            x: f32_min(_.x, rhs.x),
            y: f32_min(_.y, rhs.y),
            z: f32_min(_.z, rhs.z),
        };
    }

    /// Componentwise supremum.
    pub fn sup(rhs: Vector3f32): Vector3f32 {
        return Vector3f32{
            x: f32_max(_.x, rhs.x),
            y: f32_max(_.y, rhs.y),
            z: f32_max(_.z, rhs.z),
        };
    }

    /// Componentwise absolute value.
    pub fn abs(): Vector3f32 {
        return Vector3f32{ x: f32_abs(_.x), y: f32_abs(_.y), z: f32_abs(_.z) };
    }

    /// Try to normalize if norm `> min_norm`.
    pub fn try_normalize(min_norm: f32): Vector3f32? {
        let n = _.norm();
        if (n <= min_norm) {
            return null;
        }
        return Vector3f32{ x: _.x / n, y: _.y / n, z: _.z / n };
    }

    /// Normalize vector.
    pub fn normalize(): Vector3f32 {
        let n = _.norm();
        if (n == (0.0 as f32)) {
            return Vector3f32.zeros();
        }
        return Vector3f32{ x: _.x / n, y: _.y / n, z: _.z / n };
    }

    /// Normalize in place and return original norm.
    pub fn normalize_mut(*_): f32 {
        let n = _.norm();
        if (n > (0.0 as f32)) {
            _.x = _.x / n;
            _.y = _.y / n;
            _.z = _.z / n;
        }
        return n;
    }

    /// Linear interpolation.
    pub fn lerp(rhs: Vector3f32, t: f32): Vector3f32 {
        return Vector3f32{
            x: _.x + (rhs.x - _.x) * t,
            y: _.y + (rhs.y - _.y) * t,
            z: _.z + (rhs.z - _.z) * t,
        };
    }

    /// Spherical linear interpolation.
    pub fn slerp(rhs: Vector3f32, t: f32): Vector3f32 {
        return Vector3f32.from_f64(_.to_f64().slerp(rhs.to_f64(), t as f64));
    }

    /// Unsigned angle between `self` and `other`.
    pub fn angle(other: Vector3f32): f32 {
        return _.to_f64().angle(other.to_f64()) as f32;
    }

    /// Sum of components.
    pub fn sum(): f32 { return _.x + _.y + _.z; }

    /// Product of components.
    pub fn product(): f32 { return _.x * _.y * _.z; }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector3f32, eps: f32): bool {
        return f32_abs(_.x - other.x) <= eps
            && f32_abs(_.y - other.y) <= eps
            && f32_abs(_.z - other.z) <= eps;
    }
}

/// 4D single-precision column vector (`nalgebra::Vector4<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector4f32 {
    /// First component.
    pub x: f32;
    /// Second component.
    pub y: f32;
    /// Third component.
    pub z: f32;
    /// Fourth component.
    pub w: f32;

    /// Construct a `Vector4f32(x, y, z, w)`.
    pub static fn new(x_val: f32, y_val: f32, z_val: f32, w_val: f32): Vector4f32 {
        return Vector4f32{ x: x_val, y: y_val, z: z_val, w: w_val };
    }

    /// Zero vector.
    pub static fn zeros(): Vector4f32 {
        return Vector4f32{ x: 0.0 as f32, y: 0.0 as f32, z: 0.0 as f32, w: 0.0 as f32 };
    }

    /// Constant vector.
    pub static fn from_element(val: f32): Vector4f32 {
        return Vector4f32{ x: val, y: val, z: val, w: val };
    }

    /// Construct from `[4]f32` array.
    pub static fn from_array(a: [4]f32): Vector4f32 {
        return Vector4f32{ x: a[0], y: a[1], z: a[2], w: a[3] };
    }

    /// Construct from `Vector4` (f64 -> f32).
    pub static fn from_f64(v: Vector4): Vector4f32 {
        return Vector4f32{ x: v.x as f32, y: v.y as f32, z: v.z as f32, w: v.w as f32 };
    }

    /// Unit +X axis.
    pub static fn x_axis(): Vector4f32 {
        return Vector4f32{ x: 1.0 as f32, y: 0.0 as f32, z: 0.0 as f32, w: 0.0 as f32 };
    }

    /// Unit +Y axis.
    pub static fn y_axis(): Vector4f32 {
        return Vector4f32{ x: 0.0 as f32, y: 1.0 as f32, z: 0.0 as f32, w: 0.0 as f32 };
    }

    /// Unit +Z axis.
    pub static fn z_axis(): Vector4f32 {
        return Vector4f32{ x: 0.0 as f32, y: 0.0 as f32, z: 1.0 as f32, w: 0.0 as f32 };
    }

    /// Unit +W axis.
    pub static fn w_axis(): Vector4f32 {
        return Vector4f32{ x: 0.0 as f32, y: 0.0 as f32, z: 0.0 as f32, w: 1.0 as f32 };
    }

    /// Convert to double-precision `Vector4`.
    pub fn to_f64(): Vector4 {
        return Vector4.new(_.x as f64, _.y as f64, _.z as f64, _.w as f64);
    }

    /// Truncate to `Vector3f32`.
    pub fn xyz(): Vector3f32 {
        return Vector3f32{ x: _.x, y: _.y, z: _.z };
    }

    /// Vector addition.
    pub fn add(rhs: Vector4f32): Vector4f32 {
        return Vector4f32{ x: _.x + rhs.x, y: _.y + rhs.y, z: _.z + rhs.z, w: _.w + rhs.w };
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector4f32): Vector4f32 {
        return Vector4f32{ x: _.x - rhs.x, y: _.y - rhs.y, z: _.z - rhs.z, w: _.w - rhs.w };
    }

    /// Negation.
    pub fn neg(): Vector4f32 {
        return Vector4f32{ x: -_.x, y: -_.y, z: -_.z, w: -_.w };
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Vector4f32 {
        return Vector4f32{ x: _.x * s, y: _.y * s, z: _.z * s, w: _.w * s };
    }

    /// Scalar division.
    pub fn unscale(s: f32): Vector4f32 {
        return Vector4f32{ x: _.x / s, y: _.y / s, z: _.z / s, w: _.w / s };
    }

    /// Dot product.
    pub fn dot(rhs: Vector4f32): f32 {
        return _.x * rhs.x + _.y * rhs.y + _.z * rhs.z + _.w * rhs.w;
    }

    /// Squared Euclidean norm.
    pub fn norm_squared(): f32 {
        return _.x * _.x + _.y * _.y + _.z * _.z + _.w * _.w;
    }

    /// Euclidean norm.
    pub fn norm(): f32 {
        return f32_sqrt(_.norm_squared());
    }

    /// Normalize vector.
    pub fn normalize(): Vector4f32 {
        let n = _.norm();
        if (n == (0.0 as f32)) {
            return Vector4f32.zeros();
        }
        return _.unscale(n);
    }

    /// Linear interpolation.
    pub fn lerp(rhs: Vector4f32, t: f32): Vector4f32 {
        return Vector4f32{
            x: _.x + (rhs.x - _.x) * t,
            y: _.y + (rhs.y - _.y) * t,
            z: _.z + (rhs.z - _.z) * t,
            w: _.w + (rhs.w - _.w) * t,
        };
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector4f32, eps: f32): bool {
        return f32_abs(_.x - other.x) <= eps
            && f32_abs(_.y - other.y) <= eps
            && f32_abs(_.z - other.z) <= eps
            && f32_abs(_.w - other.w) <= eps;
    }
}

/// Dynamically-sized single-precision column vector (`nalgebra::DVector<f32>`).
@[Clone, Debug, PartialEq]
pub struct DVector32 {
    /// Contiguous `f32` elements.
    pub data: []f32;

    /// Construct a `DVector32` from a slice.
    pub static fn from_vec(v: []f32): DVector32 {
        return DVector32{ data: v };
    }

    /// Zero `DVector32` of length `n`.
    pub static fn zeros(n: usize): DVector32 {
        let out: []f32 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(0.0 as f32);
            idx = idx + 1;
        }
        return DVector32{ data: out };
    }

    /// Constant `DVector32` of length `n` filled with `val`.
    pub static fn from_element(n: usize, val: f32): DVector32 {
        let out: []f32 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(val);
            idx = idx + 1;
        }
        return DVector32{ data: out };
    }

    /// Return vector length.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Read element at `idx`.
    pub fn at(idx: usize): f32 {
        if (idx < _.data.len) {
            return _.data[idx];
        }
        return 0.0 as f32;
    }

    /// Write element at `idx`.
    pub fn set(*_, idx: usize, val: f32): bool {
        if (idx >= _.data.len) {
            return false;
        }
        _.data[idx] = val;
        return true;
    }

    /// Dot product with `rhs`.
    pub fn dot(rhs: DVector32): f32 {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < n) {
            acc = acc + _.data[idx] * rhs.data[idx];
            idx = idx + 1;
        }
        return acc;
    }

    /// Euclidean norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < _.data.len) {
            let v = _.data[idx];
            acc = acc + v * v;
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }

    /// Vector addition.
    pub fn add(rhs: DVector32): DVector32 {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []f32 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx] + rhs.data[idx]);
            idx = idx + 1;
        }
        return DVector32{ data: out };
    }

    /// Vector subtraction.
    pub fn sub(rhs: DVector32): DVector32 {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []f32 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx] - rhs.data[idx]);
            idx = idx + 1;
        }
        return DVector32{ data: out };
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): DVector32 {
        let out: []f32 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx] * s);
            idx = idx + 1;
        }
        return DVector32{ data: out };
    }

    /// Normalize vector.
    pub fn normalize(): DVector32 {
        let n = _.norm();
        if (n <= NA_EPSILON_F32) {
            return DVector32.zeros(_.data.len);
        }
        return _.scale((1.0 as f32) / n);
    }
}

/// Unit 2D single-precision vector (`nalgebra::UnitVector2<f32>`).
pub type UnitVector2f32 = Unit<Vector2f32>;
/// Unit 3D single-precision vector (`nalgebra::UnitVector3<f32>`).
pub type UnitVector3f32 = Unit<Vector3f32>;
/// Unit 4D single-precision vector (`nalgebra::UnitVector4<f32>`).
pub type UnitVector4f32 = Unit<Vector4f32>;

/// Normalize a `Vector3f32` into a `UnitVector3f32`.
pub fn unit_vector3f32_new_normalize(v: Vector3f32): UnitVector3f32 {
    return Unit<Vector3f32>.new_unchecked(v.normalize());
}
/// 5D single-precision column vector (`nalgebra::Vector5<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector5f32 {
    /// 5 contiguous `f32` components.
    pub data: [5]f32;

    /// Construct a `Vector5f32` from 5 components.
    pub static fn new(c0: f32, c1: f32, c2: f32, c3: f32, c4: f32): Vector5f32 {
        let d: [5]f32 = [c0, c1, c2, c3, c4];
        return Vector5f32{ data: d };
    }

    /// Zero `Vector5f32`.
    pub static fn zeros(): Vector5f32 {
        let d: [5]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Vector5f32{ data: d };
    }

    /// Constant `Vector5f32` filled with `val`.
    pub static fn from_element(val: f32): Vector5f32 {
        let d: [5]f32 = [val, val, val, val, val];
        return Vector5f32{ data: d };
    }

    /// Read component at `idx`.
    pub fn at(idx: usize): f32 {
        if (idx < 5) { return _.data[idx]; }
        return 0.0 as f32;
    }

    /// Write component at `idx`.
    pub fn set(*_, idx: usize, val: f32) {
        if (idx < 5) { _.data[idx] = val; }
    }

    /// Vector addition.
    pub fn add(rhs: Vector5f32): Vector5f32 {
        let out = Vector5f32.zeros();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] + rhs.data[idx]; idx = idx + 1; }
        return out;
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector5f32): Vector5f32 {
        let out = Vector5f32.zeros();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] - rhs.data[idx]; idx = idx + 1; }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Vector5f32 {
        let out = Vector5f32.zeros();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] * s; idx = idx + 1; }
        return out;
    }

    /// Dot product.
    pub fn dot(rhs: Vector5f32): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 5) { acc = acc + _.data[idx] * rhs.data[idx]; idx = idx + 1; }
        return acc;
    }

    /// Euclidean norm.
    pub fn norm(): f32 { return f32_sqrt(_.dot(_)); }

    /// Normalize vector.
    pub fn normalize(): Vector5f32 {
        let nrm = _.norm();
        if (nrm <= NA_EPSILON_F32) { return Vector5f32.zeros(); }
        return _.scale((1.0 as f32) / nrm);
    }

    /// Linear interpolation.
    pub fn lerp(rhs: Vector5f32, t: f32): Vector5f32 {
        let out = Vector5f32.zeros();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] + (rhs.data[idx] - _.data[idx]) * t; idx = idx + 1; }
        return out;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector5f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 5) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) { return false; }
            idx = idx + 1;
        }
        return true;
    }
}


/// 6D single-precision column vector (`nalgebra::Vector6<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Vector6f32 {
    /// 6 contiguous `f32` components.
    pub data: [6]f32;

    /// Construct a `Vector6f32` from 6 components.
    pub static fn new(c0: f32, c1: f32, c2: f32, c3: f32, c4: f32, c5: f32): Vector6f32 {
        let d: [6]f32 = [c0, c1, c2, c3, c4, c5];
        return Vector6f32{ data: d };
    }

    /// Zero `Vector6f32`.
    pub static fn zeros(): Vector6f32 {
        let d: [6]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Vector6f32{ data: d };
    }

    /// Constant `Vector6f32` filled with `val`.
    pub static fn from_element(val: f32): Vector6f32 {
        let d: [6]f32 = [val, val, val, val, val, val];
        return Vector6f32{ data: d };
    }

    /// Read component at `idx`.
    pub fn at(idx: usize): f32 {
        if (idx < 6) { return _.data[idx]; }
        return 0.0 as f32;
    }

    /// Write component at `idx`.
    pub fn set(*_, idx: usize, val: f32) {
        if (idx < 6) { _.data[idx] = val; }
    }

    /// Vector addition.
    pub fn add(rhs: Vector6f32): Vector6f32 {
        let out = Vector6f32.zeros();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] + rhs.data[idx]; idx = idx + 1; }
        return out;
    }

    /// Vector subtraction.
    pub fn sub(rhs: Vector6f32): Vector6f32 {
        let out = Vector6f32.zeros();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] - rhs.data[idx]; idx = idx + 1; }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Vector6f32 {
        let out = Vector6f32.zeros();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] * s; idx = idx + 1; }
        return out;
    }

    /// Dot product.
    pub fn dot(rhs: Vector6f32): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 6) { acc = acc + _.data[idx] * rhs.data[idx]; idx = idx + 1; }
        return acc;
    }

    /// Euclidean norm.
    pub fn norm(): f32 { return f32_sqrt(_.dot(_)); }

    /// Normalize vector.
    pub fn normalize(): Vector6f32 {
        let nrm = _.norm();
        if (nrm <= NA_EPSILON_F32) { return Vector6f32.zeros(); }
        return _.scale((1.0 as f32) / nrm);
    }

    /// Linear interpolation.
    pub fn lerp(rhs: Vector6f32, t: f32): Vector6f32 {
        let out = Vector6f32.zeros();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] + (rhs.data[idx] - _.data[idx]) * t; idx = idx + 1; }
        return out;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Vector6f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 6) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) { return false; }
            idx = idx + 1;
        }
        return true;
    }
}

/// 2D integer column vector (`nalgebra::Vector2<i64>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Vector2i64 {
    /// X component.
    pub x: i64;
    /// Y component.
    pub y: i64;

    /// Construct a `Vector2i64`.
    pub static fn new(x_v: i64, y_v: i64): Vector2i64 { return Vector2i64{ x: x_v, y: y_v }; }
    /// Zero vector.
    pub static fn zeros(): Vector2i64 { return Vector2i64{ x: 0, y: 0 }; }
    /// Vector addition.
    pub fn add(rhs: Vector2i64): Vector2i64 { return Vector2i64{ x: _.x + rhs.x, y: _.y + rhs.y }; }
    /// Vector subtraction.
    pub fn sub(rhs: Vector2i64): Vector2i64 { return Vector2i64{ x: _.x - rhs.x, y: _.y - rhs.y }; }
    /// Negation.
    pub fn neg(): Vector2i64 { return Vector2i64{ x: -_.x, y: -_.y }; }
    /// Scalar multiplication.
    pub fn scale(s: i64): Vector2i64 { return Vector2i64{ x: _.x * s, y: _.y * s }; }
    /// Dot product.
    pub fn dot(rhs: Vector2i64): i64 { return _.x * rhs.x + _.y * rhs.y; }
    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector2i64): Vector2i64 { return Vector2i64{ x: _.x * rhs.x, y: _.y * rhs.y }; }
    /// L1 Manhattan norm.
    pub fn l1_norm(): i64 { return (if (_.x < 0) { -_.x } else { _.x }) + (if (_.y < 0) { -_.y } else { _.y }); }
}


/// 3D integer column vector (`nalgebra::Vector3<i64>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Vector3i64 {
    /// X component.
    pub x: i64;
    /// Y component.
    pub y: i64;
    /// Z component.
    pub z: i64;

    /// Construct a `Vector3i64`.
    pub static fn new(x_v: i64, y_v: i64, z_v: i64): Vector3i64 { return Vector3i64{ x: x_v, y: y_v, z: z_v }; }
    /// Zero vector.
    pub static fn zeros(): Vector3i64 { return Vector3i64{ x: 0, y: 0, z: 0 }; }
    /// Vector addition.
    pub fn add(rhs: Vector3i64): Vector3i64 { return Vector3i64{ x: _.x + rhs.x, y: _.y + rhs.y, z: _.z + rhs.z }; }
    /// Vector subtraction.
    pub fn sub(rhs: Vector3i64): Vector3i64 { return Vector3i64{ x: _.x - rhs.x, y: _.y - rhs.y, z: _.z - rhs.z }; }
    /// Negation.
    pub fn neg(): Vector3i64 { return Vector3i64{ x: -_.x, y: -_.y, z: -_.z }; }
    /// Scalar multiplication.
    pub fn scale(s: i64): Vector3i64 { return Vector3i64{ x: _.x * s, y: _.y * s, z: _.z * s }; }
    /// Dot product.
    pub fn dot(rhs: Vector3i64): i64 { return _.x * rhs.x + _.y * rhs.y + _.z * rhs.z; }
    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector3i64): Vector3i64 { return Vector3i64{ x: _.x * rhs.x, y: _.y * rhs.y, z: _.z * rhs.z }; }
    /// L1 Manhattan norm.
    pub fn l1_norm(): i64 { return (if (_.x < 0) { -_.x } else { _.x }) + (if (_.y < 0) { -_.y } else { _.y }) + (if (_.z < 0) { -_.z } else { _.z }); }
}


/// 2D integer column vector (`nalgebra::Vector2<i32>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Vector2i32 {
    /// X component.
    pub x: i32;
    /// Y component.
    pub y: i32;

    /// Construct a `Vector2i32`.
    pub static fn new(x_v: i32, y_v: i32): Vector2i32 { return Vector2i32{ x: x_v, y: y_v }; }
    /// Zero vector.
    pub static fn zeros(): Vector2i32 { return Vector2i32{ x: 0, y: 0 }; }
    /// Vector addition.
    pub fn add(rhs: Vector2i32): Vector2i32 { return Vector2i32{ x: _.x + rhs.x, y: _.y + rhs.y }; }
    /// Vector subtraction.
    pub fn sub(rhs: Vector2i32): Vector2i32 { return Vector2i32{ x: _.x - rhs.x, y: _.y - rhs.y }; }
    /// Negation.
    pub fn neg(): Vector2i32 { return Vector2i32{ x: -_.x, y: -_.y }; }
    /// Scalar multiplication.
    pub fn scale(s: i32): Vector2i32 { return Vector2i32{ x: _.x * s, y: _.y * s }; }
    /// Dot product.
    pub fn dot(rhs: Vector2i32): i32 { return _.x * rhs.x + _.y * rhs.y; }
    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector2i32): Vector2i32 { return Vector2i32{ x: _.x * rhs.x, y: _.y * rhs.y }; }
    /// L1 Manhattan norm.
    pub fn l1_norm(): i32 { return (if (_.x < 0) { -_.x } else { _.x }) + (if (_.y < 0) { -_.y } else { _.y }); }
}


/// 3D integer column vector (`nalgebra::Vector3<i32>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Vector3i32 {
    /// X component.
    pub x: i32;
    /// Y component.
    pub y: i32;
    /// Z component.
    pub z: i32;

    /// Construct a `Vector3i32`.
    pub static fn new(x_v: i32, y_v: i32, z_v: i32): Vector3i32 { return Vector3i32{ x: x_v, y: y_v, z: z_v }; }
    /// Zero vector.
    pub static fn zeros(): Vector3i32 { return Vector3i32{ x: 0, y: 0, z: 0 }; }
    /// Vector addition.
    pub fn add(rhs: Vector3i32): Vector3i32 { return Vector3i32{ x: _.x + rhs.x, y: _.y + rhs.y, z: _.z + rhs.z }; }
    /// Vector subtraction.
    pub fn sub(rhs: Vector3i32): Vector3i32 { return Vector3i32{ x: _.x - rhs.x, y: _.y - rhs.y, z: _.z - rhs.z }; }
    /// Negation.
    pub fn neg(): Vector3i32 { return Vector3i32{ x: -_.x, y: -_.y, z: -_.z }; }
    /// Scalar multiplication.
    pub fn scale(s: i32): Vector3i32 { return Vector3i32{ x: _.x * s, y: _.y * s, z: _.z * s }; }
    /// Dot product.
    pub fn dot(rhs: Vector3i32): i32 { return _.x * rhs.x + _.y * rhs.y + _.z * rhs.z; }
    /// Componentwise multiplication.
    pub fn component_mul(rhs: Vector3i32): Vector3i32 { return Vector3i32{ x: _.x * rhs.x, y: _.y * rhs.y, z: _.z * rhs.z }; }
    /// L1 Manhattan norm.
    pub fn l1_norm(): i32 { return (if (_.x < 0) { -_.x } else { _.x }) + (if (_.y < 0) { -_.y } else { _.y }) + (if (_.z < 0) { -_.z } else { _.z }); }
}
