// Type definitions for CP

export class SinCosF32 {
    sin: f32,
    cos: f32,
}

export class SinCosF64 {
    sin: f64,
    cos: f64,
}

export class SinhCoshF32 {
    sinh: f32,
    cosh: f32,
}

export class SinhCoshF64 {
    sinh: f64,
    cosh: f64,
}

export fn realFloorF32(x: f32): f32;
export fn realCeilF32(x: f32): f32;
export fn realRoundF32(x: f32): f32;
export fn realTruncF32(x: f32): f32;
export fn realFractF32(x: f32): f32;
export fn realAbsF32(x: f32): f32;
export fn realSignumF32(x: f32): f32;
export fn realIsSignPositiveF32(x: f32): bool;
export fn realIsSignNegativeF32(x: f32): bool;
export fn realCopysignF32(x: f32, sign: f32): f32;
export fn realMulAddF32(x: f32, a: f32, b: f32): f32;
export fn realRecipF32(x: f32): f32;
export fn realPowiF32(x: f32, n: i32): f32;
export fn realPowfF32(x: f32, n: f32): f32;
export fn realSqrtF32(x: f32): f32;
export fn realTrySqrtF32(x: f32): f32?;
export fn realCbrtF32(x: f32): f32;
export fn realExpF32(x: f32): f32;
export fn realExp2F32(x: f32): f32;
export fn realExpM1F32(x: f32): f32;
export fn realLnF32(x: f32): f32;
export fn realLn1pF32(x: f32): f32;
export fn realLogF32(x: f32, base: f32): f32;
export fn realLog2F32(x: f32): f32;
export fn realLog10F32(x: f32): f32;
export fn realSinF32(x: f32): f32;
export fn realCosF32(x: f32): f32;
export fn realTanF32(x: f32): f32;
export fn realAsinF32(x: f32): f32;
export fn realAcosF32(x: f32): f32;
export fn realAtanF32(x: f32): f32;
export fn realAtan2F32(y: f32, x: f32): f32;
export fn realSinCosF32(x: f32): SinCosF32;
export fn realSinhF32(x: f32): f32;
export fn realCoshF32(x: f32): f32;
export fn realSinhCoshF32(x: f32): SinhCoshF32;
export fn realTanhF32(x: f32): f32;
export fn realAsinhF32(x: f32): f32;
export fn realAcoshF32(x: f32): f32;
export fn realAtanhF32(x: f32): f32;
export fn realSincF32(x: f32): f32;
export fn realSinhcF32(x: f32): f32;
export fn realCoscF32(x: f32): f32;
export fn realCoshcF32(x: f32): f32;
export fn realHypotF32(x: f32, y: f32): f32;
export fn realMinF32(a: f32, b: f32): f32;
export fn realMaxF32(a: f32, b: f32): f32;
export fn realClampF32(x: f32, minVal: f32, maxVal: f32): f32;
export fn realMinValueF32(): f32;
export fn realMaxValueF32(): f32;
export fn realIsFiniteF32(x: f32): bool;
export fn realApproxEqF32(a: f32, b: f32, eps: f32): bool;
export fn realRelativeEqF32(a: f32, b: f32, eps: f32, maxRel: f32): bool;
export fn realUlpsEqF32(a: f32, b: f32, eps: f32, maxUlps: u32): bool;
export fn realFloorF64(x: f64): f64;
export fn realCeilF64(x: f64): f64;
export fn realRoundF64(x: f64): f64;
export fn realTruncF64(x: f64): f64;
export fn realFractF64(x: f64): f64;
export fn realAbsF64(x: f64): f64;
export fn realSignumF64(x: f64): f64;
export fn realIsSignPositiveF64(x: f64): bool;
export fn realIsSignNegativeF64(x: f64): bool;
export fn realCopysignF64(x: f64, sign: f64): f64;
export fn realMulAddF64(x: f64, a: f64, b: f64): f64;
export fn realRecipF64(x: f64): f64;
export fn realPowiF64(x: f64, n: i32): f64;
export fn realPowfF64(x: f64, n: f64): f64;
export fn realSqrtF64(x: f64): f64;
export fn realTrySqrtF64(x: f64): f64?;
export fn realCbrtF64(x: f64): f64;
export fn realExpF64(x: f64): f64;
export fn realExp2F64(x: f64): f64;
export fn realExpM1F64(x: f64): f64;
export fn realLnF64(x: f64): f64;
export fn realLn1pF64(x: f64): f64;
export fn realLogF64(x: f64, base: f64): f64;
export fn realLog2F64(x: f64): f64;
export fn realLog10F64(x: f64): f64;
export fn realSinF64(x: f64): f64;
export fn realCosF64(x: f64): f64;
export fn realTanF64(x: f64): f64;
export fn realAsinF64(x: f64): f64;
export fn realAcosF64(x: f64): f64;
export fn realAtanF64(x: f64): f64;
export fn realAtan2F64(y: f64, x: f64): f64;
export fn realSinCosF64(x: f64): SinCosF64;
export fn realSinhF64(x: f64): f64;
export fn realCoshF64(x: f64): f64;
export fn realSinhCoshF64(x: f64): SinhCoshF64;
export fn realTanhF64(x: f64): f64;
export fn realAsinhF64(x: f64): f64;
export fn realAcoshF64(x: f64): f64;
export fn realAtanhF64(x: f64): f64;
export fn realSincF64(x: f64): f64;
export fn realSinhcF64(x: f64): f64;
export fn realCoscF64(x: f64): f64;
export fn realCoshcF64(x: f64): f64;
export fn realHypotF64(x: f64, y: f64): f64;
export fn realMinF64(a: f64, b: f64): f64;
export fn realMaxF64(a: f64, b: f64): f64;
export fn realClampF64(x: f64, minVal: f64, maxVal: f64): f64;
export fn realMinValueF64(): f64;
export fn realMaxValueF64(): f64;
export fn realIsFiniteF64(x: f64): bool;
export fn realApproxEqF64(a: f64, b: f64, eps: f64): bool;
export fn realRelativeEqF64(a: f64, b: f64, eps: f64, maxRel: f64): bool;
export fn realUlpsEqF64(a: f64, b: f64, eps: f64, maxUlps: u64): bool;
export class RealF32 {
    value: f32,
    fn new(v: f32): RealF32;
    fn zero(): RealF32;
    fn one(): RealF32;
    fn pi(): RealF32;
    fn twoPi(): RealF32;
    fn tau(): RealF32;
    fn fracPi2(): RealF32;
    fn fracPi3(): RealF32;
    fn fracPi4(): RealF32;
    fn fracPi6(): RealF32;
    fn fracPi8(): RealF32;
    fn frac1Pi(): RealF32;
    fn frac2Pi(): RealF32;
    fn frac2SqrtPi(): RealF32;
    fn e(): RealF32;
    fn log2E(): RealF32;
    fn log10E(): RealF32;
    fn ln2(): RealF32;
    fn ln10(): RealF32;
    fn minValue(): RealF32?;
    fn maxValue(): RealF32?;
    fn add(other: RealF32): RealF32;
    fn sub(other: RealF32): RealF32;
    fn mul(other: RealF32): RealF32;
    fn div(other: RealF32): RealF32;
    fn neg(): RealF32;
    fn floor(): RealF32;
    fn ceil(): RealF32;
    fn round(): RealF32;
    fn trunc(): RealF32;
    fn fract(): RealF32;
    fn abs(): RealF32;
    fn signum(): RealF32;
    fn isSignPositive(): bool;
    fn isSignNegative(): bool;
    fn copysign(sign: RealF32): RealF32;
    fn mulAdd(a: RealF32, b: RealF32): RealF32;
    fn recip(): RealF32;
    fn powi(n: i32): RealF32;
    fn powf(n: RealF32): RealF32;
    fn sqrt(): RealF32;
    fn trySqrt(): RealF32?;
    fn cbrt(): RealF32;
    fn exp(): RealF32;
    fn exp2(): RealF32;
    fn expM1(): RealF32;
    fn ln(): RealF32;
    fn ln1p(): RealF32;
    fn log(base: RealF32): RealF32;
    fn log2(): RealF32;
    fn log10(): RealF32;
    fn sin(): RealF32;
    fn cos(): RealF32;
    fn tan(): RealF32;
    fn asin(): RealF32;
    fn acos(): RealF32;
    fn atan(): RealF32;
    fn atan2(other: RealF32): RealF32;
    fn sinh(): RealF32;
    fn cosh(): RealF32;
    fn tanh(): RealF32;
    fn asinh(): RealF32;
    fn acosh(): RealF32;
    fn atanh(): RealF32;
    fn sinc(): RealF32;
    fn hypot(other: RealF32): RealF32;
    fn min(other: RealF32): RealF32;
    fn max(other: RealF32): RealF32;
    fn clamp(minVal: RealF32, maxVal: RealF32): RealF32;
    fn isFinite(): bool;
    fn approxEq(other: RealF32, eps: f32): bool;
}

export class RealF64 {
    value: f64,
    fn new(v: f64): RealF64;
    fn zero(): RealF64;
    fn one(): RealF64;
    fn pi(): RealF64;
    fn twoPi(): RealF64;
    fn tau(): RealF64;
    fn fracPi2(): RealF64;
    fn fracPi3(): RealF64;
    fn fracPi4(): RealF64;
    fn fracPi6(): RealF64;
    fn fracPi8(): RealF64;
    fn frac1Pi(): RealF64;
    fn frac2Pi(): RealF64;
    fn frac2SqrtPi(): RealF64;
    fn e(): RealF64;
    fn log2E(): RealF64;
    fn log10E(): RealF64;
    fn ln2(): RealF64;
    fn ln10(): RealF64;
    fn minValue(): RealF64?;
    fn maxValue(): RealF64?;
    fn add(other: RealF64): RealF64;
    fn sub(other: RealF64): RealF64;
    fn mul(other: RealF64): RealF64;
    fn div(other: RealF64): RealF64;
    fn neg(): RealF64;
    fn floor(): RealF64;
    fn ceil(): RealF64;
    fn round(): RealF64;
    fn trunc(): RealF64;
    fn fract(): RealF64;
    fn abs(): RealF64;
    fn signum(): RealF64;
    fn isSignPositive(): bool;
    fn isSignNegative(): bool;
    fn copysign(sign: RealF64): RealF64;
    fn mulAdd(a: RealF64, b: RealF64): RealF64;
    fn recip(): RealF64;
    fn powi(n: i32): RealF64;
    fn powf(n: RealF64): RealF64;
    fn sqrt(): RealF64;
    fn trySqrt(): RealF64?;
    fn cbrt(): RealF64;
    fn exp(): RealF64;
    fn exp2(): RealF64;
    fn expM1(): RealF64;
    fn ln(): RealF64;
    fn ln1p(): RealF64;
    fn log(base: RealF64): RealF64;
    fn log2(): RealF64;
    fn log10(): RealF64;
    fn sin(): RealF64;
    fn cos(): RealF64;
    fn tan(): RealF64;
    fn asin(): RealF64;
    fn acos(): RealF64;
    fn atan(): RealF64;
    fn atan2(other: RealF64): RealF64;
    fn sinh(): RealF64;
    fn cosh(): RealF64;
    fn tanh(): RealF64;
    fn asinh(): RealF64;
    fn acosh(): RealF64;
    fn atanh(): RealF64;
    fn sinc(): RealF64;
    fn hypot(other: RealF64): RealF64;
    fn min(other: RealF64): RealF64;
    fn max(other: RealF64): RealF64;
    fn clamp(minVal: RealF64, maxVal: RealF64): RealF64;
    fn isFinite(): bool;
    fn approxEq(other: RealF64, eps: f64): bool;
}

export class Polar32 {
    r: f32,
    theta: f32,
}

export class Polar64 {
    r: f64,
    theta: f64,
}

export class ExpForm32 {
    modulus: f32,
    unit: Complex32,
}

export class ExpForm64 {
    modulus: f64,
    unit: Complex64,
}

export class ComplexSinCos32 {
    sin: Complex32,
    cos: Complex32,
}

export class ComplexSinCos64 {
    sin: Complex64,
    cos: Complex64,
}

export class ComplexSinhCosh32 {
    sinh: Complex32,
    cosh: Complex32,
}

export class ComplexSinhCosh64 {
    sinh: Complex64,
    cosh: Complex64,
}

