// packages/simba/src/simd/simd_complex.cp — SimdComplex for Wide/Auto/Portable SIMD lanes.
// Ported from Rust `simba` 0.10.2 (`src/simd/simd_complex.rs`).

import { Complex32, Complex64 } from "../scalar/complex.cp";
import { SimdBool2, SimdBool4 } from "./simd_bool.cp";
import { AutoF32x4, AutoF64x2, AutoF64x4 } from "./auto_simd.cp";
import {
    WideF32x4,
    WideF64x2,
    WideF64x4,
    WideBoolF32x4,
    WideBoolF64x2,
    WideBoolF64x4,
} from "./wide_simd.cp";
import { PortableF32x4, PortableF64x4 } from "./portable_simd.cp";

// ============================================================================
// SimdComplexF32x4 — 4-lane Wide Complex<f32> SIMD
// ============================================================================

pub struct SimdComplexF32x4 {
    pub re: WideF32x4,
    pub im: WideF32x4,

    pub static fn new(re: WideF32x4, im: WideF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: re, im: im };
    }

    pub static fn splat(z: Complex32): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: WideF32x4.splat(z.re),
            im: WideF32x4.splat(z.im),
        };
    }

    pub static fn zero(): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: WideF32x4.zero(), im: WideF32x4.zero() };
    }

    pub static fn one(): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: WideF32x4.one(), im: WideF32x4.zero() };
    }

    pub static fn fromReal(re: WideF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: re, im: WideF32x4.zero() };
    }

    pub static fn fromPolar(r: WideF32x4, theta: WideF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: r.mul(theta.simdCos()),
            im: r.mul(theta.simdSin()),
        };
    }

    pub fn extract(i: usize): Complex32 {
        return Complex32 { re: _.re.extract(i), im: _.im.extract(i) };
    }

    pub fn replace(*_, i: usize, z: Complex32) {
        _.re.replace(i, z.re);
        _.im.replace(i, z.im);
    }

    pub fn select(cond: WideBoolF32x4, other: SimdComplexF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: _.re.select(cond, other.re),
            im: _.im.select(cond, other.im),
        };
    }

    pub fn add(other: SimdComplexF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: _.re.add(other.re), im: _.im.add(other.im) };
    }

    pub fn sub(other: SimdComplexF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: _.re.sub(other.re), im: _.im.sub(other.im) };
    }

    pub fn mul(other: SimdComplexF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }

    pub fn div(other: SimdComplexF32x4): SimdComplexF32x4 {
        let reOut: [4]f32 = undefined;
        let imOut: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            const q: Complex32 = _.extract(i).div(other.extract(i));
            reOut[i] = q.re;
            imOut[i] = q.im;
            i += 1;
        }
        return SimdComplexF32x4 { re: WideF32x4.fromArray(reOut), im: WideF32x4.fromArray(imOut) };
    }

    pub fn neg(): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: _.re.neg(), im: _.im.neg() };
    }

    pub fn conj(): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: _.re, im: _.im.neg() };
    }

    pub fn scale(factor: WideF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: _.re.mul(factor), im: _.im.mul(factor) };
    }

    pub fn unscale(factor: WideF32x4): SimdComplexF32x4 {
        return SimdComplexF32x4 { re: _.re.div(factor), im: _.im.div(factor) };
    }

    pub fn recip(): SimdComplexF32x4 {
        return SimdComplexF32x4.one().div(_);
    }

    pub fn normSqr(): WideF32x4 {
        return _.re.mul(_.re).add(_.im.mul(_.im));
    }

    pub fn norm(): WideF32x4 {
        return _.re.simdHypot(_.im);
    }

    pub fn norm1(): WideF32x4 {
        return _.re.simdAbs().add(_.im.simdAbs());
    }

    pub fn arg(): WideF32x4 {
        return _.im.simdAtan2(_.re);
    }

    pub fn exp(): SimdComplexF32x4 {
        const er: WideF32x4 = _.re.simdExp();
        return SimdComplexF32x4 {
            re: er.mul(_.im.simdCos()),
            im: er.mul(_.im.simdSin()),
        };
    }

    pub fn ln(): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: _.norm().simdLn(),
            im: _.arg(),
        };
    }

    pub fn sqrt(): SimdComplexF32x4 {
        let reOut: [4]f32 = undefined;
        let imOut: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            const s: Complex32 = _.extract(i).sqrt();
            reOut[i] = s.re;
            imOut[i] = s.im;
            i += 1;
        }
        return SimdComplexF32x4 { re: WideF32x4.fromArray(reOut), im: WideF32x4.fromArray(imOut) };
    }

    pub fn sin(): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: _.re.simdSin().mul(_.im.simdCosh()),
            im: _.re.simdCos().mul(_.im.simdSinh()),
        };
    }

    pub fn cos(): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: _.re.simdCos().mul(_.im.simdCosh()),
            im: _.re.simdSin().mul(_.im.simdSinh()).neg(),
        };
    }

    pub fn tan(): SimdComplexF32x4 {
        return _.sin().div(_.cos());
    }

    pub fn sinh(): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: _.re.simdSinh().mul(_.im.simdCos()),
            im: _.re.simdCosh().mul(_.im.simdSin()),
        };
    }

    pub fn cosh(): SimdComplexF32x4 {
        return SimdComplexF32x4 {
            re: _.re.simdCosh().mul(_.im.simdCos()),
            im: _.re.simdSinh().mul(_.im.simdSin()),
        };
    }

    pub fn tanh(): SimdComplexF32x4 {
        return _.sinh().div(_.cosh());
    }

    pub fn powi(n: i32): SimdComplexF32x4 {
        let reOut: [4]f32 = undefined;
        let imOut: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            const p: Complex32 = _.extract(i).powi(n);
            reOut[i] = p.re;
            imOut[i] = p.im;
            i += 1;
        }
        return SimdComplexF32x4 { re: WideF32x4.fromArray(reOut), im: WideF32x4.fromArray(imOut) };
    }

    pub fn powf(n: WideF32x4): SimdComplexF32x4 {
        let reOut: [4]f32 = undefined;
        let imOut: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            const p: Complex32 = _.extract(i).powf(n.extract(i));
            reOut[i] = p.re;
            imOut[i] = p.im;
            i += 1;
        }
        return SimdComplexF32x4 { re: WideF32x4.fromArray(reOut), im: WideF32x4.fromArray(imOut) };
    }

    pub fn hypot(other: SimdComplexF32x4): WideF32x4 {
        return _.norm().simdHypot(other.norm());
    }

    pub fn approxEq(other: SimdComplexF32x4, eps: f32): bool {
        return _.re.approxEq(other.re, eps) && _.im.approxEq(other.im, eps);
    }
}

