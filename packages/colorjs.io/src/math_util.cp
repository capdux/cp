// Color.js Math, Matrix, Angle, and Missing-Component Utilities
// Pure CP port of src/util.js, src/multiply-matrices.js, and src/angles.js

const std = @import("std");

pub const PI: f64 = 3.14159265358979323846;
pub const TAU: f64 = 6.28318530717958647692;
pub const DEG_TO_RAD: f64 = PI / 180.0;
pub const RAD_TO_DEG: f64 = 180.0 / PI;
pub const SQRT2: f64 = 1.41421356237309504880;
pub const INF_F64: f64 = std.math.inf(f64);
pub const NEG_INF_F64: f64 = -std.math.inf(f64);

/// Sentinel value representing CSS `none` (missing/powerless color component).
pub fn noneCoord(): f64 {
    return std.math.nan(f64);
}

/// Returns true if a coordinate represents a missing (`none` / NaN) component.
pub fn isNone(v: f64): bool {
    return std.math.isNan(v);
}

/// Replaces a missing (`none` / NaN) component with 0.0, matching Color.js `skipNone`.
pub fn skipNone(v: f64): f64 {
    if (std.math.isNan(v)) return 0.0;
    return v;
}

/// Returns true if a floating-point number is finite (neither NaN nor +/-Inf).
pub fn isFiniteF64(v: f64): bool {
    return std.math.isFinite(v);
}

/// 3-element vector for color coordinates or tristimulus values.
pub type Vec3 = [3]f64;

/// 3x3 row-major transformation matrix.
pub type Mat3 = [3][3]f64;

/// 2-element vector for chromaticity coordinates or 2D points.
pub type Vec2 = [2]f64;

/// Construct a fixed-size `Vec3` (`[3]f64`).
pub fn vec3(x: f64, y: f64, z: f64): Vec3 {
    const r: Vec3 = [x, y, z];
    return r;
}

/// Construct a fixed-size `Vec2` (`[2]f64`).
pub fn vec2(x: f64, y: f64): Vec2 {
    const r: Vec2 = [x, y];
    return r;
}

/// Identity 3x3 matrix.
pub const MAT3_IDENTITY: Mat3 = [
    [1.0, 0.0, 0.0],
    [0.0, 1.0, 0.0],
    [0.0, 0.0, 1.0],
];

/// Multiply a 3x3 matrix by a 3-element column vector: `out = M * v`.
/// Matches Color.js `multiply_v3_m3x3(v, M)`.
pub fn multiplyV3M3x3(v: Vec3, m: Mat3): Vec3 {
    const a0 = skipNone(v[0]);
    const a1 = skipNone(v[1]);
    const a2 = skipNone(v[2]);
    return vec3(m[0][0] * a0 + m[0][1] * a1 + m[0][2] * a2, m[1][0] * a0 + m[1][1] * a1 + m[1][2] * a2, m[2][0] * a0 + m[2][1] * a1 + m[2][2] * a2);
}

/// Multiply two 3x3 matrices: `out = A * B`.
pub fn multiplyMat3(a: Mat3, b: Mat3): Mat3 {
    let out: Mat3 = [
        [0.0, 0.0, 0.0],
        [0.0, 0.0, 0.0],
        [0.0, 0.0, 0.0],
    ];
    let r: usize = 0;
    while (r < 3) : (r += 1) {
        let c: usize = 0;
        while (c < 3) : (c += 1) {
            out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
        }
    }
    return out;
}

/// Transpose a 3x3 matrix.
pub fn transposeMat3(m: Mat3): Mat3 {
    return vec3(vec3(m[0][0], m[1][0], m[2][0]), vec3(m[0][1], m[1][1], m[2][1]), vec3(m[0][2], m[1][2], m[2][2]));
}

