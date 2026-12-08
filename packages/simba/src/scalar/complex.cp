// packages/simba/src/scalar/complex.cp — Complex32 and Complex64 implementing ComplexField.
// Ported from Rust `simba` 0.10.2 (`src/scalar/complex.rs`).

const std = @import("std");
import {
    LN_2_F32,
    LN_10_F32,
    LN_2_F64,
    LN_10_F64,
    realFloorF32,
    realCeilF32,
    realRoundF32,
    realTruncF32,
    realFractF32,
    realMulAddF32,
    realHypotF32,
    realAtan2F32,
    realExpF32,
    realLnF32,
    realSqrtF32,
    realSinF32,
    realCosF32,
    realSinhF32,
    realCoshF32,
    realFloorF64,
    realCeilF64,
    realRoundF64,
    realTruncF64,
    realFractF64,
    realMulAddF64,
    realHypotF64,
    realAtan2F64,
    realExpF64,
    realLnF64,
    realSqrtF64,
    realSinF64,
    realCosF64,
    realSinhF64,
    realCoshF64,
} from "./real.cp";

// ============================================================================
// Auxiliary Complex Result Structs
// ============================================================================

pub struct Polar32 {
    pub r: f32,
    pub theta: f32,
}

pub struct Polar64 {
    pub r: f64,
    pub theta: f64,
}

pub struct ExpForm32 {
    pub modulus: f32,
    pub unit: Complex32,
}

pub struct ExpForm64 {
    pub modulus: f64,
    pub unit: Complex64,
}

pub struct ComplexSinCos32 {
    pub sin: Complex32,
    pub cos: Complex32,
}

pub struct ComplexSinCos64 {
    pub sin: Complex64,
    pub cos: Complex64,
}

pub struct ComplexSinhCosh32 {
    pub sinh: Complex32,
    pub cosh: Complex32,
}

pub struct ComplexSinhCosh64 {
    pub sinh: Complex64,
    pub cosh: Complex64,
}

// ============================================================================
// Complex32 — Single-Precision Complex Field
// ============================================================================

pub struct Complex32 {
    pub re: f32,
    pub im: f32,

    pub static fn new(re: f32, im: f32): Complex32 {
        return Complex32 { re: re, im: im };
    }

    pub static fn zero(): Complex32 {
        return Complex32 { re: 0.0, im: 0.0 };
    }

    pub static fn one(): Complex32 {
        return Complex32 { re: 1.0, im: 0.0 };
    }

    pub static fn i(): Complex32 {
        return Complex32 { re: 0.0, im: 1.0 };
    }

    pub static fn fromReal(re: f32): Complex32 {
        return Complex32 { re: re, im: 0.0 };
    }

    pub static fn fromPolar(r: f32, theta: f32): Complex32 {
        return Complex32 {
            re: r * realCosF32(theta),
            im: r * realSinF32(theta),
        };
    }

    pub fn real(): f32 {
        return _.re;
    }

    pub fn imaginary(): f32 {
        return _.im;
    }

    pub fn isZero(): bool {
        return _.re == 0.0 && _.im == 0.0;
    }

    pub fn isFinite(): bool {
        return std.math.isFinite(_.re) && std.math.isFinite(_.im);
    }

    pub fn isNan(): bool {
        return std.math.isNan(_.re) || std.math.isNan(_.im);
    }

    pub fn add(other: Complex32): Complex32 {
        return Complex32 { re: _.re + other.re, im: _.im + other.im };
    }

    pub fn sub(other: Complex32): Complex32 {
        return Complex32 { re: _.re - other.re, im: _.im - other.im };
    }

    pub fn mul(other: Complex32): Complex32 {
        return Complex32 {
            re: _.re * other.re - _.im * other.im,
            im: _.re * other.im + _.im * other.re,
        };
    }

