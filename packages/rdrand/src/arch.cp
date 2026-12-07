// Architecture detection, AMD family safety guard, and entropy step primitives.
const std = @import("std");
const builtin = @import("builtin");
import { fillRandom } from "cap:crypto";
import { RdrandError } from "./errors.cp";

/// Intel DRNG Software Implementation Guide recommends up to 10 retries for RDRAND.
pub const RDRAND_MAX_RETRIES: u32 = 10;

/// RDSEED may temporarily exhaust the hardware entropy pool; retry up to 127 times with pause.
pub const RDSEED_MAX_RETRIES: u32 = 127;

/// On AMD processor families < 0x17, RDRAND and RDSEED can return 0 while reporting success.
/// Unconditionally disable hardware RDRAND/RDSEED on affected AMD families.
pub const FIRST_GOOD_AMD_FAMILY: u32 = 0x17;

/// CPUID vendor signature constants for "AuthenticAMD".
pub const AMD_VENDOR_EBX: u32 = 0x68747541;
pub const AMD_VENDOR_ECX: u32 = 0x444D4163;
pub const AMD_VENDOR_EDX: u32 = 0x69746E65;

/// CPUID leaf 1 ECX bit 30 indicates RDRAND support.
pub const CPUID_ECX_RDRAND_BIT: u32 = 1 << 30;

/// CPUID leaf 7 subleaf 0 EBX bit 18 indicates RDSEED support.
pub const CPUID_EBX_RDSEED_BIT: u32 = 1 << 18;

/// Raw x86 CPUID register result.
pub struct CpuidResult {
    pub eax: u32 = 0,
    pub ebx: u32 = 0,
    pub ecx: u32 = 0,
    pub edx: u32 = 0,
}

/// Detected CPU hardware RNG capabilities.
pub struct CpuFeatures {
    pub arch_name: []const u8,
    pub is_authentic_amd: bool,
    pub amd_family: u32,
    pub raw_has_rdrand: bool,
    pub raw_has_rdseed: bool,
    pub rdrand_available: bool,
    pub rdseed_available: bool,

    /// Detects CPU hardware RNG features safely across x86_64, x86, aarch64, and other targets.
    pub static fn detect(): CpuFeatures {
        const arch_name = @tagName(builtin.cpu.arch);

        if (builtin.cpu.arch == .x86_64 || builtin.cpu.arch == .x86) {
            const has_rdrand_ct = std.Target.x86.featureSetHas(builtin.cpu.features, .rdrnd);
            const has_rdseed_ct = std.Target.x86.featureSetHas(builtin.cpu.features, .rdseed);
            const leaf0 = queryCpuid(0, 0);
            const is_amd = isAuthenticAmd(leaf0);
            const leaf1 = queryCpuid(1, 0);
            const fam = decodeAmdFamily(leaf1);
            const leaf7 = if (leaf0.eax >= 7) queryCpuid(7, 0) else CpuidResult {};

            const raw_rdrand = has_rdrand_ct || hasRdrandBit(leaf1);
            const raw_rdseed = has_rdseed_ct || hasRdseedBit(leaf7);

            const safe_amd = !is_amd || fam >= FIRST_GOOD_AMD_FAMILY;
            return CpuFeatures {
                arch_name: arch_name,
                is_authentic_amd: is_amd,
                amd_family: fam,
                raw_has_rdrand: raw_rdrand,
                raw_has_rdseed: raw_rdseed,
                rdrand_available: raw_rdrand && safe_amd,
                rdseed_available: raw_rdseed && safe_amd,
            };
        }

        if (builtin.cpu.arch == .aarch64) {
            const has_rand = std.Target.aarch64.featureSetHas(builtin.cpu.features, .rand);
            return CpuFeatures {
                arch_name: arch_name,
                is_authentic_amd: false,
                amd_family: 0,
                raw_has_rdrand: has_rand,
                raw_has_rdseed: has_rand,
                rdrand_available: has_rand,
                rdseed_available: has_rand,
            };
        }

        return CpuFeatures {
            arch_name: arch_name,
            is_authentic_amd: false,
            amd_family: 0,
            raw_has_rdrand: false,
            raw_has_rdseed: false,
            rdrand_available: false,
            rdseed_available: false,
        };
    }
}

