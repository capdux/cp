// cpu-features::x86_features — x86/x86_64 CPUID feature flags, microarchitecture, and leaf decoder
const std = @import("std");

/// x86 CPUID raw leaf register tuple.
pub struct CpuidLeaf {
    pub eax: u32,
    pub ebx: u32,
    pub ecx: u32,
    pub edx: u32,

    pub static fn zero(): CpuidLeaf {
        return CpuidLeaf{ eax: 0, ebx: 0, ecx: 0, edx: 0 };
    }
}

/// x86 microarchitecture enumeration matching `google/cpu_features::X86Microarchitecture`.
pub enum X86Microarchitecture {
    unknown,
    zhaoxin_zhangjiang,
    zhaoxin_wudaokou,
    zhaoxin_lujiazui,
    zhaoxin_yongfeng,
    intel_80486,
    intel_p5,
    intel_lakemont,
    intel_core,
    intel_pnr,
    intel_nhm,
    intel_atom_bnl,
    intel_wsm,
    intel_snb,
    intel_ivb,
    intel_atom_smt,
    intel_hsw,
    intel_bdw,
    intel_skl,
    intel_cfl,
    intel_whl,
    intel_cml,
    intel_kbl,
    intel_cnl,
    intel_icl,
    intel_tgl,
    intel_spr,
    intel_adl,
    intel_rpl,
    intel_mtl,
    intel_gnr,
    intel_atom_gmt,
    intel_atom_gmt_plus,
    intel_atom_tmt,
    intel_knl,
    intel_knm,
    amd_hammer,
    amd_k10,
    amd_k11,
    amd_k12,
    amd_bobcat,
    amd_piledriver,
    amd_streamroller,
    amd_excavator,
    amd_bulldozer,
    amd_jaguar,
    amd_puma,
    amd_zen,
    amd_zen_plus,
    amd_zen2,
    amd_zen3,
    amd_zen4,
    amd_zen5,
}

/// Complete x86 feature bitset matching `cpu_features::X86Features`.
pub struct X86Features {
    pub fpu: bool,
    pub tsc: bool,
    pub cx8: bool,
    pub clfsh: bool,
    pub mmx: bool,
    pub aes: bool,
    pub erms: bool,
    pub f16c: bool,
    pub fma4: bool,
    pub fma3: bool,
    pub vaes: bool,
    pub vpclmulqdq: bool,
    pub bmi1: bool,
    pub hle: bool,
    pub bmi2: bool,
    pub rtm: bool,
    pub rdseed: bool,
    pub clflushopt: bool,
    pub clwb: bool,
    pub sse: bool,
    pub sse2: bool,
    pub sse3: bool,
    pub ssse3: bool,
    pub sse4_1: bool,
    pub sse4_2: bool,
    pub sse4a: bool,
    pub avx: bool,
    pub avx_vnni: bool,
    pub avx2: bool,
    pub avx512f: bool,
    pub avx512cd: bool,
    pub avx512er: bool,
    pub avx512pf: bool,
    pub avx512bw: bool,
    pub avx512dq: bool,
    pub avx512vl: bool,
    pub avx512ifma: bool,
    pub avx512vbmi: bool,
    pub avx512vbmi2: bool,
    pub avx512vnni: bool,
    pub avx512bitalg: bool,
    pub avx512vpopcntdq: bool,
    pub avx512_4vnniw: bool,
    pub avx512_4vbmi2: bool,
    pub avx512_second_fma: bool,
    pub avx512_4fmaps: bool,
    pub avx512_bf16: bool,
    pub avx512_vp2intersect: bool,
    pub avx512_fp16: bool,
    pub amx_bf16: bool,
    pub amx_tile: bool,
    pub amx_int8: bool,
    pub amx_fp16: bool,
    pub pclmulqdq: bool,
    pub smx: bool,
    pub sgx: bool,
    pub cx16: bool,
    pub sha: bool,
    pub popcnt: bool,
    pub movbe: bool,
    pub rdrnd: bool,
    pub dca: bool,
    pub ss: bool,
    pub adx: bool,
    pub lzcnt: bool,
    pub gfni: bool,
    pub movdiri: bool,
    pub movdir64b: bool,
    pub fs_rep_mov: bool,
    pub fz_rep_movsb: bool,
    pub fs_rep_stosb: bool,
    pub fs_rep_cmpsb_scasb: bool,
    pub lam: bool,
    pub uai: bool,

