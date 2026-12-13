// Source: crates.io/pulp@0.22.3 (https://github.com/sarah-quinones/pulp/, MIT) | Upstream LOC: 37283 -> CP LOC: 30159 (80.9%)
// Safe portable SIMD abstraction & runtime CPU feature dispatch in pure CP.

export {
    M8, M16, M32, M64, C32, C64,
    U8x16, I8x16, U16x8, I16x8, U32x4, I32x4, U64x2, I64x2,
    F32x4, F64x2, C32x2, C64x1, M8x16, M16x8, M32x4, M64x2,
    U8x32, I8x32, U16x16, I16x16, U32x8, I32x8, U64x4, I64x4,
    F32x8, F64x4, C32x4, C64x2, M8x32, M16x16, M32x8, M64x4,
    U8x64, I8x64, U16x32, I16x32, U32x16, I32x16, U64x8, I64x8,
    F32x16, F64x8, C32x8, C64x4, M8x64, M16x32, M32x16, M64x8,
} from "./types.cp";
export { CpuFeatures, ArchKind, Arch, SimdSliceSplit } from "./cpu_detect.cp";
export { Scalar } from "./scalar.cp";
export { X86V1Int } from "./x86_v1_int.cp";
export { X86V1Float } from "./x86_v1_float.cp";
export { X86V2Int } from "./x86_v2_int.cp";
export { X86V2Float } from "./x86_v2_float.cp";
export { X86V3Int } from "./x86_v3_int.cp";
export { X86V3Float } from "./x86_v3_float.cp";
export { X86V4Int } from "./x86_v4_int.cp";
export { X86V4Float } from "./x86_v4_float.cp";
export { NeonInt } from "./aarch64_neon_int.cp";
export { NeonFloat } from "./aarch64_neon_float.cp";
export { WasmSimd128Int } from "./wasm_simd128_int.cp";
export { WasmSimd128Float } from "./wasm_simd128_float.cp";
export { SseArch } from "./core_arch_sse.cp";
export { AvxArch } from "./core_arch_avx.cp";
export { Avx2ExtArch } from "./core_arch_avx2_ext.cp";
export { Avx512Arch } from "./core_arch_avx512.cp";
export { Avx512BwDqArch } from "./core_arch_avx512_bwdq.cp";
export { Avx512MathArch } from "./core_arch_avx512_math.cp";
export { NeonArch } from "./core_arch_neon.cp";
export { NeonExtArch } from "./core_arch_aarch64_ext.cp";
export { NeonAdvArch } from "./core_arch_aarch64_adv.cp";
export { WasmSimd128Arch } from "./core_arch_wasm.cp";
export { WasmSimd128ExtArch } from "./core_arch_wasm_ext.cp";
export { SimdShuffle } from "./core_arch_shuffle.cp";
export { SimdConvert } from "./core_arch_convert.cp";
export { X86ShiftArch } from "./core_arch_x86_shift.cp";
export { X86CmpArch } from "./core_arch_x86_cmp.cp";
export {
    dotF64,
    dotF32,
    axpyF64,
    scaleF64,
    normL2F64,
    complexConjDotC64,
} from "./kernels.cp";
export {
    addSlicesF64,
    subSlicesF64,
    mulSlicesF64,
    divSlicesF64,
    minSlicesF64,
    maxSlicesF64,
    sumF64,
    absMaxF64,
    reluF64,
    normL1F64,
    addSlicesF32,
    subSlicesF32,
    mulSlicesF32,
    divSlicesF32,
    minSlicesF32,
    maxSlicesF32,
    sumF32,
    absMaxF32,
    reluF32,
    normL1F32,
    sumI32,
    sumU32,
} from "./kernels_blas.cp";
