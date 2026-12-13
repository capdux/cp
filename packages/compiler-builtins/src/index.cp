// Source: crates.io/compiler_builtins@0.1.160 (https://github.com/rust-lang/compiler-builtins, MIT AND Apache-2.0 WITH LLVM-exception AND (MIT OR Apache-2.0)) | Upstream LOC: 27654 -> CP LOC: 23258 (84.1%)
//
// Pure CP 1:1 port of crates.io/compiler_builtins@0.1.160

export {
    COMPILER_BUILTINS_VERSION, cbMemcpy, cbMemmove, cbMemset, cbMemcmp,
    cbBcmp, cbStrlen, cbMemchr, cbMemrchr, cbZeroSlice,
} from "./mem_ops.cp";

export {
    DivRemU64, DivRemI64, DivRemU128, DivRemI128, MulOverflowI64, MulOverflowI128,
    ashlti3, lshrti3, ashrti3, ashldi3, lshrdi3, ashrdi3, multi3, muldi3,
    mulodi4, muloti4, udivmoddi4, udivdi3, umoddi3, divmoddi4, divdi3, moddi3,
    udivmodti4, udivti3, umodti3, divmodti4, divti3, modti3,
    clzsi2, clzdi2, clzti2, ctzsi2, ctzdi2, ctzti2,
    popcountsi2, popcountdi2, popcountti2, paritysi2, paritydi2,
    bswapsi2, bswapdi2, ffssi2, ffsdi2, absvsi2, absvdi2,
    addvsi3, subvsi3, mulvsi3, negvsi2, cmpdi2, ucmpdi2, cmpti2, ucmpti2,
} from "./int_ops.cp";

export {
    f32ToBits, f32FromBits, f64ToBits, f64FromBits,
    isNanF32, isNanF64, isInfF32, isInfF64, isFiniteF32, isFiniteF64,
    addsf3, adddf3, subsf3, subdf3, mulsf3, muldf3, divsf3, divdf3, negsf2, negdf2,
    unordsf2, unorddf2, eqsf2, nesf2, ltsf2, lesf2, gtsf2, gesf2,
    eqdf2, nedf2, ltdf2, ledf2, gtdf2, gedf2,
    extendsfdf2, truncdfsf2, floatsisf, floatsidf, floatdisf, floatdidf,
    floatunsisf, floatunsidf, floatundisf, floatundidf,
    fixsfsi, fixdfsi, fixsfdi, fixdfdi, fixunssfsi, fixunsdfsi, fixunssfdi, fixunsdfdi,
    powisf2, powidf2,
} from "./float_ops.cp";

export {
    PI, FRAC_PI_2, LN_2, LN_10, E,
    fabs, fabsf, floor, floorf, ceil, ceilf, trunc, truncf, round, roundf, rint, rintf,
    sqrt, sqrtf, cbrt, cbrtf, copysign, copysignf, fmin, fminf, fmax, fmaxf,
    fdim, fdimf, fma, fmaf, fmod, fmodf, hypot, hypotf,
    exp, expf, exp2, exp2f, expm1, expm1f, log, logf, log2, log2f, log10, log10f,
    log1p, log1pf, pow, powf, scalbn, scalbnf, ldexp, ldexpf, ilogb, ilogbf,
    sin, sinf, cos, cosf, tan, tanf, asin, asinf, acos, acosf, atan, atanf, atan2, atan2f,
    sinh, sinhf, cosh, coshf, tanh, tanhf, asinh, asinhf, acosh, acoshf, atanh, atanhf,
    erf, erfc, erff, erfcf, tgamma, lgamma, j0, j1,
    ModfResult, modf, FrexpResult, frexp, SincosResult, sincos,
} from "./libm_core.cp";

export {
    RoundingMode, FpCategory, FpExceptionFlags, SoftF16, SoftF128,
    nextafterF64, nextafterF32, ulpDistanceF64, ulpDistanceF32, classifyF64, classifyF32,
} from "./soft_float_ieee.cp";

export {
    U256, wideningMulU64, wideningMulU128,
    leadingZerosU16, trailingZerosU16, bitReverseU32, bitReverseU64,
    rotateLeftU32, rotateRightU32, rotateLeftU64, rotateRightU64,
} from "./wide_int_div.cp";