export class Complex32 {
    re: f32,
    im: f32,
    fn new(re: f32, im: f32): Complex32;
    fn zero(): Complex32;
    fn one(): Complex32;
    fn i(): Complex32;
    fn fromReal(re: f32): Complex32;
    fn fromPolar(r: f32, theta: f32): Complex32;
    fn real(): f32;
    fn imaginary(): f32;
    fn isZero(): bool;
    fn isFinite(): bool;
    fn isNan(): bool;
    fn add(other: Complex32): Complex32;
    fn sub(other: Complex32): Complex32;
    fn mul(other: Complex32): Complex32;
    fn div(other: Complex32): Complex32;
    fn neg(): Complex32;
    fn conj(): Complex32;
    fn conjugate(): Complex32;
    fn scale(factor: f32): Complex32;
    fn unscale(factor: f32): Complex32;
    fn recip(): Complex32;
    fn normSqr(): f32;
    fn modulusSquared(): f32;
    fn norm(): f32;
    fn modulus(): f32;
    fn abs(): f32;
    fn norm1(): f32;
    fn arg(): f32;
    fn argument(): f32;
    fn toPolar(): Polar32;
    fn toExp(): ExpForm32;
    fn signum(): Complex32;
    fn floor(): Complex32;
    fn ceil(): Complex32;
    fn round(): Complex32;
    fn trunc(): Complex32;
    fn fract(): Complex32;
    fn mulAdd(a: Complex32, b: Complex32): Complex32;
    fn hypot(other: Complex32): f32;
    fn exp(): Complex32;
    fn exp2(): Complex32;
    fn expM1(): Complex32;
    fn ln(): Complex32;
    fn ln1p(): Complex32;
    fn log(base: f32): Complex32;
    fn log2(): Complex32;
    fn log10(): Complex32;
    fn sqrt(): Complex32;
    fn trySqrt(): Complex32?;
    fn cbrt(): Complex32;
    fn powi(n: i32): Complex32;
    fn powf(n: f32): Complex32;
    fn powc(n: Complex32): Complex32;
    fn sin(): Complex32;
    fn cos(): Complex32;
    fn sinCos(): ComplexSinCos32;
    fn tan(): Complex32;
    fn sinh(): Complex32;
    fn cosh(): Complex32;
    fn sinhCosh(): ComplexSinhCosh32;
    fn tanh(): Complex32;
    fn asin(): Complex32;
    fn acos(): Complex32;
    fn atan(): Complex32;
    fn asinh(): Complex32;
    fn acosh(): Complex32;
    fn atanh(): Complex32;
    fn sinc(): Complex32;
    fn sinhc(): Complex32;
    fn cosc(): Complex32;
    fn coshc(): Complex32;
    fn approxEq(other: Complex32, eps: f32): bool;
    fn toComplex64(): Complex64;
}

export class Complex64 {
    re: f64,
    im: f64,
    fn new(re: f64, im: f64): Complex64;
    fn zero(): Complex64;
    fn one(): Complex64;
    fn i(): Complex64;
    fn fromReal(re: f64): Complex64;
    fn fromPolar(r: f64, theta: f64): Complex64;
    fn real(): f64;
    fn imaginary(): f64;
    fn isZero(): bool;
    fn isFinite(): bool;
    fn isNan(): bool;
    fn add(other: Complex64): Complex64;
    fn sub(other: Complex64): Complex64;
    fn mul(other: Complex64): Complex64;
    fn div(other: Complex64): Complex64;
    fn neg(): Complex64;
    fn conj(): Complex64;
    fn conjugate(): Complex64;
    fn scale(factor: f64): Complex64;
    fn unscale(factor: f64): Complex64;
    fn recip(): Complex64;
    fn normSqr(): f64;
    fn modulusSquared(): f64;
    fn norm(): f64;
    fn modulus(): f64;
    fn abs(): f64;
    fn norm1(): f64;
    fn arg(): f64;
    fn argument(): f64;
    fn toPolar(): Polar64;
    fn toExp(): ExpForm64;
    fn signum(): Complex64;
    fn floor(): Complex64;
    fn ceil(): Complex64;
    fn round(): Complex64;
    fn trunc(): Complex64;
    fn fract(): Complex64;
    fn mulAdd(a: Complex64, b: Complex64): Complex64;
    fn hypot(other: Complex64): f64;
    fn exp(): Complex64;
    fn exp2(): Complex64;
    fn expM1(): Complex64;
    fn ln(): Complex64;
    fn ln1p(): Complex64;
    fn log(base: f64): Complex64;
    fn log2(): Complex64;
    fn log10(): Complex64;
    fn sqrt(): Complex64;
    fn trySqrt(): Complex64?;
    fn cbrt(): Complex64;
    fn powi(n: i32): Complex64;
    fn powf(n: f64): Complex64;
    fn powc(n: Complex64): Complex64;
    fn sin(): Complex64;
    fn cos(): Complex64;
    fn sinCos(): ComplexSinCos64;
    fn tan(): Complex64;
    fn sinh(): Complex64;
    fn cosh(): Complex64;
    fn sinhCosh(): ComplexSinhCosh64;
    fn tanh(): Complex64;
    fn asin(): Complex64;
    fn acos(): Complex64;
    fn atan(): Complex64;
    fn asinh(): Complex64;
    fn acosh(): Complex64;
    fn atanh(): Complex64;
    fn sinc(): Complex64;
    fn sinhc(): Complex64;
    fn cosc(): Complex64;
    fn coshc(): Complex64;
    fn approxEq(other: Complex64, eps: f64): bool;
    fn toComplex32(): Complex32;
}

export fn closedAddF32(a: f32, b: f32): f32;
export fn closedSubF32(a: f32, b: f32): f32;
export fn closedMulF32(a: f32, b: f32): f32;
export fn closedDivF32(a: f32, b: f32): f32;
export fn closedNegF32(a: f32): f32;
export fn closedAddAssignF32(dst: &mut f32, rhs: f32);
export fn closedSubAssignF32(dst: &mut f32, rhs: f32);
export fn closedMulAssignF32(dst: &mut f32, rhs: f32);
export fn closedDivAssignF32(dst: &mut f32, rhs: f32);
export fn closedAddF64(a: f64, b: f64): f64;
export fn closedSubF64(a: f64, b: f64): f64;
export fn closedMulF64(a: f64, b: f64): f64;
export fn closedDivF64(a: f64, b: f64): f64;
export fn closedNegF64(a: f64): f64;
export fn closedAddAssignF64(dst: &mut f64, rhs: f64);
export fn closedSubAssignF64(dst: &mut f64, rhs: f64);
export fn closedMulAssignF64(dst: &mut f64, rhs: f64);
export fn closedDivAssignF64(dst: &mut f64, rhs: f64);
export fn closedAddI32(a: i32, b: i32): i32;
export fn closedSubI32(a: i32, b: i32): i32;
export fn closedMulI32(a: i32, b: i32): i32;
export fn closedDivI32(a: i32, b: i32): i32;
export fn closedNegI32(a: i32): i32;
export fn closedAddComplex32(a: Complex32, b: Complex32): Complex32;
export fn closedSubComplex32(a: Complex32, b: Complex32): Complex32;
export fn closedMulComplex32(a: Complex32, b: Complex32): Complex32;
export fn closedDivComplex32(a: Complex32, b: Complex32): Complex32;
export fn closedNegComplex32(a: Complex32): Complex32;
export fn closedAddComplex64(a: Complex64, b: Complex64): Complex64;
export fn closedSubComplex64(a: Complex64, b: Complex64): Complex64;
export fn closedMulComplex64(a: Complex64, b: Complex64): Complex64;
export fn closedDivComplex64(a: Complex64, b: Complex64): Complex64;
export fn closedNegComplex64(a: Complex64): Complex64;
export fn fieldZeroF32(): f32;
export fn fieldOneF32(): f32;
export fn fieldZeroF64(): f64;
export fn fieldOneF64(): f64;
export fn fieldZeroComplex32(): Complex32;
export fn fieldOneComplex32(): Complex32;
export fn fieldZeroComplex64(): Complex64;
export fn fieldOneComplex64(): Complex64;
export enum FieldKind {
    F32,
    F64,
    C32,
    C64
}

export class FieldElement {
    kind: FieldKind,
    re: f64,
    im: f64,
    fn fromF32(v: f32): FieldElement;
    fn fromF64(v: f64): FieldElement;
    fn fromRealF32(v: RealF32): FieldElement;
    fn fromRealF64(v: RealF64): FieldElement;
    fn fromComplex32(z: Complex32): FieldElement;
    fn fromComplex64(z: Complex64): FieldElement;
    fn toComplex64(): Complex64;
    fn toComplex32(): Complex32;
    fn toF64(): f64;
    fn toF32(): f32;
    fn isZero(): bool;
    fn add(other: FieldElement): FieldElement;
    fn sub(other: FieldElement): FieldElement;
    fn mul(other: FieldElement): FieldElement;
    fn div(other: FieldElement): FieldElement;
    fn neg(): FieldElement;
    fn conj(): FieldElement;
    fn recip(): FieldElement;
    fn norm(): f64;
}

export fn f32ToSupersetF64(x: f32): f64;
export fn f32FromSupersetF64(x: f64): f32?;
export fn f32FromSupersetUncheckedF64(x: f64): f32;
export fn f32IsInSubsetF64(x: f64): bool;
export fn f64ToSupersetF32(x: f64): f32;
export fn f64FromSupersetF32(x: f32): f64?;
export fn i32ToSupersetF64(x: i32): f64;
export fn i32IsInSubsetF64(x: f64): bool;
export fn i32FromSupersetF64(x: f64): i32?;
export fn u32IsInSubsetF64(x: f64): bool;
export fn u32FromSupersetF64(x: f64): u32?;
export fn u32IsInSubsetI32(x: i32): bool;
export fn u32FromSupersetI32(x: i32): u32?;
export fn i32IsInSubsetI64(x: i64): bool;
export fn i32FromSupersetI64(x: i64): i32?;
export fn u8IsInSubsetU32(x: u32): bool;
export fn u8FromSupersetU32(x: u32): u8?;
export fn i8IsInSubsetI32(x: i32): bool;
export fn i8FromSupersetI32(x: i32): i8?;
export fn f32ToSupersetComplex32(x: f32): Complex32;
export fn f32IsInSubsetComplex32(c: Complex32): bool;
export fn f32FromSupersetComplex32(c: Complex32): f32?;
export fn f64ToSupersetComplex64(x: f64): Complex64;
export fn f64IsInSubsetComplex64(c: Complex64): bool;
export fn f64FromSupersetComplex64(c: Complex64): f64?;
export fn i32ToSupersetComplex64(x: i32): Complex64;
export fn i32IsInSubsetComplex64(c: Complex64): bool;
export fn i32FromSupersetComplex64(c: Complex64): i32?;
export fn complex32ToSupersetComplex64(c: Complex32): Complex64;
export fn complex32FromSupersetComplex64(c: Complex64): Complex32?;
export fn complex64ToSupersetComplex32(c: Complex64): Complex32;
export fn complex64FromSupersetComplex32(c: Complex32): Complex64?;
export fn supersetToSubsetF32(x: f64): f32?;
export fn supersetFromSubsetF32(x: f32): f64;
export fn supersetComplex64ToSubsetF64(c: Complex64): f64?;
export fn supersetComplex64FromSubsetF64(x: f64): Complex64;
export fn supersetComplex64ToSubsetComplex32(c: Complex64): Complex32?;
export fn supersetComplex64FromSubsetComplex32(c: Complex32): Complex64;
export class I16F16 {
    bits: i32,
    fn fromBits(bits: i32): I16F16;
    fn zero(): I16F16;
    fn one(): I16F16;
    fn delta(): I16F16;
    fn minValue(): I16F16;
    fn maxValue(): I16F16;
    fn fromInt(v: i16): I16F16;
    fn fromF32(v: f32): I16F16;
    fn fromF64(v: f64): I16F16;
    fn pi(): I16F16;
    fn twoPi(): I16F16;
    fn fracPi2(): I16F16;
    fn fracPi3(): I16F16;
    fn fracPi4(): I16F16;
    fn fracPi6(): I16F16;
    fn fracPi8(): I16F16;
    fn frac1Pi(): I16F16;
    fn frac2Pi(): I16F16;
    fn frac2SqrtPi(): I16F16;
    fn e(): I16F16;
    fn log2E(): I16F16;
    fn log10E(): I16F16;
    fn ln2(): I16F16;
    fn ln10(): I16F16;
    fn toBits(): i32;
    fn toInt(): i16;
    fn toF32(): f32;
    fn toF64(): f64;
    fn add(other: I16F16): I16F16;
    fn sub(other: I16F16): I16F16;
    fn saturatingAdd(other: I16F16): I16F16;
    fn saturatingSub(other: I16F16): I16F16;
    fn mul(other: I16F16): I16F16;
    fn div(other: I16F16): I16F16;
    fn rem(other: I16F16): I16F16;
    fn neg(): I16F16;
    fn abs(): I16F16;
    fn signum(): I16F16;
    fn isSignPositive(): bool;
    fn isSignNegative(): bool;
    fn copysign(sign: I16F16): I16F16;
    fn floor(): I16F16;
    fn ceil(): I16F16;
    fn round(): I16F16;
    fn trunc(): I16F16;
    fn fract(): I16F16;
    fn min(other: I16F16): I16F16;
    fn max(other: I16F16): I16F16;
    fn clamp(lo: I16F16, hi: I16F16): I16F16;
    fn mulAdd(a: I16F16, b: I16F16): I16F16;
    fn recip(): I16F16;
    fn lerp(other: I16F16, t: I16F16): I16F16;
    fn sqrt(): I16F16;
    fn trySqrt(): I16F16?;
    fn cbrt(): I16F16;
    fn exp(): I16F16;
    fn exp2(): I16F16;
    fn expM1(): I16F16;
    fn ln(): I16F16;
    fn ln1p(): I16F16;
    fn log2(): I16F16;
    fn log10(): I16F16;
    fn sin(): I16F16;
    fn cos(): I16F16;
    fn tan(): I16F16;
    fn asin(): I16F16;
    fn acos(): I16F16;
    fn atan(): I16F16;
    fn atan2(other: I16F16): I16F16;
    fn sinh(): I16F16;
    fn cosh(): I16F16;
    fn tanh(): I16F16;
    fn hypot(other: I16F16): I16F16;
    fn powf(n: I16F16): I16F16;
    fn powi(n: i32): I16F16;
    fn eq(other: I16F16): bool;
    fn lt(other: I16F16): bool;
    fn le(other: I16F16): bool;
    fn gt(other: I16F16): bool;
    fn ge(other: I16F16): bool;
    fn approxEq(other: I16F16, epsBits: i32): bool;
    fn toI32F32(): I32F32;
}