    /// Overflow-safe complex division using Smith's scaling formula.
    pub fn div(other: Complex32): Complex32 {
        const are: f32 = @abs(other.re);
        const aim: f32 = @abs(other.im);
        if (are >= aim) {
            const r: f32 = other.im / other.re;
            const denom: f32 = other.re + other.im * r;
            return Complex32 {
                re: (_.re + _.im * r) / denom,
                im: (_.im - _.re * r) / denom,
            };
        }
        const r: f32 = other.re / other.im;
        const denom: f32 = other.im + other.re * r;
        return Complex32 {
            re: (_.re * r + _.im) / denom,
            im: (_.im * r - _.re) / denom,
        };
    }

    pub fn neg(): Complex32 {
        return Complex32 { re: -_.re, im: -_.im };
    }

    pub fn conj(): Complex32 {
        return Complex32 { re: _.re, im: -_.im };
    }

    pub fn conjugate(): Complex32 {
        return _.conj();
    }

    pub fn scale(factor: f32): Complex32 {
        return Complex32 { re: _.re * factor, im: _.im * factor };
    }

    pub fn unscale(factor: f32): Complex32 {
        return Complex32 { re: _.re / factor, im: _.im / factor };
    }

    pub fn recip(): Complex32 {
        return Complex32.one().div(_);
    }

    pub fn normSqr(): f32 {
        return _.re * _.re + _.im * _.im;
    }

    pub fn modulusSquared(): f32 {
        return _.normSqr();
    }

    pub fn norm(): f32 {
        return realHypotF32(_.re, _.im);
    }

    pub fn modulus(): f32 {
        return _.norm();
    }

    pub fn abs(): f32 {
        return _.norm();
    }

    pub fn norm1(): f32 {
        return @abs(_.re) + @abs(_.im);
    }

    pub fn arg(): f32 {
        return realAtan2F32(_.im, _.re);
    }

    pub fn argument(): f32 {
        return _.arg();
    }

    pub fn toPolar(): Polar32 {
        return Polar32 {
            r: _.norm(),
            theta: _.arg(),
        };
    }

    pub fn toExp(): ExpForm32 {
        const m: f32 = _.norm();
        if (m != 0.0) {
            return ExpForm32 {
                modulus: m,
                unit: _.unscale(m),
            };
        }
        return ExpForm32 {
            modulus: 0.0,
            unit: Complex32.one(),
        };
    }

    pub fn signum(): Complex32 {
        return _.toExp().unit;
    }

    pub fn floor(): Complex32 {
        return Complex32 { re: realFloorF32(_.re), im: realFloorF32(_.im) };
    }

    pub fn ceil(): Complex32 {
        return Complex32 { re: realCeilF32(_.re), im: realCeilF32(_.im) };
    }

    pub fn round(): Complex32 {
        return Complex32 { re: realRoundF32(_.re), im: realRoundF32(_.im) };
    }

    pub fn trunc(): Complex32 {
        return Complex32 { re: realTruncF32(_.re), im: realTruncF32(_.im) };
    }

    pub fn fract(): Complex32 {
        return Complex32 { re: realFractF32(_.re), im: realFractF32(_.im) };
    }

    pub fn mulAdd(a: Complex32, b: Complex32): Complex32 {
        return Complex32 {
            re: realMulAddF32(_.re, a.re, b.re - _.im * a.im),
            im: realMulAddF32(_.re, a.im, b.im + _.im * a.re),
        };
    }

    pub fn hypot(other: Complex32): f32 {
        return realHypotF32(_.norm(), other.norm());
    }

    pub fn exp(): Complex32 {
        const er: f32 = realExpF32(_.re);
        return Complex32 {
            re: er * realCosF32(_.im),
            im: er * realSinF32(_.im),
        };
    }

    pub fn exp2(): Complex32 {
        return _.scale(LN_2_F32).exp();
    }

    pub fn expM1(): Complex32 {
        return _.exp().sub(Complex32.one());
    }

    pub fn ln(): Complex32 {
        return Complex32 {
            re: realLnF32(_.norm()),
            im: _.arg(),
        };
    }

    pub fn ln1p(): Complex32 {
        return _.add(Complex32.one()).ln();
    }

    pub fn log(base: f32): Complex32 {
        return _.ln().unscale(realLnF32(base));
    }

    pub fn log2(): Complex32 {
        return _.ln().unscale(LN_2_F32);
    }

