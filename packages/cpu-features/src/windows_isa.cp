// cpu-features::windows_isa — Windows IsProcessorFeaturePresent & PF_* feature mapping
const std = @import("std");
import { Aarch64Features } from "./aarch64_features.cp";
import { X86Features } from "./x86_features.cp";

/// Win32 `IsProcessorFeaturePresent` constants (`<winnt.h>`).
pub const PF_FLOATING_POINT_PRECISION_ERRATA: u32 = 0;
pub const PF_FLOATING_POINT_EMULATED: u32 = 1;
pub const PF_COMPARE_EXCHANGE_DOUBLE: u32 = 2;
pub const PF_MMX_INSTRUCTIONS_AVAILABLE: u32 = 3;
pub const PF_XMMI_INSTRUCTIONS_AVAILABLE: u32 = 6;
pub const PF_RDTSC_INSTRUCTION_AVAILABLE: u32 = 8;
pub const PF_XMMI64_INSTRUCTIONS_AVAILABLE: u32 = 10;
pub const PF_SSE3_INSTRUCTIONS_AVAILABLE: u32 = 13;
pub const PF_COMPARE_EXCHANGE128: u32 = 14;
pub const PF_ARM_VFP_32_REGISTERS_AVAILABLE: u32 = 18;
pub const PF_ARM_NEON_INSTRUCTIONS_AVAILABLE: u32 = 19;
pub const PF_ARM_V8_INSTRUCTIONS_AVAILABLE: u32 = 29;
pub const PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE: u32 = 30;
pub const PF_ARM_V8_CRC32_INSTRUCTIONS_AVAILABLE: u32 = 31;
pub const PF_ARM_V81_ATOMIC_INSTRUCTIONS_AVAILABLE: u32 = 34;
pub const PF_SSSE3_INSTRUCTIONS_AVAILABLE: u32 = 36;
pub const PF_SSE4_1_INSTRUCTIONS_AVAILABLE: u32 = 37;
pub const PF_SSE4_2_INSTRUCTIONS_AVAILABLE: u32 = 38;
pub const PF_AVX_INSTRUCTIONS_AVAILABLE: u32 = 39;
pub const PF_AVX2_INSTRUCTIONS_AVAILABLE: u32 = 40;
pub const PF_AVX512F_INSTRUCTIONS_AVAILABLE: u32 = 41;
pub const PF_ARM_V82_DP_INSTRUCTIONS_AVAILABLE: u32 = 43;
pub const PF_ARM_V83_JSCVT_INSTRUCTIONS_AVAILABLE: u32 = 44;
pub const PF_ARM_V83_LRCPC_INSTRUCTIONS_AVAILABLE: u32 = 45;

/// Simulated or captured Windows `PF_*` bitmask snapshot (64 flags).
pub struct WinProcessorFeatureMask {
    pub bits: u64,

    pub static fn empty(): WinProcessorFeatureMask {
        return WinProcessorFeatureMask{ bits: 0 };
    }

    pub fn set(*_, pf_id: u32) {
        if (pf_id < 64) {
            let sh: u6 = @intCast(pf_id);
            _.bits |= (@as(u64, 1) << sh);
        }
    }

    pub fn isPresent(pf_id: u32): bool {
        if (pf_id >= 64) return false;
        let sh: u6 = @intCast(pf_id);
        return ((_.bits >> sh) & 1) != 0;
    }
}

/// Convert Windows `PF_*` mask to `Aarch64Features` (Windows on ARM64).
pub fn parseWindowsAarch64Features(mask: WinProcessorFeatureMask): Aarch64Features {
    let f = Aarch64Features.empty();
    if (mask.isPresent(PF_ARM_V8_INSTRUCTIONS_AVAILABLE)) {
        f.fp = true;
        f.asimd = true;
    }
    if (mask.isPresent(PF_ARM_NEON_INSTRUCTIONS_AVAILABLE)) {
        f.asimd = true;
    }
    if (mask.isPresent(PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE)) {
        f.aes = true;
        f.pmull = true;
        f.sha1 = true;
        f.sha2 = true;
    }
    if (mask.isPresent(PF_ARM_V8_CRC32_INSTRUCTIONS_AVAILABLE)) {
        f.crc32 = true;
    }
    if (mask.isPresent(PF_ARM_V81_ATOMIC_INSTRUCTIONS_AVAILABLE)) {
        f.atomics = true;
    }
    if (mask.isPresent(PF_ARM_V82_DP_INSTRUCTIONS_AVAILABLE)) {
        f.asimddp = true;
    }
    if (mask.isPresent(PF_ARM_V83_JSCVT_INSTRUCTIONS_AVAILABLE)) {
        f.jscvt = true;
    }
    if (mask.isPresent(PF_ARM_V83_LRCPC_INSTRUCTIONS_AVAILABLE)) {
        f.lrcpc = true;
    }
    return f;
}