export class I32F32 {
    bits: i64,
    fn fromBits(bits: i64): I32F32;
    fn zero(): I32F32;
    fn one(): I32F32;
    fn delta(): I32F32;
    fn minValue(): I32F32;
    fn maxValue(): I32F32;
    fn fromInt(v: i32): I32F32;
    fn fromF32(v: f32): I32F32;
    fn fromF64(v: f64): I32F32;
    fn pi(): I32F32;
    fn twoPi(): I32F32;
    fn fracPi2(): I32F32;
    fn fracPi4(): I32F32;
    fn e(): I32F32;
    fn ln2(): I32F32;
    fn ln10(): I32F32;
    fn toBits(): i64;
    fn toInt(): i32;
    fn toF32(): f32;
    fn toF64(): f64;
    fn add(other: I32F32): I32F32;
    fn sub(other: I32F32): I32F32;
    fn saturatingAdd(other: I32F32): I32F32;
    fn saturatingSub(other: I32F32): I32F32;
    fn mul(other: I32F32): I32F32;
    fn div(other: I32F32): I32F32;
    fn rem(other: I32F32): I32F32;
    fn neg(): I32F32;
    fn abs(): I32F32;
    fn signum(): I32F32;
    fn isSignPositive(): bool;
    fn isSignNegative(): bool;
    fn copysign(sign: I32F32): I32F32;
    fn floor(): I32F32;
    fn ceil(): I32F32;
    fn round(): I32F32;
    fn trunc(): I32F32;
    fn fract(): I32F32;
    fn min(other: I32F32): I32F32;
    fn max(other: I32F32): I32F32;
    fn clamp(lo: I32F32, hi: I32F32): I32F32;
    fn mulAdd(a: I32F32, b: I32F32): I32F32;
    fn recip(): I32F32;
    fn lerp(other: I32F32, t: I32F32): I32F32;
    fn sqrt(): I32F32;
    fn trySqrt(): I32F32?;
    fn cbrt(): I32F32;
    fn exp(): I32F32;
    fn exp2(): I32F32;
    fn ln(): I32F32;
    fn log2(): I32F32;
    fn log10(): I32F32;
    fn sin(): I32F32;
    fn cos(): I32F32;
    fn tan(): I32F32;
    fn asin(): I32F32;
    fn acos(): I32F32;
    fn atan(): I32F32;
    fn atan2(other: I32F32): I32F32;
    fn sinh(): I32F32;
    fn cosh(): I32F32;
    fn tanh(): I32F32;
    fn hypot(other: I32F32): I32F32;
    fn powf(n: I32F32): I32F32;
    fn powi(n: i32): I32F32;
    fn eq(other: I32F32): bool;
    fn lt(other: I32F32): bool;
    fn le(other: I32F32): bool;
    fn gt(other: I32F32): bool;
    fn ge(other: I32F32): bool;
    fn toI16F16(): I16F16;
}

export class U16F16 {
    bits: u32,
    fn fromBits(bits: u32): U16F16;
    fn zero(): U16F16;
    fn one(): U16F16;
    fn delta(): U16F16;
    fn minValue(): U16F16;
    fn maxValue(): U16F16;
    fn fromInt(v: u16): U16F16;
    fn fromF32(v: f32): U16F16;
    fn fromF64(v: f64): U16F16;
    fn toBits(): u32;
    fn toInt(): u16;
    fn toF32(): f32;
    fn toF64(): f64;
    fn add(other: U16F16): U16F16;
    fn sub(other: U16F16): U16F16;
    fn saturatingAdd(other: U16F16): U16F16;
    fn saturatingSub(other: U16F16): U16F16;
    fn mul(other: U16F16): U16F16;
    fn div(other: U16F16): U16F16;
    fn rem(other: U16F16): U16F16;
    fn floor(): U16F16;
    fn ceil(): U16F16;
    fn round(): U16F16;
    fn trunc(): U16F16;
    fn fract(): U16F16;
    fn min(other: U16F16): U16F16;
    fn max(other: U16F16): U16F16;
    fn clamp(lo: U16F16, hi: U16F16): U16F16;
    fn recip(): U16F16;
    fn sqrt(): U16F16;
    fn eq(other: U16F16): bool;
    fn lt(other: U16F16): bool;
    fn le(other: U16F16): bool;
    fn gt(other: U16F16): bool;
    fn ge(other: U16F16): bool;
    fn toU32F32(): U32F32;
}

export class U32F32 {
    bits: u64,
    fn fromBits(bits: u64): U32F32;
    fn zero(): U32F32;
    fn one(): U32F32;
    fn delta(): U32F32;
    fn minValue(): U32F32;
    fn maxValue(): U32F32;
    fn fromInt(v: u32): U32F32;
    fn fromF32(v: f32): U32F32;
    fn fromF64(v: f64): U32F32;
    fn toBits(): u64;
    fn toInt(): u32;
    fn toF32(): f32;
    fn toF64(): f64;
    fn add(other: U32F32): U32F32;
    fn sub(other: U32F32): U32F32;
    fn saturatingAdd(other: U32F32): U32F32;
    fn saturatingSub(other: U32F32): U32F32;
    fn mul(other: U32F32): U32F32;
    fn div(other: U32F32): U32F32;
    fn rem(other: U32F32): U32F32;
    fn floor(): U32F32;
    fn ceil(): U32F32;
    fn round(): U32F32;
    fn trunc(): U32F32;
    fn fract(): U32F32;
    fn min(other: U32F32): U32F32;
    fn max(other: U32F32): U32F32;
    fn clamp(lo: U32F32, hi: U32F32): U32F32;
    fn recip(): U32F32;
    fn sqrt(): U32F32;
    fn eq(other: U32F32): bool;
    fn lt(other: U32F32): bool;
    fn le(other: U32F32): bool;
    fn gt(other: U32F32): bool;
    fn ge(other: U32F32): bool;
    fn toU16F16(): U16F16;
}

export class I8F8 {
    bits: i16,
    fn fromBits(bits: i16): I8F8;
    fn zero(): I8F8;
    fn one(): I8F8;
    fn delta(): I8F8;
    fn minValue(): I8F8;
    fn maxValue(): I8F8;
    fn fromInt(v: i8): I8F8;
    fn fromF32(v: f32): I8F8;
    fn fromF64(v: f64): I8F8;
    fn toBits(): i16;
    fn toInt(): i8;
    fn toF32(): f32;
    fn toF64(): f64;
    fn add(other: I8F8): I8F8;
    fn sub(other: I8F8): I8F8;
    fn saturatingAdd(other: I8F8): I8F8;
    fn saturatingSub(other: I8F8): I8F8;
    fn mul(other: I8F8): I8F8;
    fn div(other: I8F8): I8F8;
    fn neg(): I8F8;
    fn abs(): I8F8;
    fn signum(): I8F8;
    fn floor(): I8F8;
    fn ceil(): I8F8;
    fn trunc(): I8F8;
    fn fract(): I8F8;
    fn min(other: I8F8): I8F8;
    fn max(other: I8F8): I8F8;
    fn clamp(lo: I8F8, hi: I8F8): I8F8;
    fn sqrt(): I8F8;
    fn eq(other: I8F8): bool;
    fn lt(other: I8F8): bool;
    fn gt(other: I8F8): bool;
    fn toI16F16(): I16F16;
}

export class U8F8 {
    bits: u16,
    fn fromBits(bits: u16): U8F8;
    fn zero(): U8F8;
    fn one(): U8F8;
    fn delta(): U8F8;
    fn minValue(): U8F8;
    fn maxValue(): U8F8;
    fn fromInt(v: u8): U8F8;
    fn fromF32(v: f32): U8F8;
    fn fromF64(v: f64): U8F8;
    fn toBits(): u16;
    fn toInt(): u8;
    fn toF32(): f32;
    fn toF64(): f64;
    fn add(other: U8F8): U8F8;
    fn sub(other: U8F8): U8F8;
    fn saturatingAdd(other: U8F8): U8F8;
    fn saturatingSub(other: U8F8): U8F8;
    fn mul(other: U8F8): U8F8;
    fn div(other: U8F8): U8F8;
    fn floor(): U8F8;
    fn ceil(): U8F8;
    fn trunc(): U8F8;
    fn fract(): U8F8;
    fn min(other: U8F8): U8F8;
    fn max(other: U8F8): U8F8;
    fn clamp(lo: U8F8, hi: U8F8): U8F8;
    fn sqrt(): U8F8;
    fn eq(other: U8F8): bool;
    fn lt(other: U8F8): bool;
    fn gt(other: U8F8): bool;
    fn toU16F16(): U16F16;
}

export fn boolBitmask(b: bool): u64;
export fn boolAnd(b: bool): bool;
export fn boolOr(b: bool): bool;
export fn boolXor(b: bool): bool;
export fn boolAll(b: bool): bool;
export fn boolAny(b: bool): bool;
export fn boolNone(b: bool): bool;
export fn boolIfElseF32(cond: bool, ifVal: f32, elseVal: f32): f32;
export fn boolIfElseF64(cond: bool, ifVal: f64, elseVal: f64): f64;
export fn boolIfElseI32(cond: bool, ifVal: i32, elseVal: i32): i32;
export class SimdBool2 {
    lanes: [2]bool,
    fn splat(v: bool): SimdBool2;
    fn new(a: bool, b: bool): SimdBool2;
    fn fromBitmask(mask: u64): SimdBool2;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn andReduce(): bool;
    fn orReduce(): bool;
    fn xorReduce(): bool;
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn bitAnd(other: SimdBool2): SimdBool2;
    fn bitOr(other: SimdBool2): SimdBool2;
    fn bitXor(other: SimdBool2): SimdBool2;
    fn bitNot(): SimdBool2;
    fn eq(other: SimdBool2): bool;
    fn countOnes(): usize;
    fn firstTrue(): usize?;
    fn ifElseF32(ifVal: [2]f32, elseVal: [2]f32): [2]f32;
    fn ifElseF64(ifVal: [2]f64, elseVal: [2]f64): [2]f64;
    fn ifElse2F64(ifVal: [2]f64, elseIfMask: SimdBool2, elseIfVal: [2]f64, elseVal: [2]f64): [2]f64;
}

export class SimdBool4 {
    lanes: [4]bool,
    fn splat(v: bool): SimdBool4;
    fn new(a: bool, b: bool, c: bool, d: bool): SimdBool4;
    fn fromBitmask(mask: u64): SimdBool4;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn andReduce(): bool;
    fn orReduce(): bool;
    fn xorReduce(): bool;
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn bitAnd(other: SimdBool4): SimdBool4;
    fn bitOr(other: SimdBool4): SimdBool4;
    fn bitXor(other: SimdBool4): SimdBool4;
    fn bitNot(): SimdBool4;
    fn eq(other: SimdBool4): bool;
    fn countOnes(): usize;
    fn firstTrue(): usize?;
    fn ifElseF32(ifVal: [4]f32, elseVal: [4]f32): [4]f32;
    fn ifElseF64(ifVal: [4]f64, elseVal: [4]f64): [4]f64;
    fn ifElse2F32(ifVal: [4]f32, elseIfMask: SimdBool4, elseIfVal: [4]f32, elseVal: [4]f32): [4]f32;
    fn ifElse3F32(ifVal: [4]f32, elseIfMask1: SimdBool4, elseIfVal1: [4]f32, elseIfMask2: SimdBool4, elseIfVal2: [4]f32, elseVal: [4]f32): [4]f32;
}