/// Checks whether CPUID leaf 0 matches the "AuthenticAMD" vendor string.
pub fn isAuthenticAmd(leaf0: CpuidResult): bool {
    return leaf0.ebx == AMD_VENDOR_EBX && leaf0.ecx == AMD_VENDOR_ECX && leaf0.edx == AMD_VENDOR_EDX;
}

/// Extracts the effective AMD CPU family from CPUID leaf 1 EAX.
pub fn decodeAmdFamily(leaf1: CpuidResult): u32 {
    return ((leaf1.eax >> 8) & 0xF) + ((leaf1.eax >> 20) & 0xFF);
}

/// Checks CPUID leaf 1 ECX bit 30 for RDRAND support.
pub fn hasRdrandBit(leaf1: CpuidResult): bool {
    return (leaf1.ecx & CPUID_ECX_RDRAND_BIT) == CPUID_ECX_RDRAND_BIT;
}

/// Checks CPUID leaf 7 EBX bit 18 for RDSEED support.
pub fn hasRdseedBit(leaf7: CpuidResult): bool {
    return (leaf7.ebx & CPUID_EBX_RDSEED_BIT) == CPUID_EBX_RDSEED_BIT;
}

/// Executes CPUID on x86_64; returns zeroes on other architectures.
pub fn queryCpuid(leaf: u32, subleaf: u32): CpuidResult {
    if (comptime builtin.cpu.arch == .x86_64) {
        let eax: u32 = 0;
        let ebx: u32 = 0;
        let ecx: u32 = 0;
        let edx: u32 = 0;
        asm volatile ("cpuid"
            : [eax] "={eax}" (eax),
              [ebx] "={ebx}" (ebx),
              [ecx] "={ecx}" (ecx),
              [edx] "={edx}" (edx),
            : [leaf] "{eax}" (leaf),
              [subleaf] "{ecx}" (subleaf),
        );
        return CpuidResult { eax: eax, ebx: ebx, ecx: ecx, edx: edx };
    }
    * = leaf;
    * = subleaf;
    return CpuidResult {};
}

/// Returns true if hardware RDRAND (or aarch64 RNDR) is safely available on this host.
pub fn isRdrandAvailable(): bool {
    return CpuFeatures.detect().rdrand_available;
}

/// Returns true if hardware RDSEED (or aarch64 RNDRRS) is safely available on this host.
pub fn isRdseedAvailable(): bool {
    return CpuFeatures.detect().rdseed_available;
}

/// Result of a single hardware RNG step attempt.
pub struct StepResult64 {
    pub value: u64,
    pub ok: bool,
}

/// Result of a single 32-bit hardware RNG step attempt.
pub struct StepResult32 {
    pub value: u32,
    pub ok: bool,
}

/// Portable CSPRNG 64-bit word backed by `cap:crypto` `fillRandom`.
pub fn cryptoStep64(): u64 {
    let buf: [8]u8 = undefined;
    fillRandom(&buf);
    return std.mem.readInt(u64, &buf, .little);
}

/// Portable CSPRNG 32-bit word backed by `cap:crypto` `fillRandom`.
pub fn cryptoStep32(): u32 {
    let buf: [4]u8 = undefined;
    fillRandom(&buf);
    return std.mem.readInt(u32, &buf, .little);
}

/// Portable CSPRNG 16-bit word backed by `cap:crypto` `fillRandom`.
pub fn cryptoStep16(): u16 {
    let buf: [2]u8 = undefined;
    fillRandom(&buf);
    return std.mem.readInt(u16, &buf, .little);
}

