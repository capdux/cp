// cpu-features::feature_catalog — Cross-architecture CPU feature metadata, descriptions, and report formatter
const std = @import("std");
import { CpuArch, CpuFeaturesResult } from "./detect.cp";

/// Static metadata describing a single CPU instruction set extension.
pub struct FeatureDescriptor {
    pub name: []const u8,
    pub arch: CpuArch,
    pub category: []const u8,
    pub summary: []const u8,
    pub simd_width_bits: u16,
}

/// Look up descriptor metadata for an x86/x86_64 feature flag.
pub fn lookupX86FeatureMeta(name: []const u8): FeatureDescriptor? {
    if (std.mem.eql(u8, name, "fpu")) return FeatureDescriptor{ name: "fpu", arch: .x86, category: "fp", summary: "x87 Floating Point Unit", simd_width_bits: 80 };
    if (std.mem.eql(u8, name, "tsc")) return FeatureDescriptor{ name: "tsc", arch: .x86, category: "timer", summary: "Time Stamp Counter (RDTSC)", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "cx8")) return FeatureDescriptor{ name: "cx8", arch: .x86, category: "atomic", summary: "CMPXCHG8B 64-bit atomic compare-exchange", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "cx16")) return FeatureDescriptor{ name: "cx16", arch: .x86, category: "atomic", summary: "CMPXCHG16B 128-bit atomic compare-exchange", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "mmx")) return FeatureDescriptor{ name: "mmx", arch: .x86, category: "simd", summary: "MMX 64-bit integer SIMD", simd_width_bits: 64 };
    if (std.mem.eql(u8, name, "sse")) return FeatureDescriptor{ name: "sse", arch: .x86, category: "simd", summary: "Streaming SIMD Extensions", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sse2")) return FeatureDescriptor{ name: "sse2", arch: .x86, category: "simd", summary: "Streaming SIMD Extensions 2", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sse3")) return FeatureDescriptor{ name: "sse3", arch: .x86, category: "simd", summary: "Streaming SIMD Extensions 3", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "ssse3")) return FeatureDescriptor{ name: "ssse3", arch: .x86, category: "simd", summary: "Supplemental SSE3", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sse4_1")) return FeatureDescriptor{ name: "sse4_1", arch: .x86, category: "simd", summary: "SSE 4.1 vector blends and dot products", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sse4_2")) return FeatureDescriptor{ name: "sse4_2", arch: .x86, category: "simd", summary: "SSE 4.2 string compare and CRC32C", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "avx")) return FeatureDescriptor{ name: "avx", arch: .x86, category: "simd", summary: "Advanced Vector Extensions (256-bit FP)", simd_width_bits: 256 };
    if (std.mem.eql(u8, name, "avx2")) return FeatureDescriptor{ name: "avx2", arch: .x86, category: "simd", summary: "Advanced Vector Extensions 2 (256-bit int)", simd_width_bits: 256 };
    if (std.mem.eql(u8, name, "fma3")) return FeatureDescriptor{ name: "fma3", arch: .x86, category: "simd", summary: "3-operand Fused Multiply-Add", simd_width_bits: 256 };
    if (std.mem.eql(u8, name, "f16c")) return FeatureDescriptor{ name: "f16c", arch: .x86, category: "fp", summary: "Half-precision FP16 conversion instructions", simd_width_bits: 256 };
    if (std.mem.eql(u8, name, "bmi1")) return FeatureDescriptor{ name: "bmi1", arch: .x86, category: "bit", summary: "Bit Manipulation Instruction Set 1", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "bmi2")) return FeatureDescriptor{ name: "bmi2", arch: .x86, category: "bit", summary: "Bit Manipulation Instruction Set 2 (PEXT/PDEP)", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "popcnt")) return FeatureDescriptor{ name: "popcnt", arch: .x86, category: "bit", summary: "Hardware population count", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "lzcnt")) return FeatureDescriptor{ name: "lzcnt", arch: .x86, category: "bit", summary: "Leading zero count", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "adx")) return FeatureDescriptor{ name: "adx", arch: .x86, category: "bigint", summary: "Multi-precision ADCX/ADOX carry-chain extensions", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "aes")) return FeatureDescriptor{ name: "aes", arch: .x86, category: "crypto", summary: "AES-NI hardware encryption rounds", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "vaes")) return FeatureDescriptor{ name: "vaes", arch: .x86, category: "crypto", summary: "Vector AES (256/512-bit parallel AES)", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "pclmulqdq")) return FeatureDescriptor{ name: "pclmulqdq", arch: .x86, category: "crypto", summary: "Carry-less multiplication for GCM/CRC", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "vpclmulqdq")) return FeatureDescriptor{ name: "vpclmulqdq", arch: .x86, category: "crypto", summary: "Vector carry-less multiplication", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "sha")) return FeatureDescriptor{ name: "sha", arch: .x86, category: "crypto", summary: "Intel SHA-1 / SHA-256 hardware acceleration", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "rdrnd")) return FeatureDescriptor{ name: "rdrnd", arch: .x86, category: "crypto", summary: "Hardware DRBG random number instruction", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "rdseed")) return FeatureDescriptor{ name: "rdseed", arch: .x86, category: "crypto", summary: "Hardware entropy seed instruction", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "avx512f")) return FeatureDescriptor{ name: "avx512f", arch: .x86, category: "simd", summary: "AVX-512 Foundation", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "avx512cd")) return FeatureDescriptor{ name: "avx512cd", arch: .x86, category: "simd", summary: "AVX-512 Conflict Detection", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "avx512bw")) return FeatureDescriptor{ name: "avx512bw", arch: .x86, category: "simd", summary: "AVX-512 Byte and Word instructions", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "avx512dq")) return FeatureDescriptor{ name: "avx512dq", arch: .x86, category: "simd", summary: "AVX-512 Doubleword and Quadword instructions", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "avx512vl")) return FeatureDescriptor{ name: "avx512vl", arch: .x86, category: "simd", summary: "AVX-512 Vector Length Extensions (128/256)", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "avx512vnni")) return FeatureDescriptor{ name: "avx512vnni", arch: .x86, category: "ai", summary: "AVX-512 Vector Neural Network Instructions", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "avx512_bf16")) return FeatureDescriptor{ name: "avx512_bf16", arch: .x86, category: "ai", summary: "AVX-512 BFloat16 dot products", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "avx512_fp16")) return FeatureDescriptor{ name: "avx512_fp16", arch: .x86, category: "ai", summary: "AVX-512 native FP16 arithmetic", simd_width_bits: 512 };
    if (std.mem.eql(u8, name, "amx_tile")) return FeatureDescriptor{ name: "amx_tile", arch: .x86, category: "ai", summary: "Advanced Matrix Extensions tile architecture", simd_width_bits: 8192 };
    if (std.mem.eql(u8, name, "amx_int8")) return FeatureDescriptor{ name: "amx_int8", arch: .x86, category: "ai", summary: "AMX INT8 matrix multiply", simd_width_bits: 8192 };
    if (std.mem.eql(u8, name, "amx_bf16")) return FeatureDescriptor{ name: "amx_bf16", arch: .x86, category: "ai", summary: "AMX BF16 matrix multiply", simd_width_bits: 8192 };
    return null;
}

