// cap/test/testPkgSimba.cp — Comprehensive unit tests for `simba` 0.10.2 package.
import { test, expect } from "cap:test";
import {
    PI_F64,
    FRAC_PI_2_F64,
    E_F64,
    RealF32,
    RealF64,
    realSinCosF64,
    realApproxEqF64,
    realRelativeEqF64,
    realUlpsEqF64,
    realTrySqrtF64,
    realSincF64,
    Complex32,
    Complex64,
    closedAddF64,
    closedMulComplex64,
    FieldElement,
    f32ToSupersetF64,
    f32FromSupersetF64,
    i32FromSupersetF64,
    u32FromSupersetI32,
    f64ToSupersetComplex64,
    f64FromSupersetComplex64,
    complex32ToSupersetComplex64,
    complex32FromSupersetComplex64,
    I16F16,
    I32F32,
    U16F16,
    U32F32,
    I8F8,
    U8F8,
    SimdBool2,
    SimdBool4,
    SimdBool8,
    SimdBool16,
    SimdOptionF32x4,
    SimdOptionF64x2,
    AutoF32x2,
    AutoF32x4,
    AutoF32x8,
    AutoF64x2,
    AutoF64x4,
    AutoI32x4,
    AutoU32x4,
    AutoI64x2,
    WideBoolF32x4,
    WideF32x4,
    WideF32x8,
    WideF64x2,
    WideF64x4,
    PortableF32x2,
    PortableF32x4,
    PortableF32x8,
    PortableF32x16,
    PortableF64x2,
    PortableF64x4,
    PortableF64x8,
    SimdComplexF32x4,
    SimdComplexF64x2,
    SimdComplexF64x4,
    AutoComplexF32x4,
    PortableComplexF32x4,
    SimdRng,
} from "simba";

test("simba RealField f32 and f64 operations", fn() {
    const a: RealF64 = RealF64.new(2.75);
    expect(a.floor().value == 2.0);
    expect(a.ceil().value == 3.0);
    expect(a.round().value == 3.0);
    expect(a.trunc().value == 2.0);
    expect(realApproxEqF64(a.fract().value, 0.75, 1.0e-12));

    const neg: RealF64 = RealF64.new(-4.0);
    expect(neg.abs().value == 4.0);
    expect(neg.signum().value == -1.0);
    expect(neg.isSignNegative());
    expect(a.copysign(neg).value == -2.75);

    expect(realApproxEqF64(RealF64.new(2.0).mulAdd(RealF64.new(3.0), RealF64.new(4.0)).value, 10.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(2.0).powi(10).value, 1024.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(2.0).powi(-2).value, 0.25, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(27.0).cbrt().value, 3.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(3.0).hypot(RealF64.new(4.0)).value, 5.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.e().ln().value, 1.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(1000.0).log10().value, 3.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(8.0).log2().value, 3.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(1.0).exp().value, E_F64, 1.0e-12));
    expect(realApproxEqF64(RealF64.fracPi2().sin().value, 1.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.pi().cos().value, -1.0, 1.0e-12));
    expect(realApproxEqF64(RealF64.new(1.0).atan2(RealF64.new(1.0)).value, PI_F64 / 4.0, 1.0e-12));

    const sc = realSinCosF64(FRAC_PI_2_F64);
    expect(realApproxEqF64(sc.sin, 1.0, 1.0e-12));
    expect(realApproxEqF64(sc.cos, 0.0, 1.0e-12));

    expect(realTrySqrtF64(-1.0) == null);
    if (r := realTrySqrtF64(16.0)) {
        expect(realApproxEqF64(r, 4.0, 1.0e-12));
    } else {
        expect(false);
    }
    expect(realSincF64(0.0) == 1.0);
    expect(realRelativeEqF64(100.0, 100.0001, 1.0e-6, 1.0e-5));
    expect(realUlpsEqF64(1.0, 1.0, 0.0, 1));

    const f: RealF32 = RealF32.new(9.0);
    expect(f.sqrt().approxEq(RealF32.new(3.0), 1.0e-5));
    expect(RealF32.new(5.0).clamp(RealF32.new(0.0), RealF32.new(3.0)).value == 3.0);
});

