// x86 / x86_64 CPUID feature enumeration, CPUID instruction query, and feature name resolution.
const std = @import("std");
import { Initializer, FeatureCache } from "./cache.cp";

pub const Feature = enum(u32) {
    aes = 0,
    pclmulqdq = 1,
    rdrand = 2,
    rdseed = 3,
    tsc = 4,
    mmx = 5,
    sse = 6,
    sse2 = 7,
    sse3 = 8,
    ssse3 = 9,
    sse4_1 = 10,
    sse4_2 = 11,
    sse4a = 12,
    sha = 13,
    avx = 14,
    avx2 = 15,
    avx512f = 16,
    avx512cd = 17,
    avx512er = 18,
    avx512pf = 19,
    avx512bw = 20,
    avx512dq = 21,
    avx512vl = 22,
    avx512ifma = 23,
    avx512vbmi = 24,
    avx512vpopcntdq = 25,
    avx512vbmi2 = 26,
    avx512gfni = 27,
    avx512vaes = 28,
    avx512vpclmulqdq = 29,
    avx512vnni = 30,
    avx512bitalg = 31,
    avx512bf16 = 32,
    avx512vp2intersect = 33,
    f16c = 34,
    fma = 35,
    bmi1 = 36,
    bmi2 = 37,
    abm = 38,
    lzcnt = 39,
    tbm = 40,
    popcnt = 41,
    fxsr = 42,
    xsave = 43,
    xsaveopt = 44,
    xsaves = 45,
    xsavec = 46,
    cmpxchg16b = 47,
    adx = 48,
    rtm = 49,
    avxvnni = 50,
    movbe = 51,

    pub fn index(): u32 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .aes => "aes",
            .pclmulqdq => "pclmulqdq",
            .rdrand => "rdrand",
            .rdseed => "rdseed",
            .tsc => "tsc",
            .mmx => "mmx",
            .sse => "sse",
            .sse2 => "sse2",
            .sse3 => "sse3",
            .ssse3 => "ssse3",
            .sse4_1 => "sse4.1",
            .sse4_2 => "sse4.2",
            .sse4a => "sse4a",
            .sha => "sha",
            .avx => "avx",
            .avx2 => "avx2",
            .avx512f => "avx512f",
            .avx512cd => "avx512cd",
            .avx512er => "avx512er",
            .avx512pf => "avx512pf",
            .avx512bw => "avx512bw",
            .avx512dq => "avx512dq",
            .avx512vl => "avx512vl",
            .avx512ifma => "avx512ifma",
            .avx512vbmi => "avx512vbmi",
            .avx512vpopcntdq => "avx512vpopcntdq",
            .avx512vbmi2 => "avx512vbmi2",
            .avx512gfni => "avx512gfni",
            .avx512vaes => "avx512vaes",
            .avx512vpclmulqdq => "avx512vpclmulqdq",
            .avx512vnni => "avx512vnni",
            .avx512bitalg => "avx512bitalg",
            .avx512bf16 => "avx512bf16",
            .avx512vp2intersect => "avx512vp2intersect",
            .f16c => "f16c",
            .fma => "fma",
            .bmi1 => "bmi1",
            .bmi2 => "bmi2",
            .abm => "abm",
            .lzcnt => "lzcnt",
            .tbm => "tbm",
            .popcnt => "popcnt",
            .fxsr => "fxsr",
            .xsave => "xsave",
            .xsaveopt => "xsaveopt",
            .xsaves => "xsaves",
            .xsavec => "xsavec",
            .cmpxchg16b => "cmpxchg16b",
            .adx => "adx",
            .rtm => "rtm",
            .avxvnni => "avxvnni",
            .movbe => "movbe",
        };
    }

    pub static fn lookup(feat_name: []const u8): Feature? {
        if (std.mem.eql(u8, feat_name, "aes")) return .aes;
        if (std.mem.eql(u8, feat_name, "pclmulqdq")) return .pclmulqdq;
        if (std.mem.eql(u8, feat_name, "rdrand")) return .rdrand;
        if (std.mem.eql(u8, feat_name, "rdseed")) return .rdseed;
        if (std.mem.eql(u8, feat_name, "tsc")) return .tsc;
        if (std.mem.eql(u8, feat_name, "mmx")) return .mmx;
        if (std.mem.eql(u8, feat_name, "sse")) return .sse;
        if (std.mem.eql(u8, feat_name, "sse2")) return .sse2;
        if (std.mem.eql(u8, feat_name, "sse3")) return .sse3;
        if (std.mem.eql(u8, feat_name, "ssse3")) return .ssse3;
        if (std.mem.eql(u8, feat_name, "sse4.1")) return .sse4_1;
        if (std.mem.eql(u8, feat_name, "sse4.2")) return .sse4_2;
        if (std.mem.eql(u8, feat_name, "sse4a")) return .sse4a;
        if (std.mem.eql(u8, feat_name, "sha")) return .sha;
        if (std.mem.eql(u8, feat_name, "avx")) return .avx;
        if (std.mem.eql(u8, feat_name, "avx2")) return .avx2;
        if (std.mem.eql(u8, feat_name, "avx512f")) return .avx512f;
        if (std.mem.eql(u8, feat_name, "avx512cd")) return .avx512cd;
        if (std.mem.eql(u8, feat_name, "avx512er")) return .avx512er;
        if (std.mem.eql(u8, feat_name, "avx512pf")) return .avx512pf;
        if (std.mem.eql(u8, feat_name, "avx512bw")) return .avx512bw;
        if (std.mem.eql(u8, feat_name, "avx512dq")) return .avx512dq;
        if (std.mem.eql(u8, feat_name, "avx512vl")) return .avx512vl;
        if (std.mem.eql(u8, feat_name, "avx512ifma")) return .avx512ifma;
        if (std.mem.eql(u8, feat_name, "avx512vbmi")) return .avx512vbmi;
        if (std.mem.eql(u8, feat_name, "avx512vpopcntdq")) return .avx512vpopcntdq;
        if (std.mem.eql(u8, feat_name, "avx512vbmi2")) return .avx512vbmi2;
        if (std.mem.eql(u8, feat_name, "avx512gfni")) return .avx512gfni;
        if (std.mem.eql(u8, feat_name, "avx512vaes")) return .avx512vaes;
        if (std.mem.eql(u8, feat_name, "avx512vpclmulqdq")) return .avx512vpclmulqdq;
        if (std.mem.eql(u8, feat_name, "avx512vnni")) return .avx512vnni;
        if (std.mem.eql(u8, feat_name, "avx512bitalg")) return .avx512bitalg;
        if (std.mem.eql(u8, feat_name, "avx512bf16")) return .avx512bf16;
        if (std.mem.eql(u8, feat_name, "avx512vp2intersect")) return .avx512vp2intersect;
        if (std.mem.eql(u8, feat_name, "f16c")) return .f16c;
        if (std.mem.eql(u8, feat_name, "fma")) return .fma;
        if (std.mem.eql(u8, feat_name, "bmi1")) return .bmi1;
        if (std.mem.eql(u8, feat_name, "bmi2")) return .bmi2;
        if (std.mem.eql(u8, feat_name, "abm")) return .abm;
        if (std.mem.eql(u8, feat_name, "lzcnt")) return .lzcnt;
        if (std.mem.eql(u8, feat_name, "tbm")) return .tbm;
        if (std.mem.eql(u8, feat_name, "popcnt")) return .popcnt;
        if (std.mem.eql(u8, feat_name, "fxsr")) return .fxsr;
        if (std.mem.eql(u8, feat_name, "xsave")) return .xsave;
        if (std.mem.eql(u8, feat_name, "xsaveopt")) return .xsaveopt;
        if (std.mem.eql(u8, feat_name, "xsaves")) return .xsaves;
        if (std.mem.eql(u8, feat_name, "xsavec")) return .xsavec;
        if (std.mem.eql(u8, feat_name, "cmpxchg16b")) return .cmpxchg16b;
        if (std.mem.eql(u8, feat_name, "adx")) return .adx;
        if (std.mem.eql(u8, feat_name, "rtm")) return .rtm;
        if (std.mem.eql(u8, feat_name, "avxvnni")) return .avxvnni;
        if (std.mem.eql(u8, feat_name, "movbe")) return .movbe;
        return null;
    }
};