/// Look up descriptor metadata for an AArch64 feature flag.
pub fn lookupAarch64FeatureMeta(name: []const u8): FeatureDescriptor? {
    if (std.mem.eql(u8, name, "fp")) return FeatureDescriptor{ name: "fp", arch: .aarch64, category: "fp", summary: "ARMv8 scalar floating-point", simd_width_bits: 64 };
    if (std.mem.eql(u8, name, "asimd")) return FeatureDescriptor{ name: "asimd", arch: .aarch64, category: "simd", summary: "ARMv8 Advanced SIMD (NEON)", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "aes")) return FeatureDescriptor{ name: "aes", arch: .aarch64, category: "crypto", summary: "ARMv8 AES instructions", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "pmull")) return FeatureDescriptor{ name: "pmull", arch: .aarch64, category: "crypto", summary: "Polynomial multiply long (64x64->128)", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sha1")) return FeatureDescriptor{ name: "sha1", arch: .aarch64, category: "crypto", summary: "ARMv8 SHA-1 acceleration", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sha2")) return FeatureDescriptor{ name: "sha2", arch: .aarch64, category: "crypto", summary: "ARMv8 SHA-256 acceleration", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sha3")) return FeatureDescriptor{ name: "sha3", arch: .aarch64, category: "crypto", summary: "ARMv8.2 SHA-3 / Keccak instructions", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sha512")) return FeatureDescriptor{ name: "sha512", arch: .aarch64, category: "crypto", summary: "ARMv8.2 SHA-512 acceleration", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "crc32")) return FeatureDescriptor{ name: "crc32", arch: .aarch64, category: "checksum", summary: "Hardware CRC32/CRC32C instructions", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "atomics")) return FeatureDescriptor{ name: "atomics", arch: .aarch64, category: "atomic", summary: "ARMv8.1 Large System Extensions (LSE)", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "asimddp")) return FeatureDescriptor{ name: "asimddp", arch: .aarch64, category: "ai", summary: "ARMv8.2 INT8 dot product (SDOT/UDOT)", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "i8mm")) return FeatureDescriptor{ name: "i8mm", arch: .aarch64, category: "ai", summary: "ARMv8.6 INT8 matrix multiply", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "bf16")) return FeatureDescriptor{ name: "bf16", arch: .aarch64, category: "ai", summary: "ARMv8.6 BFloat16 extensions", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "sve")) return FeatureDescriptor{ name: "sve", arch: .aarch64, category: "simd", summary: "Scalable Vector Extension", simd_width_bits: 256 };
    if (std.mem.eql(u8, name, "sve2")) return FeatureDescriptor{ name: "sve2", arch: .aarch64, category: "simd", summary: "Scalable Vector Extension 2", simd_width_bits: 256 };
    if (std.mem.eql(u8, name, "bti")) return FeatureDescriptor{ name: "bti", arch: .aarch64, category: "security", summary: "Branch Target Identification", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "mte")) return FeatureDescriptor{ name: "mte", arch: .aarch64, category: "security", summary: "Memory Tagging Extension", simd_width_bits: 0 };
    return null;
}

