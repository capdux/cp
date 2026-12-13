// cpu-features::aarch64_features — AArch64 HWCAP/HWCAP2 and /proc/cpuinfo feature decoder
const std = @import("std");

/// Linux AArch64 AT_HWCAP bit constants.
pub const AARCH64_HWCAP_FP: u64 = 1 << 0;
pub const AARCH64_HWCAP_ASIMD: u64 = 1 << 1;
pub const AARCH64_HWCAP_EVTSTRM: u64 = 1 << 2;
pub const AARCH64_HWCAP_AES: u64 = 1 << 3;
pub const AARCH64_HWCAP_PMULL: u64 = 1 << 4;
pub const AARCH64_HWCAP_SHA1: u64 = 1 << 5;
pub const AARCH64_HWCAP_SHA2: u64 = 1 << 6;
pub const AARCH64_HWCAP_CRC32: u64 = 1 << 7;
pub const AARCH64_HWCAP_ATOMICS: u64 = 1 << 8;
pub const AARCH64_HWCAP_FPHP: u64 = 1 << 9;
pub const AARCH64_HWCAP_ASIMDHP: u64 = 1 << 10;
pub const AARCH64_HWCAP_CPUID: u64 = 1 << 11;
pub const AARCH64_HWCAP_ASIMDRDM: u64 = 1 << 12;
pub const AARCH64_HWCAP_JSCVT: u64 = 1 << 13;
pub const AARCH64_HWCAP_FCMA: u64 = 1 << 14;
pub const AARCH64_HWCAP_LRCPC: u64 = 1 << 15;
pub const AARCH64_HWCAP_DCPOP: u64 = 1 << 16;
pub const AARCH64_HWCAP_SHA3: u64 = 1 << 17;
pub const AARCH64_HWCAP_SM3: u64 = 1 << 18;
pub const AARCH64_HWCAP_SM4: u64 = 1 << 19;
pub const AARCH64_HWCAP_ASIMDDP: u64 = 1 << 20;
pub const AARCH64_HWCAP_SHA512: u64 = 1 << 21;
pub const AARCH64_HWCAP_SVE: u64 = 1 << 22;
pub const AARCH64_HWCAP_ASIMDFHM: u64 = 1 << 23;
pub const AARCH64_HWCAP_DIT: u64 = 1 << 24;
pub const AARCH64_HWCAP_USCAT: u64 = 1 << 25;
pub const AARCH64_HWCAP_ILRCPC: u64 = 1 << 26;
pub const AARCH64_HWCAP_FLAGM: u64 = 1 << 27;
pub const AARCH64_HWCAP_SSBS: u64 = 1 << 28;
pub const AARCH64_HWCAP_SB: u64 = 1 << 29;
pub const AARCH64_HWCAP_PACA: u64 = 1 << 30;
pub const AARCH64_HWCAP_PACG: u64 = 1 << 31;

/// Linux AArch64 AT_HWCAP2 bit constants.
pub const AARCH64_HWCAP2_DCPODP: u64 = 1 << 0;
pub const AARCH64_HWCAP2_SVE2: u64 = 1 << 1;
pub const AARCH64_HWCAP2_SVEAES: u64 = 1 << 2;
pub const AARCH64_HWCAP2_SVEPMULL: u64 = 1 << 3;
pub const AARCH64_HWCAP2_SVEBITPERM: u64 = 1 << 4;
pub const AARCH64_HWCAP2_SVESHA3: u64 = 1 << 5;
pub const AARCH64_HWCAP2_SVESM4: u64 = 1 << 6;
pub const AARCH64_HWCAP2_FLAGM2: u64 = 1 << 7;
pub const AARCH64_HWCAP2_FRINT: u64 = 1 << 8;
pub const AARCH64_HWCAP2_SVEI8MM: u64 = 1 << 9;
pub const AARCH64_HWCAP2_SVEF32MM: u64 = 1 << 10;
pub const AARCH64_HWCAP2_SVEF64MM: u64 = 1 << 11;
pub const AARCH64_HWCAP2_SVEBF16: u64 = 1 << 12;
pub const AARCH64_HWCAP2_I8MM: u64 = 1 << 13;
pub const AARCH64_HWCAP2_BF16: u64 = 1 << 14;
pub const AARCH64_HWCAP2_DGH: u64 = 1 << 15;
pub const AARCH64_HWCAP2_RNG: u64 = 1 << 16;
pub const AARCH64_HWCAP2_BTI: u64 = 1 << 17;
pub const AARCH64_HWCAP2_MTE: u64 = 1 << 18;