    pub static fn empty(): X86Features {
        return std.mem.zeroes(X86Features);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "fpu")) return _.fpu;
        if (std.mem.eql(u8, name, "tsc")) return _.tsc;
        if (std.mem.eql(u8, name, "cx8")) return _.cx8;
        if (std.mem.eql(u8, name, "clfsh")) return _.clfsh;
        if (std.mem.eql(u8, name, "mmx")) return _.mmx;
        if (std.mem.eql(u8, name, "aes")) return _.aes;
        if (std.mem.eql(u8, name, "erms")) return _.erms;
        if (std.mem.eql(u8, name, "f16c")) return _.f16c;
        if (std.mem.eql(u8, name, "fma4")) return _.fma4;
        if (std.mem.eql(u8, name, "fma3")) return _.fma3;
        if (std.mem.eql(u8, name, "vaes")) return _.vaes;
        if (std.mem.eql(u8, name, "vpclmulqdq")) return _.vpclmulqdq;
        if (std.mem.eql(u8, name, "bmi1")) return _.bmi1;
        if (std.mem.eql(u8, name, "hle")) return _.hle;
        if (std.mem.eql(u8, name, "bmi2")) return _.bmi2;
        if (std.mem.eql(u8, name, "rtm")) return _.rtm;
        if (std.mem.eql(u8, name, "rdseed")) return _.rdseed;
        if (std.mem.eql(u8, name, "clflushopt")) return _.clflushopt;
        if (std.mem.eql(u8, name, "clwb")) return _.clwb;
        if (std.mem.eql(u8, name, "sse")) return _.sse;
        if (std.mem.eql(u8, name, "sse2")) return _.sse2;
        if (std.mem.eql(u8, name, "sse3")) return _.sse3;
        if (std.mem.eql(u8, name, "ssse3")) return _.ssse3;
        if (std.mem.eql(u8, name, "sse4_1")) return _.sse4_1;
        if (std.mem.eql(u8, name, "sse4_2")) return _.sse4_2;
        if (std.mem.eql(u8, name, "sse4a")) return _.sse4a;
        if (std.mem.eql(u8, name, "avx")) return _.avx;
        if (std.mem.eql(u8, name, "avx_vnni")) return _.avx_vnni;
        if (std.mem.eql(u8, name, "avx2")) return _.avx2;
        if (std.mem.eql(u8, name, "avx512f")) return _.avx512f;
        if (std.mem.eql(u8, name, "avx512cd")) return _.avx512cd;
        if (std.mem.eql(u8, name, "avx512er")) return _.avx512er;
        if (std.mem.eql(u8, name, "avx512pf")) return _.avx512pf;
        if (std.mem.eql(u8, name, "avx512bw")) return _.avx512bw;
        if (std.mem.eql(u8, name, "avx512dq")) return _.avx512dq;
        if (std.mem.eql(u8, name, "avx512vl")) return _.avx512vl;
        if (std.mem.eql(u8, name, "avx512ifma")) return _.avx512ifma;
        if (std.mem.eql(u8, name, "avx512vbmi")) return _.avx512vbmi;
        if (std.mem.eql(u8, name, "avx512vbmi2")) return _.avx512vbmi2;
        if (std.mem.eql(u8, name, "avx512vnni")) return _.avx512vnni;
        if (std.mem.eql(u8, name, "avx512bitalg")) return _.avx512bitalg;
        if (std.mem.eql(u8, name, "avx512vpopcntdq")) return _.avx512vpopcntdq;
        if (std.mem.eql(u8, name, "avx512_bf16")) return _.avx512_bf16;
        if (std.mem.eql(u8, name, "avx512_fp16")) return _.avx512_fp16;
        if (std.mem.eql(u8, name, "amx_bf16")) return _.amx_bf16;
        if (std.mem.eql(u8, name, "amx_tile")) return _.amx_tile;
        if (std.mem.eql(u8, name, "amx_int8")) return _.amx_int8;
        if (std.mem.eql(u8, name, "amx_fp16")) return _.amx_fp16;
        if (std.mem.eql(u8, name, "pclmulqdq")) return _.pclmulqdq;
        if (std.mem.eql(u8, name, "smx")) return _.smx;
        if (std.mem.eql(u8, name, "sgx")) return _.sgx;
        if (std.mem.eql(u8, name, "cx16")) return _.cx16;
        if (std.mem.eql(u8, name, "sha")) return _.sha;
        if (std.mem.eql(u8, name, "popcnt")) return _.popcnt;
        if (std.mem.eql(u8, name, "movbe")) return _.movbe;
        if (std.mem.eql(u8, name, "rdrnd")) return _.rdrnd;
        if (std.mem.eql(u8, name, "dca")) return _.dca;
        if (std.mem.eql(u8, name, "ss")) return _.ss;
        if (std.mem.eql(u8, name, "adx")) return _.adx;
        if (std.mem.eql(u8, name, "lzcnt")) return _.lzcnt;
        if (std.mem.eql(u8, name, "gfni")) return _.gfni;
        if (std.mem.eql(u8, name, "movdiri")) return _.movdiri;
        if (std.mem.eql(u8, name, "movdir64b")) return _.movdir64b;
        return false;
    }

    pub fn enabledCount(): usize {
        let n: usize = 0;
        if (_.fpu) n += 1;
        if (_.tsc) n += 1;
        if (_.cx8) n += 1;
        if (_.clfsh) n += 1;
        if (_.mmx) n += 1;
        if (_.aes) n += 1;
        if (_.erms) n += 1;
        if (_.f16c) n += 1;
        if (_.fma4) n += 1;
        if (_.fma3) n += 1;
        if (_.vaes) n += 1;
        if (_.vpclmulqdq) n += 1;
        if (_.bmi1) n += 1;
        if (_.hle) n += 1;
        if (_.bmi2) n += 1;
        if (_.rtm) n += 1;
        if (_.rdseed) n += 1;
        if (_.clflushopt) n += 1;
        if (_.clwb) n += 1;
        if (_.sse) n += 1;
        if (_.sse2) n += 1;
        if (_.sse3) n += 1;
        if (_.ssse3) n += 1;
        if (_.sse4_1) n += 1;
        if (_.sse4_2) n += 1;
        if (_.sse4a) n += 1;
        if (_.avx) n += 1;
        if (_.avx_vnni) n += 1;
        if (_.avx2) n += 1;
        if (_.avx512f) n += 1;
        if (_.avx512cd) n += 1;
        if (_.avx512bw) n += 1;
        if (_.avx512dq) n += 1;
        if (_.avx512vl) n += 1;
        if (_.pclmulqdq) n += 1;
        if (_.cx16) n += 1;
        if (_.sha) n += 1;
        if (_.popcnt) n += 1;
        if (_.movbe) n += 1;
        if (_.rdrnd) n += 1;
        if (_.adx) n += 1;
        if (_.lzcnt) n += 1;
        return n;
    }

    /// Collect enabled flag names (matching `mscdex/cpu-features` `.flags` object keys).
    pub fn collectFlagNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.fpu) try out.append(allocator, "fpu");
        if (_.tsc) try out.append(allocator, "tsc");
        if (_.cx8) try out.append(allocator, "cx8");
        if (_.clfsh) try out.append(allocator, "clfsh");
        if (_.mmx) try out.append(allocator, "mmx");
        if (_.aes) try out.append(allocator, "aes");
        if (_.erms) try out.append(allocator, "erms");
        if (_.f16c) try out.append(allocator, "f16c");
        if (_.fma4) try out.append(allocator, "fma4");
        if (_.fma3) try out.append(allocator, "fma3");
        if (_.vaes) try out.append(allocator, "vaes");
        if (_.vpclmulqdq) try out.append(allocator, "vpclmulqdq");
        if (_.bmi1) try out.append(allocator, "bmi1");
        if (_.hle) try out.append(allocator, "hle");
        if (_.bmi2) try out.append(allocator, "bmi2");
        if (_.rtm) try out.append(allocator, "rtm");
        if (_.rdseed) try out.append(allocator, "rdseed");
        if (_.clflushopt) try out.append(allocator, "clflushopt");
        if (_.clwb) try out.append(allocator, "clwb");
        if (_.sse) try out.append(allocator, "sse");
        if (_.sse2) try out.append(allocator, "sse2");
        if (_.sse3) try out.append(allocator, "sse3");
        if (_.ssse3) try out.append(allocator, "ssse3");
        if (_.sse4_1) try out.append(allocator, "sse4_1");
        if (_.sse4_2) try out.append(allocator, "sse4_2");
        if (_.sse4a) try out.append(allocator, "sse4a");
        if (_.avx) try out.append(allocator, "avx");
        if (_.avx_vnni) try out.append(allocator, "avx_vnni");
        if (_.avx2) try out.append(allocator, "avx2");
        if (_.avx512f) try out.append(allocator, "avx512f");
        if (_.avx512cd) try out.append(allocator, "avx512cd");
        if (_.avx512bw) try out.append(allocator, "avx512bw");
        if (_.avx512dq) try out.append(allocator, "avx512dq");
        if (_.avx512vl) try out.append(allocator, "avx512vl");
        if (_.pclmulqdq) try out.append(allocator, "pclmulqdq");
        if (_.cx16) try out.append(allocator, "cx16");
        if (_.sha) try out.append(allocator, "sha");
        if (_.popcnt) try out.append(allocator, "popcnt");
        if (_.movbe) try out.append(allocator, "movbe");
        if (_.rdrnd) try out.append(allocator, "rdrnd");
        if (_.adx) try out.append(allocator, "adx");
        if (_.lzcnt) try out.append(allocator, "lzcnt");
        if (_.gfni) try out.append(allocator, "gfni");
        return try out.toOwnedSlice(allocator);
    }
}