/// Look up descriptor metadata for a RISC-V extension flag.
pub fn lookupRiscvFeatureMeta(name: []const u8): FeatureDescriptor? {
    if (std.mem.eql(u8, name, "m")) return FeatureDescriptor{ name: "m", arch: .riscv, category: "int", summary: "Integer multiplication and division", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "a")) return FeatureDescriptor{ name: "a", arch: .riscv, category: "atomic", summary: "Atomic instructions (LR/SC/AMO)", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "f")) return FeatureDescriptor{ name: "f", arch: .riscv, category: "fp", summary: "Single-precision floating-point", simd_width_bits: 32 };
    if (std.mem.eql(u8, name, "d")) return FeatureDescriptor{ name: "d", arch: .riscv, category: "fp", summary: "Double-precision floating-point", simd_width_bits: 64 };
    if (std.mem.eql(u8, name, "c")) return FeatureDescriptor{ name: "c", arch: .riscv, category: "code", summary: "Compressed 16-bit instructions", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "v")) return FeatureDescriptor{ name: "v", arch: .riscv, category: "simd", summary: "RISC-V Vector Extension (RVV 1.0)", simd_width_bits: 128 };
    if (std.mem.eql(u8, name, "zba")) return FeatureDescriptor{ name: "zba", arch: .riscv, category: "bit", summary: "Address generation bit-manipulation", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "zbb")) return FeatureDescriptor{ name: "zbb", arch: .riscv, category: "bit", summary: "Basic bit-manipulation (clz/ctz/cpop)", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "zbc")) return FeatureDescriptor{ name: "zbc", arch: .riscv, category: "crypto", summary: "Carry-less multiplication", simd_width_bits: 0 };
    if (std.mem.eql(u8, name, "zbs")) return FeatureDescriptor{ name: "zbs", arch: .riscv, category: "bit", summary: "Single-bit manipulation", simd_width_bits: 0 };
    return null;
}

/// Format a human-readable multi-line diagnostic report for a `CpuFeaturesResult`.
pub fn formatFeatureReport(allocator: std.mem.Allocator, res: CpuFeaturesResult): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "arch        : ");
    try out.appendSlice(allocator, res.arch.name());
    try out.append(allocator, '\n');
    if (res.brand.len > 0) {
        try out.appendSlice(allocator, "brand       : ");
        try out.appendSlice(allocator, res.brand);
        try out.append(allocator, '\n');
    }
    if (res.uarch.len > 0) {
        try out.appendSlice(allocator, "uarch       : ");
        try out.appendSlice(allocator, res.uarch);
        try out.append(allocator, '\n');
    }
    if (res.psabi_level.len > 0) {
        try out.appendSlice(allocator, "psabi_level : ");
        try out.appendSlice(allocator, res.psabi_level);
        try out.append(allocator, '\n');
    }
    try out.appendSlice(allocator, "flags       : ");
    const names = try res.flagNames(allocator);
    defer allocator.free(names);
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (i > 0) try out.append(allocator, ' ');
        try out.appendSlice(allocator, names[i]);
    }
    try out.append(allocator, '\n');
    return try out.toOwnedSlice(allocator);
}

