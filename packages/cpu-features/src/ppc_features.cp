// cpu-features::ppc_features — PowerPC/PPC64 HWCAP/HWCAP2 and platform string decoder
const std = @import("std");

pub const PPC_FEATURE_32: u64 = 0x80000000;
pub const PPC_FEATURE_64: u64 = 0x40000000;
pub const PPC_FEATURE_601_INSTR: u64 = 0x20000000;
pub const PPC_FEATURE_HAS_ALTIVEC: u64 = 0x10000000;
pub const PPC_FEATURE_HAS_FPU: u64 = 0x08000000;
pub const PPC_FEATURE_HAS_MMU: u64 = 0x04000000;
pub const PPC_FEATURE_HAS_4XXMAC: u64 = 0x02000000;
pub const PPC_FEATURE_UNIFIED_CACHE: u64 = 0x01000000;
pub const PPC_FEATURE_HAS_SPE: u64 = 0x00800000;
pub const PPC_FEATURE_HAS_EFP_SINGLE: u64 = 0x00400000;
pub const PPC_FEATURE_HAS_EFP_DOUBLE: u64 = 0x00200000;
pub const PPC_FEATURE_NO_TB: u64 = 0x00100000;
pub const PPC_FEATURE_POWER4: u64 = 0x00080000;
pub const PPC_FEATURE_POWER5: u64 = 0x00040000;
pub const PPC_FEATURE_POWER5_PLUS: u64 = 0x00020000;
pub const PPC_FEATURE_CELL: u64 = 0x00010000;
pub const PPC_FEATURE_BOOKE: u64 = 0x00008000;
pub const PPC_FEATURE_SMT: u64 = 0x00004000;
pub const PPC_FEATURE_ICACHE_SNOOP: u64 = 0x00002000;
pub const PPC_FEATURE_ARCH_2_05: u64 = 0x00001000;
pub const PPC_FEATURE_PA6T: u64 = 0x00000800;
pub const PPC_FEATURE_HAS_DFP: u64 = 0x00000400;
pub const PPC_FEATURE_POWER6_EXT: u64 = 0x00000200;
pub const PPC_FEATURE_ARCH_2_06: u64 = 0x00000100;
pub const PPC_FEATURE_HAS_VSX: u64 = 0x00000080;
pub const PPC_FEATURE_PSERIES_PERFMON_COMPAT: u64 = 0x00000040;
pub const PPC_FEATURE_TRUE_LE: u64 = 0x00000002;
pub const PPC_FEATURE_PPC_LE: u64 = 0x00000001;

pub const PPC_FEATURE2_ARCH_2_07: u64 = 0x80000000;
pub const PPC_FEATURE2_HTM: u64 = 0x40000000;
pub const PPC_FEATURE2_DSCR: u64 = 0x20000000;
pub const PPC_FEATURE2_EBB: u64 = 0x10000000;
pub const PPC_FEATURE2_ISEL: u64 = 0x08000000;
pub const PPC_FEATURE2_TAR: u64 = 0x04000000;
pub const PPC_FEATURE2_VEC_CRYPTO: u64 = 0x02000000;
pub const PPC_FEATURE2_HTM_NOSC: u64 = 0x01000000;
pub const PPC_FEATURE2_ARCH_3_00: u64 = 0x00800000;
pub const PPC_FEATURE2_HAS_IEEE128: u64 = 0x00400000;
pub const PPC_FEATURE2_DARN: u64 = 0x00200000;
pub const PPC_FEATURE2_SCV: u64 = 0x00100000;
pub const PPC_FEATURE2_HTM_NO_SUSPEND: u64 = 0x00080000;
pub const PPC_FEATURE2_ARCH_3_1: u64 = 0x00040000;
pub const PPC_FEATURE2_MMA: u64 = 0x00020000;

/// PowerPC feature bitset matching `cpu_features::PPCFeatures`.
pub struct PpcFeatures {
    pub ppc32: bool,
    pub ppc64: bool,
    pub altivec: bool,
    pub fpu: bool,
    pub mmu: bool,
    pub spe: bool,
    pub power4: bool,
    pub power5: bool,
    pub power5_plus: bool,
    pub cell: bool,
    pub booke: bool,
    pub smt: bool,
    pub arch_2_05: bool,
    pub dfp: bool,
    pub arch_2_06: bool,
    pub vsx: bool,
    pub true_le: bool,
    pub arch_2_07: bool,
    pub htm: bool,
    pub dscr: bool,
    pub ebb: bool,
    pub isel: bool,
    pub tar: bool,
    pub vcryp: bool,
    pub arch_3_00: bool,
    pub ieee128: bool,
    pub darn: bool,
    pub scv: bool,
    pub arch_3_1: bool,
    pub mma: bool,