export class SimdBool8 {
    lanes: [8]bool,
    fn splat(v: bool): SimdBool8;
    fn fromArray(arr: [8]bool): SimdBool8;
    fn fromBitmask(mask: u64): SimdBool8;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn andReduce(): bool;
    fn orReduce(): bool;
    fn xorReduce(): bool;
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn bitAnd(other: SimdBool8): SimdBool8;
    fn bitOr(other: SimdBool8): SimdBool8;
    fn bitXor(other: SimdBool8): SimdBool8;
    fn bitNot(): SimdBool8;
    fn eq(other: SimdBool8): bool;
    fn countOnes(): usize;
    fn firstTrue(): usize?;
    fn ifElseF32(ifVal: [8]f32, elseVal: [8]f32): [8]f32;
    fn ifElseF64(ifVal: [8]f64, elseVal: [8]f64): [8]f64;
}

export class SimdBool16 {
    lanes: [16]bool,
    fn splat(v: bool): SimdBool16;
    fn fromBitmask(mask: u64): SimdBool16;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn andReduce(): bool;
    fn orReduce(): bool;
    fn xorReduce(): bool;
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn bitAnd(other: SimdBool16): SimdBool16;
    fn bitOr(other: SimdBool16): SimdBool16;
    fn bitXor(other: SimdBool16): SimdBool16;
    fn bitNot(): SimdBool16;
    fn countOnes(): usize;
    fn firstTrue(): usize?;
}

export fn simdSplatF32(v: f32): f32;
export fn simdExtractF32(v: f32, i: usize): f32;
export fn simdReplaceF32(dst: &mut f32, i: usize, v: f32);
export fn simdSelectF32(a: f32, cond: bool, b: f32): f32;
export fn simdSplatF64(v: f64): f64;
export fn simdExtractF64(v: f64, i: usize): f64;
export fn simdReplaceF64(dst: &mut f64, i: usize, v: f64);
export fn simdSelectF64(a: f64, cond: bool, b: f64): f64;
export fn simdGtF32(a: f32, b: f32): bool;
export fn simdLtF32(a: f32, b: f32): bool;
export fn simdMinF32(a: f32, b: f32): f32;
export fn simdMaxF32(a: f32, b: f32): f32;
export fn simdClampF32(x: f32, lo: f32, hi: f32): f32;
export fn simdGtF64(a: f64, b: f64): bool;
export fn simdLtF64(a: f64, b: f64): bool;
export fn simdMinF64(a: f64, b: f64): f64;
export fn simdMaxF64(a: f64, b: f64): f64;
export fn simdClampF64(x: f64, lo: f64, hi: f64): f64;
export fn simdAbsF32(x: f32): f32;
export fn simdAbsSubF32(a: f32, b: f32): f32;
export fn simdSignumF32(x: f32): f32;
export fn simdAbsF64(x: f64): f64;
export fn simdAbsSubF64(a: f64, b: f64): f64;
export fn simdSignumF64(x: f64): f64;
export fn simdCopysignF64(x: f64, sign: f64): f64;
export fn simdAtan2F64(y: f64, x: f64): f64;
export class SimdOptionF32 {
    val: f32,
    mask: bool,
    fn new(val: f32, mask: bool): SimdOptionF32;
    fn option(): f32?;
    fn simdUnwrap(): f32;
    fn simdUnwrapOr(fallback: f32): f32;
}

export class SimdOptionF64 {
    val: f64,
    mask: bool,
    fn new(val: f64, mask: bool): SimdOptionF64;
    fn option(): f64?;
    fn simdUnwrap(): f64;
    fn simdUnwrapOr(fallback: f64): f64;
}

export class SimdOptionF32x4 {
    val: [4]f32,
    mask: SimdBool4,
    fn new(val: [4]f32, mask: SimdBool4): SimdOptionF32x4;
    fn option(): [4]f32?;
    fn simdUnwrap(): [4]f32;
    fn simdUnwrapOr(fallback: [4]f32): [4]f32;
}

export class SimdOptionF64x2 {
    val: [2]f64,
    mask: SimdBool2,
    fn new(val: [2]f64, mask: SimdBool2): SimdOptionF64x2;
    fn option(): [2]f64?;
    fn simdUnwrap(): [2]f64;
    fn simdUnwrapOr(fallback: [2]f64): [2]f64;
}

export class SimdOptionF64x4 {
    val: [4]f64,
    mask: SimdBool4,
    fn new(val: [4]f64, mask: SimdBool4): SimdOptionF64x4;
    fn option(): [4]f64?;
    fn simdUnwrap(): [4]f64;
    fn simdUnwrapOr(fallback: [4]f64): [4]f64;
}

export class SimdOptionF32x8 {
    val: [8]f32,
    mask: SimdBool8,
    fn new(val: [8]f32, mask: SimdBool8): SimdOptionF32x8;
    fn option(): [8]f32?;
    fn simdUnwrap(): [8]f32;
    fn simdUnwrapOr(fallback: [8]f32): [8]f32;
}

export class AutoF32x2 {
    lanes: [2]f32,
    fn splat(v: f32): AutoF32x2;
    fn new(a: f32, b: f32): AutoF32x2;
    fn fromArray(arr: [2]f32): AutoF32x2;
    fn zero(): AutoF32x2;
    fn one(): AutoF32x2;
    fn simdPi(): AutoF32x2;
    fn simdTwoPi(): AutoF32x2;
    fn simdFracPi2(): AutoF32x2;
    fn simdFracPi4(): AutoF32x2;
    fn simdE(): AutoF32x2;
    fn simdLn2(): AutoF32x2;
    fn simdDefaultEpsilon(): AutoF32x2;
    fn toArray(): [2]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: SimdBool2, other: AutoF32x2): AutoF32x2;
    fn add(other: AutoF32x2): AutoF32x2;
    fn sub(other: AutoF32x2): AutoF32x2;
    fn mul(other: AutoF32x2): AutoF32x2;
    fn div(other: AutoF32x2): AutoF32x2;
    fn neg(): AutoF32x2;
    fn mulAdd(a: AutoF32x2, b: AutoF32x2): AutoF32x2;
    fn simdGt(other: AutoF32x2): SimdBool2;
    fn simdLt(other: AutoF32x2): SimdBool2;
    fn simdGe(other: AutoF32x2): SimdBool2;
    fn simdLe(other: AutoF32x2): SimdBool2;
    fn simdEq(other: AutoF32x2): SimdBool2;
    fn simdNe(other: AutoF32x2): SimdBool2;
    fn simdMin(other: AutoF32x2): AutoF32x2;
    fn simdMax(other: AutoF32x2): AutoF32x2;
    fn simdClamp(lo: AutoF32x2, hi: AutoF32x2): AutoF32x2;
    fn simdHorizontalMin(): f32;
    fn simdHorizontalMax(): f32;
    fn horizontalSum(): f32;
    fn horizontalProduct(): f32;
    fn dot(other: AutoF32x2): f32;
    fn simdAbs(): AutoF32x2;
    fn simdSignum(): AutoF32x2;
    fn simdCopysign(sign: AutoF32x2): AutoF32x2;
    fn simdFloor(): AutoF32x2;
    fn simdCeil(): AutoF32x2;
    fn simdRound(): AutoF32x2;
    fn simdTrunc(): AutoF32x2;
    fn simdFract(): AutoF32x2;
    fn simdRecip(): AutoF32x2;
    fn simdSqrt(): AutoF32x2;
    fn simdCbrt(): AutoF32x2;
    fn simdExp(): AutoF32x2;
    fn simdLn(): AutoF32x2;
    fn simdSin(): AutoF32x2;
    fn simdCos(): AutoF32x2;
    fn simdTan(): AutoF32x2;
    fn simdAtan2(other: AutoF32x2): AutoF32x2;
    fn simdHypot(other: AutoF32x2): AutoF32x2;
    fn approxEq(other: AutoF32x2, eps: f32): bool;
}

export class AutoF32x4 {
    lanes: [4]f32,
    fn splat(v: f32): AutoF32x4;
    fn new(a: f32, b: f32, c: f32, d: f32): AutoF32x4;
    fn fromArray(arr: [4]f32): AutoF32x4;
    fn zero(): AutoF32x4;
    fn one(): AutoF32x4;
    fn simdPi(): AutoF32x4;
    fn simdTwoPi(): AutoF32x4;
    fn simdFracPi2(): AutoF32x4;
    fn simdFracPi4(): AutoF32x4;
    fn simdE(): AutoF32x4;
    fn simdLn2(): AutoF32x4;
    fn simdLn10(): AutoF32x4;
    fn simdDefaultEpsilon(): AutoF32x4;
    fn toArray(): [4]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: SimdBool4, other: AutoF32x4): AutoF32x4;
    fn add(other: AutoF32x4): AutoF32x4;
    fn sub(other: AutoF32x4): AutoF32x4;
    fn mul(other: AutoF32x4): AutoF32x4;
    fn div(other: AutoF32x4): AutoF32x4;
    fn neg(): AutoF32x4;
    fn mulAdd(a: AutoF32x4, b: AutoF32x4): AutoF32x4;
    fn simdGt(other: AutoF32x4): SimdBool4;
    fn simdLt(other: AutoF32x4): SimdBool4;
    fn simdGe(other: AutoF32x4): SimdBool4;
    fn simdLe(other: AutoF32x4): SimdBool4;
    fn simdEq(other: AutoF32x4): SimdBool4;
    fn simdNe(other: AutoF32x4): SimdBool4;
    fn simdMin(other: AutoF32x4): AutoF32x4;
    fn simdMax(other: AutoF32x4): AutoF32x4;
    fn simdClamp(lo: AutoF32x4, hi: AutoF32x4): AutoF32x4;
    fn simdHorizontalMin(): f32;
    fn simdHorizontalMax(): f32;
    fn horizontalSum(): f32;
    fn horizontalProduct(): f32;
    fn dot(other: AutoF32x4): f32;
    fn simdAbs(): AutoF32x4;
    fn simdAbsSub(other: AutoF32x4): AutoF32x4;
    fn simdSignum(): AutoF32x4;
    fn isSimdPositive(): SimdBool4;
    fn isSimdNegative(): SimdBool4;
    fn simdCopysign(sign: AutoF32x4): AutoF32x4;
    fn simdFloor(): AutoF32x4;
    fn simdCeil(): AutoF32x4;
    fn simdRound(): AutoF32x4;
    fn simdTrunc(): AutoF32x4;
    fn simdFract(): AutoF32x4;
    fn simdRecip(): AutoF32x4;
    fn simdSqrt(): AutoF32x4;
    fn simdCbrt(): AutoF32x4;
    fn simdExp(): AutoF32x4;
    fn simdExp2(): AutoF32x4;
    fn simdExpM1(): AutoF32x4;
    fn simdLn(): AutoF32x4;
    fn simdLn1p(): AutoF32x4;
    fn simdLog(base: f32): AutoF32x4;
    fn simdLog2(): AutoF32x4;
    fn simdLog10(): AutoF32x4;
    fn simdPowi(n: i32): AutoF32x4;
    fn simdPowf(n: AutoF32x4): AutoF32x4;
    fn simdSin(): AutoF32x4;
    fn simdCos(): AutoF32x4;
    fn simdTan(): AutoF32x4;
    fn simdAsin(): AutoF32x4;
    fn simdAcos(): AutoF32x4;
    fn simdAtan(): AutoF32x4;
    fn simdAtan2(other: AutoF32x4): AutoF32x4;
    fn simdSinh(): AutoF32x4;
    fn simdCosh(): AutoF32x4;
    fn simdTanh(): AutoF32x4;
    fn simdAsinh(): AutoF32x4;
    fn simdAcosh(): AutoF32x4;
    fn simdAtanh(): AutoF32x4;
    fn simdSinc(): AutoF32x4;
    fn simdHypot(other: AutoF32x4): AutoF32x4;
    fn approxEq(other: AutoF32x4, eps: f32): bool;
}

export class AutoF32x8 {
    lanes: [8]f32,
    fn splat(v: f32): AutoF32x8;
    fn fromArray(arr: [8]f32): AutoF32x8;
    fn zero(): AutoF32x8;
    fn one(): AutoF32x8;
    fn simdPi(): AutoF32x8;
    fn simdE(): AutoF32x8;
    fn toArray(): [8]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: SimdBool8, other: AutoF32x8): AutoF32x8;
    fn add(other: AutoF32x8): AutoF32x8;
    fn sub(other: AutoF32x8): AutoF32x8;
    fn mul(other: AutoF32x8): AutoF32x8;
    fn div(other: AutoF32x8): AutoF32x8;
    fn neg(): AutoF32x8;
    fn mulAdd(a: AutoF32x8, b: AutoF32x8): AutoF32x8;
    fn simdGt(other: AutoF32x8): SimdBool8;
    fn simdLt(other: AutoF32x8): SimdBool8;
    fn simdGe(other: AutoF32x8): SimdBool8;
    fn simdLe(other: AutoF32x8): SimdBool8;
    fn simdEq(other: AutoF32x8): SimdBool8;
    fn simdMin(other: AutoF32x8): AutoF32x8;
    fn simdMax(other: AutoF32x8): AutoF32x8;
    fn simdClamp(lo: AutoF32x8, hi: AutoF32x8): AutoF32x8;
    fn simdHorizontalMin(): f32;
    fn simdHorizontalMax(): f32;
    fn horizontalSum(): f32;
    fn dot(other: AutoF32x8): f32;
    fn simdAbs(): AutoF32x8;
    fn simdSqrt(): AutoF32x8;
    fn simdExp(): AutoF32x8;
    fn simdLn(): AutoF32x8;
    fn simdSin(): AutoF32x8;
    fn simdCos(): AutoF32x8;
    fn approxEq(other: AutoF32x8, eps: f32): bool;
}

