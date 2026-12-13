// cpu-features::s390x_features — IBM Z / s390x HWCAP & /proc/cpuinfo facility decoder
const std = @import("std");

pub const S390X_HWCAP_ESAN3: u64 = 1 << 0;
pub const S390X_HWCAP_ZARCH: u64 = 1 << 1;
pub const S390X_HWCAP_STFLE: u64 = 1 << 2;
pub const S390X_HWCAP_MSA: u64 = 1 << 3;
pub const S390X_HWCAP_LDISP: u64 = 1 << 4;
pub const S390X_HWCAP_EIMM: u64 = 1 << 5;
pub const S390X_HWCAP_DFP: u64 = 1 << 6;
pub const S390X_HWCAP_HPAGE: u64 = 1 << 7;
pub const S390X_HWCAP_ETF3EH: u64 = 1 << 8;
pub const S390X_HWCAP_HIGH_GPRS: u64 = 1 << 9;
pub const S390X_HWCAP_TE: u64 = 1 << 10;
pub const S390X_HWCAP_VX: u64 = 1 << 11;
pub const S390X_HWCAP_VXD: u64 = 1 << 12;
pub const S390X_HWCAP_VXE: u64 = 1 << 13;
pub const S390X_HWCAP_GS: u64 = 1 << 14;
pub const S390X_HWCAP_VXE2: u64 = 1 << 15;
pub const S390X_HWCAP_VXP: u64 = 1 << 16;
pub const S390X_HWCAP_SORT: u64 = 1 << 17;
pub const S390X_HWCAP_DFLT: u64 = 1 << 18;
pub const S390X_HWCAP_VXRS_PDE2: u64 = 1 << 19;
pub const S390X_HWCAP_NNPA: u64 = 1 << 20;
pub const S390X_HWCAP_PCI_MIO: u64 = 1 << 21;
pub const S390X_HWCAP_SIE: u64 = 1 << 22;

/// s390x feature bitset matching `cpu_features::S390XFeatures`.
pub struct S390xFeatures {
    pub esan3: bool,
    pub zarch: bool,
    pub stfle: bool,
    pub msa: bool,
    pub ldisp: bool,
    pub eimm: bool,
    pub dfp: bool,
    pub edat: bool,
    pub etf3eh: bool,
    pub highgprs: bool,
    pub te: bool,
    pub vx: bool,
    pub vxd: bool,
    pub vxe: bool,
    pub gs: bool,
    pub vxe2: bool,
    pub vxp: bool,
    pub sort: bool,
    pub dflt: bool,
    pub vxp2: bool,
    pub nnpa: bool,
    pub pcimio: bool,
    pub sie: bool,

    pub static fn empty(): S390xFeatures {
        return std.mem.zeroes(S390xFeatures);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "zarch")) return _.zarch;
        if (std.mem.eql(u8, name, "stfle")) return _.stfle;
        if (std.mem.eql(u8, name, "msa")) return _.msa;
        if (std.mem.eql(u8, name, "dfp")) return _.dfp;
        if (std.mem.eql(u8, name, "vx")) return _.vx;
        if (std.mem.eql(u8, name, "vxd")) return _.vxd;
        if (std.mem.eql(u8, name, "vxe")) return _.vxe;
        if (std.mem.eql(u8, name, "vxe2")) return _.vxe2;
        if (std.mem.eql(u8, name, "sort")) return _.sort;
        if (std.mem.eql(u8, name, "dflt")) return _.dflt;
        if (std.mem.eql(u8, name, "nnpa")) return _.nnpa;
        return false;
    }
}

/// Complete s390x CPU info.
pub struct S390xInfo {
    pub features: S390xFeatures,
    pub num_processors: i32,

    pub static fn empty(): S390xInfo {
        return S390xInfo{ features: S390xFeatures.empty(), num_processors: 0 };
    }
}

/// Decode Linux s390x `AT_HWCAP` bitmask.
pub fn parseS390xAuxv(hwcap: u64): S390xFeatures {
    let f = S390xFeatures.empty();
    f.esan3 = (hwcap & S390X_HWCAP_ESAN3) != 0;
    f.zarch = (hwcap & S390X_HWCAP_ZARCH) != 0;
    f.stfle = (hwcap & S390X_HWCAP_STFLE) != 0;
    f.msa = (hwcap & S390X_HWCAP_MSA) != 0;
    f.ldisp = (hwcap & S390X_HWCAP_LDISP) != 0;
    f.eimm = (hwcap & S390X_HWCAP_EIMM) != 0;
    f.dfp = (hwcap & S390X_HWCAP_DFP) != 0;
    f.edat = (hwcap & S390X_HWCAP_HPAGE) != 0;
    f.etf3eh = (hwcap & S390X_HWCAP_ETF3EH) != 0;
    f.highgprs = (hwcap & S390X_HWCAP_HIGH_GPRS) != 0;
    f.te = (hwcap & S390X_HWCAP_TE) != 0;
    f.vx = (hwcap & S390X_HWCAP_VX) != 0;
    f.vxd = (hwcap & S390X_HWCAP_VXD) != 0;
    f.vxe = (hwcap & S390X_HWCAP_VXE) != 0;
    f.gs = (hwcap & S390X_HWCAP_GS) != 0;
    f.vxe2 = (hwcap & S390X_HWCAP_VXE2) != 0;
    f.vxp = (hwcap & S390X_HWCAP_VXP) != 0;
    f.sort = (hwcap & S390X_HWCAP_SORT) != 0;
    f.dflt = (hwcap & S390X_HWCAP_DFLT) != 0;
    f.vxp2 = (hwcap & S390X_HWCAP_VXRS_PDE2) != 0;
    f.nnpa = (hwcap & S390X_HWCAP_NNPA) != 0;
    f.pcimio = (hwcap & S390X_HWCAP_PCI_MIO) != 0;
    f.sie = (hwcap & S390X_HWCAP_SIE) != 0;
    return f;
}