// ============================================================================
// SimdComplexF64x2 — 2-lane Wide Complex<f64> SIMD
// ============================================================================

pub struct SimdComplexF64x2 {
    pub re: WideF64x2,
    pub im: WideF64x2,

    pub static fn new(re: WideF64x2, im: WideF64x2): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: re, im: im };
    }
    pub static fn splat(z: Complex64): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: WideF64x2.splat(z.re), im: WideF64x2.splat(z.im) };
    }
    pub static fn zero(): SimdComplexF64x2 { return SimdComplexF64x2 { re: WideF64x2.zero(), im: WideF64x2.zero() }; }
    pub static fn one(): SimdComplexF64x2 { return SimdComplexF64x2 { re: WideF64x2.one(), im: WideF64x2.zero() }; }
    pub static fn fromPolar(r: WideF64x2, theta: WideF64x2): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: r.mul(theta.simdCos()), im: r.mul(theta.simdSin()) };
    }

    pub fn extract(i: usize): Complex64 { return Complex64 { re: _.re.extract(i), im: _.im.extract(i) }; }
    pub fn replace(*_, i: usize, z: Complex64) { _.re.replace(i, z.re); _.im.replace(i, z.im); }
    pub fn select(cond: WideBoolF64x2, other: SimdComplexF64x2): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: _.re.select(cond, other.re), im: _.im.select(cond, other.im) };
    }

    pub fn add(other: SimdComplexF64x2): SimdComplexF64x2 { return SimdComplexF64x2 { re: _.re.add(other.re), im: _.im.add(other.im) }; }
    pub fn sub(other: SimdComplexF64x2): SimdComplexF64x2 { return SimdComplexF64x2 { re: _.re.sub(other.re), im: _.im.sub(other.im) }; }
    pub fn mul(other: SimdComplexF64x2): SimdComplexF64x2 {
        return SimdComplexF64x2 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }
    pub fn div(other: SimdComplexF64x2): SimdComplexF64x2 {
        const q0: Complex64 = _.extract(0).div(other.extract(0));
        const q1: Complex64 = _.extract(1).div(other.extract(1));
        return SimdComplexF64x2 { re: WideF64x2.new(q0.re, q1.re), im: WideF64x2.new(q0.im, q1.im) };
    }
    pub fn neg(): SimdComplexF64x2 { return SimdComplexF64x2 { re: _.re.neg(), im: _.im.neg() }; }
    pub fn conj(): SimdComplexF64x2 { return SimdComplexF64x2 { re: _.re, im: _.im.neg() }; }
    pub fn scale(factor: WideF64x2): SimdComplexF64x2 { return SimdComplexF64x2 { re: _.re.mul(factor), im: _.im.mul(factor) }; }
    pub fn unscale(factor: WideF64x2): SimdComplexF64x2 { return SimdComplexF64x2 { re: _.re.div(factor), im: _.im.div(factor) }; }
    pub fn normSqr(): WideF64x2 { return _.re.mul(_.re).add(_.im.mul(_.im)); }
    pub fn norm(): WideF64x2 { return _.re.simdHypot(_.im); }
    pub fn arg(): WideF64x2 { return _.im.simdAtan2(_.re); }
    pub fn exp(): SimdComplexF64x2 {
        const er: WideF64x2 = _.re.simdExp();
        return SimdComplexF64x2 { re: er.mul(_.im.simdCos()), im: er.mul(_.im.simdSin()) };
    }
    pub fn ln(): SimdComplexF64x2 { return SimdComplexF64x2 { re: _.norm().simdLn(), im: _.arg() }; }
    pub fn sqrt(): SimdComplexF64x2 {
        const s0: Complex64 = _.extract(0).sqrt();
        const s1: Complex64 = _.extract(1).sqrt();
        return SimdComplexF64x2 { re: WideF64x2.new(s0.re, s1.re), im: WideF64x2.new(s0.im, s1.im) };
    }
    pub fn sin(): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: _.re.simdSin().mul(_.im.simdCosh()), im: _.re.simdCos().mul(_.im.simdSinh()) };
    }
    pub fn cos(): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: _.re.simdCos().mul(_.im.simdCosh()), im: _.re.simdSin().mul(_.im.simdSinh()).neg() };
    }
    pub fn tan(): SimdComplexF64x2 { return _.sin().div(_.cos()); }
    pub fn sinh(): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: _.re.simdSinh().mul(_.im.simdCos()), im: _.re.simdCosh().mul(_.im.simdSin()) };
    }
    pub fn cosh(): SimdComplexF64x2 {
        return SimdComplexF64x2 { re: _.re.simdCosh().mul(_.im.simdCos()), im: _.re.simdSinh().mul(_.im.simdSin()) };
    }
    pub fn tanh(): SimdComplexF64x2 { return _.sinh().div(_.cosh()); }
    pub fn powf(n: WideF64x2): SimdComplexF64x2 {
        const p0: Complex64 = _.extract(0).powf(n.extract(0));
        const p1: Complex64 = _.extract(1).powf(n.extract(1));
        return SimdComplexF64x2 { re: WideF64x2.new(p0.re, p1.re), im: WideF64x2.new(p0.im, p1.im) };
    }
    pub fn approxEq(other: SimdComplexF64x2, eps: f64): bool {
        return _.re.approxEq(other.re, eps) && _.im.approxEq(other.im, eps);
    }
}