export class AutoF64x2 {
    lanes: [2]f64,
    fn splat(v: f64): AutoF64x2;
    fn new(a: f64, b: f64): AutoF64x2;
    fn fromArray(arr: [2]f64): AutoF64x2;
    fn zero(): AutoF64x2;
    fn one(): AutoF64x2;
    fn simdPi(): AutoF64x2;
    fn simdTwoPi(): AutoF64x2;
    fn simdFracPi2(): AutoF64x2;
    fn simdFracPi4(): AutoF64x2;
    fn simdE(): AutoF64x2;
    fn simdLn2(): AutoF64x2;
    fn simdLn10(): AutoF64x2;
    fn simdDefaultEpsilon(): AutoF64x2;
    fn toArray(): [2]f64;
    fn extract(i: usize): f64;
    fn replace(_: auto, i: usize, v: f64);
    fn select(cond: SimdBool2, other: AutoF64x2): AutoF64x2;
    fn add(other: AutoF64x2): AutoF64x2;
    fn sub(other: AutoF64x2): AutoF64x2;
    fn mul(other: AutoF64x2): AutoF64x2;
    fn div(other: AutoF64x2): AutoF64x2;
    fn neg(): AutoF64x2;
    fn mulAdd(a: AutoF64x2, b: AutoF64x2): AutoF64x2;
    fn simdGt(other: AutoF64x2): SimdBool2;
    fn simdLt(other: AutoF64x2): SimdBool2;
    fn simdGe(other: AutoF64x2): SimdBool2;
    fn simdLe(other: AutoF64x2): SimdBool2;
    fn simdEq(other: AutoF64x2): SimdBool2;
    fn simdNe(other: AutoF64x2): SimdBool2;
    fn simdMin(other: AutoF64x2): AutoF64x2;
    fn simdMax(other: AutoF64x2): AutoF64x2;
    fn simdClamp(lo: AutoF64x2, hi: AutoF64x2): AutoF64x2;
    fn simdHorizontalMin(): f64;
    fn simdHorizontalMax(): f64;
    fn horizontalSum(): f64;
    fn horizontalProduct(): f64;
    fn dot(other: AutoF64x2): f64;
    fn simdAbs(): AutoF64x2;
    fn simdSignum(): AutoF64x2;
    fn simdCopysign(sign: AutoF64x2): AutoF64x2;
    fn simdFloor(): AutoF64x2;
    fn simdCeil(): AutoF64x2;
    fn simdRound(): AutoF64x2;
    fn simdTrunc(): AutoF64x2;
    fn simdFract(): AutoF64x2;
    fn simdRecip(): AutoF64x2;
    fn simdSqrt(): AutoF64x2;
    fn simdCbrt(): AutoF64x2;
    fn simdExp(): AutoF64x2;
    fn simdExp2(): AutoF64x2;
    fn simdLn(): AutoF64x2;
    fn simdLog2(): AutoF64x2;
    fn simdLog10(): AutoF64x2;
    fn simdPowi(n: i32): AutoF64x2;
    fn simdPowf(n: AutoF64x2): AutoF64x2;
    fn simdSin(): AutoF64x2;
    fn simdCos(): AutoF64x2;
    fn simdTan(): AutoF64x2;
    fn simdAtan2(other: AutoF64x2): AutoF64x2;
    fn simdSinh(): AutoF64x2;
    fn simdCosh(): AutoF64x2;
    fn simdTanh(): AutoF64x2;
    fn simdHypot(other: AutoF64x2): AutoF64x2;
    fn approxEq(other: AutoF64x2, eps: f64): bool;
}

export class AutoF64x4 {
    lanes: [4]f64,
    fn splat(v: f64): AutoF64x4;
    fn new(a: f64, b: f64, c: f64, d: f64): AutoF64x4;
    fn fromArray(arr: [4]f64): AutoF64x4;
    fn zero(): AutoF64x4;
    fn one(): AutoF64x4;
    fn simdPi(): AutoF64x4;
    fn simdTwoPi(): AutoF64x4;
    fn simdE(): AutoF64x4;
    fn simdLn2(): AutoF64x4;
    fn simdDefaultEpsilon(): AutoF64x4;
    fn toArray(): [4]f64;
    fn extract(i: usize): f64;
    fn replace(_: auto, i: usize, v: f64);
    fn select(cond: SimdBool4, other: AutoF64x4): AutoF64x4;
    fn add(other: AutoF64x4): AutoF64x4;
    fn sub(other: AutoF64x4): AutoF64x4;
    fn mul(other: AutoF64x4): AutoF64x4;
    fn div(other: AutoF64x4): AutoF64x4;
    fn neg(): AutoF64x4;
    fn mulAdd(a: AutoF64x4, b: AutoF64x4): AutoF64x4;
    fn simdGt(other: AutoF64x4): SimdBool4;
    fn simdLt(other: AutoF64x4): SimdBool4;
    fn simdGe(other: AutoF64x4): SimdBool4;
    fn simdLe(other: AutoF64x4): SimdBool4;
    fn simdEq(other: AutoF64x4): SimdBool4;
    fn simdMin(other: AutoF64x4): AutoF64x4;
    fn simdMax(other: AutoF64x4): AutoF64x4;
    fn simdClamp(lo: AutoF64x4, hi: AutoF64x4): AutoF64x4;
    fn simdHorizontalMin(): f64;
    fn simdHorizontalMax(): f64;
    fn horizontalSum(): f64;
    fn horizontalProduct(): f64;
    fn dot(other: AutoF64x4): f64;
    fn simdAbs(): AutoF64x4;
    fn simdSignum(): AutoF64x4;
    fn simdCopysign(sign: AutoF64x4): AutoF64x4;
    fn simdFloor(): AutoF64x4;
    fn simdCeil(): AutoF64x4;
    fn simdRound(): AutoF64x4;
    fn simdTrunc(): AutoF64x4;
    fn simdFract(): AutoF64x4;
    fn simdRecip(): AutoF64x4;
    fn simdSqrt(): AutoF64x4;
    fn simdCbrt(): AutoF64x4;
    fn simdExp(): AutoF64x4;
    fn simdExp2(): AutoF64x4;
    fn simdExpM1(): AutoF64x4;
    fn simdLn(): AutoF64x4;
    fn simdLn1p(): AutoF64x4;
    fn simdLog(base: f64): AutoF64x4;
    fn simdLog2(): AutoF64x4;
    fn simdLog10(): AutoF64x4;
    fn simdPowi(n: i32): AutoF64x4;
    fn simdPowf(n: AutoF64x4): AutoF64x4;
    fn simdSin(): AutoF64x4;
    fn simdCos(): AutoF64x4;
    fn simdTan(): AutoF64x4;
    fn simdAsin(): AutoF64x4;
    fn simdAcos(): AutoF64x4;
    fn simdAtan(): AutoF64x4;
    fn simdAtan2(other: AutoF64x4): AutoF64x4;
    fn simdSinh(): AutoF64x4;
    fn simdCosh(): AutoF64x4;
    fn simdTanh(): AutoF64x4;
    fn simdAsinh(): AutoF64x4;
    fn simdAcosh(): AutoF64x4;
    fn simdAtanh(): AutoF64x4;
    fn simdSinc(): AutoF64x4;
    fn simdHypot(other: AutoF64x4): AutoF64x4;
    fn approxEq(other: AutoF64x4, eps: f64): bool;
}

export class AutoI32x4 {
    lanes: [4]i32,
    fn splat(v: i32): AutoI32x4;
    fn new(a: i32, b: i32, c: i32, d: i32): AutoI32x4;
    fn fromArray(arr: [4]i32): AutoI32x4;
    fn zero(): AutoI32x4;
    fn one(): AutoI32x4;
    fn toArray(): [4]i32;
    fn extract(i: usize): i32;
    fn replace(_: auto, i: usize, v: i32);
    fn select(cond: SimdBool4, other: AutoI32x4): AutoI32x4;
    fn add(other: AutoI32x4): AutoI32x4;
    fn sub(other: AutoI32x4): AutoI32x4;
    fn mul(other: AutoI32x4): AutoI32x4;
    fn neg(): AutoI32x4;
    fn bitAnd(other: AutoI32x4): AutoI32x4;
    fn bitOr(other: AutoI32x4): AutoI32x4;
    fn bitXor(other: AutoI32x4): AutoI32x4;
    fn simdAbs(): AutoI32x4;
    fn simdGt(other: AutoI32x4): SimdBool4;
    fn simdLt(other: AutoI32x4): SimdBool4;
    fn simdEq(other: AutoI32x4): SimdBool4;
    fn simdMin(other: AutoI32x4): AutoI32x4;
    fn simdMax(other: AutoI32x4): AutoI32x4;
    fn horizontalSum(): i32;
    fn simdHorizontalMin(): i32;
    fn simdHorizontalMax(): i32;
}

export class AutoU32x4 {
    lanes: [4]u32,
    fn splat(v: u32): AutoU32x4;
    fn new(a: u32, b: u32, c: u32, d: u32): AutoU32x4;
    fn fromArray(arr: [4]u32): AutoU32x4;
    fn zero(): AutoU32x4;
    fn one(): AutoU32x4;
    fn extract(i: usize): u32;
    fn replace(_: auto, i: usize, v: u32);
    fn select(cond: SimdBool4, other: AutoU32x4): AutoU32x4;
    fn add(other: AutoU32x4): AutoU32x4;
    fn sub(other: AutoU32x4): AutoU32x4;
    fn mul(other: AutoU32x4): AutoU32x4;
    fn bitAnd(other: AutoU32x4): AutoU32x4;
    fn bitOr(other: AutoU32x4): AutoU32x4;
    fn bitXor(other: AutoU32x4): AutoU32x4;
    fn simdEq(other: AutoU32x4): SimdBool4;
    fn horizontalSum(): u32;
}

export class AutoI64x2 {
    lanes: [2]i64,
    fn splat(v: i64): AutoI64x2;
    fn new(a: i64, b: i64): AutoI64x2;
    fn extract(i: usize): i64;
    fn replace(_: auto, i: usize, v: i64);
    fn add(other: AutoI64x2): AutoI64x2;
    fn sub(other: AutoI64x2): AutoI64x2;
    fn mul(other: AutoI64x2): AutoI64x2;
    fn simdEq(other: AutoI64x2): SimdBool2;
    fn horizontalSum(): i64;
}

export class WideBoolF32x4 {
    lanes: [4]bool,
    fn splat(v: bool): WideBoolF32x4;
    fn new(a: bool, b: bool, c: bool, d: bool): WideBoolF32x4;
    fn fromBitmask(mask: u64): WideBoolF32x4;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn andReduce(): bool;
    fn orReduce(): bool;
    fn xorReduce(): bool;
    fn bitAnd(other: WideBoolF32x4): WideBoolF32x4;
    fn bitOr(other: WideBoolF32x4): WideBoolF32x4;
    fn bitXor(other: WideBoolF32x4): WideBoolF32x4;
    fn bitNot(): WideBoolF32x4;
    fn ifElse(ifVal: WideF32x4, elseVal: WideF32x4): WideF32x4;
}

export class WideBoolF32x8 {
    lanes: [8]bool,
    fn splat(v: bool): WideBoolF32x8;
    fn fromArray(arr: [8]bool): WideBoolF32x8;
    fn fromBitmask(mask: u64): WideBoolF32x8;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn bitAnd(other: WideBoolF32x8): WideBoolF32x8;
    fn bitOr(other: WideBoolF32x8): WideBoolF32x8;
    fn bitXor(other: WideBoolF32x8): WideBoolF32x8;
    fn bitNot(): WideBoolF32x8;
    fn ifElse(ifVal: WideF32x8, elseVal: WideF32x8): WideF32x8;
}