test("simba Complex32 and Complex64 algebra and transcendentals", fn() {
    const z1: Complex64 = Complex64.new(3.0, 4.0);
    const z2: Complex64 = Complex64.new(1.0, -2.0);
    expect(realApproxEqF64(z1.norm(), 5.0, 1.0e-12));
    expect(realApproxEqF64(z1.normSqr(), 25.0, 1.0e-12));
    expect(realApproxEqF64(z1.norm1(), 7.0, 1.0e-12));

    const prod: Complex64 = z1.mul(z2);
    expect(prod.approxEq(Complex64.new(11.0, -2.0), 1.0e-12));
    const quot: Complex64 = prod.div(z2);
    expect(quot.approxEq(z1, 1.0e-12));

    // Euler's identity: exp(i * pi) + 1 = 0
    const euler: Complex64 = Complex64.new(0.0, PI_F64).exp();
    expect(euler.approxEq(Complex64.new(-1.0, 0.0), 1.0e-12));

    // sqrt and ln/exp roundtrip
    const rt: Complex64 = z1.sqrt();
    expect(rt.mul(rt).approxEq(z1, 1.0e-12));
    expect(z1.ln().exp().approxEq(z1, 1.0e-12));

    // trig & hyperbolic identities: sin^2(z) + cos^2(z) = 1
    const s: Complex64 = z2.sin();
    const c: Complex64 = z2.cos();
    expect(s.mul(s).add(c.mul(c)).approxEq(Complex64.one(), 1.0e-12));
    expect(z2.sinh().div(z2.cosh()).approxEq(z2.tanh(), 1.0e-12));

    // polar roundtrip
    const pol = z1.toPolar();
    expect(Complex64.fromPolar(pol.r, pol.theta).approxEq(z1, 1.0e-12));

    // Complex32
    const c32: Complex32 = Complex32.new(3.0, 4.0);
    expect(@abs(c32.norm() - 5.0) < 1.0e-5);
    expect(c32.conj().approxEq(Complex32.new(3.0, -4.0), 1.0e-5));
    expect(c32.powi(2).approxEq(Complex32.new(-7.0, 24.0), 1.0e-4));
});

test("simba Field and SubsetOf/SupersetOf conversions", fn() {
    expect(closedAddF64(1.5, 2.5) == 4.0);
    const cz: Complex64 = closedMulComplex64(Complex64.i(), Complex64.i());
    expect(cz.approxEq(Complex64.new(-1.0, 0.0), 1.0e-12));

    const fe1: FieldElement = FieldElement.fromComplex64(Complex64.new(2.0, 3.0));
    const fe2: FieldElement = FieldElement.fromF64(4.0);
    expect(fe1.add(fe2).toComplex64().approxEq(Complex64.new(6.0, 3.0), 1.0e-12));

    const d: f64 = f32ToSupersetF64(1.5);
    expect(d == 1.5);
    if (f := f32FromSupersetF64(2.5)) {
        expect(f == 2.5);
    } else {
        expect(false);
    }

    expect(i32FromSupersetF64(42.0) != null);
    expect(i32FromSupersetF64(42.5) == null);
    expect(u32FromSupersetI32(-5) == null);
    expect(u32FromSupersetI32(10) != null);

    const cReal: Complex64 = f64ToSupersetComplex64(7.0);
    expect(f64FromSupersetComplex64(cReal) != null);
    expect(f64FromSupersetComplex64(Complex64.new(7.0, 1.0)) == null);

    const c64: Complex64 = complex32ToSupersetComplex64(Complex32.new(1.0, 2.0));
    expect(complex32FromSupersetComplex64(c64) != null);
});

test("simba Fixed-Point arithmetic and math", fn() {
    const a: I16F16 = I16F16.fromF64(3.5);
    const b: I16F16 = I16F16.fromF64(2.0);
    expect(realApproxEqF64(a.add(b).toF64(), 5.5, 1.0e-4));
    expect(realApproxEqF64(a.sub(b).toF64(), 1.5, 1.0e-4));
    expect(realApproxEqF64(a.mul(b).toF64(), 7.0, 1.0e-4));
    expect(realApproxEqF64(a.div(b).toF64(), 1.75, 1.0e-4));
    expect(a.floor().toInt() == 3);
    expect(a.ceil().toInt() == 4);
    expect(realApproxEqF64(I16F16.fromF64(9.0).sqrt().toF64(), 3.0, 1.0e-3));
    expect(realApproxEqF64(I16F16.zero().cos().toF64(), 1.0, 1.0e-3));

    const bigA: I32F32 = I32F32.fromF64(12.25);
    const bigB: I32F32 = I32F32.fromF64(4.0);
    expect(realApproxEqF64(bigA.mul(bigB).toF64(), 49.0, 1.0e-6));
    expect(realApproxEqF64(bigA.mul(bigB).sqrt().toF64(), 7.0, 1.0e-6));

    const ua: U16F16 = U16F16.fromF64(6.25);
    expect(realApproxEqF64(ua.sqrt().toF64(), 2.5, 1.0e-3));

    const ub: U32F32 = U32F32.fromF64(16.0);
    expect(realApproxEqF64(ub.sqrt().toF64(), 4.0, 1.0e-6));

    const s8: I8F8 = I8F8.fromF64(-2.5);
    expect(realApproxEqF64(s8.abs().toF64(), 2.5, 1.0e-2));
    const u8: U8F8 = U8F8.fromF64(4.5);
    expect(u8.floor().toInt() == 4);
});