    pub fn log10(): Complex32 {
        return _.ln().unscale(LN_10_F32);
    }

    pub fn sqrt(): Complex32 {
        if (_.im == 0.0) {
            if (_.re >= 0.0) {
                return Complex32 { re: realSqrtF32(_.re), im: 0.0 };
            }
            return Complex32 { re: 0.0, im: realSqrtF32(-_.re) };
        }
        const r: f32 = _.norm();
        const rePart: f32 = realSqrtF32(0.5 * (r + _.re));
        const imMag: f32 = realSqrtF32(0.5 * (r - _.re));
        const imPart: f32 = if (_.im < 0.0) -imMag else imMag;
        return Complex32 { re: rePart, im: imPart };
    }

    pub fn trySqrt(): Complex32? {
        return _.sqrt();
    }

    pub fn cbrt(): Complex32 {
        if (_.isZero()) {
            return Complex32.zero();
        }
        const p: Polar32 = _.toPolar();
        const r3: f32 = std.math.cbrt(p.r);
        return Complex32.fromPolar(r3, p.theta / 3.0);
    }

    pub fn powi(n: i32): Complex32 {
        if (n == 0) {
            return Complex32.one();
        }
        let pExp: i64 = n as i64;
        let base: Complex32 = _;
        if (pExp < 0) {
            base = base.recip();
            pExp = -pExp;
        }
        let acc: Complex32 = Complex32.one();
        let cur: Complex32 = base;
        let e: u64 = pExp as u64;
        while (e > 0) {
            if ((e & 1) != 0) {
                acc = acc.mul(cur);
            }
            cur = cur.mul(cur);
            e = e >> 1;
        }
        return acc;
    }

    pub fn powf(n: f32): Complex32 {
        if (n == 0.0) {
            return Complex32.one();
        }
        if (_.isZero()) {
            return Complex32.zero();
        }
        const p: Polar32 = _.toPolar();
        const rPow: f32 = std.math.pow(f32, p.r, n);
        return Complex32.fromPolar(rPow, p.theta * n);
    }

    pub fn powc(n: Complex32): Complex32 {
        if (n.isZero()) {
            return Complex32.one();
        }
        if (_.isZero()) {
            return Complex32.zero();
        }
        return _.ln().mul(n).exp();
    }

    pub fn sin(): Complex32 {
        return Complex32 {
            re: realSinF32(_.re) * realCoshF32(_.im),
            im: realCosF32(_.re) * realSinhF32(_.im),
        };
    }

    pub fn cos(): Complex32 {
        return Complex32 {
            re: realCosF32(_.re) * realCoshF32(_.im),
            im: -realSinF32(_.re) * realSinhF32(_.im),
        };
    }

    pub fn sinCos(): ComplexSinCos32 {
        const sr: f32 = realSinF32(_.re);
        const cr: f32 = realCosF32(_.re);
        const si: f32 = realSinhF32(_.im);
        const ci: f32 = realCoshF32(_.im);
        return ComplexSinCos32 {
            sin: Complex32 { re: sr * ci, im: cr * si },
            cos: Complex32 { re: cr * ci, im: -sr * si },
        };
    }

    pub fn tan(): Complex32 {
        const sc: ComplexSinCos32 = _.sinCos();
        return sc.sin.div(sc.cos);
    }

    pub fn sinh(): Complex32 {
        return Complex32 {
            re: realSinhF32(_.re) * realCosF32(_.im),
            im: realCoshF32(_.re) * realSinF32(_.im),
        };
    }

    pub fn cosh(): Complex32 {
        return Complex32 {
            re: realCoshF32(_.re) * realCosF32(_.im),
            im: realSinhF32(_.re) * realSinF32(_.im),
        };
    }

    pub fn sinhCosh(): ComplexSinhCosh32 {
        const sr: f32 = realSinhF32(_.re);
        const cr: f32 = realCoshF32(_.re);
        const si: f32 = realSinF32(_.im);
        const ci: f32 = realCosF32(_.im);
        return ComplexSinhCosh32 {
            sinh: Complex32 { re: sr * ci, im: cr * si },
            cosh: Complex32 { re: cr * ci, im: sr * si },
        };
    }