export class WideBoolF64x2 {
    lanes: [2]bool,
    fn splat(v: bool): WideBoolF64x2;
    fn new(a: bool, b: bool): WideBoolF64x2;
    fn fromBitmask(mask: u64): WideBoolF64x2;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn bitAnd(other: WideBoolF64x2): WideBoolF64x2;
    fn bitOr(other: WideBoolF64x2): WideBoolF64x2;
    fn bitXor(other: WideBoolF64x2): WideBoolF64x2;
    fn bitNot(): WideBoolF64x2;
    fn ifElse(ifVal: WideF64x2, elseVal: WideF64x2): WideF64x2;
}

export class WideBoolF64x4 {
    lanes: [4]bool,
    fn splat(v: bool): WideBoolF64x4;
    fn new(a: bool, b: bool, c: bool, d: bool): WideBoolF64x4;
    fn fromBitmask(mask: u64): WideBoolF64x4;
    fn bitmask(): u64;
    fn extract(i: usize): bool;
    fn replace(_: auto, i: usize, v: bool);
    fn all(): bool;
    fn any(): bool;
    fn none(): bool;
    fn bitAnd(other: WideBoolF64x4): WideBoolF64x4;
    fn bitOr(other: WideBoolF64x4): WideBoolF64x4;
    fn bitXor(other: WideBoolF64x4): WideBoolF64x4;
    fn bitNot(): WideBoolF64x4;
    fn ifElse(ifVal: WideF64x4, elseVal: WideF64x4): WideF64x4;
}

export class WideF32x4 {
    lanes: [4]f32,
    fn splat(v: f32): WideF32x4;
    fn new(a: f32, b: f32, c: f32, d: f32): WideF32x4;
    fn fromArray(arr: [4]f32): WideF32x4;
    fn zero(): WideF32x4;
    fn one(): WideF32x4;
    fn simdPi(): WideF32x4;
    fn simdTwoPi(): WideF32x4;
    fn simdFracPi2(): WideF32x4;
    fn simdFracPi3(): WideF32x4;
    fn simdFracPi4(): WideF32x4;
    fn simdFracPi6(): WideF32x4;
    fn simdFracPi8(): WideF32x4;
    fn simdFrac1Pi(): WideF32x4;
    fn simdFrac2Pi(): WideF32x4;
    fn simdFrac2SqrtPi(): WideF32x4;
    fn simdE(): WideF32x4;
    fn simdLog2E(): WideF32x4;
    fn simdLog10E(): WideF32x4;
    fn simdLn2(): WideF32x4;
    fn simdLn10(): WideF32x4;
    fn simdDefaultEpsilon(): WideF32x4;
    fn toArray(): [4]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: WideBoolF32x4, other: WideF32x4): WideF32x4;
    fn add(other: WideF32x4): WideF32x4;
    fn sub(other: WideF32x4): WideF32x4;
    fn mul(other: WideF32x4): WideF32x4;
    fn div(other: WideF32x4): WideF32x4;
    fn neg(): WideF32x4;
    fn mulAdd(a: WideF32x4, b: WideF32x4): WideF32x4;
    fn simdGt(other: WideF32x4): WideBoolF32x4;
    fn simdLt(other: WideF32x4): WideBoolF32x4;
    fn simdGe(other: WideF32x4): WideBoolF32x4;
    fn simdLe(other: WideF32x4): WideBoolF32x4;
    fn simdEq(other: WideF32x4): WideBoolF32x4;
    fn simdNe(other: WideF32x4): WideBoolF32x4;
    fn simdMin(other: WideF32x4): WideF32x4;
    fn simdMax(other: WideF32x4): WideF32x4;
    fn simdClamp(lo: WideF32x4, hi: WideF32x4): WideF32x4;
    fn simdHorizontalMin(): f32;
    fn simdHorizontalMax(): f32;
    fn horizontalSum(): f32;
    fn horizontalProduct(): f32;
    fn dot(other: WideF32x4): f32;
    fn simdAbs(): WideF32x4;
    fn simdAbsSub(other: WideF32x4): WideF32x4;
    fn simdSignum(): WideF32x4;
    fn isSimdPositive(): WideBoolF32x4;
    fn isSimdNegative(): WideBoolF32x4;
    fn simdCopysign(sign: WideF32x4): WideF32x4;
    fn simdFloor(): WideF32x4;
    fn simdCeil(): WideF32x4;
    fn simdRound(): WideF32x4;
    fn simdTrunc(): WideF32x4;
    fn simdFract(): WideF32x4;
    fn simdRecip(): WideF32x4;
    fn simdSqrt(): WideF32x4;
    fn simdCbrt(): WideF32x4;
    fn simdExp(): WideF32x4;
    fn simdExp2(): WideF32x4;
    fn simdExpM1(): WideF32x4;
    fn simdLn(): WideF32x4;
    fn simdLn1p(): WideF32x4;
    fn simdLog(base: f32): WideF32x4;
    fn simdLog2(): WideF32x4;
    fn simdLog10(): WideF32x4;
    fn simdPowi(n: i32): WideF32x4;
    fn simdPowf(n: WideF32x4): WideF32x4;
    fn simdSin(): WideF32x4;
    fn simdCos(): WideF32x4;
    fn simdTan(): WideF32x4;
    fn simdAsin(): WideF32x4;
    fn simdAcos(): WideF32x4;
    fn simdAtan(): WideF32x4;
    fn simdAtan2(other: WideF32x4): WideF32x4;
    fn simdSinh(): WideF32x4;
    fn simdCosh(): WideF32x4;
    fn simdTanh(): WideF32x4;
    fn simdAsinh(): WideF32x4;
    fn simdAcosh(): WideF32x4;
    fn simdAtanh(): WideF32x4;
    fn simdSinc(): WideF32x4;
    fn simdHypot(other: WideF32x4): WideF32x4;
    fn approxEq(other: WideF32x4, eps: f32): bool;
}

export class WideF32x8 {
    lanes: [8]f32,
    fn splat(v: f32): WideF32x8;
    fn fromArray(arr: [8]f32): WideF32x8;
    fn zero(): WideF32x8;
    fn one(): WideF32x8;
    fn simdPi(): WideF32x8;
    fn simdE(): WideF32x8;
    fn toArray(): [8]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: WideBoolF32x8, other: WideF32x8): WideF32x8;
    fn add(other: WideF32x8): WideF32x8;
    fn sub(other: WideF32x8): WideF32x8;
    fn mul(other: WideF32x8): WideF32x8;
    fn div(other: WideF32x8): WideF32x8;
    fn neg(): WideF32x8;
    fn mulAdd(a: WideF32x8, b: WideF32x8): WideF32x8;
    fn horizontalSum(): f32;
    fn dot(other: WideF32x8): f32;
    fn simdGt(other: WideF32x8): WideBoolF32x8;
    fn simdLt(other: WideF32x8): WideBoolF32x8;
    fn simdMin(other: WideF32x8): WideF32x8;
    fn simdMax(other: WideF32x8): WideF32x8;
    fn simdAbs(): WideF32x8;
    fn simdSqrt(): WideF32x8;
    fn simdExp(): WideF32x8;
    fn simdLn(): WideF32x8;
    fn simdSin(): WideF32x8;
    fn simdCos(): WideF32x8;
    fn approxEq(other: WideF32x8, eps: f32): bool;
}

export class WideF64x2 {
    lanes: [2]f64,
    fn splat(v: f64): WideF64x2;
    fn new(a: f64, b: f64): WideF64x2;
    fn fromArray(arr: [2]f64): WideF64x2;
    fn zero(): WideF64x2;
    fn one(): WideF64x2;
    fn simdPi(): WideF64x2;
    fn simdTwoPi(): WideF64x2;
    fn simdFracPi2(): WideF64x2;
    fn simdE(): WideF64x2;
    fn simdLn2(): WideF64x2;
    fn simdDefaultEpsilon(): WideF64x2;
    fn toArray(): [2]f64;
    fn extract(i: usize): f64;
    fn replace(_: auto, i: usize, v: f64);
    fn select(cond: WideBoolF64x2, other: WideF64x2): WideF64x2;
    fn add(other: WideF64x2): WideF64x2;
    fn sub(other: WideF64x2): WideF64x2;
    fn mul(other: WideF64x2): WideF64x2;
    fn div(other: WideF64x2): WideF64x2;
    fn neg(): WideF64x2;
    fn mulAdd(a: WideF64x2, b: WideF64x2): WideF64x2;
    fn simdGt(other: WideF64x2): WideBoolF64x2;
    fn simdLt(other: WideF64x2): WideBoolF64x2;
    fn simdGe(other: WideF64x2): WideBoolF64x2;
    fn simdLe(other: WideF64x2): WideBoolF64x2;
    fn simdEq(other: WideF64x2): WideBoolF64x2;
    fn simdMin(other: WideF64x2): WideF64x2;
    fn simdMax(other: WideF64x2): WideF64x2;
    fn simdClamp(lo: WideF64x2, hi: WideF64x2): WideF64x2;
    fn horizontalSum(): f64;
    fn dot(other: WideF64x2): f64;
    fn simdAbs(): WideF64x2;
    fn simdFloor(): WideF64x2;
    fn simdCeil(): WideF64x2;
    fn simdRound(): WideF64x2;
    fn simdTrunc(): WideF64x2;
    fn simdFract(): WideF64x2;
    fn simdRecip(): WideF64x2;
    fn simdSqrt(): WideF64x2;
    fn simdExp(): WideF64x2;
    fn simdLn(): WideF64x2;
    fn simdSin(): WideF64x2;
    fn simdCos(): WideF64x2;
    fn simdTan(): WideF64x2;
    fn simdSinh(): WideF64x2;
    fn simdCosh(): WideF64x2;
    fn simdTanh(): WideF64x2;
    fn simdAtan2(other: WideF64x2): WideF64x2;
    fn simdHypot(other: WideF64x2): WideF64x2;
    fn simdCopysign(sign: WideF64x2): WideF64x2;
    fn simdPowf(n: WideF64x2): WideF64x2;
    fn approxEq(other: WideF64x2, eps: f64): bool;
}

export class WideF64x4 {
    lanes: [4]f64,
    fn splat(v: f64): WideF64x4;
    fn new(a: f64, b: f64, c: f64, d: f64): WideF64x4;
    fn fromArray(arr: [4]f64): WideF64x4;
    fn zero(): WideF64x4;
    fn one(): WideF64x4;
    fn simdPi(): WideF64x4;
    fn simdTwoPi(): WideF64x4;
    fn simdFracPi2(): WideF64x4;
    fn simdFracPi3(): WideF64x4;
    fn simdFracPi4(): WideF64x4;
    fn simdFracPi6(): WideF64x4;
    fn simdFracPi8(): WideF64x4;
    fn simdFrac1Pi(): WideF64x4;
    fn simdFrac2Pi(): WideF64x4;
    fn simdFrac2SqrtPi(): WideF64x4;
    fn simdE(): WideF64x4;
    fn simdLog2E(): WideF64x4;
    fn simdLog10E(): WideF64x4;
    fn simdLn2(): WideF64x4;
    fn simdLn10(): WideF64x4;
    fn simdDefaultEpsilon(): WideF64x4;
    fn toArray(): [4]f64;
    fn extract(i: usize): f64;
    fn replace(_: auto, i: usize, v: f64);
    fn select(cond: WideBoolF64x4, other: WideF64x4): WideF64x4;
    fn add(other: WideF64x4): WideF64x4;
    fn sub(other: WideF64x4): WideF64x4;
    fn mul(other: WideF64x4): WideF64x4;
    fn div(other: WideF64x4): WideF64x4;
    fn neg(): WideF64x4;
    fn mulAdd(a: WideF64x4, b: WideF64x4): WideF64x4;
    fn simdGt(other: WideF64x4): WideBoolF64x4;
    fn simdLt(other: WideF64x4): WideBoolF64x4;
    fn simdGe(other: WideF64x4): WideBoolF64x4;
    fn simdLe(other: WideF64x4): WideBoolF64x4;
    fn simdEq(other: WideF64x4): WideBoolF64x4;
    fn simdMin(other: WideF64x4): WideF64x4;
    fn simdMax(other: WideF64x4): WideF64x4;
    fn simdClamp(lo: WideF64x4, hi: WideF64x4): WideF64x4;
    fn simdHorizontalMin(): f64;
    fn simdHorizontalMax(): f64;
    fn horizontalSum(): f64;
    fn horizontalProduct(): f64;
    fn dot(other: WideF64x4): f64;
    fn simdAbs(): WideF64x4;
    fn simdFloor(): WideF64x4;
    fn simdCeil(): WideF64x4;
    fn simdRound(): WideF64x4;
    fn simdTrunc(): WideF64x4;
    fn simdFract(): WideF64x4;
    fn simdRecip(): WideF64x4;
    fn simdSqrt(): WideF64x4;
    fn simdCbrt(): WideF64x4;
    fn simdExp(): WideF64x4;
    fn simdExp2(): WideF64x4;
    fn simdExpM1(): WideF64x4;
    fn simdLn(): WideF64x4;
    fn simdLn1p(): WideF64x4;
    fn simdLog(base: f64): WideF64x4;
    fn simdLog2(): WideF64x4;
    fn simdLog10(): WideF64x4;
    fn simdPowi(n: i32): WideF64x4;
    fn simdPowf(n: WideF64x4): WideF64x4;
    fn simdSin(): WideF64x4;
    fn simdCos(): WideF64x4;
    fn simdTan(): WideF64x4;
    fn simdAsin(): WideF64x4;
    fn simdAcos(): WideF64x4;
    fn simdAtan(): WideF64x4;
    fn simdAtan2(other: WideF64x4): WideF64x4;
    fn simdSinh(): WideF64x4;
    fn simdCosh(): WideF64x4;
    fn simdTanh(): WideF64x4;
    fn simdAsinh(): WideF64x4;
    fn simdAcosh(): WideF64x4;
    fn simdAtanh(): WideF64x4;
    fn simdSinc(): WideF64x4;
    fn simdHypot(other: WideF64x4): WideF64x4;
    fn simdCopysign(sign: WideF64x4): WideF64x4;
    fn approxEq(other: WideF64x4, eps: f64): bool;
}

