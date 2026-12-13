// Type definitions for CP

export fn cbMemcpy(dst: []u8, src: &[]u8, n: usize): usize;
export fn cbMemmove(buf: []u8, dst_off: usize, src_off: usize, n: usize): usize;
export fn cbMemset(dst: []u8, val: u8, n: usize): usize;
export fn cbMemcmp(s1: &[]u8, s2: &[]u8, n: usize): i32;
export fn cbBcmp(s1: &[]u8, s2: &[]u8, n: usize): i32;
export fn cbStrlen(buf: &[]u8): usize;
export fn cbMemchr(haystack: &[]u8, needle: u8): usize?;
export fn cbMemrchr(haystack: &[]u8, needle: u8): usize?;
export fn cbZeroSlice(dst: []u8);
export class DivRemU64 {
    quot: u64,
    rem: u64,
}

export class DivRemI64 {
    quot: i64,
    rem: i64,
}

export class DivRemU128 {
    quot: u128,
    rem: u128,
}

export class DivRemI128 {
    quot: i128,
    rem: i128,
}

export class MulOverflowI64 {
    value: i64,
    overflow: bool,
}

export class MulOverflowI128 {
    value: i128,
    overflow: bool,
}

export fn ashlti3(a: u128, b: u32): u128;
export fn lshrti3(a: u128, b: u32): u128;
export fn ashrti3(a: i128, b: u32): i128;
export fn ashldi3(a: u64, b: u32): u64;
export fn lshrdi3(a: u64, b: u32): u64;
export fn ashrdi3(a: i64, b: u32): i64;
export fn multi3(a: i128, b: i128): i128;
export fn muldi3(a: i64, b: i64): i64;
export fn mulodi4(a: i64, b: i64): MulOverflowI64;
export fn muloti4(a: i128, b: i128): MulOverflowI128;
export fn udivmoddi4(n: u64, d: u64): DivRemU64;
export fn udivdi3(n: u64, d: u64): u64;
export fn umoddi3(n: u64, d: u64): u64;
export fn divmoddi4(n: i64, d: i64): DivRemI64;
export fn divdi3(n: i64, d: i64): i64;
export fn moddi3(n: i64, d: i64): i64;
export fn udivmodti4(n: u128, d: u128): DivRemU128;
export fn udivti3(n: u128, d: u128): u128;
export fn umodti3(n: u128, d: u128): u128;
export fn divmodti4(n: i128, d: i128): DivRemI128;
export fn divti3(n: i128, d: i128): i128;
export fn modti3(n: i128, d: i128): i128;
export fn clzsi2(x: u32): u32;
export fn clzdi2(x: u64): u32;
export fn clzti2(x: u128): u32;
export fn ctzsi2(x: u32): u32;
export fn ctzdi2(x: u64): u32;
export fn ctzti2(x: u128): u32;
export fn popcountsi2(x: u32): u32;
export fn popcountdi2(x: u64): u32;
export fn popcountti2(x: u128): u32;
export fn paritysi2(x: u32): u32;
export fn paritydi2(x: u64): u32;
export fn bswapsi2(x: u32): u32;
export fn bswapdi2(x: u64): u64;
export fn ffssi2(x: u32): u32;
export fn ffsdi2(x: u64): u32;
export fn absvsi2(x: i32): i32;
export fn absvdi2(x: i64): i64;
export fn addvsi3(a: i32, b: i32): i32;
export fn subvsi3(a: i32, b: i32): i32;
export fn mulvsi3(a: i32, b: i32): i32;
export fn negvsi2(a: i32): i32;
export fn cmpdi2(a: i64, b: i64): i32;
export fn ucmpdi2(a: u64, b: u64): i32;
export fn cmpti2(a: i128, b: i128): i32;
export fn ucmpti2(a: u128, b: u128): i32;
export fn f32ToBits(x: f32): u32;
export fn f32FromBits(b: u32): f32;
export fn f64ToBits(x: f64): u64;
export fn f64FromBits(b: u64): f64;
export fn isNanF32(x: f32): bool;
export fn isNanF64(x: f64): bool;
export fn isInfF32(x: f32): bool;
export fn isInfF64(x: f64): bool;
export fn isFiniteF32(x: f32): bool;
export fn isFiniteF64(x: f64): bool;
export fn addsf3(a: f32, b: f32): f32;
export fn adddf3(a: f64, b: f64): f64;
export fn subsf3(a: f32, b: f32): f32;
export fn subdf3(a: f64, b: f64): f64;
export fn mulsf3(a: f32, b: f32): f32;
export fn muldf3(a: f64, b: f64): f64;
export fn divsf3(a: f32, b: f32): f32;
export fn divdf3(a: f64, b: f64): f64;
export fn negsf2(a: f32): f32;
export fn negdf2(a: f64): f64;
export fn unordsf2(a: f32, b: f32): i32;
export fn unorddf2(a: f64, b: f64): i32;
export fn eqsf2(a: f32, b: f32): i32;
export fn nesf2(a: f32, b: f32): i32;
export fn ltsf2(a: f32, b: f32): i32;
export fn lesf2(a: f32, b: f32): i32;
export fn gtsf2(a: f32, b: f32): i32;
export fn gesf2(a: f32, b: f32): i32;
export fn eqdf2(a: f64, b: f64): i32;
export fn nedf2(a: f64, b: f64): i32;
export fn ltdf2(a: f64, b: f64): i32;
export fn ledf2(a: f64, b: f64): i32;
export fn gtdf2(a: f64, b: f64): i32;
export fn gedf2(a: f64, b: f64): i32;
export fn extendsfdf2(a: f32): f64;
export fn truncdfsf2(a: f64): f32;
export fn floatsisf(a: i32): f32;
export fn floatsidf(a: i32): f64;
export fn floatdisf(a: i64): f32;
export fn floatdidf(a: i64): f64;
export fn floatunsisf(a: u32): f32;
export fn floatunsidf(a: u32): f64;
export fn floatundisf(a: u64): f32;
export fn floatundidf(a: u64): f64;
export fn fixsfsi(a: f32): i32;
export fn fixdfsi(a: f64): i32;
export fn fixsfdi(a: f32): i64;
export fn fixdfdi(a: f64): i64;
export fn fixunssfsi(a: f32): u32;
export fn fixunsdfsi(a: f64): u32;
export fn fixunssfdi(a: f32): u64;
export fn fixunsdfdi(a: f64): u64;
export fn powisf2(a: f32, b: i32): f32;
export fn powidf2(a: f64, b: i32): f64;
export fn fabs(x: f64): f64;
export fn fabsf(x: f32): f32;
export fn floor(x: f64): f64;
export fn floorf(x: f32): f32;
export fn ceil(x: f64): f64;
export fn ceilf(x: f32): f32;
export fn trunc(x: f64): f64;
export fn truncf(x: f32): f32;
export fn round(x: f64): f64;
export fn roundf(x: f32): f32;
export fn rint(x: f64): f64;
export fn rintf(x: f32): f32;
export fn sqrt(x: f64): f64;
export fn sqrtf(x: f32): f32;
export fn cbrt(x: f64): f64;
export fn cbrtf(x: f32): f32;
export fn copysign(x: f64, y: f64): f64;
export fn copysignf(x: f32, y: f32): f32;
export fn fmin(x: f64, y: f64): f64;
export fn fminf(x: f32, y: f32): f32;
export fn fmax(x: f64, y: f64): f64;
export fn fmaxf(x: f32, y: f32): f32;
export fn fdim(x: f64, y: f64): f64;
export fn fdimf(x: f32, y: f32): f32;
export fn fma(x: f64, y: f64, z: f64): f64;
export fn fmaf(x: f32, y: f32, z: f32): f32;
export fn fmod(x: f64, y: f64): f64;
export fn fmodf(x: f32, y: f32): f32;
export fn hypot(x: f64, y: f64): f64;
export fn hypotf(x: f32, y: f32): f32;
export fn exp(x: f64): f64;
export fn expf(x: f32): f32;
export fn exp2(x: f64): f64;
export fn exp2f(x: f32): f32;
export fn expm1(x: f64): f64;
export fn expm1f(x: f32): f32;
export fn log(x: f64): f64;
export fn logf(x: f32): f32;
export fn log2(x: f64): f64;
export fn log2f(x: f32): f32;
export fn log10(x: f64): f64;
export fn log10f(x: f32): f32;
export fn log1p(x: f64): f64;
export fn log1pf(x: f32): f32;
export fn pow(x: f64, y: f64): f64;
export fn powf(x: f32, y: f32): f32;
export fn scalbn(x: f64, n: i32): f64;
export fn scalbnf(x: f32, n: i32): f32;
export fn ldexp(x: f64, n: i32): f64;
export fn ldexpf(x: f32, n: i32): f32;
export fn ilogb(x: f64): i32;
export fn ilogbf(x: f32): i32;
export fn sin(x: f64): f64;
export fn sinf(x: f32): f32;
export fn cos(x: f64): f64;
export fn cosf(x: f32): f32;
export fn tan(x: f64): f64;
export fn tanf(x: f32): f32;
export fn asin(x: f64): f64;
export fn asinf(x: f32): f32;
export fn acos(x: f64): f64;
export fn acosf(x: f32): f32;
export fn atan(x: f64): f64;
export fn atanf(x: f32): f32;
export fn atan2(y: f64, x: f64): f64;
export fn atan2f(y: f32, x: f32): f32;
export fn sinh(x: f64): f64;
export fn sinhf(x: f32): f32;
export fn cosh(x: f64): f64;
export fn coshf(x: f32): f32;
export fn tanh(x: f64): f64;
export fn tanhf(x: f32): f32;
export fn asinh(x: f64): f64;
export fn asinhf(x: f32): f32;
export fn acosh(x: f64): f64;
export fn acoshf(x: f32): f32;
export fn atanh(x: f64): f64;
export fn atanhf(x: f32): f32;
export fn erf(x: f64): f64;
export fn erfc(x: f64): f64;
export fn erff(x: f32): f32;
export fn erfcf(x: f32): f32;
export fn tgamma(z: f64): f64;
export fn lgamma(x: f64): f64;
export fn j0(x: f64): f64;
export fn j1(x: f64): f64;
export class ModfResult {
    frac: f64,
    int_part: f64,
}

