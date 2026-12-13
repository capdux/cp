// cpu-features::detect — Unified `cpuFeatures()` entrypoint matching `npm/cpu-features` API
const std = @import("std");
const builtin = @import("builtin");
import { X86Features, X86Info, getX86Microarchitecture, x86MicroarchName } from "./x86_features.cp";
import { Aarch64Features, Aarch64Info } from "./aarch64_features.cp";
import { ArmFeatures, ArmInfo } from "./arm_features.cp";
import { PpcFeatures, PpcInfo } from "./ppc_features.cp";
import { MipsFeatures, MipsInfo } from "./mips_features.cp";
import { RiscvFeatures, RiscvInfo } from "./riscv_features.cp";
import { S390xFeatures, S390xInfo } from "./s390x_features.cp";
import { LoongarchFeatures } from "./loongarch_features.cp";
import { X86PsAbiLevel, classifyX86PsAbiLevel, psAbiLevelName } from "./x86_uarch_db.cp";

/// Target CPU architecture enum matching `mscdex/cpu-features` `arch` field.
pub enum CpuArch {
    x86,
    aarch64,
    arm,
    ppc,
    mips,
    riscv,
    s390x,
    loongarch,
    unknown,

    pub fn name(): []const u8 {
        return switch (_) {
            .x86 => "x86",
            .aarch64 => "aarch64",
            .arm => "arm",
            .ppc => "ppc",
            .mips => "mips",
            .riscv => "riscv",
            .s390x => "s390x",
            .loongarch => "loongarch",
            .unknown => "unknown",
        };
    }
}

/// Unified result returned by `cpuFeatures()` (mirrors `require('cpu-features')()`).
pub struct CpuFeaturesResult {
    pub arch: CpuArch,
    pub brand: []const u8,
    pub vendor: []const u8,
    pub family: i32,
    pub model: i32,
    pub stepping: i32,
    pub uarch: []const u8,
    pub psabi_level: []const u8,
    pub x86: X86Features,
    pub aarch64: Aarch64Features,
    pub arm: ArmFeatures,
    pub ppc: PpcFeatures,
    pub mips: MipsFeatures,
    pub riscv: RiscvFeatures,
    pub s390x: S390xFeatures,
    pub loongarch: LoongarchFeatures,

    pub static fn empty(arch: CpuArch): CpuFeaturesResult {
        return CpuFeaturesResult{
            arch: arch,
            brand: "",
            vendor: "",
            family: 0,
            model: 0,
            stepping: 0,
            uarch: "UNKNOWN",
            psabi_level: "",
            x86: X86Features.empty(),
            aarch64: Aarch64Features.empty(),
            arm: ArmFeatures.empty(),
            ppc: PpcFeatures.empty(),
            mips: MipsFeatures.empty(),
            riscv: RiscvFeatures.empty(),
            s390x: S390xFeatures.empty(),
            loongarch: LoongarchFeatures.empty(),
        };
    }

    /// Query whether a named CPU feature flag is present on this architecture.
    pub fn hasFlag(flag: []const u8): bool {
        return switch (_.arch) {
            .x86 => _.x86.hasByName(flag),
            .aarch64 => _.aarch64.hasByName(flag),
            .arm => _.arm.hasByName(flag),
            .ppc => _.ppc.hasByName(flag),
            .mips => _.mips.hasByName(flag),
            .riscv => _.riscv.hasByName(flag),
            .s390x => _.s390x.hasByName(flag),
            .loongarch => _.loongarch.hasByName(flag),
            .unknown => false,
        };
    }

    /// Collect all enabled feature flag names for the active architecture.
    pub fn flagNames(allocator: std.mem.Allocator): ![][]const u8 {
        return switch (_.arch) {
            .x86 => try _.x86.collectFlagNames(allocator),
            .aarch64 => try _.aarch64.collectFlagNames(allocator),
            .arm => try _.arm.collectFlagNames(allocator),
            .ppc => try _.ppc.collectFlagNames(allocator),
            .mips => try _.mips.collectFlagNames(allocator),
            .riscv => try _.riscv.collectFlagNames(allocator),
            else => try allocator.alloc([]const u8, 0),
        };
    }