/// Complete x86 CPU info struct matching `cpu_features::X86Info`.
pub struct X86Info {
    pub features: X86Features,
    pub family: i32,
    pub model: i32,
    pub stepping: i32,
    pub vendor: [13]u8,
    pub brand_string: [49]u8,

    pub static fn empty(): X86Info {
        return X86Info{
            features: X86Features.empty(),
            family: 0,
            model: 0,
            stepping: 0,
            vendor: std.mem.zeroes([13]u8),
            brand_string: std.mem.zeroes([49]u8),
        };
    }

    pub fn vendorSlice(): []const u8 {
        let len: usize = 0;
        while (len < 12 and _.vendor[len] != 0) : (len += 1) {}
        return _.vendor[0..len];
    }

    pub fn brandSlice(): []const u8 {
        let len: usize = 0;
        while (len < 48 and _.brand_string[len] != 0) : (len += 1) {}
        return std.mem.trim(u8, _.brand_string[0..len], " \t\r\n");
    }
}

fn bitSet(reg: u32, bit: u5): bool {
    return ((reg >> bit) & 1) != 0;
}

/// Decode CPUID leaf 0 vendor string into 12-byte ASCII buffer.
pub fn decodeCpuidVendor(leaf0: CpuidLeaf): [13]u8 {
    let out: [13]u8 = std.mem.zeroes([13]u8);
    std.mem.writeInt(u32, out[0..4], leaf0.ebx, .little);
    std.mem.writeInt(u32, out[4..8], leaf0.edx, .little);
    std.mem.writeInt(u32, out[8..12], leaf0.ecx, .little);
    return out;
}