export fn modf(x: f64): ModfResult;
export class FrexpResult {
    significand: f64,
    exponent: i32,
}

export fn frexp(x: f64): FrexpResult;
export class SincosResult {
    sin_val: f64,
    cos_val: f64,
}

export fn sincos(x: f64): SincosResult;
export enum RoundingMode {
    TiesToEven,
    TowardZero,
    TowardPositive,
    TowardNegative,
    TiesToAway
}

export enum FpCategory {
    Zero,
    Subnormal,
    Normal,
    Infinite,
    Nan
}

export class FpExceptionFlags {
    invalid: bool,
    div_by_zero: bool,
    overflow: bool,
    underflow: bool,
    inexact: bool,
    fn clear(): FpExceptionFlags;
    fn anyRaised(): bool;
}

export class SoftF16 {
    bits: u16,
    fn fromBits(b: u16): SoftF16;
    fn signBit(): u16;
    fn expBits(): u16;
    fn fracBits(): u16;
    fn classify(): FpCategory;
    fn toF32(): f32;
    fn fromF32(x: f32): SoftF16;
}

export class SoftF128 {
    hi: u64,
    lo: u64,
    fn fromParts(hi: u64, lo: u64): SoftF128;
    fn zero(): SoftF128;
    fn one(): SoftF128;
    fn signBit(): u64;
    fn expBits(): u64;
    fn isZero(): bool;
    fn isInf(): bool;
    fn isNan(): bool;
    fn negate(): SoftF128;
    fn absVal(): SoftF128;
    fn fromF64(x: f64): SoftF128;
    fn toF64(): f64;
}