test("simba SimdBool masks and SimdOption", fn() {
    const m4: SimdBool4 = SimdBool4.new(true, false, true, false);
    expect(m4.bitmask() == 5);
    expect(m4.any());
    expect(!m4.all());
    expect(!m4.none());
    expect(m4.countOnes() == 2);
    expect(m4.bitNot().bitmask() == 10);
    expect(SimdBool4.fromBitmask(5).eq(m4));

    const m2: SimdBool2 = SimdBool2.new(true, true);
    expect(m2.all());
    expect(m2.bitmask() == 3);

    const m8: SimdBool8 = SimdBool8.fromBitmask(0b1010_0101);
    expect(m8.bitmask() == 0b1010_0101);
    expect(m8.countOnes() == 4);

    const m16: SimdBool16 = SimdBool16.fromBitmask(0x00FF);
    expect(m16.countOnes() == 8);

    const optSome: SimdOptionF32x4 = SimdOptionF32x4.new([1.0, 2.0, 3.0, 4.0], SimdBool4.splat(true));
    expect(optSome.option() != null);
    const optPart: SimdOptionF32x4 = SimdOptionF32x4.new([1.0, 2.0, 3.0, 4.0], m4);
    expect(optPart.option() == null);
    const merged: [4]f32 = optPart.simdUnwrapOr([10.0, 20.0, 30.0, 40.0]);
    expect(merged[0] == 1.0 && merged[1] == 20.0 && merged[2] == 3.0 && merged[3] == 40.0);

    const opt2: SimdOptionF64x2 = SimdOptionF64x2.new([5.0, 6.0], m2);
    expect(opt2.simdUnwrap()[0] == 5.0);
});

test("simba AutoSimd float and integer vectors", fn() {
    const a: AutoF32x4 = AutoF32x4.new(1.0, 4.0, 9.0, 16.0);
    const b: AutoF32x4 = AutoF32x4.new(2.0, 2.0, 2.0, 2.0);
    expect(a.simdSqrt().approxEq(AutoF32x4.new(1.0, 2.0, 3.0, 4.0), 1.0e-5));
    expect(a.add(b).horizontalSum() == 38.0);
    expect(a.simdHorizontalMin() == 1.0);
    expect(a.simdHorizontalMax() == 16.0);
    expect(a.simdGt(AutoF32x4.splat(5.0)).bitmask() == 0b1100);

    const d4: AutoF64x4 = AutoF64x4.new(0.0, FRAC_PI_2_F64, PI_F64, 0.0);
    expect(d4.simdCos().approxEq(AutoF64x4.new(1.0, 0.0, -1.0, 1.0), 1.0e-12));

    const a2: AutoF32x2 = AutoF32x2.new(3.0, 4.0);
    expect(a2.dot(a2) == 25.0);
    const a8: AutoF32x8 = AutoF32x8.splat(2.0);
    expect(a8.horizontalSum() == 16.0);
    const d2: AutoF64x2 = AutoF64x2.new(3.0, 4.0);
    expect(d2.dot(d2) == 25.0);

    const iv: AutoI32x4 = AutoI32x4.new(-1, 2, -3, 4);
    expect(iv.simdAbs().horizontalSum() == 10);
    const uv: AutoU32x4 = AutoU32x4.new(1, 2, 3, 4);
    expect(uv.horizontalSum() == 10);
    const i64v: AutoI64x2 = AutoI64x2.new(100, 200);
    expect(i64v.horizontalSum() == 300);
});

test("simba WideSimd hardware-accelerated vectors", fn() {
    const a: WideF32x4 = WideF32x4.new(1.0, 2.0, 3.0, 4.0);
    const b: WideF32x4 = WideF32x4.new(5.0, 6.0, 7.0, 8.0);
    expect(a.add(b).approxEq(WideF32x4.new(6.0, 8.0, 10.0, 12.0), 1.0e-6));
    expect(a.dot(b) == 70.0);
    expect(a.mulAdd(b, WideF32x4.one()).approxEq(WideF32x4.new(6.0, 13.0, 22.0, 33.0), 1.0e-5));

    const mask: WideBoolF32x4 = a.simdGt(WideF32x4.splat(2.5));
    expect(mask.bitmask() == 0b1100);
    const sel: WideF32x4 = a.select(mask, b);
    expect(sel.approxEq(WideF32x4.new(5.0, 6.0, 3.0, 4.0), 1.0e-6));

    const w8: WideF32x8 = WideF32x8.splat(4.0);
    expect(w8.simdSqrt().horizontalSum() == 16.0);

    const w64x2: WideF64x2 = WideF64x2.new(9.0, 16.0);
    expect(w64x2.simdSqrt().approxEq(WideF64x2.new(3.0, 4.0), 1.0e-12));

    const w64x4: WideF64x4 = WideF64x4.new(1.0, 4.0, 9.0, 16.0);
    expect(w64x4.simdSqrt().horizontalSum() == 10.0);
});

