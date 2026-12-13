// cpu-features::darwin_sysctl — macOS/iOS sysctlbyname feature mapping (Apple Silicon & Intel Mac)
const std = @import("std");
import { Aarch64Features } from "./aarch64_features.cp";
import { X86Features } from "./x86_features.cp";

/// Key-value sysctl snapshot entry (`hw.optional.*` / `machdep.cpu.*`).
pub struct SysctlEntry {
    pub key: []const u8,
    pub value: i64,
}

/// Apply macOS Apple Silicon `hw.optional.*` sysctl entries onto `Aarch64Features`.
pub fn parseDarwinAarch64Sysctl(entries: []const SysctlEntry): Aarch64Features {
    let f = Aarch64Features.empty();
    for (e of entries) {
        let on = e.value != 0;
        if (!on) continue;
        if (std.mem.eql(u8, e.key, "hw.optional.floatingpoint")) f.fp = true;
        if (std.mem.eql(u8, e.key, "hw.optional.AdvSIMD") or std.mem.eql(u8, e.key, "hw.optional.neon")) f.asimd = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_AES")) f.aes = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_PMULL")) f.pmull = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_SHA1")) f.sha1 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_SHA256")) f.sha2 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_SHA512")) f.sha512 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_SHA3")) f.sha3 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.armv8_crc32")) f.crc32 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.armv8_1_atomics") or std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_LSE")) f.atomics = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_FP16")) {
            f.fphp = true;
            f.asimdhp = true;
        }
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_DotProd")) f.asimddp = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_RDM")) f.asimdrdm = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_JSCVT")) f.jscvt = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_FCMA")) f.fcma = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_LRCPC")) f.lrcpc = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_LRCPC2")) f.ilrcpc = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_FHM")) f.asimdfhm = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_DIT")) f.dit = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_FlagM")) f.flagm = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_FlagM2")) f.flagm2 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_SSBS")) f.ssbs = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_SB")) f.sb = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_FRINTTS")) f.frint = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_I8MM")) f.i8mm = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_BF16")) f.bf16 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.arm.FEAT_BTI")) f.bti = true;
    }
    return f;
}

/// Apply macOS Intel `hw.optional.*` sysctl entries onto `X86Features`.
pub fn parseDarwinX86Sysctl(entries: []const SysctlEntry): X86Features {
    let f = X86Features.empty();
    for (e of entries) {
        if (e.value == 0) continue;
        if (std.mem.eql(u8, e.key, "hw.optional.sse")) f.sse = true;
        if (std.mem.eql(u8, e.key, "hw.optional.sse2")) f.sse2 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.sse3")) f.sse3 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.supplementalsse3")) f.ssse3 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.sse4_1")) f.sse4_1 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.sse4_2")) f.sse4_2 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.aes")) f.aes = true;
        if (std.mem.eql(u8, e.key, "hw.optional.avx1_0")) f.avx = true;
        if (std.mem.eql(u8, e.key, "hw.optional.avx2_0")) f.avx2 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.avx512f")) f.avx512f = true;
        if (std.mem.eql(u8, e.key, "hw.optional.avx512cd")) f.avx512cd = true;
        if (std.mem.eql(u8, e.key, "hw.optional.avx512dq")) f.avx512dq = true;
        if (std.mem.eql(u8, e.key, "hw.optional.avx512bw")) f.avx512bw = true;
        if (std.mem.eql(u8, e.key, "hw.optional.avx512vl")) f.avx512vl = true;
        if (std.mem.eql(u8, e.key, "hw.optional.fma")) f.fma3 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.f16c")) f.f16c = true;
        if (std.mem.eql(u8, e.key, "hw.optional.bmi1")) f.bmi1 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.bmi2")) f.bmi2 = true;
        if (std.mem.eql(u8, e.key, "hw.optional.adx")) f.adx = true;
        if (std.mem.eql(u8, e.key, "hw.optional.rdrand")) f.rdrnd = true;
    }
    return f;
}

/// Preset feature profile for Apple Silicon generations (M1, M2, M3, M4).
pub enum AppleSiliconGen {
    m1,
    m2,
    m3,
    m4,
}

pub fn appleSiliconPreset(gen: AppleSiliconGen): Aarch64Features {
    let f = Aarch64Features.empty();
    f.fp = true;
    f.asimd = true;
    f.aes = true;
    f.pmull = true;
    f.sha1 = true;
    f.sha2 = true;
    f.sha512 = true;
    f.sha3 = true;
    f.crc32 = true;
    f.atomics = true;
    f.fphp = true;
    f.asimdhp = true;
    f.asimdrdm = true;
    f.jscvt = true;
    f.fcma = true;
    f.lrcpc = true;
    f.ilrcpc = true;
    f.asimddp = true;
    f.asimdfhm = true;
    f.dit = true;
    f.flagm = true;
    f.flagm2 = true;
    f.sb = true;
    f.paca = true;
    f.pacg = true;
    f.frint = true;
    if (gen == .m2 or gen == .m3 or gen == .m4) {
        f.i8mm = true;
        f.bf16 = true;
        f.bti = true;
    }
    return f;
}