export class PortableF32x2 {
    lanes: [2]f32,
    fn splat(v: f32): PortableF32x2;
    fn new(a: f32, b: f32): PortableF32x2;
    fn fromArray(arr: [2]f32): PortableF32x2;
    fn zero(): PortableF32x2;
    fn one(): PortableF32x2;
    fn simdPi(): PortableF32x2;
    fn toArray(): [2]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: SimdBool2, other: PortableF32x2): PortableF32x2;
    fn swizzle(idx0: usize, idx1: usize): PortableF32x2;
    fn reverse(): PortableF32x2;
    fn add(other: PortableF32x2): PortableF32x2;
    fn sub(other: PortableF32x2): PortableF32x2;
    fn mul(other: PortableF32x2): PortableF32x2;
    fn div(other: PortableF32x2): PortableF32x2;
    fn neg(): PortableF32x2;
    fn reduceSum(): f32;
    fn reduceProduct(): f32;
    fn reduceMin(): f32;
    fn reduceMax(): f32;
    fn dot(other: PortableF32x2): f32;
    fn simdGt(other: PortableF32x2): SimdBool2;
    fn simdLt(other: PortableF32x2): SimdBool2;
    fn simdEq(other: PortableF32x2): SimdBool2;
    fn simdAbs(): PortableF32x2;
    fn simdSqrt(): PortableF32x2;
    fn simdSin(): PortableF32x2;
    fn simdCos(): PortableF32x2;
    fn approxEq(other: PortableF32x2, eps: f32): bool;
}

export class PortableF32x4 {
    lanes: [4]f32,
    fn splat(v: f32): PortableF32x4;
    fn new(a: f32, b: f32, c: f32, d: f32): PortableF32x4;
    fn fromArray(arr: [4]f32): PortableF32x4;
    fn zero(): PortableF32x4;
    fn one(): PortableF32x4;
    fn simdPi(): PortableF32x4;
    fn simdTwoPi(): PortableF32x4;
    fn simdFracPi2(): PortableF32x4;
    fn simdFracPi4(): PortableF32x4;
    fn simdE(): PortableF32x4;
    fn simdLn2(): PortableF32x4;
    fn simdDefaultEpsilon(): PortableF32x4;
    fn toArray(): [4]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: SimdBool4, other: PortableF32x4): PortableF32x4;
    fn swizzle(idx0: usize, idx1: usize, idx2: usize, idx3: usize): PortableF32x4;
    fn reverse(): PortableF32x4;
    fn rotateLeft(amount: usize): PortableF32x4;
    fn rotateRight(amount: usize): PortableF32x4;
    fn add(other: PortableF32x4): PortableF32x4;
    fn sub(other: PortableF32x4): PortableF32x4;
    fn mul(other: PortableF32x4): PortableF32x4;
    fn div(other: PortableF32x4): PortableF32x4;
    fn neg(): PortableF32x4;
    fn mulAdd(a: PortableF32x4, b: PortableF32x4): PortableF32x4;
    fn simdGt(other: PortableF32x4): SimdBool4;
    fn simdLt(other: PortableF32x4): SimdBool4;
    fn simdGe(other: PortableF32x4): SimdBool4;
    fn simdLe(other: PortableF32x4): SimdBool4;
    fn simdEq(other: PortableF32x4): SimdBool4;
    fn simdNe(other: PortableF32x4): SimdBool4;
    fn simdMin(other: PortableF32x4): PortableF32x4;
    fn simdMax(other: PortableF32x4): PortableF32x4;
    fn simdClamp(lo: PortableF32x4, hi: PortableF32x4): PortableF32x4;
    fn reduceSum(): f32;
    fn reduceProduct(): f32;
    fn reduceMin(): f32;
    fn reduceMax(): f32;
    fn dot(other: PortableF32x4): f32;
    fn simdAbs(): PortableF32x4;
    fn simdSignum(): PortableF32x4;
    fn simdCopysign(sign: PortableF32x4): PortableF32x4;
    fn simdFloor(): PortableF32x4;
    fn simdCeil(): PortableF32x4;
    fn simdRound(): PortableF32x4;
    fn simdTrunc(): PortableF32x4;
    fn simdFract(): PortableF32x4;
    fn simdRecip(): PortableF32x4;
    fn simdSqrt(): PortableF32x4;
    fn simdCbrt(): PortableF32x4;
    fn simdExp(): PortableF32x4;
    fn simdExp2(): PortableF32x4;
    fn simdExpM1(): PortableF32x4;
    fn simdLn(): PortableF32x4;
    fn simdLn1p(): PortableF32x4;
    fn simdLog2(): PortableF32x4;
    fn simdLog10(): PortableF32x4;
    fn simdPowi(n: i32): PortableF32x4;
    fn simdPowf(n: PortableF32x4): PortableF32x4;
    fn simdSin(): PortableF32x4;
    fn simdCos(): PortableF32x4;
    fn simdTan(): PortableF32x4;
    fn simdAsin(): PortableF32x4;
    fn simdAcos(): PortableF32x4;
    fn simdAtan(): PortableF32x4;
    fn simdAtan2(other: PortableF32x4): PortableF32x4;
    fn simdSinh(): PortableF32x4;
    fn simdCosh(): PortableF32x4;
    fn simdTanh(): PortableF32x4;
    fn simdHypot(other: PortableF32x4): PortableF32x4;
    fn approxEq(other: PortableF32x4, eps: f32): bool;
}

export class PortableF32x8 {
    lanes: [8]f32,
    fn splat(v: f32): PortableF32x8;
    fn fromArray(arr: [8]f32): PortableF32x8;
    fn zero(): PortableF32x8;
    fn one(): PortableF32x8;
    fn toArray(): [8]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: SimdBool8, other: PortableF32x8): PortableF32x8;
    fn reverse(): PortableF32x8;
    fn rotateLeft(amount: usize): PortableF32x8;
    fn add(other: PortableF32x8): PortableF32x8;
    fn sub(other: PortableF32x8): PortableF32x8;
    fn mul(other: PortableF32x8): PortableF32x8;
    fn div(other: PortableF32x8): PortableF32x8;
    fn reduceSum(): f32;
    fn reduceMin(): f32;
    fn reduceMax(): f32;
    fn dot(other: PortableF32x8): f32;
    fn simdSqrt(): PortableF32x8;
    fn simdAbs(): PortableF32x8;
    fn approxEq(other: PortableF32x8, eps: f32): bool;
}

export class PortableF32x16 {
    lanes: [16]f32,
    fn splat(v: f32): PortableF32x16;
    fn fromArray(arr: [16]f32): PortableF32x16;
    fn zero(): PortableF32x16;
    fn one(): PortableF32x16;
    fn toArray(): [16]f32;
    fn extract(i: usize): f32;
    fn replace(_: auto, i: usize, v: f32);
    fn select(cond: SimdBool16, other: PortableF32x16): PortableF32x16;
    fn add(other: PortableF32x16): PortableF32x16;
    fn sub(other: PortableF32x16): PortableF32x16;
    fn mul(other: PortableF32x16): PortableF32x16;
    fn div(other: PortableF32x16): PortableF32x16;
    fn reduceSum(): f32;
    fn reduceMin(): f32;
    fn reduceMax(): f32;
    fn dot(other: PortableF32x16): f32;
    fn simdSqrt(): PortableF32x16;
}

export class PortableF64x2 {
    lanes: [2]f64,
    fn splat(v: f64): PortableF64x2;
    fn new(a: f64, b: f64): PortableF64x2;
    fn fromArray(arr: [2]f64): PortableF64x2;
    fn zero(): PortableF64x2;
    fn one(): PortableF64x2;
    fn simdPi(): PortableF64x2;
    fn toArray(): [2]f64;
    fn extract(i: usize): f64;
    fn replace(_: auto, i: usize, v: f64);
    fn select(cond: SimdBool2, other: PortableF64x2): PortableF64x2;
    fn reverse(): PortableF64x2;
    fn add(other: PortableF64x2): PortableF64x2;
    fn sub(other: PortableF64x2): PortableF64x2;
    fn mul(other: PortableF64x2): PortableF64x2;
    fn div(other: PortableF64x2): PortableF64x2;
    fn neg(): PortableF64x2;
    fn reduceSum(): f64;
    fn reduceMin(): f64;
    fn reduceMax(): f64;
    fn dot(other: PortableF64x2): f64;
    fn simdAbs(): PortableF64x2;
    fn simdSqrt(): PortableF64x2;
    fn simdSin(): PortableF64x2;
    fn simdCos(): PortableF64x2;
    fn approxEq(other: PortableF64x2, eps: f64): bool;
}

export class PortableF64x4 {
    lanes: [4]f64,
    fn splat(v: f64): PortableF64x4;
    fn new(a: f64, b: f64, c: f64, d: f64): PortableF64x4;
    fn fromArray(arr: [4]f64): PortableF64x4;
    fn zero(): PortableF64x4;
    fn one(): PortableF64x4;
    fn simdPi(): PortableF64x4;
    fn simdTwoPi(): PortableF64x4;
    fn simdFracPi2(): PortableF64x4;
    fn simdFracPi4(): PortableF64x4;
    fn simdE(): PortableF64x4;
    fn simdLn2(): PortableF64x4;
    fn simdDefaultEpsilon(): PortableF64x4;
    fn toArray(): [4]f64;
    fn extract(i: usize): f64;
    fn replace(_: auto, i: usize, v: f64);
    fn select(cond: SimdBool4, other: PortableF64x4): PortableF64x4;
    fn swizzle(idx0: usize, idx1: usize, idx2: usize, idx3: usize): PortableF64x4;
    fn reverse(): PortableF64x4;
    fn rotateLeft(amount: usize): PortableF64x4;
    fn add(other: PortableF64x4): PortableF64x4;
    fn sub(other: PortableF64x4): PortableF64x4;
    fn mul(other: PortableF64x4): PortableF64x4;
    fn div(other: PortableF64x4): PortableF64x4;
    fn neg(): PortableF64x4;
    fn mulAdd(a: PortableF64x4, b: PortableF64x4): PortableF64x4;
    fn simdGt(other: PortableF64x4): SimdBool4;
    fn simdLt(other: PortableF64x4): SimdBool4;
    fn simdEq(other: PortableF64x4): SimdBool4;
    fn simdMin(other: PortableF64x4): PortableF64x4;
    fn simdMax(other: PortableF64x4): PortableF64x4;
    fn simdClamp(lo: PortableF64x4, hi: PortableF64x4): PortableF64x4;
    fn reduceSum(): f64;
    fn reduceProduct(): f64;
    fn reduceMin(): f64;
    fn reduceMax(): f64;
    fn dot(other: PortableF64x4): f64;
    fn simdAbs(): PortableF64x4;
    fn simdSignum(): PortableF64x4;
    fn simdCopysign(sign: PortableF64x4): PortableF64x4;
    fn simdFloor(): PortableF64x4;
    fn simdCeil(): PortableF64x4;
    fn simdRound(): PortableF64x4;
    fn simdTrunc(): PortableF64x4;
    fn simdFract(): PortableF64x4;
    fn simdRecip(): PortableF64x4;
    fn simdSqrt(): PortableF64x4;
    fn simdCbrt(): PortableF64x4;
    fn simdExp(): PortableF64x4;
    fn simdExp2(): PortableF64x4;
    fn simdExpM1(): PortableF64x4;
    fn simdLn(): PortableF64x4;
    fn simdLn1p(): PortableF64x4;
    fn simdLog2(): PortableF64x4;
    fn simdLog10(): PortableF64x4;
    fn simdPowi(n: i32): PortableF64x4;
    fn simdPowf(n: PortableF64x4): PortableF64x4;
    fn simdSin(): PortableF64x4;
    fn simdCos(): PortableF64x4;
    fn simdTan(): PortableF64x4;
    fn simdAsin(): PortableF64x4;
    fn simdAcos(): PortableF64x4;
    fn simdAtan(): PortableF64x4;
    fn simdAtan2(other: PortableF64x4): PortableF64x4;
    fn simdSinh(): PortableF64x4;
    fn simdCosh(): PortableF64x4;
    fn simdTanh(): PortableF64x4;
    fn simdHypot(other: PortableF64x4): PortableF64x4;
    fn approxEq(other: PortableF64x4, eps: f64): bool;
}