/// Executes a single x86_64 `rdrand` 64-bit instruction when available; otherwise signals failure.
pub fn hwRdrand64Step(): StepResult64 {
    if (comptime builtin.cpu.arch == .x86_64) {
        let val: u64 = 0;
        let ok: u8 = 0;
        asm volatile ("rdrand %[val]; setc %[ok]"
            : [val] "=r" (val),
              [ok] "=r" (ok),
        );
        return StepResult64 { value: val, ok: ok != 0 };
    }
    return StepResult64 { value: 0, ok: false };
}

/// Executes a single x86_64 `rdrand` 32-bit instruction when available; otherwise signals failure.
pub fn hwRdrand32Step(): StepResult32 {
    if (comptime builtin.cpu.arch == .x86_64) {
        let val: u32 = 0;
        let ok: u8 = 0;
        asm volatile ("rdrand %[val]; setc %[ok]"
            : [val] "=r" (val),
              [ok] "=r" (ok),
        );
        return StepResult32 { value: val, ok: ok != 0 };
    }
    return StepResult32 { value: 0, ok: false };
}

/// Executes a single x86_64 `rdseed` 64-bit instruction when available; otherwise signals failure.
pub fn hwRdseed64Step(): StepResult64 {
    if (comptime builtin.cpu.arch == .x86_64) {
        let val: u64 = 0;
        let ok: u8 = 0;
        asm volatile ("rdseed %[val]; setc %[ok]"
            : [val] "=r" (val),
              [ok] "=r" (ok),
        );
        return StepResult64 { value: val, ok: ok != 0 };
    }
    return StepResult64 { value: 0, ok: false };
}

/// Executes a single x86_64 `rdseed` 32-bit instruction when available; otherwise signals failure.
pub fn hwRdseed32Step(): StepResult32 {
    if (comptime builtin.cpu.arch == .x86_64) {
        let val: u32 = 0;
        let ok: u8 = 0;
        asm volatile ("rdseed %[val]; setc %[ok]"
            : [val] "=r" (val),
              [ok] "=r" (ok),
        );
        return StepResult32 { value: val, ok: ok != 0 };
    }
    return StepResult32 { value: 0, ok: false };
}

/// Retries hardware RDRAND 64-bit up to `RDRAND_MAX_RETRIES` times.
pub fn loopRdrand64(retries_out: *u64): RdrandError!u64 {
    let idx: u32 = 0;
    while (true) {
        const res = hwRdrand64Step();
        if (res.ok) {
            return res.value;
        }
        if (idx == RDRAND_MAX_RETRIES) {
            return RdrandError.HardwareFailure;
        }
        idx += 1;
        retries_out.* += 1;
    }
}

/// Retries hardware RDRAND 32-bit up to `RDRAND_MAX_RETRIES` times.
pub fn loopRdrand32(retries_out: *u64): RdrandError!u32 {
    let idx: u32 = 0;
    while (true) {
        const res = hwRdrand32Step();
        if (res.ok) {
            return res.value;
        }
        if (idx == RDRAND_MAX_RETRIES) {
            return RdrandError.HardwareFailure;
        }
        idx += 1;
        retries_out.* += 1;
    }
}

/// Retries hardware RDSEED 64-bit up to `RDSEED_MAX_RETRIES` times with spin-loop pause.
pub fn loopRdseed64(retries_out: *u64): RdrandError!u64 {
    let idx: u32 = 0;
    while (true) {
        const res = hwRdseed64Step();
        if (res.ok) {
            return res.value;
        }
        if (idx == RDSEED_MAX_RETRIES) {
            return RdrandError.HardwareFailure;
        }
        idx += 1;
        retries_out.* += 1;
        std.atomic.spinLoopHint();
    }
}

/// Retries hardware RDSEED 32-bit up to `RDSEED_MAX_RETRIES` times with spin-loop pause.
pub fn loopRdseed32(retries_out: *u64): RdrandError!u32 {
    let idx: u32 = 0;
    while (true) {
        const res = hwRdseed32Step();
        if (res.ok) {
            return res.value;
        }
        if (idx == RDSEED_MAX_RETRIES) {
            return RdrandError.HardwareFailure;
        }
        idx += 1;
        retries_out.* += 1;
        std.atomic.spinLoopHint();
    }
}