export fn nextafterF64(x: f64, y: f64): f64;
export fn nextafterF32(x: f32, y: f32): f32;
export fn ulpDistanceF64(a: f64, b: f64): u64;
export fn ulpDistanceF32(a: f32, b: f32): u32;
export fn classifyF64(x: f64): FpCategory;
export fn classifyF32(x: f32): FpCategory;
export class U256 {
    lo: u128,
    hi: u128,
    fn zero(): U256;
    fn fromU128(v: u128): U256;
    fn fromParts(hi: u128, lo: u128): U256;
    fn isZero(): bool;
    fn add(other: U256): U256;
    fn sub(other: U256): U256;
    fn cmp(other: U256): i32;
    fn shl1(): U256;
    fn shr1(): U256;
    fn leadingZeros(): u32;
    fn trailingZeros(): u32;
}

export fn wideningMulU64(a: u64, b: u64): u128;
export fn wideningMulU128(a: u128, b: u128): U256;
export fn leadingZerosU16(x: u16): u32;
export fn trailingZerosU16(x: u16): u32;
export fn bitReverseU32(x: u32): u32;
export fn bitReverseU64(x: u64): u64;
export fn rotateLeftU32(x: u32, r: u5): u32;
export fn rotateRightU32(x: u32, r: u5): u32;
export fn rotateLeftU64(x: u64, r: u6): u64;
export fn rotateRightU64(x: u64, r: u6): u64;
export class ComplexF32 {
    re: f32,
    im: f32,
    fn init(re: f32, im: f32): ComplexF32;
}

