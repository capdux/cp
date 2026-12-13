// cpu-features::mips_features — MIPS/MIPS64 HWCAP & /proc/cpuinfo ASEs decoder
const std = @import("std");

pub const MIPS_HWCAP_R6: u64 = 1 << 0;
pub const MIPS_HWCAP_MSA: u64 = 1 << 1;
pub const MIPS_HWCAP_CRC32: u64 = 1 << 2;

/// MIPS feature bitset matching `cpu_features::MipsFeatures`.
pub struct MipsFeatures {
    pub msa: bool,
    pub eva: bool,
    pub r6: bool,
    pub mips16: bool,
    pub mdmx: bool,
    pub mips3d: bool,
    pub smart: bool,
    pub dsp: bool,
    pub dsp2: bool,
    pub crc32: bool,

    pub static fn empty(): MipsFeatures {
        return std.mem.zeroes(MipsFeatures);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "msa")) return _.msa;
        if (std.mem.eql(u8, name, "eva")) return _.eva;
        if (std.mem.eql(u8, name, "r6")) return _.r6;
        if (std.mem.eql(u8, name, "mips16")) return _.mips16;
        if (std.mem.eql(u8, name, "mdmx")) return _.mdmx;
        if (std.mem.eql(u8, name, "mips3d")) return _.mips3d;
        if (std.mem.eql(u8, name, "smart")) return _.smart;
        if (std.mem.eql(u8, name, "dsp")) return _.dsp;
        if (std.mem.eql(u8, name, "dsp2")) return _.dsp2;
        if (std.mem.eql(u8, name, "crc32")) return _.crc32;
        return false;
    }

    pub fn collectFlagNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.msa) try out.append(allocator, "msa");
        if (_.eva) try out.append(allocator, "eva");
        if (_.r6) try out.append(allocator, "r6");
        if (_.mips16) try out.append(allocator, "mips16");
        if (_.mdmx) try out.append(allocator, "mdmx");
        if (_.mips3d) try out.append(allocator, "mips3d");
        if (_.smart) try out.append(allocator, "smart");
        if (_.dsp) try out.append(allocator, "dsp");
        if (_.dsp2) try out.append(allocator, "dsp2");
        if (_.crc32) try out.append(allocator, "crc32");
        return try out.toOwnedSlice(allocator);
    }
}

/// Complete MIPS CPU info matching `cpu_features::MipsInfo`.
pub struct MipsInfo {
    pub features: MipsFeatures,

    pub static fn empty(): MipsInfo {
        return MipsInfo{ features: MipsFeatures.empty() };
    }
}

/// Parse MIPS `ASEs implemented : ...` line from `/proc/cpuinfo` plus `AT_HWCAP`.
pub fn parseMipsCpuinfo(ase_line: []const u8, hwcap: u64): MipsInfo {
    let info = MipsInfo.empty();
    info.features.r6 = (hwcap & MIPS_HWCAP_R6) != 0;
    info.features.msa = (hwcap & MIPS_HWCAP_MSA) != 0;
    info.features.crc32 = (hwcap & MIPS_HWCAP_CRC32) != 0;

    let it = std.mem.tokenizeAny(u8, ase_line, " \t\r\n,:");
    while (tok := it.next()) {
        if (std.mem.eql(u8, tok, "msa")) info.features.msa = true;
        if (std.mem.eql(u8, tok, "eva")) info.features.eva = true;
        if (std.mem.eql(u8, tok, "mips16")) info.features.mips16 = true;
        if (std.mem.eql(u8, tok, "mdmx")) info.features.mdmx = true;
        if (std.mem.eql(u8, tok, "mips3d")) info.features.mips3d = true;
        if (std.mem.eql(u8, tok, "smartmips")) info.features.smart = true;
        if (std.mem.eql(u8, tok, "dsp")) info.features.dsp = true;
        if (std.mem.eql(u8, tok, "dsp2")) info.features.dsp2 = true;
    }
    return info;
}
