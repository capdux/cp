// cpu-features::x86_uarch_db — x86-64 microarchitecture level (v1..v4), vendor & brand database
const std = @import("std");
import { X86Features, X86Info, X86Microarchitecture, getX86Microarchitecture } from "./x86_features.cp";

/// psABI x86-64 microarchitecture feature level (`x86-64-v1` .. `x86-64-v4`).
pub enum X86PsAbiLevel {
    v0_legacy,
    v1_baseline,
    v2_sse4_2,
    v3_avx2,
    v4_avx512,
}

/// CPU vendor classification.
pub enum CpuVendor {
    unknown,
    intel,
    amd,
    hygon,
    zhaoxin,
    centaur,
    cyrix,
    transmeta,
    nsc,
    vortex86,
    apple,
    arm,
    qualcomm,
    ampere,
    ibm,
    loongson,
}

/// Identify CPU vendor from a 12-byte CPUID vendor string.
pub fn identifyX86Vendor(vendor: []const u8): CpuVendor {
    if (std.mem.eql(u8, vendor, "GenuineIntel")) return .intel;
    if (std.mem.eql(u8, vendor, "AuthenticAMD")) return .amd;
    if (std.mem.eql(u8, vendor, "HygonGenuine")) return .hygon;
    if (std.mem.eql(u8, vendor, "  Shanghai  ")) return .zhaoxin;
    if (std.mem.eql(u8, vendor, "CentaurHauls")) return .centaur;
    if (std.mem.eql(u8, vendor, "CyrixInstead")) return .cyrix;
    if (std.mem.eql(u8, vendor, "GenuineTMx86")) return .transmeta;
    if (std.mem.eql(u8, vendor, "Geode by NSC")) return .nsc;
    if (std.mem.eql(u8, vendor, "Vortex86 SoC")) return .vortex86;
    return .unknown;
}

/// Return canonical vendor display name.
pub fn vendorDisplayName(v: CpuVendor): []const u8 {
    return switch (v) {
        .unknown => "Unknown",
        .intel => "Intel",
        .amd => "AMD",
        .hygon => "Hygon",
        .zhaoxin => "Zhaoxin",
        .centaur => "VIA/Centaur",
        .cyrix => "Cyrix",
        .transmeta => "Transmeta",
        .nsc => "National Semiconductor",
        .vortex86 => "Vortex86",
        .apple => "Apple",
        .arm => "ARM",
        .qualcomm => "Qualcomm",
        .ampere => "Ampere",
        .ibm => "IBM",
        .loongson => "Loongson",
    };
}

/// Classify `X86Features` into the highest supported x86-64 psABI level (`v1`..`v4`).
pub fn classifyX86PsAbiLevel(f: X86Features): X86PsAbiLevel {
    let has_v1 = f.fpu and f.cx8 and f.sse and f.sse2;
    if (!has_v1) return .v0_legacy;

    let has_v2 = f.cx16 and f.popcnt and f.sse3 and f.ssse3 and f.sse4_1 and f.sse4_2;
    if (!has_v2) return .v1_baseline;

    let has_v3 = f.avx and f.avx2 and f.bmi1 and f.bmi2 and f.f16c and f.fma3 and f.lzcnt and f.movbe;
    if (!has_v3) return .v2_sse4_2;

    let has_v4 = f.avx512f and f.avx512bw and f.avx512cd and f.avx512dq and f.avx512vl;
    if (!has_v4) return .v3_avx2;

    return .v4_avx512;
}

/// Return psABI level string (`"x86-64-v3"`, etc.).
pub fn psAbiLevelName(level: X86PsAbiLevel): []const u8 {
    return switch (level) {
        .v0_legacy => "x86-legacy",
        .v1_baseline => "x86-64-v1",
        .v2_sse4_2 => "x86-64-v2",
        .v3_avx2 => "x86-64-v3",
        .v4_avx512 => "x86-64-v4",
    };
}

/// Microarchitecture metadata entry.
pub struct MicroarchMeta {
    pub uarch: X86Microarchitecture,
    pub codename: []const u8,
    pub vendor: CpuVendor,
    pub release_year: u16,
    pub default_line_size: u16,
    pub supports_avx2: bool,
    pub supports_avx512: bool,
}

