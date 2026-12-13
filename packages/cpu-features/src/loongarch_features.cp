// cpu-features::loongarch_features — LoongArch64 HWCAP decoder
const std = @import("std");

pub const LOONGARCH_HWCAP_CPUCFG: u64 = 1 << 0;
pub const LOONGARCH_HWCAP_LAM: u64 = 1 << 1;
pub const LOONGARCH_HWCAP_UAL: u64 = 1 << 2;
pub const LOONGARCH_HWCAP_FPU: u64 = 1 << 3;
pub const LOONGARCH_HWCAP_LSX: u64 = 1 << 4;
pub const LOONGARCH_HWCAP_LASX: u64 = 1 << 5;
pub const LOONGARCH_HWCAP_CRC32: u64 = 1 << 6;
pub const LOONGARCH_HWCAP_COMPLEX: u64 = 1 << 7;
pub const LOONGARCH_HWCAP_CRYPTO: u64 = 1 << 8;
pub const LOONGARCH_HWCAP_LVZ: u64 = 1 << 9;
pub const LOONGARCH_HWCAP_LBT_X86: u64 = 1 << 10;
pub const LOONGARCH_HWCAP_LBT_ARM: u64 = 1 << 11;
pub const LOONGARCH_HWCAP_LBT_MIPS: u64 = 1 << 12;
pub const LOONGARCH_HWCAP_PTW: u64 = 1 << 13;

/// LoongArch feature bitset matching `cpu_features::LoongArchFeatures`.
pub struct LoongarchFeatures {
    pub cpucfg: bool,
    pub lam: bool,
    pub ual: bool,
    pub fpu: bool,
    pub lsx: bool,
    pub lasx: bool,
    pub crc32: bool,
    pub complex: bool,
    pub crypto: bool,
    pub lvz: bool,
    pub lbt_x86: bool,
    pub lbt_arm: bool,
    pub lbt_mips: bool,
    pub ptw: bool,

    pub static fn empty(): LoongarchFeatures {
        return std.mem.zeroes(LoongarchFeatures);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "cpucfg")) return _.cpucfg;
        if (std.mem.eql(u8, name, "lam")) return _.lam;
        if (std.mem.eql(u8, name, "ual")) return _.ual;
        if (std.mem.eql(u8, name, "fpu")) return _.fpu;
        if (std.mem.eql(u8, name, "lsx")) return _.lsx;
        if (std.mem.eql(u8, name, "lasx")) return _.lasx;
        if (std.mem.eql(u8, name, "crc32")) return _.crc32;
        if (std.mem.eql(u8, name, "complex")) return _.complex;
        if (std.mem.eql(u8, name, "crypto")) return _.crypto;
        if (std.mem.eql(u8, name, "lvz")) return _.lvz;
        if (std.mem.eql(u8, name, "ptw")) return _.ptw;
        return false;
    }
}

/// Decode Linux LoongArch `AT_HWCAP` bitmask.
pub fn parseLoongarchAuxv(hwcap: u64): LoongarchFeatures {
    let f = LoongarchFeatures.empty();
    f.cpucfg = (hwcap & LOONGARCH_HWCAP_CPUCFG) != 0;
    f.lam = (hwcap & LOONGARCH_HWCAP_LAM) != 0;
    f.ual = (hwcap & LOONGARCH_HWCAP_UAL) != 0;
    f.fpu = (hwcap & LOONGARCH_HWCAP_FPU) != 0;
    f.lsx = (hwcap & LOONGARCH_HWCAP_LSX) != 0;
    f.lasx = (hwcap & LOONGARCH_HWCAP_LASX) != 0;
    f.crc32 = (hwcap & LOONGARCH_HWCAP_CRC32) != 0;
    f.complex = (hwcap & LOONGARCH_HWCAP_COMPLEX) != 0;
    f.crypto = (hwcap & LOONGARCH_HWCAP_CRYPTO) != 0;
    f.lvz = (hwcap & LOONGARCH_HWCAP_LVZ) != 0;
    f.lbt_x86 = (hwcap & LOONGARCH_HWCAP_LBT_X86) != 0;
    f.lbt_arm = (hwcap & LOONGARCH_HWCAP_LBT_ARM) != 0;
    f.lbt_mips = (hwcap & LOONGARCH_HWCAP_LBT_MIPS) != 0;
    f.ptw = (hwcap & LOONGARCH_HWCAP_PTW) != 0;
    return f;
}