/// Complete AArch64 feature bitset matching `cpu_features::Aarch64Features`.
pub struct Aarch64Features {
    pub fp: bool,
    pub asimd: bool,
    pub evtstrm: bool,
    pub aes: bool,
    pub pmull: bool,
    pub sha1: bool,
    pub sha2: bool,
    pub crc32: bool,
    pub atomics: bool,
    pub fphp: bool,
    pub asimdhp: bool,
    pub cpuid: bool,
    pub asimdrdm: bool,
    pub jscvt: bool,
    pub fcma: bool,
    pub lrcpc: bool,
    pub dcpop: bool,
    pub sha3: bool,
    pub sm3: bool,
    pub sm4: bool,
    pub asimddp: bool,
    pub sha512: bool,
    pub sve: bool,
    pub asimdfhm: bool,
    pub dit: bool,
    pub uscat: bool,
    pub ilrcpc: bool,
    pub flagm: bool,
    pub ssbs: bool,
    pub sb: bool,
    pub paca: bool,
    pub pacg: bool,
    pub dcpodp: bool,
    pub sve2: bool,
    pub sveaes: bool,
    pub svepmull: bool,
    pub svebitperm: bool,
    pub svesha3: bool,
    pub svesm4: bool,
    pub flagm2: bool,
    pub frint: bool,
    pub svei8mm: bool,
    pub svef32mm: bool,
    pub svef64mm: bool,
    pub svebf16: bool,
    pub i8mm: bool,
    pub bf16: bool,
    pub dgh: bool,
    pub rng: bool,
    pub bti: bool,
    pub mte: bool,

    pub static fn empty(): Aarch64Features {
        return std.mem.zeroes(Aarch64Features);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "fp")) return _.fp;
        if (std.mem.eql(u8, name, "asimd")) return _.asimd;
        if (std.mem.eql(u8, name, "aes")) return _.aes;
        if (std.mem.eql(u8, name, "pmull")) return _.pmull;
        if (std.mem.eql(u8, name, "sha1")) return _.sha1;
        if (std.mem.eql(u8, name, "sha2")) return _.sha2;
        if (std.mem.eql(u8, name, "crc32")) return _.crc32;
        if (std.mem.eql(u8, name, "atomics")) return _.atomics;
        if (std.mem.eql(u8, name, "fphp")) return _.fphp;
        if (std.mem.eql(u8, name, "asimdhp")) return _.asimdhp;
        if (std.mem.eql(u8, name, "sha3")) return _.sha3;
        if (std.mem.eql(u8, name, "sm3")) return _.sm3;
        if (std.mem.eql(u8, name, "sm4")) return _.sm4;
        if (std.mem.eql(u8, name, "asimddp")) return _.asimddp;
        if (std.mem.eql(u8, name, "sha512")) return _.sha512;
        if (std.mem.eql(u8, name, "sve")) return _.sve;
        if (std.mem.eql(u8, name, "sve2")) return _.sve2;
        if (std.mem.eql(u8, name, "i8mm")) return _.i8mm;
        if (std.mem.eql(u8, name, "bf16")) return _.bf16;
        if (std.mem.eql(u8, name, "rng")) return _.rng;
        if (std.mem.eql(u8, name, "bti")) return _.bti;
        if (std.mem.eql(u8, name, "mte")) return _.mte;
        return false;
    }

    pub fn collectFlagNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.fp) try out.append(allocator, "fp");
        if (_.asimd) try out.append(allocator, "asimd");
        if (_.aes) try out.append(allocator, "aes");
        if (_.pmull) try out.append(allocator, "pmull");
        if (_.sha1) try out.append(allocator, "sha1");
        if (_.sha2) try out.append(allocator, "sha2");
        if (_.crc32) try out.append(allocator, "crc32");
        if (_.atomics) try out.append(allocator, "atomics");
        if (_.fphp) try out.append(allocator, "fphp");
        if (_.asimdhp) try out.append(allocator, "asimdhp");
        if (_.sha3) try out.append(allocator, "sha3");
        if (_.sm3) try out.append(allocator, "sm3");
        if (_.sm4) try out.append(allocator, "sm4");
        if (_.asimddp) try out.append(allocator, "asimddp");
        if (_.sha512) try out.append(allocator, "sha512");
        if (_.sve) try out.append(allocator, "sve");
        if (_.sve2) try out.append(allocator, "sve2");
        if (_.i8mm) try out.append(allocator, "i8mm");
        if (_.bf16) try out.append(allocator, "bf16");
        if (_.rng) try out.append(allocator, "rng");
        if (_.bti) try out.append(allocator, "bti");
        if (_.mte) try out.append(allocator, "mte");
        return try out.toOwnedSlice(allocator);
    }
}