    pub fn tanh(): Complex32 {
        const sc: ComplexSinhCosh32 = _.sinhCosh();
        return sc.sinh.div(sc.cosh);
    }

    pub fn asin(): Complex32 {
        // asin(z) = -i * ln(i*z + sqrt(1 - z^2))
        const iz: Complex32 = Complex32 { re: -_.im, im: _.re };
        const root: Complex32 = Complex32.one().sub(_.mul(_)).sqrt();
        const l: Complex32 = iz.add(root).ln();
        return Complex32 { re: l.im, im: -l.re };
    }

    pub fn acos(): Complex32 {
        // acos(z) = -i * ln(z + i * sqrt(1 - z^2))
        const root: Complex32 = Complex32.one().sub(_.mul(_)).sqrt();
        const iRoot: Complex32 = Complex32 { re: -root.im, im: root.re };
        const l: Complex32 = _.add(iRoot).ln();
        return Complex32 { re: l.im, im: -l.re };
    }

    pub fn atan(): Complex32 {
        // atan(z) = (i / 2) * ln((i + z) / (i - z))
        const izPlus: Complex32 = Complex32 { re: _.re, im: _.im + 1.0 };
        const izMinus: Complex32 = Complex32 { re: -_.re, im: 1.0 - _.im };
        const l: Complex32 = izPlus.div(izMinus).ln();
        return Complex32 { re: -0.5 * l.im, im: 0.5 * l.re };
    }

    pub fn asinh(): Complex32 {
        // asinh(z) = ln(z + sqrt(z^2 + 1))
        const root: Complex32 = _.mul(_).add(Complex32.one()).sqrt();
        return _.add(root).ln();
    }

    pub fn acosh(): Complex32 {
        // acosh(z) = ln(z + sqrt(z - 1) * sqrt(z + 1))
        const r1: Complex32 = _.sub(Complex32.one()).sqrt();
        const r2: Complex32 = _.add(Complex32.one()).sqrt();
        return _.add(r1.mul(r2)).ln();
    }

    pub fn atanh(): Complex32 {
        // atanh(z) = 0.5 * ln((1 + z) / (1 - z))
        const num: Complex32 = Complex32.one().add(_);
        const den: Complex32 = Complex32.one().sub(_);
        return num.div(den).ln().scale(0.5);
    }

    pub fn sinc(): Complex32 {
        if (_.isZero()) {
            return Complex32.one();
        }
        return _.sin().div(_);
    }

    pub fn sinhc(): Complex32 {
        if (_.isZero()) {
            return Complex32.one();
        }
        return _.sinh().div(_);
    }

    pub fn cosc(): Complex32 {
        if (_.isZero()) {
            return Complex32.one();
        }
        return _.cos().div(_);
    }

    pub fn coshc(): Complex32 {
        if (_.isZero()) {
            return Complex32.one();
        }
        return _.cosh().div(_);
    }

    pub fn approxEq(other: Complex32, eps: f32): bool {
        return @abs(_.re - other.re) <= eps && @abs(_.im - other.im) <= eps;
    }

    pub fn toComplex64(): Complex64 {
        return Complex64 { re: _.re as f64, im: _.im as f64 };
    }
}

// ============================================================================
// Complex64 — Double-Precision Complex Field
// ============================================================================

pub struct Complex64 {
    pub re: f64,
    pub im: f64,

    pub static fn new(re: f64, im: f64): Complex64 {
        return Complex64 { re: re, im: im };
    }

    pub static fn zero(): Complex64 {
        return Complex64 { re: 0.0, im: 0.0 };
    }

    pub static fn one(): Complex64 {
        return Complex64 { re: 1.0, im: 0.0 };
    }

    pub static fn i(): Complex64 {
        return Complex64 { re: 0.0, im: 1.0 };
    }

    pub static fn fromReal(re: f64): Complex64 {
        return Complex64 { re: re, im: 0.0 };
    }

    pub static fn fromPolar(r: f64, theta: f64): Complex64 {
        return Complex64 {
            re: r * realCosF64(theta),
            im: r * realSinF64(theta),
        };
    }