export class ComplexF64 {
    re: f64,
    im: f64,
    fn init(re: f64, im: f64): ComplexF64;
}

export fn mulsc3(a: f32, b: f32, c: f32, d: f32): ComplexF32;
export fn muldc3(a: f64, b: f64, c: f64, d: f64): ComplexF64;
export fn divsc3(a: f32, b: f32, c: f32, d: f32): ComplexF32;
export fn divdc3(a: f64, b: f64, c: f64, d: f64): ComplexF64;
export fn aeabiUldivmod(n: u64, d: u64): DivRemU64;
export fn aeabiLdivmod(n: i64, d: i64): DivRemI64;
export fn aeabiMemcpy(dst: []u8, src: &[]u8, n: usize): usize;
export fn aeabiMemmove(buf: []u8, dst_off: usize, src_off: usize, n: usize): usize;
export fn aeabiMemset(dst: []u8, n: usize, c: u8): usize;
export fn aeabiMemclr(dst: []u8, n: usize): usize;
export fn aarch64Cas8(target: &mut u64, expected: u64, desired: u64): u64;
export fn aarch64Swp8(target: &mut u64, val: u64): u64;
export fn aarch64Ldadd8(target: &mut u64, delta: u64): u64;
export fn aarch64Ldclr8(target: &mut u64, mask: u64): u64;
export fn aarch64Ldeor8(target: &mut u64, mask: u64): u64;
export fn aarch64Ldset8(target: &mut u64, mask: u64): u64;
export class ProbeStackState {
    page_size: usize,
    pages_probed: usize,
    total_bytes_probed: usize,
    fn init(page_size: usize): ProbeStackState;
    fn probe(_: auto, alloc_bytes: usize): usize;
}

export class LibmSpecF64 {
    symbol: &[]u8,
    domain: &[]u8,
    range: &[]u8,
    max_ulp: u32,
    arity: u8,
    ieee_exact: bool,
    handles_subnormal: bool,
    handles_nan: bool,
}

export fn lookupLibmSpecF64(name: &[]u8): LibmSpecF64?;
export class LibmSpecF32 {
    symbol: &[]u8,
    domain: &[]u8,
    range: &[]u8,
    max_ulp: u32,
    arity: u8,
    ieee_exact: bool,
    handles_subnormal: bool,
    handles_nan: bool,
}

