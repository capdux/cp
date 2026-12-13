// cpu-features::arm_features — 32-bit ARM HWCAP/HWCAP2 and MIDR feature decoder
const std = @import("std");

pub const ARM_HWCAP_SWP: u64 = 1 << 0;
pub const ARM_HWCAP_HALF: u64 = 1 << 1;
pub const ARM_HWCAP_THUMB: u64 = 1 << 2;
pub const ARM_HWCAP_26BIT: u64 = 1 << 3;
pub const ARM_HWCAP_FAST_MULT: u64 = 1 << 4;
pub const ARM_HWCAP_FPA: u64 = 1 << 5;
pub const ARM_HWCAP_VFP: u64 = 1 << 6;
pub const ARM_HWCAP_EDSP: u64 = 1 << 7;
pub const ARM_HWCAP_JAVA: u64 = 1 << 8;
pub const ARM_HWCAP_IWMMXT: u64 = 1 << 9;
pub const ARM_HWCAP_CRUNCH: u64 = 1 << 10;
pub const ARM_HWCAP_THUMBEE: u64 = 1 << 11;
pub const ARM_HWCAP_NEON: u64 = 1 << 12;
pub const ARM_HWCAP_VFPV3: u64 = 1 << 13;
pub const ARM_HWCAP_VFPV3D16: u64 = 1 << 14;
pub const ARM_HWCAP_TLS: u64 = 1 << 15;
pub const ARM_HWCAP_VFPV4: u64 = 1 << 16;
pub const ARM_HWCAP_IDIVA: u64 = 1 << 17;
pub const ARM_HWCAP_IDIVT: u64 = 1 << 18;
pub const ARM_HWCAP_VFPD32: u64 = 1 << 19;
pub const ARM_HWCAP_LPAE: u64 = 1 << 20;
pub const ARM_HWCAP_EVTSTRM: u64 = 1 << 21;

pub const ARM_HWCAP2_AES: u64 = 1 << 0;
pub const ARM_HWCAP2_PMULL: u64 = 1 << 1;
pub const ARM_HWCAP2_SHA1: u64 = 1 << 2;
pub const ARM_HWCAP2_SHA2: u64 = 1 << 3;
pub const ARM_HWCAP2_CRC32: u64 = 1 << 4;

/// 32-bit ARM feature bitset matching `cpu_features::ArmFeatures`.
pub struct ArmFeatures {
    pub swp: bool,
    pub half: bool,
    pub thumb: bool,
    pub fastmult: bool,
    pub vfp: bool,
    pub edsp: bool,
    pub thumbee: bool,
    pub neon: bool,
    pub vfpv3: bool,
    pub tls: bool,
    pub vfpv4: bool,
    pub idiva: bool,
    pub idivt: bool,
    pub vfpd32: bool,
    pub lpae: bool,
    pub evtstrm: bool,
    pub aes: bool,
    pub pmull: bool,
    pub sha1: bool,
    pub sha2: bool,
    pub crc32: bool,

    pub static fn empty(): ArmFeatures {
        return std.mem.zeroes(ArmFeatures);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "swp")) return _.swp;
        if (std.mem.eql(u8, name, "half")) return _.half;
        if (std.mem.eql(u8, name, "thumb")) return _.thumb;
        if (std.mem.eql(u8, name, "fastmult")) return _.fastmult;
        if (std.mem.eql(u8, name, "vfp")) return _.vfp;
        if (std.mem.eql(u8, name, "edsp")) return _.edsp;
        if (std.mem.eql(u8, name, "thumbee")) return _.thumbee;
        if (std.mem.eql(u8, name, "neon")) return _.neon;
        if (std.mem.eql(u8, name, "vfpv3")) return _.vfpv3;
        if (std.mem.eql(u8, name, "tls")) return _.tls;
        if (std.mem.eql(u8, name, "vfpv4")) return _.vfpv4;
        if (std.mem.eql(u8, name, "idiva")) return _.idiva;
        if (std.mem.eql(u8, name, "idivt")) return _.idivt;
        if (std.mem.eql(u8, name, "vfpd32")) return _.vfpd32;
        if (std.mem.eql(u8, name, "lpae")) return _.lpae;
        if (std.mem.eql(u8, name, "evtstrm")) return _.evtstrm;
        if (std.mem.eql(u8, name, "aes")) return _.aes;
        if (std.mem.eql(u8, name, "pmull")) return _.pmull;
        if (std.mem.eql(u8, name, "sha1")) return _.sha1;
        if (std.mem.eql(u8, name, "sha2")) return _.sha2;
        if (std.mem.eql(u8, name, "crc32")) return _.crc32;
        return false;
    }

    pub fn collectFlagNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.swp) try out.append(allocator, "swp");
        if (_.half) try out.append(allocator, "half");
        if (_.thumb) try out.append(allocator, "thumb");
        if (_.vfp) try out.append(allocator, "vfp");
        if (_.neon) try out.append(allocator, "neon");
        if (_.vfpv3) try out.append(allocator, "vfpv3");
        if (_.vfpv4) try out.append(allocator, "vfpv4");
        if (_.idiva) try out.append(allocator, "idiva");
        if (_.idivt) try out.append(allocator, "idivt");
        if (_.aes) try out.append(allocator, "aes");
        if (_.pmull) try out.append(allocator, "pmull");
        if (_.sha1) try out.append(allocator, "sha1");
        if (_.sha2) try out.append(allocator, "sha2");
        if (_.crc32) try out.append(allocator, "crc32");
        return try out.toOwnedSlice(allocator);
    }
}

