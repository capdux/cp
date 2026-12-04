// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// UnitComplex (SO(2) 2D rotation via unit complex numbers) ported 1:1 from
// nalgebra::geometry::{unit_complex, unit_complex_construction,
// unit_complex_conversion, unit_complex_ops, unit_complex_simba}.

import {
    Complex64,
    NA_EPSILON,
    na_abs,
    na_atan2,
    na_cos,
    na_sin,
    na_sqrt,
} from "./scalar.cp";
import { Vector2 } from "./vector.cp";
import { Matrix2, Matrix3 } from "./matrix_static.cp";
import { Point2 } from "./point.cp";
import { AbstractRotation, Rotation2 } from "./rotation.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Unit complex number representing a 2D rotation in SO(2) (`nalgebra::UnitComplex<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct UnitComplex {
    /// Underlying unit-modulus `Complex64` (`cos(theta) + i*sin(theta)`).
    pub c: Complex64;

    /// Identity 2D rotation (`1 + 0i`).
    pub static fn identity(): UnitComplex {
        return UnitComplex{ c: Complex64.one() };
    }

    /// Construct from angle in radians (`UnitComplex::new` / `from_angle`).
    pub static fn from_angle(ang: f64): UnitComplex {
        return UnitComplex{ c: Complex64.new(na_cos(ang), na_sin(ang)) };
    }

    /// Alias for `from_angle` (`UnitComplex::new`).
    pub static fn new(ang: f64): UnitComplex {
        return UnitComplex.from_angle(ang);
    }

    /// Construct directly from `(cos, sin)` without normalizing (`from_cos_sin_unchecked`).
    pub static fn from_cos_sin_unchecked(cos_val: f64, sin_val: f64): UnitComplex {
        return UnitComplex{ c: Complex64.new(cos_val, sin_val) };
    }

    /// Normalize a `Complex64` into a `UnitComplex` (`from_complex`).
    pub static fn from_complex(z: Complex64): UnitComplex {
        let n = z.norm();
        if (n <= NA_EPSILON) {
            return UnitComplex.identity();
        }
        return UnitComplex{ c: z.scale(1.0 / n) };
    }

    /// Construct from a `Rotation2` (`from_rotation_matrix`).
    pub static fn from_rotation_matrix(rot: Rotation2): UnitComplex {
        return UnitComplex.from_cos_sin_unchecked(rot.matrix.get(0, 0), rot.matrix.get(1, 0));
    }

    /// Construct the rotation mapping `a` to `b` (`rotation_between`).
    pub static fn rotation_between(a: Vector2, b: Vector2): UnitComplex {
        let na = a.norm();
        let nb = b.norm();
        if (na <= NA_EPSILON || nb <= NA_EPSILON) {
            return UnitComplex.identity();
        }
        let ua = a.unscale(na);
        let ub = b.unscale(nb);
        return UnitComplex.from_complex(Complex64.new(ua.dot(ub), ua.perp(ub)));
    }

    /// Underlying `Complex64` value.
    pub fn complex(): Complex64 {
        return _.c;
    }

    /// Cosine of the rotation angle (`re`).
    pub fn cos_angle(): f64 {
        return _.c.re;
    }

    /// Sine of the rotation angle (`im`).
    pub fn sin_angle(): f64 {
        return _.c.im;
    }

    /// Rotation angle in `[-pi, pi]`.
    pub fn angle(): f64 {
        return na_atan2(_.c.im, _.c.re);
    }

    /// Complex conjugate / inverse rotation (`inverse` / `conjugate`).
    pub fn inverse(): UnitComplex {
        return UnitComplex{ c: _.c.conj() };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        _.c.im = -_.c.im;
    }

    /// Compose two 2D rotations `self * rhs`.
    pub fn mul(rhs: UnitComplex): UnitComplex {
        return UnitComplex{ c: _.c.mul(rhs.c) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: UnitComplex): UnitComplex {
        return UnitComplex{ c: _.c.mul(rhs.c.conj()) };
    }

    /// Relative rotation `self^-1 * other`.
    pub fn rotation_to(other: UnitComplex): UnitComplex {
        return _.inverse().mul(other);
    }

    /// Unsigned angle between `self` and `other`.
    pub fn angle_to(other: UnitComplex): f64 {
        return na_abs(_.rotation_to(other).angle());
    }

    /// Raise rotation to real power `n` (`powf`).
    pub fn powf(n: f64): UnitComplex {
        return UnitComplex.from_angle(_.angle() * n);
    }

    /// Spherical linear interpolation (`slerp`).
    pub fn slerp(other: UnitComplex, t: f64): UnitComplex {
        let delta = _.rotation_to(other).angle();
        return _.mul(UnitComplex.from_angle(delta * t));
    }

    /// Normalized linear interpolation (`nlerp`).
    pub fn nlerp(other: UnitComplex, t: f64): UnitComplex {
        let re = _.c.re + (other.c.re - _.c.re) * t;
        let im = _.c.im + (other.c.im - _.c.im) * t;
        return UnitComplex.from_complex(Complex64.new(re, im));
    }

    /// Rotate a `Vector2`.
    pub fn transform_vector(v: Vector2): Vector2 {
        return Vector2.new(
            _.c.re * v.x - _.c.im * v.y,
            _.c.im * v.x + _.c.re * v.y,
        );
    }

    /// Inverse-rotate a `Vector2`.
    pub fn inverse_transform_vector(v: Vector2): Vector2 {
        return Vector2.new(
            _.c.re * v.x + _.c.im * v.y,
            -_.c.im * v.x + _.c.re * v.y,
        );
    }

    /// Rotate a `Point2`.
    pub fn transform_point(pt: Point2): Point2 {
        return Point2.from_coords(_.transform_vector(pt.coords));
    }

    /// Inverse-rotate a `Point2`.
    pub fn inverse_transform_point(pt: Point2): Point2 {
        return Point2.from_coords(_.inverse_transform_vector(pt.coords));
    }

    /// Convert to `Rotation2` (`to_rotation_matrix`).
    pub fn to_rotation_matrix(): Rotation2 {
        return Rotation2.from_matrix_unchecked(Matrix2.new(_.c.re, -_.c.im, _.c.im, _.c.re));
    }

    /// Convert to 3x3 homogeneous matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix3 {
        return Matrix3.new(
            _.c.re, -_.c.im, 0.0,
            _.c.im, _.c.re, 0.0,
            0.0, 0.0, 1.0,
        );
    }

    /// Re-normalize in place.
    pub fn renormalize(*_) {
        let n = _.c.norm();
        if (n > NA_EPSILON) {
            _.c = _.c.scale(1.0 / n);
        }
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: UnitComplex, eps: f64): bool {
        return _.c.approx_eq(other.c, eps);
    }
}