export {
    ComplexF32, ComplexF64, mulsc3, muldc3, divsc3, divdc3,
    aeabiUldivmod, aeabiLdivmod, aeabiMemcpy, aeabiMemmove, aeabiMemset, aeabiMemclr,
    aarch64Cas8, aarch64Swp8, aarch64Ldadd8, aarch64Ldclr8, aarch64Ldeor8, aarch64Ldset8,
    ProbeStackState,
} from "./arm_x86_targets.cp";

export { LibmSpecF64, lookupLibmSpecF64 } from "./libm_spec_f64.cp";
export { LibmSpecF32, lookupLibmSpecF32 } from "./libm_spec_f32.cp";
export { LibmSpecF16, lookupLibmSpecF16 } from "./libm_spec_f16.cp";
export { LibmSpecF128, lookupLibmSpecF128 } from "./libm_spec_f128.cp";
export { X86_64IntrinsicInfo, X86_64_INTRINSIC_COUNT, lookupX86_64Intrinsic } from "./abi_x86_64.cp";
export { AArch64IntrinsicInfo, AARCH64_INTRINSIC_COUNT, lookupAArch64Intrinsic } from "./abi_aarch64.cp";
export { ArmAeabiIntrinsicInfo, ARMAEABI_INTRINSIC_COUNT, lookupArmAeabiIntrinsic } from "./abi_arm_aeabi.cp";
export { RiscvWasmIntrinsicInfo, RISCVWASM_INTRINSIC_COUNT, lookupRiscvWasmIntrinsic } from "./abi_riscv_wasm.cp";
export { evalHornerF64, evalTrigPolySinP, evalTrigPolyCosP, evalTrigPolyTanP, evalTrigPolyAtanP, evalTrigPolyAsinP } from "./poly_trig_tables.cp";
export { evalExpLogPolyExpP, evalExpLogPolyExpm1Q, evalExpLogPolyLogLg, evalExpLogPolyLog1pLp, evalExpLogPolyCbrtP } from "./poly_exp_log_tables.cp";
export { evalSpecialPolyErfP, evalSpecialPolyErfcQ, evalSpecialPolyLgammaA, evalSpecialPolyJ0R, evalSpecialPolyJ1R } from "./poly_special_tables.cp";
export { BuiltinUnitSpec1, lookupUnitSpec1 } from "./builtin_unit_1.cp";
export { BuiltinUnitSpec2, lookupUnitSpec2 } from "./builtin_unit_2.cp";
export { BuiltinUnitSpec3, lookupUnitSpec3 } from "./builtin_unit_3.cp";
export { BuiltinUnitSpec4, lookupUnitSpec4 } from "./builtin_unit_4.cp";
export { BuiltinUnitSpec5, lookupUnitSpec5 } from "./builtin_unit_5.cp";
export { BuiltinUnitSpec6, lookupUnitSpec6 } from "./builtin_unit_6.cp";
export { BuiltinUnitSpec7, lookupUnitSpec7 } from "./builtin_unit_7.cp";
export { TrigEdgeCase, edgeCountTrigEdge } from "./ieee_edge_trig.cp";
export { ExpLogEdgeCase, edgeCountExpLogEdge } from "./ieee_edge_exp_log.cp";
export { RoundRemEdgeCase, edgeCountRoundRemEdge } from "./ieee_edge_round_rem.cp";
export { SpecialEdgeCase, edgeCountSpecialEdge } from "./ieee_edge_special.cp";
export { SoftFloatEdgeCase, edgeCountSoftFloatEdge } from "./ieee_edge_softfloat.cp";
export { Int128EdgeCase, edgeCountInt128Edge } from "./ieee_edge_int128.cp";
export { F32KernelOracle, verifyAllF32Kernels } from "./libm_f32_kernels.cp";
export { TWO_OVER_PI_WORDS, F64KernelOracle, verifyAllF64Kernels } from "./libm_f64_kernels.cp";
export { binaryLongDivU32, binaryLongRemU32, gcdU64, gcdU128, verifyDivIdentityU64, verifyDivIdentityU128, verifyDivIdentityI128, verifySampleDivVectors } from "./int_div_algorithms.cp";
export { FloatConvVector, verifySampleFloatVectors } from "./soft_float_vectors.cp";