/// 32-bit ARM CPU info matching `cpu_features::ArmInfo`.
pub struct ArmInfo {
    pub features: ArmFeatures,
    pub implementer: i32,
    pub architecture: i32,
    pub variant: i32,
    pub part: i32,
    pub revision: i32,

    pub static fn empty(): ArmInfo {
        return ArmInfo{
            features: ArmFeatures.empty(),
            implementer: 0,
            architecture: 0,
            variant: 0,
            part: 0,
            revision: 0,
        };
    }

    /// Computes synthetic 32-bit ARM CPU ID (`getArmCpuId`).
    pub fn cpuId(): u32 {
        let imp: u32 = @intCast((_.implementer & 0xFF));
        let var_bits: u32 = @intCast((_.variant & 0xF));
        let part_bits: u32 = @intCast((_.part & 0xFFF));
        let rev_bits: u32 = @intCast((_.revision & 0xF));
        return (imp << 24) | (var_bits << 20) | (part_bits << 4) | rev_bits;
    }
}

/// Decode Linux ARM32 `AT_HWCAP` / `AT_HWCAP2` bitmasks.
pub fn parseArmAuxv(hwcap: u64, hwcap2: u64): ArmFeatures {
    let f = ArmFeatures.empty();
    f.swp = (hwcap & ARM_HWCAP_SWP) != 0;
    f.half = (hwcap & ARM_HWCAP_HALF) != 0;
    f.thumb = (hwcap & ARM_HWCAP_THUMB) != 0;
    f.fastmult = (hwcap & ARM_HWCAP_FAST_MULT) != 0;
    f.vfp = (hwcap & ARM_HWCAP_VFP) != 0;
    f.edsp = (hwcap & ARM_HWCAP_EDSP) != 0;
    f.thumbee = (hwcap & ARM_HWCAP_THUMBEE) != 0;
    f.neon = (hwcap & ARM_HWCAP_NEON) != 0;
    f.vfpv3 = (hwcap & ARM_HWCAP_VFPV3) != 0;
    f.tls = (hwcap & ARM_HWCAP_TLS) != 0;
    f.vfpv4 = (hwcap & ARM_HWCAP_VFPV4) != 0;
    f.idiva = (hwcap & ARM_HWCAP_IDIVA) != 0;
    f.idivt = (hwcap & ARM_HWCAP_IDIVT) != 0;
    f.vfpd32 = (hwcap & ARM_HWCAP_VFPD32) != 0;
    f.lpae = (hwcap & ARM_HWCAP_LPAE) != 0;
    f.evtstrm = (hwcap & ARM_HWCAP_EVTSTRM) != 0;
    f.aes = (hwcap2 & ARM_HWCAP2_AES) != 0;
    f.pmull = (hwcap2 & ARM_HWCAP2_PMULL) != 0;
    f.sha1 = (hwcap2 & ARM_HWCAP2_SHA1) != 0;
    f.sha2 = (hwcap2 & ARM_HWCAP2_SHA2) != 0;
    f.crc32 = (hwcap2 & ARM_HWCAP2_CRC32) != 0;
    return f;
}