    /// Build a `CpuFeaturesResult` from a parsed `X86Info`.
    pub static fn fromX86Info(info: X86Info): CpuFeaturesResult {
        let res = CpuFeaturesResult.empty(.x86);
        res.x86 = info.features;
        res.family = info.family;
        res.model = info.model;
        res.stepping = info.stepping;
        let u = getX86Microarchitecture(info.vendorSlice(), info.family, info.model);
        res.uarch = x86MicroarchName(u);
        let lvl: X86PsAbiLevel = classifyX86PsAbiLevel(info.features);
        res.psabi_level = psAbiLevelName(lvl);
        return res;
    }

    /// Build a `CpuFeaturesResult` from a parsed `Aarch64Info`.
    pub static fn fromAarch64Info(info: Aarch64Info): CpuFeaturesResult {
        let res = CpuFeaturesResult.empty(.aarch64);
        res.aarch64 = info.features;
        res.vendor = info.implementerName();
        res.family = info.implementer;
        res.model = info.part;
        res.stepping = info.revision;
        return res;
    }

    /// Build a `CpuFeaturesResult` from a parsed `ArmInfo`.
    pub static fn fromArmInfo(info: ArmInfo): CpuFeaturesResult {
        let res = CpuFeaturesResult.empty(.arm);
        res.arm = info.features;
        res.family = info.implementer;
        res.model = info.part;
        res.stepping = info.revision;
        return res;
    }

    /// Build a `CpuFeaturesResult` from a parsed `RiscvInfo`.
    pub static fn fromRiscvInfo(info: RiscvInfo): CpuFeaturesResult {
        let res = CpuFeaturesResult.empty(.riscv);
        res.riscv = info.features;
        return res;
    }

    /// Serialize `CpuFeaturesResult` to a JSON object string matching `mscdex/cpu-features`.
    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "{\"arch\":\"");
        try out.appendSlice(allocator, _.arch.name());
        try out.appendSlice(allocator, "\",\"brand\":\"");
        try out.appendSlice(allocator, _.brand);
        try out.appendSlice(allocator, "\",\"uarch\":\"");
        try out.appendSlice(allocator, _.uarch);
        try out.appendSlice(allocator, "\",\"flags\":{");
        const names = try _.flagNames(allocator);
        defer allocator.free(names);
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            if (i > 0) try out.append(allocator, ',');
            try out.append(allocator, '"');
            try out.appendSlice(allocator, names[i]);
            try out.appendSlice(allocator, "\":true");
        }
        try out.appendSlice(allocator, "}}");
        return try out.toOwnedSlice(allocator);
    }
}

/// Detect the current host CPU architecture and compile-time/target CPU features
/// (zero-FFI native equivalent of `require('cpu-features')()`).
pub fn getCpuFeatures(): CpuFeaturesResult {
    let arch: CpuArch = switch (builtin.cpu.arch) {
        .x86, .x86_64 => .x86,
        .aarch64, .aarch64_be => .aarch64,
        .arm, .armeb, .thumb, .thumbeb => .arm,
        .powerpc, .powerpc64, .powerpc64le => .ppc,
        .mips, .mipsel, .mips64, .mips64el => .mips,
        .riscv32, .riscv64 => .riscv,
        .s390x => .s390x,
        .loongarch32, .loongarch64 => .loongarch,
        else => .unknown,
    };
    let res = CpuFeaturesResult.empty(arch);
    res.brand = builtin.cpu.model.name;
    if (arch == .x86) {
        res.x86.fpu = true;
        res.x86.tsc = true;
        res.x86.cx8 = true;
        res.x86.sse = true;
        res.x86.sse2 = true;
        res.psabi_level = psAbiLevelName(classifyX86PsAbiLevel(res.x86));
    } else if (arch == .aarch64) {
        res.aarch64.fp = true;
        res.aarch64.asimd = true;
    }
    return res;
}