/// Convert Windows `PF_*` mask to `X86Features`.
pub fn parseWindowsX86Features(mask: WinProcessorFeatureMask): X86Features {
    let f = X86Features.empty();
    f.cx8 = mask.isPresent(PF_COMPARE_EXCHANGE_DOUBLE);
    f.mmx = mask.isPresent(PF_MMX_INSTRUCTIONS_AVAILABLE);
    f.sse = mask.isPresent(PF_XMMI_INSTRUCTIONS_AVAILABLE);
    f.tsc = mask.isPresent(PF_RDTSC_INSTRUCTION_AVAILABLE);
    f.sse2 = mask.isPresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE);
    f.sse3 = mask.isPresent(PF_SSE3_INSTRUCTIONS_AVAILABLE);
    f.cx16 = mask.isPresent(PF_COMPARE_EXCHANGE128);
    f.ssse3 = mask.isPresent(PF_SSSE3_INSTRUCTIONS_AVAILABLE);
    f.sse4_1 = mask.isPresent(PF_SSE4_1_INSTRUCTIONS_AVAILABLE);
    f.sse4_2 = mask.isPresent(PF_SSE4_2_INSTRUCTIONS_AVAILABLE);
    f.avx = mask.isPresent(PF_AVX_INSTRUCTIONS_AVAILABLE);
    f.avx2 = mask.isPresent(PF_AVX2_INSTRUCTIONS_AVAILABLE);
    f.avx512f = mask.isPresent(PF_AVX512F_INSTRUCTIONS_AVAILABLE);
    return f;
}

/// Return symbolic name of a Windows `PF_*` constant.
pub fn winPfName(pf_id: u32): []const u8 {
    return switch (pf_id) {
        PF_COMPARE_EXCHANGE_DOUBLE => "PF_COMPARE_EXCHANGE_DOUBLE",
        PF_MMX_INSTRUCTIONS_AVAILABLE => "PF_MMX_INSTRUCTIONS_AVAILABLE",
        PF_XMMI_INSTRUCTIONS_AVAILABLE => "PF_XMMI_INSTRUCTIONS_AVAILABLE",
        PF_RDTSC_INSTRUCTION_AVAILABLE => "PF_RDTSC_INSTRUCTION_AVAILABLE",
        PF_XMMI64_INSTRUCTIONS_AVAILABLE => "PF_XMMI64_INSTRUCTIONS_AVAILABLE",
        PF_SSE3_INSTRUCTIONS_AVAILABLE => "PF_SSE3_INSTRUCTIONS_AVAILABLE",
        PF_COMPARE_EXCHANGE128 => "PF_COMPARE_EXCHANGE128",
        PF_ARM_NEON_INSTRUCTIONS_AVAILABLE => "PF_ARM_NEON_INSTRUCTIONS_AVAILABLE",
        PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE => "PF_ARM_V8_CRYPTO_INSTRUCTIONS_AVAILABLE",
        PF_ARM_V8_CRC32_INSTRUCTIONS_AVAILABLE => "PF_ARM_V8_CRC32_INSTRUCTIONS_AVAILABLE",
        PF_ARM_V81_ATOMIC_INSTRUCTIONS_AVAILABLE => "PF_ARM_V81_ATOMIC_INSTRUCTIONS_AVAILABLE",
        PF_SSSE3_INSTRUCTIONS_AVAILABLE => "PF_SSSE3_INSTRUCTIONS_AVAILABLE",
        PF_SSE4_1_INSTRUCTIONS_AVAILABLE => "PF_SSE4_1_INSTRUCTIONS_AVAILABLE",
        PF_SSE4_2_INSTRUCTIONS_AVAILABLE => "PF_SSE4_2_INSTRUCTIONS_AVAILABLE",
        PF_AVX_INSTRUCTIONS_AVAILABLE => "PF_AVX_INSTRUCTIONS_AVAILABLE",
        PF_AVX2_INSTRUCTIONS_AVAILABLE => "PF_AVX2_INSTRUCTIONS_AVAILABLE",
        PF_AVX512F_INSTRUCTIONS_AVAILABLE => "PF_AVX512F_INSTRUCTIONS_AVAILABLE",
        else => "PF_UNKNOWN",
    };
}
