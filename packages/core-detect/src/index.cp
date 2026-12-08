// Source: crates.io/core_detect@1.0.0 (https://github.com/thomcc/core_detect, MIT/Apache-2.0) | Upstream LOC: 902 -> CP LOC: 800 (88.7%)
// Runtime CPU feature detection (`isX86FeatureDetected`, `cpuid`, `Feature`, `FeatureCache`, `vendorString`).

const std = @import("std");
import * as cache_mod from "./cache.cp";
import * as x86_mod from "./x86.cp";
import * as arch_other_mod from "./arch_other.cp";

export {
    cache_mod,
    x86_mod,
    arch_other_mod,
};

pub const Aarch64Feature = arch_other_mod.Aarch64Feature;
pub const ArmFeature = arch_other_mod.ArmFeature;
pub const RiscvFeature = arch_other_mod.RiscvFeature;
pub const CpuSignature = arch_other_mod.CpuSignature;
pub const brandString = arch_other_mod.brandString;
pub const cacheLineSize = arch_other_mod.cacheLineSize;
pub const cpuSignature = arch_other_mod.cpuSignature;

pub const Initializer = cache_mod.Initializer;
pub const FeatureCache = cache_mod.FeatureCache;
pub const Feature = x86_mod.Feature;
pub const CpuidResult = x86_mod.CpuidResult;
pub const cpuid = x86_mod.cpuid;
pub const cpuidCount = x86_mod.cpuidCount;
pub const xgetbv = x86_mod.xgetbv;
pub const detectX86Features = x86_mod.detectX86Features;
pub const vendorString = x86_mod.vendorString;
pub const checkFor = x86_mod.checkFor;
pub const isX86FeatureDetected = x86_mod.isX86FeatureDetected;
pub const cachedSnapshot = x86_mod.cachedSnapshot;
pub const resetCache = x86_mod.resetCache;

/// Convenience helper: return a human-readable summary list of all detected x86 features.
pub fn detectedFeatureNames(allocator: std.mem.Allocator): ![][]const u8 {
    let list = std.ArrayListUnmanaged([]const u8).empty;
    errdefer list.deinit(allocator);
    const snap = cachedSnapshot();
    const all_features: [42]Feature = .{
        .aes, .pclmulqdq, .rdrand, .rdseed, .tsc, .mmx, .sse, .sse2, .sse3, .ssse3,
        .sse4_1, .sse4_2, .sse4a, .sha, .avx, .avx2, .avx512f, .avx512cd, .avx512bw,
        .avx512dq, .avx512vl, .avx512vbmi, .avx512vnni, .avx512bitalg, .f16c, .fma,
        .bmi1, .bmi2, .abm, .lzcnt, .tbm, .popcnt, .fxsr, .xsave, .xsaveopt, .xsaves,
        .xsavec, .cmpxchg16b, .adx, .rtm, .avxvnni, .movbe,
    };
    let i: usize = 0;
    while (i < all_features.len) {
        if (snap.testBit(all_features[i].index())) {
            try list.append(allocator, all_features[i].name());
        }
        i += 1;
    }
    return list.toOwnedSlice(allocator);
}

/// Host architecture name string.
pub fn hostArchName(): []const u8 {
    return @tagName(@import("builtin").cpu.arch);
}

/// Check if current host is x86 or x86_64.
pub fn isHostX86(): bool {
    const a = @import("builtin").cpu.arch;
    return a == .x86_64 or a == .x86;
}