// ============================================================================
// SimdComplexF64x4 — 4-lane Wide Complex<f64> SIMD
// ============================================================================

pub struct SimdComplexF64x4 {
    pub re: WideF64x4,
    pub im: WideF64x4,

    pub static fn new(re: WideF64x4, im: WideF64x4): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: re, im: im };
    }
    pub static fn splat(z: Complex64): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: WideF64x4.splat(z.re), im: WideF64x4.splat(z.im) };
    }
    pub static fn zero(): SimdComplexF64x4 { return SimdComplexF64x4 { re: WideF64x4.zero(), im: WideF64x4.zero() }; }
    pub static fn one(): SimdComplexF64x4 { return SimdComplexF64x4 { re: WideF64x4.one(), im: WideF64x4.zero() }; }
    pub static fn fromPolar(r: WideF64x4, theta: WideF64x4): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: r.mul(theta.simdCos()), im: r.mul(theta.simdSin()) };
    }

    pub fn extract(i: usize): Complex64 { return Complex64 { re: _.re.extract(i), im: _.im.extract(i) }; }
    pub fn replace(*_, i: usize, z: Complex64) { _.re.replace(i, z.re); _.im.replace(i, z.im); }
    pub fn select(cond: WideBoolF64x4, other: SimdComplexF64x4): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: _.re.select(cond, other.re), im: _.im.select(cond, other.im) };
    }

    pub fn add(other: SimdComplexF64x4): SimdComplexF64x4 { return SimdComplexF64x4 { re: _.re.add(other.re), im: _.im.add(other.im) }; }
    pub fn sub(other: SimdComplexF64x4): SimdComplexF64x4 { return SimdComplexF64x4 { re: _.re.sub(other.re), im: _.im.sub(other.im) }; }
    pub fn mul(other: SimdComplexF64x4): SimdComplexF64x4 {
        return SimdComplexF64x4 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }
    pub fn div(other: SimdComplexF64x4): SimdComplexF64x4 {
        let reOut: [4]f64 = undefined;
        let imOut: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) {
            const q: Complex64 = _.extract(i).div(other.extract(i));
            reOut[i] = q.re;
            imOut[i] = q.im;
            i += 1;
        }
        return SimdComplexF64x4 { re: WideF64x4.fromArray(reOut), im: WideF64x4.fromArray(imOut) };
    }
    pub fn neg(): SimdComplexF64x4 { return SimdComplexF64x4 { re: _.re.neg(), im: _.im.neg() }; }
    pub fn conj(): SimdComplexF64x4 { return SimdComplexF64x4 { re: _.re, im: _.im.neg() }; }
    pub fn scale(factor: WideF64x4): SimdComplexF64x4 { return SimdComplexF64x4 { re: _.re.mul(factor), im: _.im.mul(factor) }; }
    pub fn unscale(factor: WideF64x4): SimdComplexF64x4 { return SimdComplexF64x4 { re: _.re.div(factor), im: _.im.div(factor) }; }
    pub fn normSqr(): WideF64x4 { return _.re.mul(_.re).add(_.im.mul(_.im)); }
    pub fn norm(): WideF64x4 { return _.re.simdHypot(_.im); }
    pub fn arg(): WideF64x4 { return _.im.simdAtan2(_.re); }
    pub fn exp(): SimdComplexF64x4 {
        const er: WideF64x4 = _.re.simdExp();
        return SimdComplexF64x4 { re: er.mul(_.im.simdCos()), im: er.mul(_.im.simdSin()) };
    }
    pub fn ln(): SimdComplexF64x4 { return SimdComplexF64x4 { re: _.norm().simdLn(), im: _.arg() }; }
    pub fn sqrt(): SimdComplexF64x4 {
        let reOut: [4]f64 = undefined;
        let imOut: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) {
            const s: Complex64 = _.extract(i).sqrt();
            reOut[i] = s.re;
            imOut[i] = s.im;
            i += 1;
        }
        return SimdComplexF64x4 { re: WideF64x4.fromArray(reOut), im: WideF64x4.fromArray(imOut) };
    }
    pub fn sin(): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: _.re.simdSin().mul(_.im.simdCosh()), im: _.re.simdCos().mul(_.im.simdSinh()) };
    }
    pub fn cos(): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: _.re.simdCos().mul(_.im.simdCosh()), im: _.re.simdSin().mul(_.im.simdSinh()).neg() };
    }
    pub fn tan(): SimdComplexF64x4 { return _.sin().div(_.cos()); }
    pub fn sinh(): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: _.re.simdSinh().mul(_.im.simdCos()), im: _.re.simdCosh().mul(_.im.simdSin()) };
    }
    pub fn cosh(): SimdComplexF64x4 {
        return SimdComplexF64x4 { re: _.re.simdCosh().mul(_.im.simdCos()), im: _.re.simdSinh().mul(_.im.simdSin()) };
    }
    pub fn tanh(): SimdComplexF64x4 { return _.sinh().div(_.cosh()); }
    pub fn powf(n: WideF64x4): SimdComplexF64x4 {
        let reOut: [4]f64 = undefined;
        let imOut: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) {
            const p: Complex64 = _.extract(i).powf(n.extract(i));
            reOut[i] = p.re;
            imOut[i] = p.im;
            i += 1;
        }
        return SimdComplexF64x4 { re: WideF64x4.fromArray(reOut), im: WideF64x4.fromArray(imOut) };
    }
    pub fn approxEq(other: SimdComplexF64x4, eps: f64): bool {
        return _.re.approxEq(other.re, eps) && _.im.approxEq(other.im, eps);
    }
}