    pub fn real(): f64 {
        return _.re;
    }

    pub fn imaginary(): f64 {
        return _.im;
    }

    pub fn isZero(): bool {
        return _.re == 0.0 && _.im == 0.0;
    }

    pub fn isFinite(): bool {
        return std.math.isFinite(_.re) && std.math.isFinite(_.im);
    }

    pub fn isNan(): bool {
        return std.math.isNan(_.re) || std.math.isNan(_.im);
    }

    pub fn add(other: Complex64): Complex64 {
        return Complex64 { re: _.re + other.re, im: _.im + other.im };
    }

    pub fn sub(other: Complex64): Complex64 {
        return Complex64 { re: _.re - other.re, im: _.im - other.im };
    }

    pub fn mul(other: Complex64): Complex64 {
        return Complex64 {
            re: _.re * other.re - _.im * other.im,
            im: _.re * other.im + _.im * other.re,
        };
    }

    /// Overflow-safe complex division using Smith's scaling formula.
    pub fn div(other: Complex64): Complex64 {
        const are: f64 = @abs(other.re);
        const aim: f64 = @abs(other.im);
        if (are >= aim) {
            const r: f64 = other.im / other.re;
            const denom: f64 = other.re + other.im * r;
            return Complex64 {
                re: (_.re + _.im * r) / denom,
                im: (_.im - _.re * r) / denom,
            };
        }
        const r: f64 = other.re / other.im;
        const denom: f64 = other.im + other.re * r;
        return Complex64 {
            re: (_.re * r + _.im) / denom,
            im: (_.im * r - _.re) / denom,
        };
    }

    pub fn neg(): Complex64 {
        return Complex64 { re: -_.re, im: -_.im };
    }

    pub fn conj(): Complex64 {
        return Complex64 { re: _.re, im: -_.im };
    }

    pub fn conjugate(): Complex64 {
        return _.conj();
    }

    pub fn scale(factor: f64): Complex64 {
        return Complex64 { re: _.re * factor, im: _.im * factor };
    }

    pub fn unscale(factor: f64): Complex64 {
        return Complex64 { re: _.re / factor, im: _.im / factor };
    }

    pub fn recip(): Complex64 {
        return Complex64.one().div(_);
    }

    pub fn normSqr(): f64 {
        return _.re * _.re + _.im * _.im;
    }

    pub fn modulusSquared(): f64 {
        return _.normSqr();
    }

    pub fn norm(): f64 {
        return realHypotF64(_.re, _.im);
    }

    pub fn modulus(): f64 {
        return _.norm();
    }

    pub fn abs(): f64 {
        return _.norm();
    }

    pub fn norm1(): f64 {
        return @abs(_.re) + @abs(_.im);
    }

    pub fn arg(): f64 {
        return realAtan2F64(_.im, _.re);
    }

    pub fn argument(): f64 {
        return _.arg();
    }

    pub fn toPolar(): Polar64 {
        return Polar64 {
            r: _.norm(),
            theta: _.arg(),
        };
    }

    pub fn toExp(): ExpForm64 {
        const m: f64 = _.norm();
        if (m != 0.0) {
            return ExpForm64 {
                modulus: m,
                unit: _.unscale(m),
            };
        }
        return ExpForm64 {
            modulus: 0.0,
            unit: Complex64.one(),
        };
    }

    pub fn signum(): Complex64 {
        return _.toExp().unit;
    }

    pub fn floor(): Complex64 {
        return Complex64 { re: realFloorF64(_.re), im: realFloorF64(_.im) };
    }

    pub fn ceil(): Complex64 {
        return Complex64 { re: realCeilF64(_.re), im: realCeilF64(_.im) };
    }

    pub fn round(): Complex64 {
        return Complex64 { re: realRoundF64(_.re), im: realRoundF64(_.im) };
    }

    pub fn trunc(): Complex64 {
        return Complex64 { re: realTruncF64(_.re), im: realTruncF64(_.im) };
    }

    pub fn fract(): Complex64 {
        return Complex64 { re: realFractF64(_.re), im: realFractF64(_.im) };
    }