/// Decode CPUID leaves 1, 7 (subleaf 0 & 1), 0x80000001 and OS XCR0 mask into `X86Info`.
pub fn parseX86FromCpuid(leaf0: CpuidLeaf, leaf1: CpuidLeaf, leaf7_0: CpuidLeaf, leaf7_1: CpuidLeaf, leaf_ext1: CpuidLeaf, xcr0: u32): X86Info {
    let info = X86Info.empty();
    info.vendor = decodeCpuidVendor(leaf0);

    let raw_family: i32 = @intCast((leaf1.eax >> 8) & 0xF);
    let raw_model: i32 = @intCast((leaf1.eax >> 4) & 0xF);
    let ext_family: i32 = @intCast((leaf1.eax >> 20) & 0xFF);
    let ext_model: i32 = @intCast((leaf1.eax >> 16) & 0xF);
    info.stepping = @intCast(leaf1.eax & 0xF);
    info.family = if (raw_family == 0xF) raw_family + ext_family else raw_family;
    info.model = if (raw_family == 0x6 or raw_family == 0xF) (ext_model << 4) + raw_model else raw_model;

    // Leaf 1 EDX
    info.features.fpu = bitSet(leaf1.edx, 0);
    info.features.tsc = bitSet(leaf1.edx, 4);
    info.features.cx8 = bitSet(leaf1.edx, 8);
    info.features.clfsh = bitSet(leaf1.edx, 19);
    info.features.mmx = bitSet(leaf1.edx, 23);
    info.features.sse = bitSet(leaf1.edx, 25);
    info.features.sse2 = bitSet(leaf1.edx, 26);
    info.features.ss = bitSet(leaf1.edx, 27);

    // Leaf 1 ECX
    info.features.sse3 = bitSet(leaf1.ecx, 0);
    info.features.pclmulqdq = bitSet(leaf1.ecx, 1);
    info.features.smx = bitSet(leaf1.ecx, 6);
    info.features.ssse3 = bitSet(leaf1.ecx, 9);
    info.features.cx16 = bitSet(leaf1.ecx, 13);
    info.features.dca = bitSet(leaf1.ecx, 18);
    info.features.sse4_1 = bitSet(leaf1.ecx, 19);
    info.features.sse4_2 = bitSet(leaf1.ecx, 20);
    info.features.movbe = bitSet(leaf1.ecx, 22);
    info.features.popcnt = bitSet(leaf1.ecx, 23);
    info.features.aes = bitSet(leaf1.ecx, 25);
    info.features.rdrnd = bitSet(leaf1.ecx, 30);

    let os_avx = ((xcr0 & 0x6) == 0x6) and bitSet(leaf1.ecx, 27);
    let os_avx512 = os_avx and ((xcr0 & 0xE0) == 0xE0);

    if (os_avx) {
        info.features.avx = bitSet(leaf1.ecx, 28);
        info.features.f16c = bitSet(leaf1.ecx, 29);
        info.features.fma3 = bitSet(leaf1.ecx, 12);
        info.features.avx2 = bitSet(leaf7_0.ebx, 5);
        info.features.vaes = bitSet(leaf7_0.ecx, 9);
        info.features.vpclmulqdq = bitSet(leaf7_0.ecx, 10);
        info.features.avx_vnni = bitSet(leaf7_1.eax, 4);
    }

    // Leaf 7 subleaf 0
    info.features.sgx = bitSet(leaf7_0.ebx, 2);
    info.features.bmi1 = bitSet(leaf7_0.ebx, 3);
    info.features.hle = bitSet(leaf7_0.ebx, 4);
    info.features.bmi2 = bitSet(leaf7_0.ebx, 8);
    info.features.erms = bitSet(leaf7_0.ebx, 9);
    info.features.rtm = bitSet(leaf7_0.ebx, 11);
    info.features.rdseed = bitSet(leaf7_0.ebx, 18);
    info.features.adx = bitSet(leaf7_0.ebx, 19);
    info.features.clflushopt = bitSet(leaf7_0.ebx, 23);
    info.features.clwb = bitSet(leaf7_0.ebx, 24);
    info.features.sha = bitSet(leaf7_0.ebx, 29);
    info.features.gfni = bitSet(leaf7_0.ecx, 8);
    info.features.movdiri = bitSet(leaf7_0.ecx, 27);
    info.features.movdir64b = bitSet(leaf7_0.ecx, 28);
    info.features.fs_rep_mov = bitSet(leaf7_0.edx, 4);

    if (os_avx512) {
        info.features.avx512f = bitSet(leaf7_0.ebx, 16);
        info.features.avx512dq = bitSet(leaf7_0.ebx, 17);
        info.features.avx512ifma = bitSet(leaf7_0.ebx, 21);
        info.features.avx512pf = bitSet(leaf7_0.ebx, 26);
        info.features.avx512er = bitSet(leaf7_0.ebx, 27);
        info.features.avx512cd = bitSet(leaf7_0.ebx, 28);
        info.features.avx512bw = bitSet(leaf7_0.ebx, 30);
        info.features.avx512vl = bitSet(leaf7_0.ebx, 31);
        info.features.avx512vbmi = bitSet(leaf7_0.ecx, 1);
        info.features.avx512vbmi2 = bitSet(leaf7_0.ecx, 6);
        info.features.avx512vnni = bitSet(leaf7_0.ecx, 11);
        info.features.avx512bitalg = bitSet(leaf7_0.ecx, 12);
        info.features.avx512vpopcntdq = bitSet(leaf7_0.ecx, 14);
        info.features.avx512_4vnniw = bitSet(leaf7_0.edx, 2);
        info.features.avx512_4fmaps = bitSet(leaf7_0.edx, 3);
        info.features.avx512_vp2intersect = bitSet(leaf7_0.edx, 8);
        info.features.avx512_fp16 = bitSet(leaf7_0.edx, 23);
        info.features.avx512_bf16 = bitSet(leaf7_1.eax, 5);
    }

    // Extended leaf 0x80000001
    info.features.lzcnt = bitSet(leaf_ext1.ecx, 5);
    info.features.sse4a = bitSet(leaf_ext1.ecx, 6);
    if (os_avx) {
        info.features.fma4 = bitSet(leaf_ext1.ecx, 16);
    }

    return info;
}