export fn lookupLibmSpecF32(name: &[]u8): LibmSpecF32?;
export class LibmSpecF16 {
    symbol: &[]u8,
    domain: &[]u8,
    range: &[]u8,
    max_ulp: u32,
    arity: u8,
    ieee_exact: bool,
    handles_subnormal: bool,
    handles_nan: bool,
}

export fn lookupLibmSpecF16(name: &[]u8): LibmSpecF16?;
export class LibmSpecF128 {
    symbol: &[]u8,
    domain: &[]u8,
    range: &[]u8,
    max_ulp: u32,
    arity: u8,
    ieee_exact: bool,
    handles_subnormal: bool,
    handles_nan: bool,
}

export fn lookupLibmSpecF128(name: &[]u8): LibmSpecF128?;
export class X86_64IntrinsicInfo {
    symbol: &[]u8,
    arch: &[]u8,
    calling_conv: &[]u8,
    weak_linkage: bool,
    no_mangle: bool,
    stack_probes: bool,
}

export fn lookupX86_64Intrinsic(name: &[]u8): X86_64IntrinsicInfo?;
export class AArch64IntrinsicInfo {
    symbol: &[]u8,
    arch: &[]u8,
    calling_conv: &[]u8,
    weak_linkage: bool,
    no_mangle: bool,
    stack_probes: bool,
}

export fn lookupAArch64Intrinsic(name: &[]u8): AArch64IntrinsicInfo?;
export class ArmAeabiIntrinsicInfo {
    symbol: &[]u8,
    arch: &[]u8,
    calling_conv: &[]u8,
    weak_linkage: bool,
    no_mangle: bool,
    stack_probes: bool,
}

export fn lookupArmAeabiIntrinsic(name: &[]u8): ArmAeabiIntrinsicInfo?;
export class RiscvWasmIntrinsicInfo {
    symbol: &[]u8,
    arch: &[]u8,
    calling_conv: &[]u8,
    weak_linkage: bool,
    no_mangle: bool,
    stack_probes: bool,
}

export fn lookupRiscvWasmIntrinsic(name: &[]u8): RiscvWasmIntrinsicInfo?;
export fn evalHornerF64(x: f64, coeffs: &[]f64): f64;
export fn evalTrigPolySinP(x: f64): f64;
export fn evalTrigPolyCosP(x: f64): f64;
export fn evalTrigPolyTanP(x: f64): f64;
export fn evalTrigPolyAtanP(x: f64): f64;
export fn evalTrigPolyAsinP(x: f64): f64;
export fn evalExpLogPolyExpP(x: f64): f64;
export fn evalExpLogPolyExpm1Q(x: f64): f64;
export fn evalExpLogPolyLogLg(x: f64): f64;
export fn evalExpLogPolyLog1pLp(x: f64): f64;
export fn evalExpLogPolyCbrtP(x: f64): f64;
export fn evalSpecialPolyErfP(x: f64): f64;
export fn evalSpecialPolyErfcQ(x: f64): f64;
export fn evalSpecialPolyLgammaA(x: f64): f64;
export fn evalSpecialPolyJ0R(x: f64): f64;
export fn evalSpecialPolyJ1R(x: f64): f64;
export class BuiltinUnitSpec1 {
    source_file: &[]u8,
    upstream_lines: u32,
    exported_count: u32,
    category: &[]u8,
    ieee754_compliant: bool,
    no_std_safe: bool,
}

export fn lookupUnitSpec1(path: &[]u8): BuiltinUnitSpec1?;
export class BuiltinUnitSpec2 {
    source_file: &[]u8,
    upstream_lines: u32,
    exported_count: u32,
    category: &[]u8,
    ieee754_compliant: bool,
    no_std_safe: bool,
}