    pub fn mulAdd(a: Complex64, b: Complex64): Complex64 {
        return Complex64 {
            re: realMulAddF64(_.re, a.re, b.re - _.im * a.im),
            im: realMulAddF64(_.re, a.im, b.im + _.im * a.re),
        };
    }

    pub fn hypot(other: Complex64): f64 {
        return realHypotF64(_.norm(), other.norm());
    }

    pub fn exp(): Complex64 {
        const er: f64 = realExpF64(_.re);
        return Complex64 {
            re: er * realCosF64(_.im),
            im: er * realSinF64(_.im),
        };
    }

    pub fn exp2(): Complex64 {
        return _.scale(LN_2_F64).exp();
    }

    pub fn expM1(): Complex64 {
        return _.exp().sub(Complex64.one());
    }

    pub fn ln(): Complex64 {
        return Complex64 {
            re: realLnF64(_.norm()),
            im: _.arg(),
        };
    }

    pub fn ln1p(): Complex64 {
        return _.add(Complex64.one()).ln();
    }

    pub fn log(base: f64): Complex64 {
        return _.ln().unscale(realLnF64(base));
    }

    pub fn log2(): Complex64 {
        return _.ln().unscale(LN_2_F64);
    }

    pub fn log10(): Complex64 {
        return _.ln().unscale(LN_10_F64);
    }

    pub fn sqrt(): Complex64 {
        if (_.im == 0.0) {
            if (_.re >= 0.0) {
                return Complex64 { re: realSqrtF64(_.re), im: 0.0 };
            }
            return Complex64 { re: 0.0, im: realSqrtF64(-_.re) };
        }
        const r: f64 = _.norm();
        const rePart: f64 = realSqrtF64(0.5 * (r + _.re));
        const imMag: f64 = realSqrtF64(0.5 * (r - _.re));
        const imPart: f64 = if (_.im < 0.0) -imMag else imMag;
        return Complex64 { re: rePart, im: imPart };
    }

    pub fn trySqrt(): Complex64? {
        return _.sqrt();
    }

    pub fn cbrt(): Complex64 {
        if (_.isZero()) {
            return Complex64.zero();
        }
        const p: Polar64 = _.toPolar();
        const r3: f64 = std.math.cbrt(p.r);
        return Complex64.fromPolar(r3, p.theta / 3.0);
    }

    pub fn powi(n: i32): Complex64 {
        if (n == 0) {
            return Complex64.one();
        }
        let pExp: i64 = n as i64;
        let base: Complex64 = _;
        if (pExp < 0) {
            base = base.recip();
            pExp = -pExp;
        }
        let acc: Complex64 = Complex64.one();
        let cur: Complex64 = base;
        let e: u64 = pExp as u64;
        while (e > 0) {
            if ((e & 1) != 0) {
                acc = acc.mul(cur);
            }
            cur = cur.mul(cur);
            e = e >> 1;
        }
        return acc;
    }

    pub fn powf(n: f64): Complex64 {
        if (n == 0.0) {
            return Complex64.one();
        }
        if (_.isZero()) {
            return Complex64.zero();
        }
        const p: Polar64 = _.toPolar();
        const rPow: f64 = std.math.pow(f64, p.r, n);
        return Complex64.fromPolar(rPow, p.theta * n);
    }

    pub fn powc(n: Complex64): Complex64 {
        if (n.isZero()) {
            return Complex64.one();
        }
        if (_.isZero()) {
            return Complex64.zero();
        }
        return _.ln().mul(n).exp();
    }

    pub fn sin(): Complex64 {
        return Complex64 {
            re: realSinF64(_.re) * realCoshF64(_.im),
            im: realCosF64(_.re) * realSinhF64(_.im),
        };
    }

    pub fn cos(): Complex64 {
        return Complex64 {
            re: realCosF64(_.re) * realCoshF64(_.im),
            im: -realSinF64(_.re) * realSinhF64(_.im),
        };
    }

