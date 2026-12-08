// CPU SIMD feature detection and dispatch level selection for av-scenechange.
const std = @import("std");
const builtin = @import("builtin");

/// Ordered SIMD acceleration tiers supported by av-scenechange kernels.
pub const CpuFeatureLevel = enum(u8) {
    Native = 0,
    Sse2 = 1,
    Ssse3 = 2,
    Sse41 = 3,
    Avx2 = 4,
    Avx512Icl = 5,
    Neon = 6,

    pub fn name(): []const u8 {
        return switch (_) {
            .Native => "native",
            .Sse2 => "sse2",
            .Ssse3 => "ssse3",
            .Sse41 => "sse4.1",
            .Avx2 => "avx2",
            .Avx512Icl => "avx512icl",
            .Neon => "neon",
        };
    }

    pub fn vectorWidthBytes(): usize {
        return switch (_) {
            .Native => 8,
            .Sse2, .Ssse3, .Sse41, .Neon => 16,
            .Avx2 => 32,
            .Avx512Icl => 64,
        };
    }
};

/// Snapshot of compile-time detected CPU SIMD capabilities.
pub const CpuFeatures = struct {
    sse2: bool,
    ssse3: bool,
    sse4_1: bool,
    avx2: bool,
    avx512icl: bool,
    neon: bool,

    pub static fn detect(): CpuFeatures {
        return CpuFeatures {
            sse2: hasSse2(),
            ssse3: hasSsse3(),
            sse4_1: hasSse4(),
            avx2: hasAvx2(),
            avx512icl: hasAvx512icl(),
            neon: hasNeon(),
        };
    }

    pub fn bestLevel(): CpuFeatureLevel {
        if (_.avx512icl) return .Avx512Icl;
        if (_.avx2) return .Avx2;
        if (_.sse4_1) return .Sse41;
        if (_.ssse3) return .Ssse3;
        if (_.sse2) return .Sse2;
        if (_.neon) return .Neon;
        return .Native;
    }

    pub fn supports(level: CpuFeatureLevel): bool {
        return switch (level) {
            .Native => true,
            .Sse2 => _.sse2,
            .Ssse3 => _.ssse3,
            .Sse41 => _.sse4_1,
            .Avx2 => _.avx2,
            .Avx512Icl => _.avx512icl,
            .Neon => _.neon,
        };
    }
};

pub fn hasSse2(): bool {
    if (comptime builtin.cpu.arch == .x86_64) {
        return std.Target.x86.featureSetHas(builtin.cpu.features, .sse2);
    }
    return false;
}

pub fn hasSsse3(): bool {
    if (comptime builtin.cpu.arch == .x86_64) {
        return std.Target.x86.featureSetHas(builtin.cpu.features, .ssse3);
    }
    return false;
}

pub fn hasSse4(): bool {
    if (comptime builtin.cpu.arch == .x86_64) {
        return std.Target.x86.featureSetHas(builtin.cpu.features, .sse4_1);
    }
    return false;
}

pub fn hasAvx2(): bool {
    if (comptime builtin.cpu.arch == .x86_64) {
        return std.Target.x86.featureSetHas(builtin.cpu.features, .avx2);
    }
    return false;
}

pub fn hasAvx512icl(): bool {
    if (comptime builtin.cpu.arch == .x86_64) {
        return std.Target.x86.featureSetHas(builtin.cpu.features, .avx512f) and
            std.Target.x86.featureSetHas(builtin.cpu.features, .avx512cd) and
            std.Target.x86.featureSetHas(builtin.cpu.features, .avx512bw) and
            std.Target.x86.featureSetHas(builtin.cpu.features, .avx512dq) and
            std.Target.x86.featureSetHas(builtin.cpu.features, .avx512vl);
    }
    return false;
}

pub fn hasNeon(): bool {
    if (comptime builtin.cpu.arch == .aarch64) {
        return std.Target.aarch64.featureSetHas(builtin.cpu.features, .neon);
    }
    return false;
}