/// Resolve x86 microarchitecture from vendor, family, and model (mirrors `GetX86Microarchitecture`).
pub fn getX86Microarchitecture(vendor: []const u8, family: i32, model: i32): X86Microarchitecture {
    if (std.mem.eql(u8, vendor, "GenuineIntel")) {
        if (family == 0x06) {
            return switch (model) {
                0x0F, 0x16 => .intel_core,
                0x17, 0x1D => .intel_pnr,
                0x1A, 0x1E, 0x1F, 0x2E => .intel_nhm,
                0x25, 0x2C, 0x2F => .intel_wsm,
                0x2A, 0x2D => .intel_snb,
                0x3A, 0x3E => .intel_ivb,
                0x3C, 0x3F, 0x45, 0x46 => .intel_hsw,
                0x3D, 0x47, 0x4F, 0x56 => .intel_bdw,
                0x4E, 0x5E, 0x55 => .intel_skl,
                0x8E, 0x9E => .intel_kbl,
                0x66 => .intel_cnl,
                0x7D, 0x7E, 0x6A, 0x6C => .intel_icl,
                0x8C, 0x8D => .intel_tgl,
                0x8F => .intel_spr,
                0x97, 0x9A => .intel_adl,
                0xB7, 0xBA, 0xBF => .intel_rpl,
                0xAA, 0xAC => .intel_mtl,
                0xAD, 0xAE => .intel_gnr,
                0x57 => .intel_knl,
                0x85 => .intel_knm,
                else => .unknown,
            };
        }
        return .unknown;
    }
    if (std.mem.eql(u8, vendor, "AuthenticAMD")) {
        return switch (family) {
            0x0F => .amd_hammer,
            0x10 => .amd_k10,
            0x11 => .amd_k11,
            0x12 => .amd_k12,
            0x14 => .amd_bobcat,
            0x15 => .amd_bulldozer,
            0x16 => .amd_jaguar,
            0x17 => if (model >= 0x30) .amd_zen2 else .amd_zen,
            0x19 => if (model >= 0x60) .amd_zen4 else .amd_zen3,
            0x1A => .amd_zen5,
            else => .unknown,
        };
    }
    if (std.mem.eql(u8, vendor, "  Shanghai  ") or std.mem.eql(u8, vendor, "CentaurHauls")) {
        if (family == 7) {
            return switch (model) {
                0x1B => .zhaoxin_wudaokou,
                0x3B => .zhaoxin_lujiazui,
                0x5B => .zhaoxin_yongfeng,
                else => .zhaoxin_zhangjiang,
            };
        }
    }
    return .unknown;
}