// ============================================================================
// AutoComplexF32x4 & PortableComplexF32x4
// ============================================================================

pub struct AutoComplexF32x4 {
    pub re: AutoF32x4,
    pub im: AutoF32x4,

    pub static fn new(re: AutoF32x4, im: AutoF32x4): AutoComplexF32x4 { return AutoComplexF32x4 { re: re, im: im }; }
    pub static fn splat(z: Complex32): AutoComplexF32x4 { return AutoComplexF32x4 { re: AutoF32x4.splat(z.re), im: AutoF32x4.splat(z.im) }; }
    pub fn extract(i: usize): Complex32 { return Complex32 { re: _.re.extract(i), im: _.im.extract(i) }; }
    pub fn select(cond: SimdBool4, other: AutoComplexF32x4): AutoComplexF32x4 {
        return AutoComplexF32x4 { re: _.re.select(cond, other.re), im: _.im.select(cond, other.im) };
    }
    pub fn add(other: AutoComplexF32x4): AutoComplexF32x4 { return AutoComplexF32x4 { re: _.re.add(other.re), im: _.im.add(other.im) }; }
    pub fn sub(other: AutoComplexF32x4): AutoComplexF32x4 { return AutoComplexF32x4 { re: _.re.sub(other.re), im: _.im.sub(other.im) }; }
    pub fn mul(other: AutoComplexF32x4): AutoComplexF32x4 {
        return AutoComplexF32x4 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }
    pub fn conj(): AutoComplexF32x4 { return AutoComplexF32x4 { re: _.re, im: _.im.neg() }; }
    pub fn norm(): AutoF32x4 { return _.re.simdHypot(_.im); }
    pub fn arg(): AutoF32x4 { return _.im.simdAtan2(_.re); }
    pub fn exp(): AutoComplexF32x4 {
        const er: AutoF32x4 = _.re.simdExp();
        return AutoComplexF32x4 { re: er.mul(_.im.simdCos()), im: er.mul(_.im.simdSin()) };
    }
    pub fn approxEq(other: AutoComplexF32x4, eps: f32): bool {
        return _.re.approxEq(other.re, eps) && _.im.approxEq(other.im, eps);
    }
}