test("simba PortableSimd lanes, swizzle, rotations, reductions", fn() {
    const p4: PortableF32x4 = PortableF32x4.new(1.0, 2.0, 3.0, 4.0);
    expect(p4.reverse().approxEq(PortableF32x4.new(4.0, 3.0, 2.0, 1.0), 1.0e-6));
    expect(p4.rotateLeft(1).approxEq(PortableF32x4.new(2.0, 3.0, 4.0, 1.0), 1.0e-6));
    expect(p4.rotateRight(1).approxEq(PortableF32x4.new(4.0, 1.0, 2.0, 3.0), 1.0e-6));
    expect(p4.swizzle(3, 1, 2, 0).approxEq(PortableF32x4.new(4.0, 2.0, 3.0, 1.0), 1.0e-6));
    expect(p4.reduceSum() == 10.0);
    expect(p4.reduceProduct() == 24.0);
    expect(p4.reduceMin() == 1.0);
    expect(p4.reduceMax() == 4.0);

    expect(PortableF32x2.new(2.0, 3.0).reduceSum() == 5.0);
    expect(PortableF32x8.splat(3.0).reduceSum() == 24.0);
    expect(PortableF32x16.splat(1.0).reduceSum() == 16.0);
    expect(PortableF64x2.new(2.0, 5.0).reduceSum() == 7.0);
    expect(PortableF64x4.new(1.0, 2.0, 3.0, 4.0).reduceSum() == 10.0);
    expect(PortableF64x8.splat(2.0).reduceSum() == 16.0);
});

test("simba SimdComplex across Wide/Auto/Portable lanes", fn() {
    const z1: SimdComplexF32x4 = SimdComplexF32x4.new(
        WideF32x4.new(3.0, 0.0, 1.0, 5.0),
        WideF32x4.new(4.0, 1.0, 1.0, 12.0),
    );
    expect(z1.norm().approxEq(WideF32x4.new(5.0, 1.0, 1.4142135, 13.0), 1.0e-4));
    expect(z1.mul(z1.conj()).im.approxEq(WideF32x4.zero(), 1.0e-4));

    const z64: SimdComplexF64x2 = SimdComplexF64x2.new(
        WideF64x2.new(0.0, 1.0),
        WideF64x2.new(PI_F64, 0.0),
    );
    expect(z64.exp().approxEq(SimdComplexF64x2.new(WideF64x2.new(-1.0, E_F64), WideF64x2.zero()), 1.0e-12));

    const z64x4: SimdComplexF64x4 = SimdComplexF64x4.splat(Complex64.new(3.0, 4.0));
    expect(z64x4.norm().approxEq(WideF64x4.splat(5.0), 1.0e-12));
    expect(z64x4.sqrt().mul(z64x4.sqrt()).approxEq(z64x4, 1.0e-12));

    const ac: AutoComplexF32x4 = AutoComplexF32x4.splat(Complex32.new(3.0, 4.0));
    expect(ac.norm().approxEq(AutoF32x4.splat(5.0), 1.0e-5));

    const pc: PortableComplexF32x4 = PortableComplexF32x4.splat(Complex32.new(3.0, 4.0));
    expect(pc.norm().approxEq(PortableF32x4.splat(5.0), 1.0e-5));
});

test("simba SimdRng deterministic sampling", fn() {
    let rng1: SimdRng = SimdRng.fromSeed(123456789);
    let rng2: SimdRng = SimdRng.fromSeed(123456789);

    const w1: WideF32x4 = rng1.sampleWideF32x4();
    const w2: WideF32x4 = rng2.sampleWideF32x4();
    expect(w1.approxEq(w2, 0.0));
    expect(w1.simdGe(WideF32x4.zero()).all());
    expect(w1.simdLt(WideF32x4.one()).all());

    const rRange: AutoF32x4 = rng1.sampleAutoF32x4Range(-5.0, 5.0);
    expect(rRange.simdGe(AutoF32x4.splat(-5.0)).all());
    expect(rRange.simdLt(AutoF32x4.splat(5.0)).all());

    const norm: WideF64x4 = rng1.sampleWideF64x4Normal();
    expect(@abs(norm.extract(0)) < 10.0);

    const p16: PortableF32x16 = rng1.samplePortableF32x16();
    expect(p16.reduceMin() >= 0.0 && p16.reduceMax() < 1.0);
});