export class PortableF64x8 {
    lanes: [8]f64,
    fn splat(v: f64): PortableF64x8;
    fn fromArray(arr: [8]f64): PortableF64x8;
    fn zero(): PortableF64x8;
    fn one(): PortableF64x8;
    fn toArray(): [8]f64;
    fn extract(i: usize): f64;
    fn replace(_: auto, i: usize, v: f64);
    fn select(cond: SimdBool8, other: PortableF64x8): PortableF64x8;
    fn add(other: PortableF64x8): PortableF64x8;
    fn sub(other: PortableF64x8): PortableF64x8;
    fn mul(other: PortableF64x8): PortableF64x8;
    fn div(other: PortableF64x8): PortableF64x8;
    fn reduceSum(): f64;
    fn reduceMin(): f64;
    fn reduceMax(): f64;
    fn dot(other: PortableF64x8): f64;
    fn simdSqrt(): PortableF64x8;
}

export class SimdComplexF32x4 {
    re: WideF32x4,
    im: WideF32x4,
    fn new(re: WideF32x4, im: WideF32x4): SimdComplexF32x4;
    fn splat(z: Complex32): SimdComplexF32x4;
    fn zero(): SimdComplexF32x4;
    fn one(): SimdComplexF32x4;
    fn fromReal(re: WideF32x4): SimdComplexF32x4;
    fn fromPolar(r: WideF32x4, theta: WideF32x4): SimdComplexF32x4;
    fn extract(i: usize): Complex32;
    fn replace(_: auto, i: usize, z: Complex32);
    fn select(cond: WideBoolF32x4, other: SimdComplexF32x4): SimdComplexF32x4;
    fn add(other: SimdComplexF32x4): SimdComplexF32x4;
    fn sub(other: SimdComplexF32x4): SimdComplexF32x4;
    fn mul(other: SimdComplexF32x4): SimdComplexF32x4;
    fn div(other: SimdComplexF32x4): SimdComplexF32x4;
    fn neg(): SimdComplexF32x4;
    fn conj(): SimdComplexF32x4;
    fn scale(factor: WideF32x4): SimdComplexF32x4;
    fn unscale(factor: WideF32x4): SimdComplexF32x4;
    fn recip(): SimdComplexF32x4;
    fn normSqr(): WideF32x4;
    fn norm(): WideF32x4;
    fn norm1(): WideF32x4;
    fn arg(): WideF32x4;
    fn exp(): SimdComplexF32x4;
    fn ln(): SimdComplexF32x4;
    fn sqrt(): SimdComplexF32x4;
    fn sin(): SimdComplexF32x4;
    fn cos(): SimdComplexF32x4;
    fn tan(): SimdComplexF32x4;
    fn sinh(): SimdComplexF32x4;
    fn cosh(): SimdComplexF32x4;
    fn tanh(): SimdComplexF32x4;
    fn powi(n: i32): SimdComplexF32x4;
    fn powf(n: WideF32x4): SimdComplexF32x4;
    fn hypot(other: SimdComplexF32x4): WideF32x4;
    fn approxEq(other: SimdComplexF32x4, eps: f32): bool;
}

export class SimdComplexF64x2 {
    re: WideF64x2,
    im: WideF64x2,
    fn new(re: WideF64x2, im: WideF64x2): SimdComplexF64x2;
    fn splat(z: Complex64): SimdComplexF64x2;
    fn zero(): SimdComplexF64x2;
    fn one(): SimdComplexF64x2;
    fn fromPolar(r: WideF64x2, theta: WideF64x2): SimdComplexF64x2;
    fn extract(i: usize): Complex64;
    fn replace(_: auto, i: usize, z: Complex64);
    fn select(cond: WideBoolF64x2, other: SimdComplexF64x2): SimdComplexF64x2;
    fn add(other: SimdComplexF64x2): SimdComplexF64x2;
    fn sub(other: SimdComplexF64x2): SimdComplexF64x2;
    fn mul(other: SimdComplexF64x2): SimdComplexF64x2;
    fn div(other: SimdComplexF64x2): SimdComplexF64x2;
    fn neg(): SimdComplexF64x2;
    fn conj(): SimdComplexF64x2;
    fn scale(factor: WideF64x2): SimdComplexF64x2;
    fn unscale(factor: WideF64x2): SimdComplexF64x2;
    fn normSqr(): WideF64x2;
    fn norm(): WideF64x2;
    fn arg(): WideF64x2;
    fn exp(): SimdComplexF64x2;
    fn ln(): SimdComplexF64x2;
    fn sqrt(): SimdComplexF64x2;
    fn sin(): SimdComplexF64x2;
    fn cos(): SimdComplexF64x2;
    fn tan(): SimdComplexF64x2;
    fn sinh(): SimdComplexF64x2;
    fn cosh(): SimdComplexF64x2;
    fn tanh(): SimdComplexF64x2;
    fn powf(n: WideF64x2): SimdComplexF64x2;
    fn approxEq(other: SimdComplexF64x2, eps: f64): bool;
}

export class SimdComplexF64x4 {
    re: WideF64x4,
    im: WideF64x4,
    fn new(re: WideF64x4, im: WideF64x4): SimdComplexF64x4;
    fn splat(z: Complex64): SimdComplexF64x4;
    fn zero(): SimdComplexF64x4;
    fn one(): SimdComplexF64x4;
    fn fromPolar(r: WideF64x4, theta: WideF64x4): SimdComplexF64x4;
    fn extract(i: usize): Complex64;
    fn replace(_: auto, i: usize, z: Complex64);
    fn select(cond: WideBoolF64x4, other: SimdComplexF64x4): SimdComplexF64x4;
    fn add(other: SimdComplexF64x4): SimdComplexF64x4;
    fn sub(other: SimdComplexF64x4): SimdComplexF64x4;
    fn mul(other: SimdComplexF64x4): SimdComplexF64x4;
    fn div(other: SimdComplexF64x4): SimdComplexF64x4;
    fn neg(): SimdComplexF64x4;
    fn conj(): SimdComplexF64x4;
    fn scale(factor: WideF64x4): SimdComplexF64x4;
    fn unscale(factor: WideF64x4): SimdComplexF64x4;
    fn normSqr(): WideF64x4;
    fn norm(): WideF64x4;
    fn arg(): WideF64x4;
    fn exp(): SimdComplexF64x4;
    fn ln(): SimdComplexF64x4;
    fn sqrt(): SimdComplexF64x4;
    fn sin(): SimdComplexF64x4;
    fn cos(): SimdComplexF64x4;
    fn tan(): SimdComplexF64x4;
    fn sinh(): SimdComplexF64x4;
    fn cosh(): SimdComplexF64x4;
    fn tanh(): SimdComplexF64x4;
    fn powf(n: WideF64x4): SimdComplexF64x4;
    fn approxEq(other: SimdComplexF64x4, eps: f64): bool;
}

export class AutoComplexF32x4 {
    re: AutoF32x4,
    im: AutoF32x4,
    fn new(re: AutoF32x4, im: AutoF32x4): AutoComplexF32x4;
    fn splat(z: Complex32): AutoComplexF32x4;
    fn extract(i: usize): Complex32;
    fn select(cond: SimdBool4, other: AutoComplexF32x4): AutoComplexF32x4;
    fn add(other: AutoComplexF32x4): AutoComplexF32x4;
    fn sub(other: AutoComplexF32x4): AutoComplexF32x4;
    fn mul(other: AutoComplexF32x4): AutoComplexF32x4;
    fn conj(): AutoComplexF32x4;
    fn norm(): AutoF32x4;
    fn arg(): AutoF32x4;
    fn exp(): AutoComplexF32x4;
    fn approxEq(other: AutoComplexF32x4, eps: f32): bool;
}

export class PortableComplexF32x4 {
    re: PortableF32x4,
    im: PortableF32x4,
    fn new(re: PortableF32x4, im: PortableF32x4): PortableComplexF32x4;
    fn splat(z: Complex32): PortableComplexF32x4;
    fn extract(i: usize): Complex32;
    fn select(cond: SimdBool4, other: PortableComplexF32x4): PortableComplexF32x4;
    fn add(other: PortableComplexF32x4): PortableComplexF32x4;
    fn sub(other: PortableComplexF32x4): PortableComplexF32x4;
    fn mul(other: PortableComplexF32x4): PortableComplexF32x4;
    fn conj(): PortableComplexF32x4;
    fn norm(): PortableF32x4;
    fn arg(): PortableF32x4;
    fn exp(): PortableComplexF32x4;
    fn approxEq(other: PortableComplexF32x4, eps: f32): bool;
}

export class AutoComplexF64x2 {
    re: AutoF64x2,
    im: AutoF64x2,
    fn new(re: AutoF64x2, im: AutoF64x2): AutoComplexF64x2;
    fn extract(i: usize): Complex64;
    fn select(cond: SimdBool2, other: AutoComplexF64x2): AutoComplexF64x2;
    fn add(other: AutoComplexF64x2): AutoComplexF64x2;
    fn mul(other: AutoComplexF64x2): AutoComplexF64x2;
    fn norm(): AutoF64x2;
}

export class PortableComplexF64x4 {
    re: PortableF64x4,
    im: PortableF64x4,
    fn new(re: PortableF64x4, im: PortableF64x4): PortableComplexF64x4;
    fn extract(i: usize): Complex64;
    fn select(cond: SimdBool4, other: PortableComplexF64x4): PortableComplexF64x4;
    fn add(other: PortableComplexF64x4): PortableComplexF64x4;
    fn mul(other: PortableComplexF64x4): PortableComplexF64x4;
    fn norm(): PortableF64x4;
}

export class AutoComplexF64x4 {
    re: AutoF64x4,
    im: AutoF64x4,
    fn new(re: AutoF64x4, im: AutoF64x4): AutoComplexF64x4;
    fn extract(i: usize): Complex64;
    fn add(other: AutoComplexF64x4): AutoComplexF64x4;
    fn mul(other: AutoComplexF64x4): AutoComplexF64x4;
    fn norm(): AutoF64x4;
}

export class SimdRng {
    s: [4]u64,
    fn fromSeed(seed: u64): SimdRng;
    fn nextU64(_: auto): u64;
    fn nextU32(_: auto): u32;
    fn nextI32(_: auto): i32;
    fn nextBool(_: auto): bool;
    fn nextStandardF64(_: auto): f64;
    fn nextStandardF32(_: auto): f32;
    fn uniformF64(_: auto, low: f64, high: f64): f64;
    fn uniformF32(_: auto, low: f32, high: f32): f32;
    fn nextStandardNormalF64(_: auto): f64;
    fn nextStandardNormalPairF64(_: auto): [2]f64;
    fn sampleAutoF32x2(_: auto): AutoF32x2;
    fn sampleAutoF32x4(_: auto): AutoF32x4;
    fn sampleAutoF32x4Range(_: auto, low: f32, high: f32): AutoF32x4;
    fn sampleAutoF32x8(_: auto): AutoF32x8;
    fn sampleAutoF64x2(_: auto): AutoF64x2;
    fn sampleAutoF64x4(_: auto): AutoF64x4;
    fn sampleAutoF64x4Normal(_: auto): AutoF64x4;
    fn sampleAutoI32x4(_: auto): AutoI32x4;
    fn sampleAutoU32x4(_: auto): AutoU32x4;
    fn sampleSimdBool2(_: auto): SimdBool2;
    fn sampleSimdBool4(_: auto): SimdBool4;
    fn sampleSimdBool8(_: auto): SimdBool8;
    fn sampleWideF32x4(_: auto): WideF32x4;
    fn sampleWideF32x4Range(_: auto, low: f32, high: f32): WideF32x4;
    fn sampleWideF32x8(_: auto): WideF32x8;
    fn sampleWideF64x2(_: auto): WideF64x2;
    fn sampleWideF64x4(_: auto): WideF64x4;
    fn sampleWideF64x4Normal(_: auto): WideF64x4;
    fn samplePortableF32x2(_: auto): PortableF32x2;
    fn samplePortableF32x4(_: auto): PortableF32x4;
    fn samplePortableF32x8(_: auto): PortableF32x8;
    fn samplePortableF32x16(_: auto): PortableF32x16;
    fn samplePortableF64x2(_: auto): PortableF64x2;
    fn samplePortableF64x4(_: auto): PortableF64x4;
    fn samplePortableF64x8(_: auto): PortableF64x8;
}