/// Return human-readable name for `X86Microarchitecture`.
pub fn x86MicroarchName(uarch: X86Microarchitecture): []const u8 {
    return switch (uarch) {
        .unknown => "UNKNOWN",
        .intel_core => "INTEL_CORE",
        .intel_nhm => "INTEL_NHM",
        .intel_snb => "INTEL_SNB",
        .intel_ivb => "INTEL_IVB",
        .intel_hsw => "INTEL_HSW",
        .intel_bdw => "INTEL_BDW",
        .intel_skl => "INTEL_SKL",
        .intel_kbl => "INTEL_KBL",
        .intel_icl => "INTEL_ICL",
        .intel_tgl => "INTEL_TGL",
        .intel_spr => "INTEL_SPR",
        .intel_adl => "INTEL_ADL",
        .intel_rpl => "INTEL_RPL",
        .intel_mtl => "INTEL_MTL",
        .intel_gnr => "INTEL_GNR",
        .amd_zen => "AMD_ZEN",
        .amd_zen_plus => "AMD_ZEN_PLUS",
        .amd_zen2 => "AMD_ZEN2",
        .amd_zen3 => "AMD_ZEN3",
        .amd_zen4 => "AMD_ZEN4",
        .amd_zen5 => "AMD_ZEN5",
        else => "X86_OTHER",
    };
}