/// Filter enabled flags from a `CpuFeaturesResult` by category (e.g. `"crypto"`, `"simd"`, `"ai"`).
pub fn filterFlagsByCategory(allocator: std.mem.Allocator, res: CpuFeaturesResult, category: []const u8): ![][]const u8 {
    const all_names = try res.flagNames(allocator);
    defer allocator.free(all_names);
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);

    for (name of all_names) {
        let meta: FeatureDescriptor? = switch (res.arch) {
            .x86 => lookupX86FeatureMeta(name),
            .aarch64 => lookupAarch64FeatureMeta(name),
            .riscv => lookupRiscvFeatureMeta(name),
            else => null,
        };
        if (d := meta) {
            if (std.mem.eql(u8, d.category, category)) {
                try out.append(allocator, name);
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Check if a `CpuFeaturesResult` satisfies every flag name listed in `required_flags`.
pub fn hasAllFlags(res: CpuFeaturesResult, required_flags: []const []const u8): bool {
    for (flag of required_flags) {
        if (!res.hasFlag(flag)) return false;
    }
    return true;
}

/// Check if a `CpuFeaturesResult` satisfies at least one flag name listed in `candidate_flags`.
pub fn hasAnyFlag(res: CpuFeaturesResult, candidate_flags: []const []const u8): bool {
    for (flag of candidate_flags) {
        if (res.hasFlag(flag)) return true;
    }
    return false;
}

/// Count how many flags from `list` are supported by `res`.
pub fn countMatchingFlags(res: CpuFeaturesResult, list: []const []const u8): usize {
    let n: usize = 0;
    for (flag of list) {
        if (res.hasFlag(flag)) n += 1;
    }
    return n;
}

/// Estimate recommended memory alignment in bytes for SIMD loads/stores on `res`.
pub fn recommendedSimdAlignmentBytes(res: CpuFeaturesResult): usize {
    return switch (res.arch) {
        .x86 => if (res.x86.avx512f) 64 else if (res.x86.avx or res.x86.avx2) 32 else 16,
        .aarch64 => if (res.aarch64.sve or res.aarch64.sve2) 32 else 16,
        .loongarch => if (res.loongarch.lasx) 32 else 16,
        else => 16,
    };
}

/// Return true if hardware accelerated AES-GCM (AES + carry-less multiply) is available.
pub fn supportsHardwareAesGcm(res: CpuFeaturesResult): bool {
    return switch (res.arch) {
        .x86 => (res.x86.aes or res.x86.vaes) and (res.x86.pclmulqdq or res.x86.vpclmulqdq),
        .aarch64 => res.aarch64.aes and res.aarch64.pmull,
        .arm => res.arm.aes and res.arm.pmull,
        .ppc => res.ppc.vcryp,
        .s390x => res.s390x.msa,
        .riscv => res.riscv.zkn and res.riscv.zbc,
        else => false,
    };
}

/// Return true if hardware accelerated SHA-256 is available.
pub fn supportsHardwareSha256(res: CpuFeaturesResult): bool {
    return switch (res.arch) {
        .x86 => res.x86.sha,
        .aarch64 => res.aarch64.sha2,
        .arm => res.arm.sha2,
        .ppc => res.ppc.vcryp,
        .riscv => res.riscv.zknh or res.riscv.zkn,
        .s390x => res.s390x.msa,
        .loongarch => res.loongarch.crypto,
        else => false,
    };
}

/// Return true if hardware accelerated CRC32/CRC32C is available.
pub fn supportsHardwareCrc32(res: CpuFeaturesResult): bool {
    return switch (res.arch) {
        .x86 => res.x86.sse4_2,
        .aarch64 => res.aarch64.crc32,
        .arm => res.arm.crc32,
        .mips => res.mips.crc32,
        .riscv => res.riscv.zbc,
        .loongarch => res.loongarch.crc32,
        else => false,
    };
}

/// Return true if dedicated AI matrix/dot-product acceleration is available.
pub fn supportsAiMatrixAccel(res: CpuFeaturesResult): bool {
    return switch (res.arch) {
        .x86 => res.x86.amx_int8 or res.x86.amx_bf16 or res.x86.avx512vnni or res.x86.avx_vnni,
        .aarch64 => res.aarch64.i8mm or res.aarch64.bf16 or res.aarch64.asimddp,
        .ppc => res.ppc.mma,
        .s390x => res.s390x.nnpa,
        else => false,
    };
}