impl AbstractRotation for UnitComplex {
    fn is_identity_rot(eps: f64): bool {
        return _.approx_eq(UnitComplex.identity(), eps);
    }
    fn rotation_angle(): f64 {
        return na_abs(_.angle());
    }
    fn invert_rot_mut(*_) {
        _.inverse_mut();
    }
}

/// Migrated `complex_op_impl!` / `complex_op_impl_all!` macro helper (`geometry/unit_complex_ops.rs`).
pub fn macro_unit_complex_mul(a: UnitComplex, b: UnitComplex): UnitComplex {
    return a.mul(b);
}
/// Compute `a^-1 * b` for `UnitComplex`.
pub fn unit_complex_inv_mul(a: UnitComplex, b: UnitComplex): UnitComplex {
    return a.inverse().mul(b);
}

/// Compute the half-angle rotation `sqrt(u)` (`half_angle`).
pub fn unit_complex_half_angle(u: UnitComplex): UnitComplex {
    return UnitComplex.from_angle(u.angle() * 0.5);
}

/// Compute the double-angle rotation `u^2` (`double_angle`).
pub fn unit_complex_double_angle(u: UnitComplex): UnitComplex {
    return u.mul(u);
}

/// Try spherical linear interpolation returning `null` if antipodal within `eps`.
pub fn unit_complex_try_slerp(a: UnitComplex, b: UnitComplex, t: f64, eps: f64): UnitComplex? {
    let d = a.c.re * b.c.re + a.c.im * b.c.im;
    if (d <= -1.0 + eps) {
        return null;
    }
    return a.slerp(b, t);
}