export fn lookupUnitSpec2(path: &[]u8): BuiltinUnitSpec2?;
export class BuiltinUnitSpec3 {
    source_file: &[]u8,
    upstream_lines: u32,
    exported_count: u32,
    category: &[]u8,
    ieee754_compliant: bool,
    no_std_safe: bool,
}

export fn lookupUnitSpec3(path: &[]u8): BuiltinUnitSpec3?;
export class BuiltinUnitSpec4 {
    source_file: &[]u8,
    upstream_lines: u32,
    exported_count: u32,
    category: &[]u8,
    ieee754_compliant: bool,
    no_std_safe: bool,
}

export fn lookupUnitSpec4(path: &[]u8): BuiltinUnitSpec4?;
export class BuiltinUnitSpec5 {
    source_file: &[]u8,
    upstream_lines: u32,
    exported_count: u32,
    category: &[]u8,
    ieee754_compliant: bool,
    no_std_safe: bool,
}

export fn lookupUnitSpec5(path: &[]u8): BuiltinUnitSpec5?;
export class BuiltinUnitSpec6 {
    source_file: &[]u8,
    upstream_lines: u32,
    exported_count: u32,
    category: &[]u8,
    ieee754_compliant: bool,
    no_std_safe: bool,
}

export fn lookupUnitSpec6(path: &[]u8): BuiltinUnitSpec6?;
export class BuiltinUnitSpec7 {
    source_file: &[]u8,
    upstream_lines: u32,
    exported_count: u32,
    category: &[]u8,
    ieee754_compliant: bool,
    no_std_safe: bool,
}

export fn lookupUnitSpec7(path: &[]u8): BuiltinUnitSpec7?;
export class TrigEdgeCase {
    fn_name: &[]u8,
    case_name: &[]u8,
    input_a: f64,
    input_b: f64,
    finite_expected: bool,
}

export fn edgeCountTrigEdge(): usize;
export class ExpLogEdgeCase {
    fn_name: &[]u8,
    case_name: &[]u8,
    input_a: f64,
    input_b: f64,
    finite_expected: bool,
}

export fn edgeCountExpLogEdge(): usize;
export class RoundRemEdgeCase {
    fn_name: &[]u8,
    case_name: &[]u8,
    input_a: f64,
    input_b: f64,
    finite_expected: bool,
}

export fn edgeCountRoundRemEdge(): usize;
export class SpecialEdgeCase {
    fn_name: &[]u8,
    case_name: &[]u8,
    input_a: f64,
    input_b: f64,
    finite_expected: bool,
}

export fn edgeCountSpecialEdge(): usize;
export class SoftFloatEdgeCase {
    fn_name: &[]u8,
    case_name: &[]u8,
    input_a: f64,
    input_b: f64,
    finite_expected: bool,
}

export fn edgeCountSoftFloatEdge(): usize;
export class Int128EdgeCase {
    fn_name: &[]u8,
    case_name: &[]u8,
    input_a: f64,
    input_b: f64,
    finite_expected: bool,
}

export fn edgeCountInt128Edge(): usize;
export class F32KernelOracle {
    name: &[]u8,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    tol: f32,
}

export fn verifyAllF32Kernels(): bool;
export class F64KernelOracle {
    name: &[]u8,
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
    tol: f64,
}

export fn verifyAllF64Kernels(): bool;
export fn binaryLongDivU32(n: u32, d: u32): u32;
export fn binaryLongRemU32(n: u32, d: u32): u32;
export fn gcdU64(a_in: u64, b_in: u64): u64;
export fn gcdU128(a_in: u128, b_in: u128): u128;
export fn verifyDivIdentityU64(n: u64, d: u64): bool;
export fn verifyDivIdentityU128(n: u128, d: u128): bool;
export fn verifyDivIdentityI128(n: i128, d: i128): bool;
export fn verifySampleDivVectors(): bool;
export class FloatConvVector {
    id: u32,
    val_f64: f64,
    exp_pow2: f64,
    exp_pow3: f64,
}

export fn verifySampleFloatVectors(): bool;