    pub static fn empty(): PpcFeatures {
        return std.mem.zeroes(PpcFeatures);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "ppc32")) return _.ppc32;
        if (std.mem.eql(u8, name, "ppc64")) return _.ppc64;
        if (std.mem.eql(u8, name, "altivec")) return _.altivec;
        if (std.mem.eql(u8, name, "fpu")) return _.fpu;
        if (std.mem.eql(u8, name, "vsx")) return _.vsx;
        if (std.mem.eql(u8, name, "dfp")) return _.dfp;
        if (std.mem.eql(u8, name, "htm")) return _.htm;
        if (std.mem.eql(u8, name, "vcryp")) return _.vcryp;
        if (std.mem.eql(u8, name, "arch_2_07")) return _.arch_2_07;
        if (std.mem.eql(u8, name, "arch_3_00")) return _.arch_3_00;
        if (std.mem.eql(u8, name, "arch_3_1")) return _.arch_3_1;
        if (std.mem.eql(u8, name, "ieee128")) return _.ieee128;
        if (std.mem.eql(u8, name, "darn")) return _.darn;
        if (std.mem.eql(u8, name, "mma")) return _.mma;
        return false;
    }

    pub fn collectFlagNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.ppc64) try out.append(allocator, "ppc64");
        if (_.altivec) try out.append(allocator, "altivec");
        if (_.fpu) try out.append(allocator, "fpu");
        if (_.vsx) try out.append(allocator, "vsx");
        if (_.dfp) try out.append(allocator, "dfp");
        if (_.htm) try out.append(allocator, "htm");
        if (_.vcryp) try out.append(allocator, "vcryp");
        if (_.arch_2_07) try out.append(allocator, "arch_2_07");
        if (_.arch_3_00) try out.append(allocator, "arch_3_00");
        if (_.arch_3_1) try out.append(allocator, "arch_3_1");
        if (_.ieee128) try out.append(allocator, "ieee128");
        if (_.darn) try out.append(allocator, "darn");
        if (_.mma) try out.append(allocator, "mma");
        return try out.toOwnedSlice(allocator);
    }
}

/// PowerPC platform type strings (`PPCPlatformTypeStrings`).
pub struct PpcPlatformStrings {
    pub platform: [64]u8,
    pub model: [64]u8,
    pub machine: [64]u8,
    pub cpu: [64]u8,

    pub static fn empty(): PpcPlatformStrings {
        return std.mem.zeroes(PpcPlatformStrings);
    }
}

/// Complete PowerPC CPU info matching `cpu_features::PPCInfo`.
pub struct PpcInfo {
    pub features: PpcFeatures,
    pub strings: PpcPlatformStrings,

    pub static fn empty(): PpcInfo {
        return PpcInfo{
            features: PpcFeatures.empty(),
            strings: PpcPlatformStrings.empty(),
        };
    }
}

/// Decode Linux PowerPC `AT_HWCAP` / `AT_HWCAP2` bitmasks.
pub fn parsePpcAuxv(hwcap: u64, hwcap2: u64): PpcFeatures {
    let f = PpcFeatures.empty();
    f.ppc32 = (hwcap & PPC_FEATURE_32) != 0;
    f.ppc64 = (hwcap & PPC_FEATURE_64) != 0;
    f.altivec = (hwcap & PPC_FEATURE_HAS_ALTIVEC) != 0;
    f.fpu = (hwcap & PPC_FEATURE_HAS_FPU) != 0;
    f.mmu = (hwcap & PPC_FEATURE_HAS_MMU) != 0;
    f.spe = (hwcap & PPC_FEATURE_HAS_SPE) != 0;
    f.power4 = (hwcap & PPC_FEATURE_POWER4) != 0;
    f.power5 = (hwcap & PPC_FEATURE_POWER5) != 0;
    f.power5_plus = (hwcap & PPC_FEATURE_POWER5_PLUS) != 0;
    f.cell = (hwcap & PPC_FEATURE_CELL) != 0;
    f.booke = (hwcap & PPC_FEATURE_BOOKE) != 0;
    f.smt = (hwcap & PPC_FEATURE_SMT) != 0;
    f.arch_2_05 = (hwcap & PPC_FEATURE_ARCH_2_05) != 0;
    f.dfp = (hwcap & PPC_FEATURE_HAS_DFP) != 0;
    f.arch_2_06 = (hwcap & PPC_FEATURE_ARCH_2_06) != 0;
    f.vsx = (hwcap & PPC_FEATURE_HAS_VSX) != 0;
    f.true_le = (hwcap & PPC_FEATURE_TRUE_LE) != 0;
    f.arch_2_07 = (hwcap2 & PPC_FEATURE2_ARCH_2_07) != 0;
    f.htm = (hwcap2 & PPC_FEATURE2_HTM) != 0;
    f.dscr = (hwcap2 & PPC_FEATURE2_DSCR) != 0;
    f.ebb = (hwcap2 & PPC_FEATURE2_EBB) != 0;
    f.isel = (hwcap2 & PPC_FEATURE2_ISEL) != 0;
    f.tar = (hwcap2 & PPC_FEATURE2_TAR) != 0;
    f.vcryp = (hwcap2 & PPC_FEATURE2_VEC_CRYPTO) != 0;
    f.arch_3_00 = (hwcap2 & PPC_FEATURE2_ARCH_3_00) != 0;
    f.ieee128 = (hwcap2 & PPC_FEATURE2_HAS_IEEE128) != 0;
    f.darn = (hwcap2 & PPC_FEATURE2_DARN) != 0;
    f.scv = (hwcap2 & PPC_FEATURE2_SCV) != 0;
    f.arch_3_1 = (hwcap2 & PPC_FEATURE2_ARCH_3_1) != 0;
    f.mma = (hwcap2 & PPC_FEATURE2_MMA) != 0;
    return f;
}