/// Look up rich metadata for an `X86Microarchitecture`.
pub fn getMicroarchMeta(uarch: X86Microarchitecture): MicroarchMeta {
    return switch (uarch) {
        .intel_core => MicroarchMeta{ uarch: uarch, codename: "Core (Merom/Conroe)", vendor: .intel, release_year: 2006, default_line_size: 64, supports_avx2: false, supports_avx512: false },
        .intel_pnr => MicroarchMeta{ uarch: uarch, codename: "Penryn", vendor: .intel, release_year: 2007, default_line_size: 64, supports_avx2: false, supports_avx512: false },
        .intel_nhm => MicroarchMeta{ uarch: uarch, codename: "Nehalem", vendor: .intel, release_year: 2008, default_line_size: 64, supports_avx2: false, supports_avx512: false },
        .intel_wsm => MicroarchMeta{ uarch: uarch, codename: "Westmere", vendor: .intel, release_year: 2010, default_line_size: 64, supports_avx2: false, supports_avx512: false },
        .intel_snb => MicroarchMeta{ uarch: uarch, codename: "Sandy Bridge", vendor: .intel, release_year: 2011, default_line_size: 64, supports_avx2: false, supports_avx512: false },
        .intel_ivb => MicroarchMeta{ uarch: uarch, codename: "Ivy Bridge", vendor: .intel, release_year: 2012, default_line_size: 64, supports_avx2: false, supports_avx512: false },
        .intel_hsw => MicroarchMeta{ uarch: uarch, codename: "Haswell", vendor: .intel, release_year: 2013, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .intel_bdw => MicroarchMeta{ uarch: uarch, codename: "Broadwell", vendor: .intel, release_year: 2014, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .intel_skl => MicroarchMeta{ uarch: uarch, codename: "Skylake", vendor: .intel, release_year: 2015, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .intel_kbl => MicroarchMeta{ uarch: uarch, codename: "Kaby Lake", vendor: .intel, release_year: 2016, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .intel_cnl => MicroarchMeta{ uarch: uarch, codename: "Cannon Lake", vendor: .intel, release_year: 2018, default_line_size: 64, supports_avx2: true, supports_avx512: true },
        .intel_icl => MicroarchMeta{ uarch: uarch, codename: "Ice Lake", vendor: .intel, release_year: 2019, default_line_size: 64, supports_avx2: true, supports_avx512: true },
        .intel_tgl => MicroarchMeta{ uarch: uarch, codename: "Tiger Lake", vendor: .intel, release_year: 2020, default_line_size: 64, supports_avx2: true, supports_avx512: true },
        .intel_spr => MicroarchMeta{ uarch: uarch, codename: "Sapphire Rapids", vendor: .intel, release_year: 2023, default_line_size: 64, supports_avx2: true, supports_avx512: true },
        .intel_adl => MicroarchMeta{ uarch: uarch, codename: "Alder Lake", vendor: .intel, release_year: 2021, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .intel_rpl => MicroarchMeta{ uarch: uarch, codename: "Raptor Lake", vendor: .intel, release_year: 2022, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .intel_mtl => MicroarchMeta{ uarch: uarch, codename: "Meteor Lake", vendor: .intel, release_year: 2023, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .intel_gnr => MicroarchMeta{ uarch: uarch, codename: "Granite Rapids", vendor: .intel, release_year: 2024, default_line_size: 64, supports_avx2: true, supports_avx512: true },
        .amd_zen => MicroarchMeta{ uarch: uarch, codename: "AMD Zen", vendor: .amd, release_year: 2017, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .amd_zen_plus => MicroarchMeta{ uarch: uarch, codename: "AMD Zen+", vendor: .amd, release_year: 2018, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .amd_zen2 => MicroarchMeta{ uarch: uarch, codename: "AMD Zen 2", vendor: .amd, release_year: 2019, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .amd_zen3 => MicroarchMeta{ uarch: uarch, codename: "AMD Zen 3", vendor: .amd, release_year: 2020, default_line_size: 64, supports_avx2: true, supports_avx512: false },
        .amd_zen4 => MicroarchMeta{ uarch: uarch, codename: "AMD Zen 4", vendor: .amd, release_year: 2022, default_line_size: 64, supports_avx2: true, supports_avx512: true },
        .amd_zen5 => MicroarchMeta{ uarch: uarch, codename: "AMD Zen 5", vendor: .amd, release_year: 2024, default_line_size: 64, supports_avx2: true, supports_avx512: true },
        else => MicroarchMeta{ uarch: uarch, codename: "Unknown", vendor: .unknown, release_year: 0, default_line_size: 64, supports_avx2: false, supports_avx512: false },
    };
}

/// Convenience helper combining `X86Info` vendor/family/model into `MicroarchMeta`.
pub fn resolveX86Meta(info: X86Info): MicroarchMeta {
    let uarch = getX86Microarchitecture(info.vendorSlice(), info.family, info.model);
    return getMicroarchMeta(uarch);
}

/// Normalize a raw 48-byte CPUID brand string by collapsing runs of spaces.
pub fn normalizeBrandString(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let trimmed = std.mem.trim(u8, raw, " \t\r\n\x00");
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let prev_space = false;
    for (b of trimmed) {
        if (b == 0) break;
        if (b == ' ' or b == '\t') {
            if (!prev_space) {
                try out.append(allocator, ' ');
                prev_space = true;
            }
        } else {
            try out.append(allocator, b);
            prev_space = false;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Extract base clock frequency in MHz from a brand string like `"... @ 3.60GHz"`, if present.
pub fn extractClockMhzFromBrand(brand: []const u8): u32? {
    let at_idx = std.mem.indexOf(u8, brand, "@") orelse return null;
    let rest = std.mem.trim(u8, brand[at_idx + 1 ..], " \t");
    let is_ghz = std.mem.endsWith(u8, rest, "GHz");
    let is_mhz = std.mem.endsWith(u8, rest, "MHz");
    if (!is_ghz and !is_mhz) return null;
    let num_str = std.mem.trim(u8, rest[0 .. rest.len - 3], " \t");
    let int_part: u32 = 0;
    let frac_part: u32 = 0;
    let frac_scale: u32 = 1;
    let in_frac = false;
    for (b of num_str) {
        if (b == '.') {
            in_frac = true;
        } else if (b >= '0' and b <= '9') {
            let d: u32 = @as(u32, b - '0');
            if (!in_frac) {
                int_part = int_part * 10 + d;
            } else if (frac_scale < 1000) {
                frac_part = frac_part * 10 + d;
                frac_scale *= 10;
            }
        } else {
            return null;
        }
    }
    if (is_ghz) {
        return int_part * 1000 + (frac_part * 1000) / frac_scale;
    }
    return int_part;
}
