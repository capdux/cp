// Cross-architecture feature definitions (aarch64, arm, riscv, powerpc, mips) and extended CPUID info.
const std = @import("std");
import * as x86 from "./x86.cp";

pub const Aarch64Feature = enum(u32) {
    neon = 0,
    pmull = 1,
    fp = 2,
    fp16 = 3,
    sve = 4,
    crc = 5,
    lse = 6,
    lse2 = 7,
    rdm = 8,
    rcpc = 9,
    rcpc2 = 10,
    dotprod = 11,
    tme = 12,
    fhm = 13,
    dit = 14,
    flagm = 15,
    ssbs = 16,
    sb = 17,
    paca = 18,
    pacg = 19,
    dpb = 20,
    dpb2 = 21,
    sve2 = 22,
    sve2_aes = 23,
    sve2_sm4 = 24,
    sve2_sha3 = 25,
    sve2_bitperm = 26,
    frintts = 27,
    i8mm = 28,
    f32mm = 29,
    f64mm = 30,
    bf16 = 31,
    rand = 32,
    bti = 33,
    mte = 34,
    jsconv = 35,
    fcma = 36,
    aes = 37,
    sha2 = 38,
    sha3 = 39,
    sm4 = 40,
    asimd = 41,

    pub fn name(): []const u8 {
        return switch (_) {
            .neon => "neon",
            .pmull => "pmull",
            .fp => "fp",
            .fp16 => "fp16",
            .sve => "sve",
            .crc => "crc",
            .lse => "lse",
            .lse2 => "lse2",
            .rdm => "rdm",
            .rcpc => "rcpc",
            .rcpc2 => "rcpc2",
            .dotprod => "dotprod",
            .tme => "tme",
            .fhm => "fhm",
            .dit => "dit",
            .flagm => "flagm",
            .ssbs => "ssbs",
            .sb => "sb",
            .paca => "paca",
            .pacg => "pacg",
            .dpb => "dpb",
            .dpb2 => "dpb2",
            .sve2 => "sve2",
            .sve2_aes => "sve2-aes",
            .sve2_sm4 => "sve2-sm4",
            .sve2_sha3 => "sve2-sha3",
            .sve2_bitperm => "sve2-bitperm",
            .frintts => "frintts",
            .i8mm => "i8mm",
            .f32mm => "f32mm",
            .f64mm => "f64mm",
            .bf16 => "bf16",
            .rand => "rand",
            .bti => "bti",
            .mte => "mte",
            .jsconv => "jsconv",
            .fcma => "fcma",
            .aes => "aes",
            .sha2 => "sha2",
            .sha3 => "sha3",
            .sm4 => "sm4",
            .asimd => "asimd",
        };
    }

    pub static fn fromName(feat_name: []const u8): Aarch64Feature? {
        if (std.mem.eql(u8, feat_name, "neon")) return .neon;
        if (std.mem.eql(u8, feat_name, "pmull")) return .pmull;
        if (std.mem.eql(u8, feat_name, "fp")) return .fp;
        if (std.mem.eql(u8, feat_name, "fp16")) return .fp16;
        if (std.mem.eql(u8, feat_name, "sve")) return .sve;
        if (std.mem.eql(u8, feat_name, "crc")) return .crc;
        if (std.mem.eql(u8, feat_name, "lse")) return .lse;
        if (std.mem.eql(u8, feat_name, "lse2")) return .lse2;
        if (std.mem.eql(u8, feat_name, "rdm")) return .rdm;
        if (std.mem.eql(u8, feat_name, "rcpc")) return .rcpc;
        if (std.mem.eql(u8, feat_name, "rcpc2")) return .rcpc2;
        if (std.mem.eql(u8, feat_name, "dotprod")) return .dotprod;
        if (std.mem.eql(u8, feat_name, "tme")) return .tme;
        if (std.mem.eql(u8, feat_name, "fhm")) return .fhm;
        if (std.mem.eql(u8, feat_name, "dit")) return .dit;
        if (std.mem.eql(u8, feat_name, "flagm")) return .flagm;
        if (std.mem.eql(u8, feat_name, "ssbs")) return .ssbs;
        if (std.mem.eql(u8, feat_name, "sb")) return .sb;
        if (std.mem.eql(u8, feat_name, "paca")) return .paca;
        if (std.mem.eql(u8, feat_name, "pacg")) return .pacg;
        if (std.mem.eql(u8, feat_name, "dpb")) return .dpb;
        if (std.mem.eql(u8, feat_name, "dpb2")) return .dpb2;
        if (std.mem.eql(u8, feat_name, "sve2")) return .sve2;
        if (std.mem.eql(u8, feat_name, "i8mm")) return .i8mm;
        if (std.mem.eql(u8, feat_name, "bf16")) return .bf16;
        if (std.mem.eql(u8, feat_name, "aes")) return .aes;
        if (std.mem.eql(u8, feat_name, "sha2")) return .sha2;
        if (std.mem.eql(u8, feat_name, "sha3")) return .sha3;
        if (std.mem.eql(u8, feat_name, "sm4")) return .sm4;
        if (std.mem.eql(u8, feat_name, "asimd")) return .asimd;
        return null;
    }
};