pub struct CpuidResult {
    pub eax: u32,
    pub ebx: u32,
    pub ecx: u32,
    pub edx: u32,
}

pub fn cpuidCount(leaf: u32, sub_leaf: u32): CpuidResult {
    if (comptime @import("builtin").cpu.arch == .x86_64 or @import("builtin").cpu.arch == .x86) {
        const in_leaf: u32 = leaf;
        const in_sub: u32 = sub_leaf;
        let eax: u32 = 0;
        let ebx: u32 = 0;
        let ecx: u32 = 0;
        let edx: u32 = 0;
        asm volatile ("cpuid"
            : [eax] "={eax}" (eax),
              [ebx] "={ebx}" (ebx),
              [ecx] "={ecx}" (ecx),
              [edx] "={edx}" (edx),
            : [leaf] "{eax}" (in_leaf),
              [sub] "{ecx}" (in_sub),
        );
        return CpuidResult{ .eax = eax, .ebx = ebx, .ecx = ecx, .edx = edx };
    }
    return CpuidResult{ .eax = 0, .ebx = 0, .ecx = 0, .edx = 0 };
}

pub fn cpuid(leaf: u32): CpuidResult {
    return cpuidCount(leaf, 0);
}

pub fn xgetbv(xcr: u32): u64 {
    if (comptime @import("builtin").cpu.arch == .x86_64 or @import("builtin").cpu.arch == .x86) {
        const in_xcr: u32 = xcr;
        let eax: u32 = 0;
        let edx: u32 = 0;
        asm volatile ("xgetbv"
            : [eax] "={eax}" (eax),
              [edx] "={edx}" (edx),
            : [xcr] "{ecx}" (in_xcr),
        );
        return (@as(u64, edx) << 32) | @as(u64, eax);
    }
    return 0;
}