/// Compute the determinant of a 3x3 matrix.
pub fn detMat3(m: Mat3): f64 {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
        - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
        + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

/// Invert a 3x3 matrix. Returns `null` if singular.
pub fn invertMat3(m: Mat3): Mat3? {
    const det = detMat3(m);
    if (@abs(det) < 1e-30) return null;
    const inv_det = 1.0 / det;
    return vec3(vec3((m[1][1] * m[2][2] - m[1][2] * m[2][1]) * inv_det, (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * inv_det, (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * inv_det), vec3((m[1][2] * m[2][0] - m[1][0] * m[2][2]) * inv_det, (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * inv_det, (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * inv_det), vec3((m[1][0] * m[2][1] - m[1][1] * m[2][0]) * inv_det, (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * inv_det, (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * inv_det));
}

/// Dot product of two 3-element vectors.
pub fn dot3(a: Vec3, b: Vec3): f64 {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/// Dot product of two 2-element vectors.
pub fn dot2(a: Vec2, b: Vec2): f64 {
    return a[0] * b[0] + a[1] * b[1];
}

/// Scale a 3-element vector by a scalar.
pub fn scaleVec3(v: Vec3, s: f64): Vec3 {
    return vec3(v[0] * s, v[1] * s, v[2] * s);
}

/// Component-wise product of two 3-element vectors.
pub fn mulVec3(a: Vec3, b: Vec3): Vec3 {
    return vec3(a[0] * b[0], a[1] * b[1], a[2] * b[2]);
}

/// Component-wise difference of two 3-element vectors.
pub fn subVec3(a: Vec3, b: Vec3): Vec3 {
    return vec3(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

/// Euclidean distance between two 3-element vectors (missing components treated as 0).
pub fn distVec3(a: Vec3, b: Vec3): f64 {
    const d0 = skipNone(a[0]) - skipNone(b[0]);
    const d1 = skipNone(a[1]) - skipNone(b[1]);
    const d2 = skipNone(a[2]) - skipNone(b[2]);
    return @sqrt(d0 * d0 + d1 * d1 + d2 * d2);
}

/// Signed power: `sign(base) * |base|^exp`, preserving sign for negative bases.
pub fn spow(base: f64, exp_val: f64): f64 {
    if (base == 0.0) return 0.0;
    const sign: f64 = if (base < 0.0) -1.0 else 1.0;
    return sign * std.math.pow(f64, @abs(base), exp_val);
}

/// Copy sign from `y` onto magnitude of `x`.
pub fn copySign(x: f64, y: f64): f64 {
    return std.math.copysign(@abs(x), y);
}

/// Sign function returning -1.0, 0.0, or 1.0.
pub fn signF64(x: f64): f64 {
    if (x < 0.0) return -1.0;
    if (x > 0.0) return 1.0;
    return 0.0;
}

/// Cube root supporting negative values.
pub fn cbrtF64(x: f64): f64 {
    return std.math.cbrt(x);
}

/// Safe division returning 0.0 if denominator is 0.0.
pub fn zdiv(a: f64, b: f64): f64 {
    if (b == 0.0) return 0.0;
    return a / b;
}

/// Clamp `val` to `vec2(min_v, max_v)`. Preserves `none` (NaN).
pub fn clamp(min_v: f64, val: f64, max_v: f64): f64 {
    if (isNone(val)) return val;
    if (val < min_v) return min_v;
    if (val > max_v) return max_v;
    return val;
}

/// Minimum of two f64 values.
pub fn min2(a: f64, b: f64): f64 {
    return if (a < b) a else b;
}

/// Maximum of two f64 values.
pub fn max2(a: f64, b: f64): f64 {
    return if (a > b) a else b;
}

/// Minimum of three f64 values.
pub fn min3(a: f64, b: f64, c: f64): f64 {
    return min2(min2(a, b), c);
}

/// Maximum of three f64 values.
pub fn max3(a: f64, b: f64, c: f64): f64 {
    return max2(max2(a, b), c);
}

/// Linear interpolation handling CSS Color 4 missing (`none`) components:
/// - If both are `none`, returns `none`.
/// - If one is `none`, returns the other.
/// - Otherwise `start + (end - start) * p`.
pub fn interpolate(start: f64, end: f64, p: f64): f64 {
    const n1 = isNone(start);
    const n2 = isNone(end);
    if (n1 && n2) return noneCoord();
    if (n1) return end;
    if (n2) return start;
    return start + (end - start) * p;
}

/// Linearly map a number from `vec2(from_min, from_max)` to `vec2(to_min, to_max)`.
pub fn mapRange(from_min: f64, from_max: f64, to_min: f64, to_max: f64, val: f64): f64 {
    if (from_max == from_min) return to_min;
    return ((val - from_min) * (to_max - to_min)) / (from_max - from_min) + to_min;
}

/// Exact binary search insertion point (like Python `bisect.bisect_left`).
pub fn bisectLeft(arr: []const f64, val: f64): usize {
    let lo: usize = 0;
    let hi: usize = arr.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (arr[mid] < val) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Round to `precision` significant digits, matching Color.js `toPrecision`.
pub fn toPrecision(n: f64, precision: u32): f64 {
    if (precision == 0 || !isFiniteF64(n) || n == 0.0) {
        return if (n == 0.0) 0.0 else n;
    }
    const abs_n = @abs(n);
    const mag = @floor(@log10(abs_n));
    const shift_exp: f64 = f64(precision) - 1.0 - mag;
    const factor = std.math.pow(f64, 10.0, shift_exp);
    const rounded = @round(n * factor) / factor;
    if (rounded == 0.0) return 0.0;
    return rounded;
}

/// Positive modulo for f64: result in `[0, m)`.
pub fn fmodPos(x: f64, m: f64): f64 {
    const r = @rem(x, m);
    if (r < 0.0) return r + m;
    if (r == 0.0) return 0.0;
    return r;
}

/// Constrain an angle in degrees to `[0, 360)`. Preserves `none` (NaN).
pub fn constrainAngle(angle: f64): f64 {
    if (isNone(angle)) return angle;
    return fmodPos(angle, 360.0);
}

/// Hue interpolation method per CSS Color 4.
pub enum HueArc {
    Shorter,
    Longer,
    Increasing,
    Decreasing,
    Raw,
}

/// Parse a hue interpolation method name (case-insensitive).
pub fn parseHueArc(name: []const u8): HueArc? {
    if (std.ascii.eqlIgnoreCase(name, "shorter")) return .Shorter;
    if (std.ascii.eqlIgnoreCase(name, "longer")) return .Longer;
    if (std.ascii.eqlIgnoreCase(name, "increasing")) return .Increasing;
    if (std.ascii.eqlIgnoreCase(name, "decreasing")) return .Decreasing;
    if (std.ascii.eqlIgnoreCase(name, "raw")) return .Raw;
    return null;
}

/// Adjust a pair of hue angles `vec2(a1, a2)` according to the CSS Color 4 hue interpolation arc.
pub fn adjustAngles(arc: HueArc, angles: Vec2): Vec2 {
    let a1 = angles[0];
    let a2 = angles[1];
    const none1 = isNone(a1);
    const none2 = isNone(a2);

    if (none1 && none2) {
        return vec2(a1, a2);
    } else if (none1) {
        a1 = a2;
    } else if (none2) {
        a2 = a1;
    }

    if (arc == .Raw) {
        return vec2(a1, a2);
    }

    a1 = constrainAngle(a1);
    a2 = constrainAngle(a2);

    const diff = a2 - a1;

    switch (arc) {
        .Increasing => {
            if (diff < 0.0) a2 += 360.0;
        },
        .Decreasing => {
            if (diff > 0.0) a1 += 360.0;
        },
        .Longer => {
            if (diff > -180.0 && diff < 180.0) {
                if (diff > 0.0) {
                    a1 += 360.0;
                } else {
                    a2 += 360.0;
                }
            }
        },
        .Shorter => {
            if (diff > 180.0) {
                a1 += 360.0;
            } else if (diff < -180.0) {
                a2 += 360.0;
            }
        },
        .Raw => {},
    }

    return vec2(a1, a2);
}

/// Check approximate equality of two floats within tolerance `eps`.
pub fn approxEq(a: f64, b: f64, eps: f64): bool {
    if (isNone(a) && isNone(b)) return true;
    if (isNone(a) || isNone(b)) return false;
    return @abs(a - b) <= eps;
}

/// Check approximate equality of two Vec3 values within tolerance `eps`.
pub fn approxEqVec3(a: Vec3, b: Vec3, eps: f64): bool {
    return approxEq(a[0], b[0], eps) && approxEq(a[1], b[1], eps) && approxEq(a[2], b[2], eps);
}

/// Compute `x^7` without `pow` overhead (used in CIEDE2000).
pub fn pow7(x: f64): f64 {
    const x2 = x * x;
    return x2 * x2 * x2 * x;
}

/// Compute `x^4` without `pow` overhead (used in CMC and CAM16).
pub fn pow4(x: f64): f64 {
    const x2 = x * x;
    return x2 * x2;
}

/// Compute `x^3` without `pow` overhead.
pub fn pow3(x: f64): f64 {
    return x * x * x;
}

/// Hyperbolic sine for f64.
pub fn sinhF64(x: f64): f64 {
    return std.math.sinh(x);
}

/// Inverse hyperbolic sine for f64.
pub fn asinhF64(x: f64): f64 {
    return std.math.asinh(x);
}

/// Natural logarithm for f64.
pub fn lnF64(x: f64): f64 {
    return @log(x);
}

/// Base-2 logarithm for f64.
pub fn log2F64(x: f64): f64 {
    return @log2(x);
}

/// Base-10 logarithm for f64.
pub fn log10F64(x: f64): f64 {
    return @log10(x);
}

/// Exponential `e^x` for f64.
pub fn expF64(x: f64): f64 {
    return @exp(x);
}

/// Power `2^x` for f64.
pub fn exp2F64(x: f64): f64 {
    return @exp2(x);
}

/// Power `x^y` for f64.
pub fn powF64(x: f64, y: f64): f64 {
    return std.math.pow(f64, x, y);
}

/// Two-argument arctangent in radians.
pub fn atan2F64(y: f64, x: f64): f64 {
    return std.math.atan2(y, x);
}

/// Format a floating-point number with optional significant-digit precision and unit suffix
/// into a caller-provided stack buffer. Returns the formatted slice.
pub fn formatNumberBuf(val: f64, precision: u32, unit: []const u8, buf: []u8): []const u8 {
    if (isNone(val)) {
        const s = "none";
        if (buf.len < s.len) return s[0..buf.len];
        @memcpy(buf[0..s.len], s);
        return buf[0..s.len];
    }

    const rounded = if (precision > 0) toPrecision(val, precision) else val;
    const clean = if (rounded == 0.0) 0.0 else rounded;

    // Format compactly without trailing zeros
    let tmp: [64]u8 = undefined;
    const raw = std.fmt.bufPrint(&tmp, "{d}", .{clean}) catch {
        const fallback = "0";
        if (buf.len >= 1) {
            @memcpy(buf[0..1], "0");
            return buf[0..1];
        }
        return buf[0..0];
    };

    // Strip redundant trailing zeros after decimal point
    let end: usize = raw.len;
    let has_dot = false;
    let has_exp = false;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        if (raw[i] == '.') has_dot = true;
        if (raw[i] == 'e' || raw[i] == 'E') has_exp = true;
    }
    if (has_dot && !has_exp) {
        while (end > 1 && raw[end - 1] == '0') {
            end -= 1;
        }
        if (end > 1 && raw[end - 1] == '.') {
            end -= 1;
        }
    }

    const num_slice = raw[0..end];
    const total_len = num_slice.len + unit.len;
    if (total_len > buf.len) {
        const copy_n = minUsize(num_slice.len, buf.len);
        @memcpy(buf[0..copy_n], num_slice[0..copy_n]);
        return buf[0..copy_n];
    }
    @memcpy(buf[0..num_slice.len], num_slice);
    if (unit.len > 0) {
        @memcpy(buf[num_slice.len..total_len], unit);
    }
    return buf[0..total_len];
}

fn minUsize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}