pub const ArmFeature = enum(u32) {
    neon = 0,
    pmull = 1,
    crc = 2,
    crypto = 3,
    aes = 4,
    sha2 = 5,
    i8mm = 6,
    dotprod = 7,

    pub fn name(): []const u8 {
        return switch (_) {
            .neon => "neon",
            .pmull => "pmull",
            .crc => "crc",
            .crypto => "crypto",
            .aes => "aes",
            .sha2 => "sha2",
            .i8mm => "i8mm",
            .dotprod => "dotprod",
        };
    }
};

pub const RiscvFeature = enum(u32) {
    rv32i = 0,
    rv64i = 1,
    m = 2,
    a = 3,
    f = 4,
    d = 5,
    c = 6,
    v = 7,
    zba = 8,
    zbb = 9,
    zbc = 10,
    zbs = 11,

    pub fn name(): []const u8 {
        return switch (_) {
            .rv32i => "rv32i",
            .rv64i => "rv64i",
            .m => "m",
            .a => "a",
            .f => "f",
            .d => "d",
            .c => "c",
            .v => "v",
            .zba => "zba",
            .zbb => "zbb",
            .zbc => "zbc",
            .zbs => "zbs",
        };
    }
};

/// Extract the 48-byte CPU processor brand string from extended CPUID leaves `0x8000_0002..=0x8000_0004`.
pub fn brandString(): [48]u8 {
    let out: [48]u8 = undefined;
    @memset(&out, 0);
    if (comptime @import("builtin").cpu.arch != .x86_64 and @import("builtin").cpu.arch != .x86) {
        return out;
    }
    const ext_max = x86.cpuid(0x8000_0000).eax;
    if (ext_max < 0x8000_0004) return out;
    let i: u32 = 0;
    while (i < 3) {
        const r = x86.cpuid(0x8000_0002 + i);
        const base: usize = @as(usize, i) * 16;
        std.mem.writeInt(u32, out[base + 0 ..][0..4], r.eax, .little);
        std.mem.writeInt(u32, out[base + 4 ..][0..4], r.ebx, .little);
        std.mem.writeInt(u32, out[base + 8 ..][0..4], r.ecx, .little);
        std.mem.writeInt(u32, out[base + 12 ..][0..4], r.edx, .little);
        i += 1;
    }
    return out;
}

/// Read the CLFLUSH cache line size in bytes from CPUID leaf 1 EBX[15:8] * 8 (defaults to 64).
pub fn cacheLineSize(): u32 {
    if (comptime @import("builtin").cpu.arch != .x86_64 and @import("builtin").cpu.arch != .x86) {
        return 64;
    }
    const r = x86.cpuid(1);
    const clflush = ((r.ebx >> 8) & 0xFF) * 8;
    return if (clflush == 0) 64 else clflush;
}

/// Read the CPU stepping, model, and family from CPUID leaf 1 EAX.
pub struct CpuSignature {
    pub stepping: u8,
    pub model: u8,
    pub family: u16,
}

pub fn cpuSignature(): CpuSignature {
    if (comptime @import("builtin").cpu.arch != .x86_64 and @import("builtin").cpu.arch != .x86) {
        return CpuSignature{ .stepping = 0, .model = 0, .family = 0 };
    }
    const eax = x86.cpuid(1).eax;
    const stepping: u8 = @intCast(eax & 0x0F);
    const base_model: u8 = @intCast((eax >> 4) & 0x0F);
    const base_family: u16 = @intCast((eax >> 8) & 0x0F);
    const ext_model: u8 = @intCast((eax >> 16) & 0x0F);
    const ext_family: u16 = @intCast((eax >> 20) & 0xFF);
    const family: u16 = if (base_family == 0x0F) base_family + ext_family else base_family;
    const model: u8 = if (base_family == 0x06 or base_family == 0x0F) (ext_model << 4) | base_model else base_model;
    return CpuSignature{ .stepping = stepping, .model = model, .family = family };
}