/// Full AArch64 CPU info matching `cpu_features::Aarch64Info`.
pub struct Aarch64Info {
    pub features: Aarch64Features,
    pub implementer: i32,
    pub variant: i32,
    pub part: i32,
    pub revision: i32,

    pub static fn empty(): Aarch64Info {
        return Aarch64Info{
            features: Aarch64Features.empty(),
            implementer: 0,
            variant: 0,
            part: 0,
            revision: 0,
        };
    }

    pub fn implementerName(): []const u8 {
        return switch (_.implementer) {
            0x41 => "ARM",
            0x42 => "Broadcom",
            0x43 => "Cavium",
            0x44 => "DEC",
            0x46 => "Fujitsu",
            0x48 => "HiSilicon",
            0x49 => "Infineon",
            0x4D => "Motorola",
            0x4E => "NVIDIA",
            0x50 => "APM",
            0x51 => "Qualcomm",
            0x56 => "Marvell",
            0x61 => "Apple",
            0x69 => "Intel",
            0xC0 => "Ampere",
            else => "Unknown",
        };
    }
}

/// Decode Linux `AT_HWCAP` and `AT_HWCAP2` bitmasks into `Aarch64Features`.
pub fn parseAarch64Auxv(hwcap: u64, hwcap2: u64): Aarch64Features {
    let f = Aarch64Features.empty();
    f.fp = (hwcap & AARCH64_HWCAP_FP) != 0;
    f.asimd = (hwcap & AARCH64_HWCAP_ASIMD) != 0;
    f.evtstrm = (hwcap & AARCH64_HWCAP_EVTSTRM) != 0;
    f.aes = (hwcap & AARCH64_HWCAP_AES) != 0;
    f.pmull = (hwcap & AARCH64_HWCAP_PMULL) != 0;
    f.sha1 = (hwcap & AARCH64_HWCAP_SHA1) != 0;
    f.sha2 = (hwcap & AARCH64_HWCAP_SHA2) != 0;
    f.crc32 = (hwcap & AARCH64_HWCAP_CRC32) != 0;
    f.atomics = (hwcap & AARCH64_HWCAP_ATOMICS) != 0;
    f.fphp = (hwcap & AARCH64_HWCAP_FPHP) != 0;
    f.asimdhp = (hwcap & AARCH64_HWCAP_ASIMDHP) != 0;
    f.cpuid = (hwcap & AARCH64_HWCAP_CPUID) != 0;
    f.asimdrdm = (hwcap & AARCH64_HWCAP_ASIMDRDM) != 0;
    f.jscvt = (hwcap & AARCH64_HWCAP_JSCVT) != 0;
    f.fcma = (hwcap & AARCH64_HWCAP_FCMA) != 0;
    f.lrcpc = (hwcap & AARCH64_HWCAP_LRCPC) != 0;
    f.dcpop = (hwcap & AARCH64_HWCAP_DCPOP) != 0;
    f.sha3 = (hwcap & AARCH64_HWCAP_SHA3) != 0;
    f.sm3 = (hwcap & AARCH64_HWCAP_SM3) != 0;
    f.sm4 = (hwcap & AARCH64_HWCAP_SM4) != 0;
    f.asimddp = (hwcap & AARCH64_HWCAP_ASIMDDP) != 0;
    f.sha512 = (hwcap & AARCH64_HWCAP_SHA512) != 0;
    f.sve = (hwcap & AARCH64_HWCAP_SVE) != 0;
    f.asimdfhm = (hwcap & AARCH64_HWCAP_ASIMDFHM) != 0;
    f.dit = (hwcap & AARCH64_HWCAP_DIT) != 0;
    f.uscat = (hwcap & AARCH64_HWCAP_USCAT) != 0;
    f.ilrcpc = (hwcap & AARCH64_HWCAP_ILRCPC) != 0;
    f.flagm = (hwcap & AARCH64_HWCAP_FLAGM) != 0;
    f.ssbs = (hwcap & AARCH64_HWCAP_SSBS) != 0;
    f.sb = (hwcap & AARCH64_HWCAP_SB) != 0;
    f.paca = (hwcap & AARCH64_HWCAP_PACA) != 0;
    f.pacg = (hwcap & AARCH64_HWCAP_PACG) != 0;

    f.dcpodp = (hwcap2 & AARCH64_HWCAP2_DCPODP) != 0;
    f.sve2 = (hwcap2 & AARCH64_HWCAP2_SVE2) != 0;
    f.sveaes = (hwcap2 & AARCH64_HWCAP2_SVEAES) != 0;
    f.svepmull = (hwcap2 & AARCH64_HWCAP2_SVEPMULL) != 0;
    f.svebitperm = (hwcap2 & AARCH64_HWCAP2_SVEBITPERM) != 0;
    f.svesha3 = (hwcap2 & AARCH64_HWCAP2_SVESHA3) != 0;
    f.svesm4 = (hwcap2 & AARCH64_HWCAP2_SVESM4) != 0;
    f.flagm2 = (hwcap2 & AARCH64_HWCAP2_FLAGM2) != 0;
    f.frint = (hwcap2 & AARCH64_HWCAP2_FRINT) != 0;
    f.svei8mm = (hwcap2 & AARCH64_HWCAP2_SVEI8MM) != 0;
    f.svef32mm = (hwcap2 & AARCH64_HWCAP2_SVEF32MM) != 0;
    f.svef64mm = (hwcap2 & AARCH64_HWCAP2_SVEF64MM) != 0;
    f.svebf16 = (hwcap2 & AARCH64_HWCAP2_SVEBF16) != 0;
    f.i8mm = (hwcap2 & AARCH64_HWCAP2_I8MM) != 0;
    f.bf16 = (hwcap2 & AARCH64_HWCAP2_BF16) != 0;
    f.dgh = (hwcap2 & AARCH64_HWCAP2_DGH) != 0;
    f.rng = (hwcap2 & AARCH64_HWCAP2_RNG) != 0;
    f.bti = (hwcap2 & AARCH64_HWCAP2_BTI) != 0;
    f.mte = (hwcap2 & AARCH64_HWCAP2_MTE) != 0;
    return f;
}