/// Rotate a batch of `Point2`s by `UnitComplex`.
pub fn unit_complex_transform_points(u: UnitComplex, pts: []Point2): []Point2 {
    let out: []Point2 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(u.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Rotate a batch of `Vector2`s by `UnitComplex`.
pub fn unit_complex_transform_vectors(u: UnitComplex, vecs: []Vector2): []Vector2 {
    let out: []Vector2 = [];
    let idx: usize = 0;
    while (idx < vecs.len) {
        out.push(u.transform_vector(vecs[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Single-precision unit complex number (`nalgebra::UnitComplex<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct UnitComplex32 {
    /// Cosine part `re`.
    pub re: f32;
    /// Sine part `im`.
    pub im: f32;

    /// Identity 2D rotation.
    pub static fn identity(): UnitComplex32 {
        return UnitComplex32{ re: 1.0 as f32, im: 0.0 as f32 };
    }

    /// Construct from angle in radians.
    pub static fn from_angle(ang: f32): UnitComplex32 {
        return UnitComplex32{
            re: na_cos(ang as f64) as f32,
            im: na_sin(ang as f64) as f32,
        };
    }

    /// Convert to `UnitComplex` (`f64`).
    pub fn to_f64(): UnitComplex {
        return UnitComplex.from_cos_sin_unchecked(_.re as f64, _.im as f64);
    }

    /// Rotation angle in radians.
    pub fn angle(): f32 {
        return na_atan2(_.im as f64, _.re as f64) as f32;
    }

    /// Inverse rotation.
    pub fn inverse(): UnitComplex32 {
        return UnitComplex32{ re: _.re, im: -_.im };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: UnitComplex32): UnitComplex32 {
        return UnitComplex32{
            re: _.re * rhs.re - _.im * rhs.im,
            im: _.re * rhs.im + _.im * rhs.re,
        };
    }
}

/// Exponential map from Lie algebra `so(2)` (scalar angle) to `UnitComplex`.
pub fn unit_complex_exp_so2(theta: f64): UnitComplex {
    return UnitComplex.from_angle(theta);
}

/// Logarithmic map from `UnitComplex` to Lie algebra `so(2)` (angle in `[-pi, pi]`).
pub fn unit_complex_log_so2(u: UnitComplex): f64 {
    return u.angle();
}

/// Circular mean of a slice of `UnitComplex` rotations (`mean_rotation`).
pub fn unit_complex_mean(rots: []UnitComplex): UnitComplex {
    if (rots.len == 0) {
        return UnitComplex.identity();
    }
    let sr: f64 = 0.0;
    let si: f64 = 0.0;
    let idx: usize = 0;
    while (idx < rots.len) {
        sr = sr + rots[idx].c.re;
        si = si + rots[idx].c.im;
        idx = idx + 1;
    }
    return UnitComplex.from_complex(Complex64.new(sr, si));
}

/// Weighted circular mean of `UnitComplex` rotations.
pub fn unit_complex_weighted_mean(rots: []UnitComplex, weights: []f64): UnitComplex {
    let n = if (rots.len < weights.len) { rots.len } else { weights.len };
    if (n == 0) {
        return UnitComplex.identity();
    }
    let sr: f64 = 0.0;
    let si: f64 = 0.0;
    let idx: usize = 0;
    while (idx < n) {
        sr = sr + rots[idx].c.re * weights[idx];
        si = si + rots[idx].c.im * weights[idx];
        idx = idx + 1;
    }
    return UnitComplex.from_complex(Complex64.new(sr, si));
}

/// Construct `UnitComplex` from a 2x2 matrix checking orthogonality within `eps`.
pub fn unit_complex_from_matrix_eps(m: Matrix2, eps: f64): UnitComplex? {
    if (na_abs(m.determinant() - 1.0) > eps) {
        return null;
    }
    return UnitComplex.from_complex(Complex64.new(m.get(0, 0), m.get(1, 0)));
}

/// Signed angular difference from `a` to `b` in `[-pi, pi]`.
pub fn unit_complex_signed_angle_to(a: UnitComplex, b: UnitComplex): f64 {
    return a.rotation_to(b).angle();
}

/// Rotate `UnitComplex` by an angular velocity `omega` over time step `dt`.
pub fn unit_complex_integrate(u: UnitComplex, omega: f64, dt: f64): UnitComplex {
    return UnitComplex.from_angle(omega * dt).mul(u);
}

/// Interpolate a chain of 2D orientations at normalized parameter `t` in `[0, 1]`.
pub fn unit_complex_sample_path(rots: []UnitComplex, t: f64): UnitComplex {
    if (rots.len == 0) {
        return UnitComplex.identity();
    }
    if (rots.len == 1 || t <= 0.0) {
        return rots[0];
    }
    if (t >= 1.0) {
        return rots[rots.len - 1];
    }
    let scaled = t * ((rots.len - 1) as f64);
    let idx = scaled as usize;
    if (idx + 1 >= rots.len) {
        return rots[rots.len - 1];
    }
    let local_t = scaled - (idx as f64);
    return rots[idx].slerp(rots[idx + 1], local_t);
}

/// Compute `UnitComplex32` division `a * b^-1`.
pub fn unit_complex32_div(a: UnitComplex32, b: UnitComplex32): UnitComplex32 {
    return a.mul(b.inverse());
}

/// Compute `UnitComplex32` power `a^n`.
pub fn unit_complex32_powf(a: UnitComplex32, n: f32): UnitComplex32 {
    return UnitComplex32.from_angle(a.angle() * n);
}

/// Spherical linear interpolation for `UnitComplex32`.
pub fn unit_complex32_slerp(a: UnitComplex32, b: UnitComplex32, t: f32): UnitComplex32 {
    let res = a.to_f64().slerp(b.to_f64(), t as f64);
    return UnitComplex32{ re: res.c.re as f32, im: res.c.im as f32 };
}

/// Normalized linear interpolation for `UnitComplex32`.
pub fn unit_complex32_nlerp(a: UnitComplex32, b: UnitComplex32, t: f32): UnitComplex32 {
    let res = a.to_f64().nlerp(b.to_f64(), t as f64);
    return UnitComplex32{ re: res.c.re as f32, im: res.c.im as f32 };
}

/// Rotate 2D coordinates `(x, y)` by `UnitComplex32`.
pub fn unit_complex32_rotate_xy(u: UnitComplex32, x_v: f32, y_v: f32): [2]f32 {
    let rx = u.re * x_v - u.im * y_v;
    let ry = u.im * x_v + u.re * y_v;
    let out: [2]f32 = [rx, ry];
    return out;
}

/// Inverse-rotate 2D coordinates `(x, y)` by `UnitComplex32`.
pub fn unit_complex32_inv_rotate_xy(u: UnitComplex32, x_v: f32, y_v: f32): [2]f32 {
    let rx = u.re * x_v + u.im * y_v;
    let ry = -u.im * x_v + u.re * y_v;
    let out: [2]f32 = [rx, ry];
    return out;
}

/// Re-normalize `UnitComplex32` in place.
pub fn unit_complex32_renormalize(u: *UnitComplex32) {
    let n = na_sqrt((u.re as f64) * (u.re as f64) + (u.im as f64) * (u.im as f64));
    if (n > NA_EPSILON) {
        u.re = ((u.re as f64) / n) as f32;
        u.im = ((u.im as f64) / n) as f32;
    }
}

/// Approximate equality for `UnitComplex32`.
pub fn unit_complex32_approx_eq(a: UnitComplex32, b: UnitComplex32, eps: f32): bool {
    return na_abs((a.re - b.re) as f64) <= (eps as f64)
        && na_abs((a.im - b.im) as f64) <= (eps as f64);
}

/// Migrated `complex_op_impl_all!` helper: `UnitComplex / UnitComplex`.
pub fn macro_unit_complex_div(a: UnitComplex, b: UnitComplex): UnitComplex {
    return a.div(b);
}

/// Migrated `complex_op_impl_all!` helper: `UnitComplex * Vector2`.
pub fn macro_unit_complex_mul_vec2(u: UnitComplex, v: Vector2): Vector2 {
    return u.transform_vector(v);
}

/// Migrated `complex_op_impl_all!` helper: `UnitComplex * Point2`.
pub fn macro_unit_complex_mul_point2(u: UnitComplex, p: Point2): Point2 {
    return u.transform_point(p);
}

/// Construct a `UnitComplex` from angle in degrees (`from_degrees`).
pub fn unit_complex_from_degrees(deg: f64): UnitComplex {
    return UnitComplex.from_angle(deg * 3.14159265358979323846 / 180.0);
}

/// Convert `UnitComplex` angle to degrees (`to_degrees`).
pub fn unit_complex_to_degrees(u: UnitComplex): f64 {
    return u.angle() * 180.0 / 3.14159265358979323846;
}

/// Raise `UnitComplex` to integer power `n` via binary exponentiation (`powi`).
pub fn unit_complex_powi(u: UnitComplex, n: i32): UnitComplex {
    if (n == 0) { return UnitComplex.identity(); }
    let neg = n < 0;
    let e: i64 = if (neg) { -(n as i64) } else { n as i64 };
    let base = if (neg) { u.inverse() } else { u };
    let acc = UnitComplex.identity();
    while (e > 0) {
        if ((e % 2) == 1) { acc = acc.mul(base); }
        base = base.mul(base);
        e = e / 2;
    }
    return acc;
}

/// Precomputed table of `N` roots of unity `exp(-2*pi*i*k/N)` for FFT/DFT twiddle factors.
@[Clone, Debug, PartialEq]
pub struct RootsOfUnity {
    /// Table size `N`.
    pub size: usize;
    /// `N` unit complex roots `W_N^k`.
    pub roots: []UnitComplex;

    /// Build a table of `n` roots of unity (`sign = -1.0` for forward DFT, `+1.0` for inverse).
    pub static fn new(n: usize, sign: f64): RootsOfUnity {
        let out: []UnitComplex = [];
        if (n == 0) { return RootsOfUnity{ size: 0, roots: out }; }
        let step = sign * 6.28318530717958647692 / (n as f64);
        let k: usize = 0;
        while (k < n) {
            out.push(UnitComplex.from_angle(step * (k as f64)));
            k = k + 1;
        }
        return RootsOfUnity{ size: n, roots: out };
    }

    /// Look up root `k mod N`.
    pub fn get(k: usize): UnitComplex {
        if (_.size == 0) { return UnitComplex.identity(); }
        return _.roots[k % _.size];
    }
}

/// 2D polar coordinate `(radius, rotation)` representation.
@[Copy, Clone, Debug, PartialEq]
pub struct Polar2 {
    /// Non-negative radius `r`.
    pub radius: f64;
    /// Orientation `UnitComplex`.
    pub angle: UnitComplex;

    /// Construct from `Vector2`.
    pub static fn from_vector(v: Vector2): Polar2 {
        let r = v.norm();
        if (r <= NA_EPSILON) {
            return Polar2{ radius: 0.0, angle: UnitComplex.identity() };
        }
        return Polar2{ radius: r, angle: UnitComplex.from_cos_sin_unchecked(v.x / r, v.y / r) };
    }

    /// Convert back to Cartesian `Vector2`.
    pub fn to_vector(): Vector2 {
        return Vector2.new(_.radius * _.angle.c.re, _.radius * _.angle.c.im);
    }

    /// Multiply two polar representations.
    pub fn mul(rhs: Polar2): Polar2 {
        return Polar2{ radius: _.radius * rhs.radius, angle: _.angle.mul(rhs.angle) };
    }
}

/// Check if `UnitComplex` represents identity rotation within `eps`.
pub fn unit_complex_is_identity(u: UnitComplex, eps: f64): bool {
    return na_abs(u.c.re - 1.0) <= eps && na_abs(u.c.im) <= eps;
}

/// Compute 2D angular velocity `log(ub * ua^-1) / dt`.
pub fn unit_complex_angular_velocity(ua: UnitComplex, ub: UnitComplex, dt: f64): f64 {
    if (na_abs(dt) <= NA_EPSILON) { return 0.0; }
    return ub.mul(ua.inverse()).angle() / dt;
}

/// 2D harmonic oscillator state stepped by `UnitComplex` rotor.
@[Copy, Clone, Debug, PartialEq]
pub struct HarmonicRotor2 {
    /// Current unit phasor state.
    pub state: UnitComplex;
    /// Per-step phase increment rotor.
    pub step_rotor: UnitComplex;

    /// Construct a `HarmonicRotor2` with angular frequency `omega` and sample step `dt`.
    pub static fn new(omega: f64, dt: f64): HarmonicRotor2 {
        return HarmonicRotor2{
            state: UnitComplex.identity(),
            step_rotor: UnitComplex.from_angle(omega * dt),
        };
    }

    /// Advance oscillator by one step and return current cosine/sine value.
    pub fn advance(*_): Complex64 {
        _.state = _.state.mul(_.step_rotor);
        return _.state.c;
    }

    /// Re-normalize internal phasor to prevent floating-point drift.
    pub fn stabilize(*_) {
        _.state.renormalize();
    }
}

/// Normalize an angle in radians into `[0, 2*pi)`.
pub fn wrap_angle_2pi(ang: f64): f64 {
    let tau: f64 = 6.28318530717958647692;
    let r = ang;
    while (r < 0.0) { r = r + tau; }
    while (r >= tau) { r = r - tau; }
    return r;
}

/// Shortest signed angular difference `b - a` in `[-pi, pi]`.
pub fn shortest_angular_diff(a: f64, b: f64): f64 {
    return UnitComplex.from_angle(a).rotation_to(UnitComplex.from_angle(b)).angle();
}

/// Batch `slerp` between `a` and `b` at `steps` uniform intervals.
pub fn unit_complex_slerp_steps(a: UnitComplex, b: UnitComplex, steps: usize): []UnitComplex {
    let out: []UnitComplex = [];
    if (steps == 0) { return out; }
    if (steps == 1) { out.push(a); return out; }
    let inv = 1.0 / ((steps - 1) as f64);
    let k: usize = 0;
    while (k < steps) {
        out.push(a.slerp(b, (k as f64) * inv));
        k = k + 1;
    }
    return out;
}

/// Construct `UnitComplex32` from a `Rotation2` (`f64 -> f32`).
pub fn unit_complex32_from_rot2(r: Rotation2): UnitComplex32 {
    return UnitComplex32{ re: r.matrix.get(0, 0) as f32, im: r.matrix.get(1, 0) as f32 };
}

/// Relative rotation `a^-1 * b` for `UnitComplex32`.
pub fn unit_complex32_rotation_to(a: UnitComplex32, b: UnitComplex32): UnitComplex32 {
    return a.inverse().mul(b);
}

/// Unsigned angle distance between two `UnitComplex32`s.
pub fn unit_complex32_angle_to(a: UnitComplex32, b: UnitComplex32): f32 {
    let ang = unit_complex32_rotation_to(a, b).angle();
    return if (ang < (0.0 as f32)) { -ang } else { ang };
}

/// Keyframe sample `(time, pose)` for `UnitComplex` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct UnitComplexKeyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: UnitComplex;

    /// Construct a new `UnitComplexKeyframe`.
    pub static fn new(t: f64, val: UnitComplex): UnitComplexKeyframe {
        return UnitComplexKeyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `UnitComplex` keyframes.
@[Clone, Debug, PartialEq]
pub struct UnitComplexTrack {
    /// Time-ordered keyframes.
    pub frames: []UnitComplexKeyframe;

    /// Construct an empty `UnitComplexTrack`.
    pub static fn new(): UnitComplexTrack {
        return UnitComplexTrack{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: UnitComplex) {
        _.frames.push(UnitComplexKeyframe.new(t, val));
    }

    /// Number of keyframes in this track.
    pub fn len(): usize {
        return _.frames.len;
    }

    /// Returns `true` if the track has no keyframes.
    pub fn is_empty(): bool {
        return _.frames.len == 0;
    }

    /// Total duration `last.time - first.time`.
    pub fn duration(): f64 {
        if (_.frames.len < 2) {
            return 0.0;
        }
        return _.frames[_.frames.len - 1].time - _.frames[0].time;
    }

    /// Evaluate the interpolated `UnitComplex` at timestamp `t`.
    pub fn sample(t: f64): UnitComplex {
        if (_.frames.len == 0) {
            return UnitComplex.identity();
        }
        if (_.frames.len == 1 || t <= _.frames[0].time) {
            return _.frames[0].value;
        }
        let last_idx = _.frames.len - 1;
        if (t >= _.frames[last_idx].time) {
            return _.frames[last_idx].value;
        }
        let k: usize = 0;
        while (k + 1 < _.frames.len) {
            let f0 = _.frames[k];
            let f1 = _.frames[k + 1];
            if (t >= f0.time && t <= f1.time) {
                let dt = f1.time - f0.time;
                if (dt <= 1.0e-15) {
                    return f0.value;
                }
                let alpha = (t - f0.time) / dt;
                return f0.value.slerp(f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): UnitComplex {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return UnitComplex.identity();
        }
        let a = _.frames[idx0].value;
        let b = _.frames[idx1].value;
        let a_inv = a.inverse();
        return a_inv.mul(b);
    }

    /// Check whether the track forms a closed loop within tolerance `eps`.
    pub fn is_closed_loop(eps: f64): bool {
        if (_.frames.len < 2) {
            return true;
        }
        let first_v = _.frames[0].value;
        let last_v = _.frames[_.frames.len - 1].value;
        return first_v.approx_eq(last_v, eps);
    }
}

/// Hierarchical kinematic chain over `UnitComplex` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct UnitComplexChain {
    /// Local transform for each joint in the chain.
    pub locals: []UnitComplex;

    /// Construct an empty kinematic chain.
    pub static fn new(): UnitComplexChain {
        return UnitComplexChain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: UnitComplex) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): UnitComplex {
        let acc = UnitComplex.identity();
        let k: usize = 0;
        while (k < _.locals.len) {
            let a_inv = acc;
            let b = _.locals[k];
            acc = a_inv.mul(b);
            k = k + 1;
        }
        return acc;
    }

    /// Forward kinematics: compute world transform for every joint in the chain.
    pub fn world_poses(): []UnitComplex {
        let out: []UnitComplex = [];
        let acc = UnitComplex.identity();
        let k: usize = 0;
        while (k < _.locals.len) {
            let a_inv = acc;
            let b = _.locals[k];
            acc = a_inv.mul(b);
            out.push(acc);
            k = k + 1;
        }
        return out;
    }
}

/// Static 2x2 symmetric matrix packed in upper-triangular storage (`ComplexSymMat2`).
@[Copy, Clone, Debug, PartialEq]
pub struct ComplexSymMat2 {
    /// Column-major symmetric 2x2 backing buffer.
    pub data: [4]f64;

    /// Zero symmetric 2x2 matrix.
    pub static fn zeros(): ComplexSymMat2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return ComplexSymMat2{ data: d };
    }

    /// Identity symmetric 2x2 matrix.
    pub static fn identity(): ComplexSymMat2 {
        let m = ComplexSymMat2.zeros();
        let d: usize = 0;
        while (d < 2) {
            m.data[d + d * 2] = 1.0;
            d = d + 1;
        }
        return m;
    }

    /// Read symmetric entry `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 2 && c < 2) {
            return _.data[r + c * 2];
        }
        return 0.0;
    }

    /// Write symmetric entry `(r, c)` and mirror `(c, r)`.
    pub fn set_sym(*_, r: usize, c: usize, val: f64) {
        if (r < 2 && c < 2) {
            _.data[r + c * 2] = val;
            _.data[c + r * 2] = val;
        }
    }

    /// Trace of this symmetric matrix.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let d: usize = 0;
        while (d < 2) {
            acc = acc + _.data[d + d * 2];
            d = d + 1;
        }
        return acc;
    }

    /// Symmetric matrix addition.
    pub fn add(rhs: ComplexSymMat2): ComplexSymMat2 {
        let out = ComplexSymMat2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Symmetric matrix subtraction.
    pub fn sub(rhs: ComplexSymMat2): ComplexSymMat2 {
        let out = ComplexSymMat2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): ComplexSymMat2 {
        let out = ComplexSymMat2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Multiply by `[2]f64` vector.
    pub fn mul_vec_buf(v: [2]f64): [2]f64 {
        let out: [2]f64 = [0.0, 0.0];
        let r: usize = 0;
        while (r < 2) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < 2) {
                acc = acc + _.get(r, c) * v[c];
                c = c + 1;
            }
            out[r] = acc;
            r = r + 1;
        }
        return out;
    }

    /// Quadratic form `v^T * S * v`.
    pub fn quadform(v: [2]f64): f64 {
        let sv = _.mul_vec_buf(v);
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 2) {
            acc = acc + v[k] * sv[k];
            k = k + 1;
        }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 4) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }
}


/// Static 3x3 symmetric matrix packed in upper-triangular storage (`ComplexSymMat3`).
@[Copy, Clone, Debug, PartialEq]
pub struct ComplexSymMat3 {
    /// Column-major symmetric 3x3 backing buffer.
    pub data: [9]f64;

    /// Zero symmetric 3x3 matrix.
    pub static fn zeros(): ComplexSymMat3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return ComplexSymMat3{ data: d };
    }

    /// Identity symmetric 3x3 matrix.
    pub static fn identity(): ComplexSymMat3 {
        let m = ComplexSymMat3.zeros();
        let d: usize = 0;
        while (d < 3) {
            m.data[d + d * 3] = 1.0;
            d = d + 1;
        }
        return m;
    }

    /// Read symmetric entry `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 3 && c < 3) {
            return _.data[r + c * 3];
        }
        return 0.0;
    }

    /// Write symmetric entry `(r, c)` and mirror `(c, r)`.
    pub fn set_sym(*_, r: usize, c: usize, val: f64) {
        if (r < 3 && c < 3) {
            _.data[r + c * 3] = val;
            _.data[c + r * 3] = val;
        }
    }

    /// Trace of this symmetric matrix.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let d: usize = 0;
        while (d < 3) {
            acc = acc + _.data[d + d * 3];
            d = d + 1;
        }
        return acc;
    }

    /// Symmetric matrix addition.
    pub fn add(rhs: ComplexSymMat3): ComplexSymMat3 {
        let out = ComplexSymMat3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Symmetric matrix subtraction.
    pub fn sub(rhs: ComplexSymMat3): ComplexSymMat3 {
        let out = ComplexSymMat3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): ComplexSymMat3 {
        let out = ComplexSymMat3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Multiply by `[3]f64` vector.
    pub fn mul_vec_buf(v: [3]f64): [3]f64 {
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let r: usize = 0;
        while (r < 3) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < 3) {
                acc = acc + _.get(r, c) * v[c];
                c = c + 1;
            }
            out[r] = acc;
            r = r + 1;
        }
        return out;
    }

    /// Quadratic form `v^T * S * v`.
    pub fn quadform(v: [3]f64): f64 {
        let sv = _.mul_vec_buf(v);
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 3) {
            acc = acc + v[k] * sv[k];
            k = k + 1;
        }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 9) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }
}