pub struct PortableComplexF32x4 {
    pub re: PortableF32x4,
    pub im: PortableF32x4,

    pub static fn new(re: PortableF32x4, im: PortableF32x4): PortableComplexF32x4 { return PortableComplexF32x4 { re: re, im: im }; }
    pub static fn splat(z: Complex32): PortableComplexF32x4 { return PortableComplexF32x4 { re: PortableF32x4.splat(z.re), im: PortableF32x4.splat(z.im) }; }
    pub fn extract(i: usize): Complex32 { return Complex32 { re: _.re.extract(i), im: _.im.extract(i) }; }
    pub fn select(cond: SimdBool4, other: PortableComplexF32x4): PortableComplexF32x4 {
        return PortableComplexF32x4 { re: _.re.select(cond, other.re), im: _.im.select(cond, other.im) };
    }
    pub fn add(other: PortableComplexF32x4): PortableComplexF32x4 { return PortableComplexF32x4 { re: _.re.add(other.re), im: _.im.add(other.im) }; }
    pub fn sub(other: PortableComplexF32x4): PortableComplexF32x4 { return PortableComplexF32x4 { re: _.re.sub(other.re), im: _.im.sub(other.im) }; }
    pub fn mul(other: PortableComplexF32x4): PortableComplexF32x4 {
        return PortableComplexF32x4 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }
    pub fn conj(): PortableComplexF32x4 { return PortableComplexF32x4 { re: _.re, im: _.im.neg() }; }
    pub fn norm(): PortableF32x4 { return _.re.simdHypot(_.im); }
    pub fn arg(): PortableF32x4 { return _.im.simdAtan2(_.re); }
    pub fn exp(): PortableComplexF32x4 {
        const er: PortableF32x4 = _.re.simdExp();
        return PortableComplexF32x4 { re: er.mul(_.im.simdCos()), im: er.mul(_.im.simdSin()) };
    }
    pub fn approxEq(other: PortableComplexF32x4, eps: f32): bool {
        return _.re.approxEq(other.re, eps) && _.im.approxEq(other.im, eps);
    }
}