    pub fn sinCos(): ComplexSinCos64 {
        const sr: f64 = realSinF64(_.re);
        const cr: f64 = realCosF64(_.re);
        const si: f64 = realSinhF64(_.im);
        const ci: f64 = realCoshF64(_.im);
        return ComplexSinCos64 {
            sin: Complex64 { re: sr * ci, im: cr * si },
            cos: Complex64 { re: cr * ci, im: -sr * si },
        };
    }

    pub fn tan(): Complex64 {
        const sc: ComplexSinCos64 = _.sinCos();
        return sc.sin.div(sc.cos);
    }

    pub fn sinh(): Complex64 {
        return Complex64 {
            re: realSinhF64(_.re) * realCosF64(_.im),
            im: realCoshF64(_.re) * realSinF64(_.im),
        };
    }

    pub fn cosh(): Complex64 {
        return Complex64 {
            re: realCoshF64(_.re) * realCosF64(_.im),
            im: realSinhF64(_.re) * realSinF64(_.im),
        };
    }

    pub fn sinhCosh(): ComplexSinhCosh64 {
        const sr: f64 = realSinhF64(_.re);
        const cr: f64 = realCoshF64(_.re);
        const si: f64 = realSinF64(_.im);
        const ci: f64 = realCosF64(_.im);
        return ComplexSinhCosh64 {
            sinh: Complex64 { re: sr * ci, im: cr * si },
            cosh: Complex64 { re: cr * ci, im: sr * si },
        };
    }

    pub fn tanh(): Complex64 {
        const sc: ComplexSinhCosh64 = _.sinhCosh();
        return sc.sinh.div(sc.cosh);
    }

    pub fn asin(): Complex64 {
        const iz: Complex64 = Complex64 { re: -_.im, im: _.re };
        const root: Complex64 = Complex64.one().sub(_.mul(_)).sqrt();
        const l: Complex64 = iz.add(root).ln();
        return Complex64 { re: l.im, im: -l.re };
    }

    pub fn acos(): Complex64 {
        const root: Complex64 = Complex64.one().sub(_.mul(_)).sqrt();
        const iRoot: Complex64 = Complex64 { re: -root.im, im: root.re };
        const l: Complex64 = _.add(iRoot).ln();
        return Complex64 { re: l.im, im: -l.re };
    }

    pub fn atan(): Complex64 {
        const izPlus: Complex64 = Complex64 { re: _.re, im: _.im + 1.0 };
        const izMinus: Complex64 = Complex64 { re: -_.re, im: 1.0 - _.im };
        const l: Complex64 = izPlus.div(izMinus).ln();
        return Complex64 { re: -0.5 * l.im, im: 0.5 * l.re };
    }

    pub fn asinh(): Complex64 {
        const root: Complex64 = _.mul(_).add(Complex64.one()).sqrt();
        return _.add(root).ln();
    }

    pub fn acosh(): Complex64 {
        const r1: Complex64 = _.sub(Complex64.one()).sqrt();
        const r2: Complex64 = _.add(Complex64.one()).sqrt();
        return _.add(r1.mul(r2)).ln();
    }

    pub fn atanh(): Complex64 {
        const num: Complex64 = Complex64.one().add(_);
        const den: Complex64 = Complex64.one().sub(_);
        return num.div(den).ln().scale(0.5);
    }

    pub fn sinc(): Complex64 {
        if (_.isZero()) {
            return Complex64.one();
        }
        return _.sin().div(_);
    }

    pub fn sinhc(): Complex64 {
        if (_.isZero()) {
            return Complex64.one();
        }
        return _.sinh().div(_);
    }

    pub fn cosc(): Complex64 {
        if (_.isZero()) {
            return Complex64.one();
        }
        return _.cos().div(_);
    }

    pub fn coshc(): Complex64 {
        if (_.isZero()) {
            return Complex64.one();
        }
        return _.cosh().div(_);
    }

    pub fn approxEq(other: Complex64, eps: f64): bool {
        return @abs(_.re - other.re) <= eps && @abs(_.im - other.im) <= eps;
    }

    pub fn toComplex32(): Complex32 {
        return Complex32 { re: _.re as f32, im: _.im as f32 };
    }
}
