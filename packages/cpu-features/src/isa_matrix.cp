// cpu-features::isa_matrix — Cross-architecture SIMD width, crypto, and kernel dispatch matrix
const std = @import("std");
import { CpuArch, CpuFeaturesResult } from "./detect.cp";

/// Optimal SIMD/scalar kernel tier selected for hot-loop dispatch.
pub enum SimdKernelTier {
    scalar,
    simd128,
    simd256,
    simd512,
    scalable_vector,
}

/// Cross-architecture capability summary derived from `CpuFeaturesResult`.
pub struct IsaCapabilities {
    pub arch: CpuArch,
    pub simd_bits: u16,
    pub kernel_tier: SimdKernelTier,
    pub has_aes: bool,
    pub has_sha256: bool,
    pub has_crc32: bool,
    pub has_fma: bool,
    pub has_fp16: bool,
    pub has_bf16: bool,
    pub has_int8_dotprod: bool,
    pub has_atomics_fast: bool,

    pub static fn fromResult(res: CpuFeaturesResult): IsaCapabilities {
        return switch (res.arch) {
            .x86 => fromX86(res),
            .aarch64 => fromAarch64(res),
            .arm => fromArm(res),
            .ppc => fromPpc(res),
            .riscv => fromRiscv(res),
            .s390x => fromS390x(res),
            .loongarch => fromLoongarch(res),
            .mips => fromMips(res),
            .unknown => IsaCapabilities{
                arch: .unknown,
                simd_bits: 0,
                kernel_tier: .scalar,
                has_aes: false,
                has_sha256: false,
                has_crc32: false,
                has_fma: false,
                has_fp16: false,
                has_bf16: false,
                has_int8_dotprod: false,
                has_atomics_fast: false,
            },
        };
    }

    pub fn simdLanesF32(): usize {
        return @as(usize, _.simd_bits) / 32;
    }

    pub fn simdLanesU8(): usize {
        return @as(usize, _.simd_bits) / 8;
    }

    pub fn tierName(): []const u8 {
        return switch (_.kernel_tier) {
            .scalar => "scalar",
            .simd128 => "simd128",
            .simd256 => "simd256",
            .simd512 => "simd512",
            .scalable_vector => "scalable-vector",
        };
    }
}

fn fromX86(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.x86;
    let bits: u16 = 0;
    let tier: SimdKernelTier = .scalar;
    if (f.avx512f) {
        bits = 512;
        tier = .simd512;
    } else if (f.avx2 or f.avx) {
        bits = 256;
        tier = .simd256;
    } else if (f.sse2 or f.sse) {
        bits = 128;
        tier = .simd128;
    }
    return IsaCapabilities{
        arch: .x86,
        simd_bits: bits,
        kernel_tier: tier,
        has_aes: f.aes or f.vaes,
        has_sha256: f.sha,
        has_crc32: f.sse4_2,
        has_fma: f.fma3 or f.fma4,
        has_fp16: f.f16c or f.avx512_fp16,
        has_bf16: f.avx512_bf16 or f.amx_bf16,
        has_int8_dotprod: f.avx512vnni or f.avx_vnni or f.amx_int8,
        has_atomics_fast: f.cx16,
    };
}

fn fromAarch64(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.aarch64;
    let bits: u16 = if (f.sve or f.sve2) 256 else if (f.asimd) 128 else 0;
    let tier: SimdKernelTier = if (f.sve or f.sve2) .scalable_vector else if (f.asimd) .simd128 else .scalar;
    return IsaCapabilities{
        arch: .aarch64,
        simd_bits: bits,
        kernel_tier: tier,
        has_aes: f.aes or f.sveaes,
        has_sha256: f.sha2,
        has_crc32: f.crc32,
        has_fma: f.fp and f.asimd,
        has_fp16: f.fphp or f.asimdhp,
        has_bf16: f.bf16 or f.svebf16,
        has_int8_dotprod: f.asimddp or f.i8mm,
        has_atomics_fast: f.atomics,
    };
}

fn fromArm(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.arm;
    return IsaCapabilities{
        arch: .arm,
        simd_bits: if (f.neon) 128 else 0,
        kernel_tier: if (f.neon) .simd128 else .scalar,
        has_aes: f.aes,
        has_sha256: f.sha2,
        has_crc32: f.crc32,
        has_fma: f.vfpv4,
        has_fp16: false,
        has_bf16: false,
        has_int8_dotprod: false,
        has_atomics_fast: f.lpae,
    };
}

fn fromPpc(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.ppc;
    let has_vec = f.altivec or f.vsx;
    return IsaCapabilities{
        arch: .ppc,
        simd_bits: if (has_vec) 128 else 0,
        kernel_tier: if (has_vec) .simd128 else .scalar,
        has_aes: f.vcryp,
        has_sha256: f.vcryp,
        has_crc32: false,
        has_fma: f.vsx,
        has_fp16: f.arch_3_00,
        has_bf16: f.mma,
        has_int8_dotprod: f.mma,
        has_atomics_fast: f.ppc64,
    };
}

fn fromRiscv(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.riscv;
    return IsaCapabilities{
        arch: .riscv,
        simd_bits: if (f.v) 128 else 0,
        kernel_tier: if (f.v) .scalable_vector else .scalar,
        has_aes: f.zkn,
        has_sha256: f.zknh or f.zkn,
        has_crc32: f.zbc,
        has_fma: f.f or f.d,
        has_fp16: f.zfh or f.zfhmin,
        has_bf16: false,
        has_int8_dotprod: f.v,
        has_atomics_fast: f.a,
    };
}

fn fromS390x(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.s390x;
    return IsaCapabilities{
        arch: .s390x,
        simd_bits: if (f.vx) 128 else 0,
        kernel_tier: if (f.vx) .simd128 else .scalar,
        has_aes: f.msa,
        has_sha256: f.msa,
        has_crc32: false,
        has_fma: f.vxe,
        has_fp16: f.nnpa,
        has_bf16: f.nnpa,
        has_int8_dotprod: f.nnpa,
        has_atomics_fast: f.zarch,
    };
}

fn fromLoongarch(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.loongarch;
    let bits: u16 = if (f.lasx) 256 else if (f.lsx) 128 else 0;
    let tier: SimdKernelTier = if (f.lasx) .simd256 else if (f.lsx) .simd128 else .scalar;
    return IsaCapabilities{
        arch: .loongarch,
        simd_bits: bits,
        kernel_tier: tier,
        has_aes: f.crypto,
        has_sha256: f.crypto,
        has_crc32: f.crc32,
        has_fma: f.fpu,
        has_fp16: false,
        has_bf16: false,
        has_int8_dotprod: f.lasx,
        has_atomics_fast: f.lam,
    };
}

fn fromMips(res: CpuFeaturesResult): IsaCapabilities {
    let f = res.mips;
    return IsaCapabilities{
        arch: .mips,
        simd_bits: if (f.msa) 128 else 0,
        kernel_tier: if (f.msa) .simd128 else .scalar,
        has_aes: false,
        has_sha256: false,
        has_crc32: f.crc32,
        has_fma: f.msa,
        has_fp16: false,
        has_bf16: false,
        has_int8_dotprod: false,
        has_atomics_fast: f.r6,
    };
}