pub struct AutoComplexF64x2 {
    pub re: AutoF64x2,
    pub im: AutoF64x2,

    pub static fn new(re: AutoF64x2, im: AutoF64x2): AutoComplexF64x2 { return AutoComplexF64x2 { re: re, im: im }; }
    pub fn extract(i: usize): Complex64 { return Complex64 { re: _.re.extract(i), im: _.im.extract(i) }; }
    pub fn select(cond: SimdBool2, other: AutoComplexF64x2): AutoComplexF64x2 {
        return AutoComplexF64x2 { re: _.re.select(cond, other.re), im: _.im.select(cond, other.im) };
    }
    pub fn add(other: AutoComplexF64x2): AutoComplexF64x2 { return AutoComplexF64x2 { re: _.re.add(other.re), im: _.im.add(other.im) }; }
    pub fn mul(other: AutoComplexF64x2): AutoComplexF64x2 {
        return AutoComplexF64x2 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }
    pub fn norm(): AutoF64x2 { return _.re.simdHypot(_.im); }
}

pub struct PortableComplexF64x4 {
    pub re: PortableF64x4,
    pub im: PortableF64x4,

    pub static fn new(re: PortableF64x4, im: PortableF64x4): PortableComplexF64x4 { return PortableComplexF64x4 { re: re, im: im }; }
    pub fn extract(i: usize): Complex64 { return Complex64 { re: _.re.extract(i), im: _.im.extract(i) }; }
    pub fn select(cond: SimdBool4, other: PortableComplexF64x4): PortableComplexF64x4 {
        return PortableComplexF64x4 { re: _.re.select(cond, other.re), im: _.im.select(cond, other.im) };
    }
    pub fn add(other: PortableComplexF64x4): PortableComplexF64x4 { return PortableComplexF64x4 { re: _.re.add(other.re), im: _.im.add(other.im) }; }
    pub fn mul(other: PortableComplexF64x4): PortableComplexF64x4 {
        return PortableComplexF64x4 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }
    pub fn norm(): PortableF64x4 { return _.re.simdHypot(_.im); }
}

pub struct AutoComplexF64x4 {
    pub re: AutoF64x4,
    pub im: AutoF64x4,

    pub static fn new(re: AutoF64x4, im: AutoF64x4): AutoComplexF64x4 { return AutoComplexF64x4 { re: re, im: im }; }
    pub fn extract(i: usize): Complex64 { return Complex64 { re: _.re.extract(i), im: _.im.extract(i) }; }
    pub fn add(other: AutoComplexF64x4): AutoComplexF64x4 { return AutoComplexF64x4 { re: _.re.add(other.re), im: _.im.add(other.im) }; }
    pub fn mul(other: AutoComplexF64x4): AutoComplexF64x4 {
        return AutoComplexF64x4 {
            re: _.re.mul(other.re).sub(_.im.mul(other.im)),
            im: _.re.mul(other.im).add(_.im.mul(other.re)),
        };
    }
    pub fn norm(): AutoF64x4 { return _.re.simdHypot(_.im); }
}
