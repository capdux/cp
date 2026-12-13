// cpu-features::riscv_features — RISC-V RV32/RV64 ISA string & extension decoder
const std = @import("std");

/// RISC-V ISA feature bitset matching `cpu_features::RiscvFeatures`.
pub struct RiscvFeatures {
    pub rv32i: bool,
    pub rv64i: bool,
    pub m: bool,
    pub a: bool,
    pub f: bool,
    pub d: bool,
    pub q: bool,
    pub c: bool,
    pub v: bool,
    pub zicsr: bool,
    pub zifencei: bool,
    pub zicbom: bool,
    pub zicboz: bool,
    pub zba: bool,
    pub zbb: bool,
    pub zbc: bool,
    pub zbs: bool,
    pub zfh: bool,
    pub zfhmin: bool,
    pub zknh: bool,
    pub zkn: bool,
    pub zks: bool,
    pub zkt: bool,

    pub static fn empty(): RiscvFeatures {
        return std.mem.zeroes(RiscvFeatures);
    }

    pub fn hasByName(name: []const u8): bool {
        if (std.mem.eql(u8, name, "rv32i")) return _.rv32i;
        if (std.mem.eql(u8, name, "rv64i")) return _.rv64i;
        if (std.mem.eql(u8, name, "m")) return _.m;
        if (std.mem.eql(u8, name, "a")) return _.a;
        if (std.mem.eql(u8, name, "f")) return _.f;
        if (std.mem.eql(u8, name, "d")) return _.d;
        if (std.mem.eql(u8, name, "q")) return _.q;
        if (std.mem.eql(u8, name, "c")) return _.c;
        if (std.mem.eql(u8, name, "v")) return _.v;
        if (std.mem.eql(u8, name, "zicsr")) return _.zicsr;
        if (std.mem.eql(u8, name, "zifencei")) return _.zifencei;
        if (std.mem.eql(u8, name, "zicbom")) return _.zicbom;
        if (std.mem.eql(u8, name, "zicboz")) return _.zicboz;
        if (std.mem.eql(u8, name, "zba")) return _.zba;
        if (std.mem.eql(u8, name, "zbb")) return _.zbb;
        if (std.mem.eql(u8, name, "zbc")) return _.zbc;
        if (std.mem.eql(u8, name, "zbs")) return _.zbs;
        if (std.mem.eql(u8, name, "zfh")) return _.zfh;
        if (std.mem.eql(u8, name, "zfhmin")) return _.zfhmin;
        if (std.mem.eql(u8, name, "zknh")) return _.zknh;
        if (std.mem.eql(u8, name, "zkn")) return _.zkn;
        if (std.mem.eql(u8, name, "zks")) return _.zks;
        if (std.mem.eql(u8, name, "zkt")) return _.zkt;
        return false;
    }

    pub fn collectFlagNames(allocator: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.rv64i) try out.append(allocator, "rv64i");
        if (_.rv32i) try out.append(allocator, "rv32i");
        if (_.m) try out.append(allocator, "m");
        if (_.a) try out.append(allocator, "a");
        if (_.f) try out.append(allocator, "f");
        if (_.d) try out.append(allocator, "d");
        if (_.q) try out.append(allocator, "q");
        if (_.c) try out.append(allocator, "c");
        if (_.v) try out.append(allocator, "v");
        if (_.zba) try out.append(allocator, "zba");
        if (_.zbb) try out.append(allocator, "zbb");
        if (_.zbc) try out.append(allocator, "zbc");
        if (_.zbs) try out.append(allocator, "zbs");
        if (_.zfh) try out.append(allocator, "zfh");
        if (_.zicbom) try out.append(allocator, "zicbom");
        if (_.zicboz) try out.append(allocator, "zicboz");
        return try out.toOwnedSlice(allocator);
    }
}

/// Full RISC-V CPU info matching `cpu_features::RiscvInfo`.
pub struct RiscvInfo {
    pub features: RiscvFeatures,
    pub uarch: [64]u8,
    pub vendor: [64]u8,

    pub static fn empty(): RiscvInfo {
        return RiscvInfo{
            features: RiscvFeatures.empty(),
            uarch: std.mem.zeroes([64]u8),
            vendor: std.mem.zeroes([64]u8),
        };
    }
}

/// Parse a canonical RISC-V ISA string such as `"rv64imafdc_zba_zbb_zbs_v"`.
pub fn parseRiscvIsaString(isa: []const u8): RiscvFeatures {
    let f = RiscvFeatures.empty();
    let trimmed = std.mem.trim(u8, isa, " \t\r\n");
    let pos: usize = 0;

    if (std.mem.startsWith(u8, trimmed, "rv64")) {
        f.rv64i = true;
        pos = 4;
    } else if (std.mem.startsWith(u8, trimmed, "rv32")) {
        f.rv32i = true;
        pos = 4;
    }

    // Parse single-letter base extensions until '_' or end
    while (pos < trimmed.len and trimmed[pos] != '_') : (pos += 1) {
        switch (trimmed[pos]) {
            'g', 'G' => {
                f.m = true;
                f.a = true;
                f.f = true;
                f.d = true;
                f.zicsr = true;
                f.zifencei = true;
            },
            'm', 'M' => f.m = true,
            'a', 'A' => f.a = true,
            'f', 'F' => f.f = true,
            'd', 'D' => f.d = true,
            'q', 'Q' => f.q = true,
            'c', 'C' => f.c = true,
            'v', 'V' => f.v = true,
            else => {},
        }
    }

    // Parse underscore-separated multi-letter Z-extensions
    if (pos < trimmed.len) {
        let it = std.mem.tokenizeScalar(u8, trimmed[pos..], '_');
        while (ext := it.next()) {
            if (std.mem.eql(u8, ext, "zicsr")) f.zicsr = true;
            if (std.mem.eql(u8, ext, "zifencei")) f.zifencei = true;
            if (std.mem.eql(u8, ext, "zicbom")) f.zicbom = true;
            if (std.mem.eql(u8, ext, "zicboz")) f.zicboz = true;
            if (std.mem.eql(u8, ext, "zba")) f.zba = true;
            if (std.mem.eql(u8, ext, "zbb")) f.zbb = true;
            if (std.mem.eql(u8, ext, "zbc")) f.zbc = true;
            if (std.mem.eql(u8, ext, "zbs")) f.zbs = true;
            if (std.mem.eql(u8, ext, "zfh")) f.zfh = true;
            if (std.mem.eql(u8, ext, "zfhmin")) f.zfhmin = true;
            if (std.mem.eql(u8, ext, "zknh")) f.zknh = true;
            if (std.mem.eql(u8, ext, "zkn")) f.zkn = true;
            if (std.mem.eql(u8, ext, "zks")) f.zks = true;
            if (std.mem.eql(u8, ext, "zkt")) f.zkt = true;
            if (std.mem.eql(u8, ext, "v")) f.v = true;
        }
    }
    return f;
}
