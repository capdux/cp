// Runtime CPU feature detection & SIMD architecture dispatcher.
// Port of crates.io/pulp/src/lib.rs (Arch) & src/core_arch/raw_cpuid_detect.rs.

const builtin = @import("builtin");

/// Detected or overridden CPU SIMD instruction set features.
pub struct CpuFeatures {
    // x86 / x86_64
    pub sse: bool,
    pub sse2: bool,
    pub sse3: bool,
    pub ssse3: bool,
    pub sse4_1: bool,
    pub sse4_2: bool,
    pub popcnt: bool,
    pub avx: bool,
    pub avx2: bool,
    pub fma: bool,
    pub bmi1: bool,
    pub bmi2: bool,
    pub f16c: bool,
    pub avx512f: bool,
    pub avx512cd: bool,
    pub avx512dq: bool,
    pub avx512bw: bool,
    pub avx512vl: bool,
    pub avx512ifma: bool,
    // aarch64
    pub neon: bool,
    pub aarch64_fp16: bool,
    pub aarch64_dotprod: bool,
    pub aarch64_fcma: bool,
    pub aarch64_i8mm: bool,
    // wasm32
    pub wasm_simd128: bool,

    pub static fn none(): CpuFeatures {
        return CpuFeatures {
            sse: false, sse2: false, sse3: false, ssse3: false,
            sse4_1: false, sse4_2: false, popcnt: false,
            avx: false, avx2: false, fma: false, bmi1: false, bmi2: false, f16c: false,
            avx512f: false, avx512cd: false, avx512dq: false, avx512bw: false, avx512vl: false, avx512ifma: false,
            neon: false, aarch64_fp16: false, aarch64_dotprod: false, aarch64_fcma: false, aarch64_i8mm: false,
            wasm_simd128: false,
        };
    }

    pub static fn detectHost(): CpuFeatures {
        let f = CpuFeatures.none();
        if (builtin.cpu.arch == .x86_64) {
            f.sse = true;
            f.sse2 = true;
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .sse3)) { f.sse3 = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .ssse3)) { f.ssse3 = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .sse4_1)) { f.sse4_1 = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .sse4_2)) { f.sse4_2 = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .popcnt)) { f.popcnt = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx)) { f.avx = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx2)) { f.avx2 = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .fma)) { f.fma = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .bmi)) { f.bmi1 = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .bmi2)) { f.bmi2 = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .f16c)) { f.f16c = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx512f)) { f.avx512f = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx512cd)) { f.avx512cd = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx512dq)) { f.avx512dq = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx512bw)) { f.avx512bw = true; }
            if (std.Target.x86.featureSetHas(builtin.cpu.features, .avx512vl)) { f.avx512vl = true; }
        } else if (builtin.cpu.arch == .aarch64) {
            f.neon = true;
        } else if (builtin.cpu.arch == .wasm32 || builtin.cpu.arch == .wasm64) {
            f.wasm_simd128 = true;
        }
        return f;
    }

    pub fn hasX86V1(): bool { return _.sse && _.sse2; }
    pub fn hasX86V2(): bool { return _.hasX86V1() && _.sse3 && _.ssse3 && _.sse4_1 && _.sse4_2; }
    pub fn hasX86V3(): bool { return _.hasX86V2() && _.avx && _.avx2 && _.fma; }
    pub fn hasX86V4(): bool { return _.hasX86V3() && _.avx512f && _.avx512cd && _.avx512dq && _.avx512bw && _.avx512vl; }
}

/// Active SIMD dispatch tier selected by `Arch`.
pub enum ArchKind {
    Scalar,
    X86V1,
    X86V2,
    X86V3,
    X86V4,
    Aarch64Neon,
    WasmSimd128,

    pub fn name(): string {
        match (_) {
            .Scalar => return "Scalar",
            .X86V1 => return "x86-64-v1 (SSE2)",
            .X86V2 => return "x86-64-v2 (SSE4.2)",
            .X86V3 => return "x86-64-v3 (AVX2+FMA)",
            .X86V4 => return "x86-64-v4 (AVX-512)",
            .Aarch64Neon => return "AArch64 NEON",
            .WasmSimd128 => return "WASM SIMD128",
        }
    }

    pub fn registerBytes(): usize {
        match (_) {
            .Scalar => return 8,
            .X86V1 => return 16,
            .X86V2 => return 16,
            .X86V3 => return 32,
            .X86V4 => return 64,
            .Aarch64Neon => return 16,
            .WasmSimd128 => return 16,
        }
    }

    pub fn f64Lanes(): usize {
        return _.registerBytes() / 8;
    }

    pub fn f32Lanes(): usize {
        let r: usize = _.registerBytes() / 4;
        return if (r == 0) { 1 } else { r };
    }

    pub fn eq(other: ArchKind): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Runtime SIMD architecture dispatcher (`pulp::Arch`).
pub struct Arch {
    pub kind: ArchKind,
    pub features: CpuFeatures,

    pub static fn new(): Arch {
        let feats = CpuFeatures.detectHost();
        let kind: ArchKind = ArchKind.Scalar;
        if (feats.hasX86V4()) {
            kind = ArchKind.X86V4;
        } else if (feats.hasX86V3()) {
            kind = ArchKind.X86V3;
        } else if (feats.hasX86V2()) {
            kind = ArchKind.X86V2;
        } else if (feats.hasX86V1()) {
            kind = ArchKind.X86V1;
        } else if (feats.neon) {
            kind = ArchKind.Aarch64Neon;
        } else if (feats.wasm_simd128) {
            kind = ArchKind.WasmSimd128;
        }
        return Arch { kind: kind, features: feats };
    }

    pub static fn fromKind(kind: ArchKind): Arch {
        return Arch { kind: kind, features: CpuFeatures.none() };
    }

    pub fn registerBytes(): usize {
        return _.kind.registerBytes();
    }

    pub fn f64Lanes(): usize {
        return _.kind.f64Lanes();
    }

    pub fn f32Lanes(): usize {
        return _.kind.f32Lanes();
    }
}

/// Slice split result `(head_count_elements, tail_start_index)` for SIMD loop chunking.
pub struct SimdSliceSplit {
    pub vector_count: usize,
    pub tail_offset: usize,
    pub tail_len: usize,

    pub static fn compute(total_len: usize, lanes: usize): SimdSliceSplit {
        let w: usize = if (lanes == 0) { 1 } else { lanes };
        let vc: usize = total_len / w;
        let off: usize = vc * w;
        return SimdSliceSplit {
            vector_count: vc,
            tail_offset: off,
            tail_len: total_len - off,
        };
    }
}