fn bitTest(word: u32, bit: u5): bool {
    return (word & (@as(u32, 1) << bit)) != 0;
}

fn enableIf(init_val: *Initializer, feat: Feature, cond: bool) {
    if (cond) init_val.set(feat.index());
}

/// Detect all x86/x86_64 CPU features via CPUID & XGETBV (mirrors `core_detect::os::x86::detect_features`).
pub fn detectX86Features(): Initializer {
    let value = Initializer.init();
    if (comptime @import("builtin").cpu.arch != .x86_64 and @import("builtin").cpu.arch != .x86) {
        return value;
    }

    const leaf0 = cpuid(0);
    const max_basic_leaf = leaf0.eax;
    if (max_basic_leaf < 1) return value;

    const leaf1 = cpuid(1);
    const proc_ecx = leaf1.ecx;
    const proc_edx = leaf1.edx;

    enableIf(&value, .tsc, bitTest(proc_edx, 4));
    enableIf(&value, .mmx, bitTest(proc_edx, 23));
    enableIf(&value, .fxsr, bitTest(proc_edx, 24));
    enableIf(&value, .sse, bitTest(proc_edx, 25));
    enableIf(&value, .sse2, bitTest(proc_edx, 26));

    enableIf(&value, .sse3, bitTest(proc_ecx, 0));
    enableIf(&value, .pclmulqdq, bitTest(proc_ecx, 1));
    enableIf(&value, .ssse3, bitTest(proc_ecx, 9));
    enableIf(&value, .cmpxchg16b, bitTest(proc_ecx, 13));
    enableIf(&value, .sse4_1, bitTest(proc_ecx, 19));
    enableIf(&value, .sse4_2, bitTest(proc_ecx, 20));
    enableIf(&value, .movbe, bitTest(proc_ecx, 22));
    enableIf(&value, .popcnt, bitTest(proc_ecx, 23));
    enableIf(&value, .aes, bitTest(proc_ecx, 25));
    enableIf(&value, .xsave, bitTest(proc_ecx, 26));
    enableIf(&value, .rdrand, bitTest(proc_ecx, 30));

    let ext_ebx: u32 = 0;
    let ext_ecx: u32 = 0;
    let ext_edx: u32 = 0;
    let ext1_eax: u32 = 0;
    if (max_basic_leaf >= 7) {
        const leaf7 = cpuidCount(7, 0);
        ext_ebx = leaf7.ebx;
        ext_ecx = leaf7.ecx;
        ext_edx = leaf7.edx;
        enableIf(&value, .bmi1, bitTest(ext_ebx, 3));
        enableIf(&value, .bmi2, bitTest(ext_ebx, 8));
        enableIf(&value, .rtm, bitTest(ext_ebx, 11));
        enableIf(&value, .rdseed, bitTest(ext_ebx, 18));
        enableIf(&value, .adx, bitTest(ext_ebx, 19));
        enableIf(&value, .sha, bitTest(ext_ebx, 29));
        if (leaf7.eax >= 1) {
            ext1_eax = cpuidCount(7, 1).eax;
        }
    }

    if (max_basic_leaf >= 13) {
        const leaf13 = cpuidCount(13, 1);
        enableIf(&value, .xsaveopt, bitTest(leaf13.eax, 0));
        enableIf(&value, .xsavec, bitTest(leaf13.eax, 1));
        enableIf(&value, .xsaves, bitTest(leaf13.eax, 3));
    }

    const ext_max = cpuid(0x8000_0000).eax;
    if (ext_max >= 0x8000_0001) {
        const ext_info = cpuid(0x8000_0001);
        enableIf(&value, .abm, bitTest(ext_info.ecx, 5));
        enableIf(&value, .lzcnt, bitTest(ext_info.ecx, 5));
        enableIf(&value, .sse4a, bitTest(ext_info.ecx, 6));
        enableIf(&value, .tbm, bitTest(ext_info.ecx, 21));
    }

    const cpu_xsave = bitTest(proc_ecx, 26);
    const cpu_osxsave = bitTest(proc_ecx, 27);
    if (cpu_xsave and cpu_osxsave) {
        const xcr0 = xgetbv(0);
        const os_avx = (xcr0 & 0x6) == 0x6;
        const os_avx512 = os_avx and ((xcr0 & 0xe0) == 0xe0);

        if (os_avx) {
            const has_avx = bitTest(proc_ecx, 28);
            enableIf(&value, .avx, has_avx);
            enableIf(&value, .f16c, bitTest(proc_ecx, 29));
            enableIf(&value, .fma, bitTest(proc_ecx, 12));
            if (has_avx) {
                enableIf(&value, .avx2, bitTest(ext_ebx, 5));
                enableIf(&value, .avxvnni, bitTest(ext1_eax, 4));
            }
        }

        if (os_avx512) {
            enableIf(&value, .avx512f, bitTest(ext_ebx, 16));
            enableIf(&value, .avx512dq, bitTest(ext_ebx, 17));
            enableIf(&value, .avx512ifma, bitTest(ext_ebx, 21));
            enableIf(&value, .avx512pf, bitTest(ext_ebx, 26));
            enableIf(&value, .avx512er, bitTest(ext_ebx, 27));
            enableIf(&value, .avx512cd, bitTest(ext_ebx, 28));
            enableIf(&value, .avx512bw, bitTest(ext_ebx, 30));
            enableIf(&value, .avx512vl, bitTest(ext_ebx, 31));
            enableIf(&value, .avx512vbmi, bitTest(ext_ecx, 1));
            enableIf(&value, .avx512vbmi2, bitTest(ext_ecx, 6));
            enableIf(&value, .avx512gfni, bitTest(ext_ecx, 8));
            enableIf(&value, .avx512vaes, bitTest(ext_ecx, 9));
            enableIf(&value, .avx512vpclmulqdq, bitTest(ext_ecx, 10));
            enableIf(&value, .avx512vnni, bitTest(ext_ecx, 11));
            enableIf(&value, .avx512bitalg, bitTest(ext_ecx, 12));
            enableIf(&value, .avx512vpopcntdq, bitTest(ext_ecx, 14));
            enableIf(&value, .avx512vp2intersect, bitTest(ext_edx, 8));
            enableIf(&value, .avx512bf16, bitTest(ext1_eax, 5));
        }
    }

    return value;
}

/// Extract the 12-byte CPU vendor string from CPUID leaf 0 (e.g. `"GenuineIntel"`, `"AuthenticAMD"`).
pub fn vendorString(): [12]u8 {
    let out: [12]u8 = undefined;
    @memset(&out, 0);
    if (comptime @import("builtin").cpu.arch != .x86_64 and @import("builtin").cpu.arch != .x86) {
        return out;
    }
    const r = cpuid(0);
    std.mem.writeInt(u32, out[0..4], r.ebx, .little);
    std.mem.writeInt(u32, out[4..8], r.edx, .little);
    std.mem.writeInt(u32, out[8..12], r.ecx, .little);
    return out;
}

let g_x86_cache = FeatureCache.init();

pub fn checkFor(feature: Feature): bool {
    return g_x86_cache.testFeature(feature.index(), &detectX86Features);
}

pub fn isX86FeatureDetected(feat_name: []const u8): bool {
    if (f := Feature.lookup(feat_name)) {
        return checkFor(f);
    }
    return false;
}

pub fn cachedSnapshot(): Initializer {
    return g_x86_cache.snapshot(&detectX86Features);
}

pub fn resetCache() {
    g_x86_cache.reset();
}
