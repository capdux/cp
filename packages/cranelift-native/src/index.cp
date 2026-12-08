// Source: crates.io/cranelift-native@0.138.1 (https://github.com/bytecodealliance/wasmtime, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 335 -> CP LOC: 285 (85.1%)
// Host CPU & ISA autodetection for Cranelift JIT compilation (reusing `packages/core-detect`).

const std = @import("std");
import * as core_detect from "../../core-detect/src/index.cp";

pub const NativeIsaError = error{
    UnsupportedArchitecture,
    SupportDisabled,
    Sse2Required,
    InvalidFlag,
    OutOfMemory,
};

pub const HostArch = enum {
    x86_64,
    aarch64,
    riscv64,
    s390x,
    unknown,

    pub static fn current(): HostArch {
        return switch (@import("builtin").cpu.arch) {
            .x86_64 => .x86_64,
            .aarch64 => .aarch64,
            .riscv64 => .riscv64,
            .s390x => .s390x,
            else => .unknown,
        };
    }

    pub fn tripleName(): []const u8 {
        return switch (_) {
            .x86_64 => "x86_64",
            .aarch64 => "aarch64",
            .riscv64 => "riscv64",
            .s390x => "s390x",
            .unknown => "unknown",
        };
    }
};

pub const HostOs = enum {
    linux,
    macos,
    windows,
    freebsd,
    unknown,

    pub static fn current(): HostOs {
        return switch (@import("builtin").os.tag) {
            .linux => .linux,
            .macos => .macos,
            .windows => .windows,
            .freebsd => .freebsd,
            else => .unknown,
        };
    }

    pub fn tripleName(): []const u8 {
        return switch (_) {
            .linux => "unknown-linux-gnu",
            .macos => "apple-darwin",
            .windows => "pc-windows-msvc",
            .freebsd => "unknown-freebsd",
            .unknown => "unknown-unknown",
        };
    }
};

pub struct TargetTriple {
    pub arch: HostArch,
    pub os: HostOs,

    pub static fn host(): TargetTriple {
        return TargetTriple{
            .arch = HostArch.current(),
            .os = HostOs.current(),
        };
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "{s}-{s}", .{ _.arch.tripleName(), _.os.tripleName() });
    }
}

pub struct FlagEntry {
    pub name: []const u8,
    pub value: []const u8,
}

/// Cranelift ISA builder holding target triple and inferred/configured ISA flags.
pub struct IsaBuilder {
    pub allocator: std.mem.Allocator,
    pub triple: TargetTriple,
    pub flags: std.ArrayListUnmanaged(FlagEntry),

    pub static fn init(allocator: std.mem.Allocator, triple: TargetTriple): IsaBuilder {
        return IsaBuilder{
            .allocator = allocator,
            .triple = triple,
            .flags = std.ArrayListUnmanaged(FlagEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.flags.deinit(_.allocator);
    }

    pub fn enable(*_, flag_name: []const u8): !void {
        try _.set(flag_name, "true");
    }

    pub fn set(*_, flag_name: []const u8, value: []const u8): !void {
        if (flag_name.len == 0) return NativeIsaError.InvalidFlag;
        let i: usize = 0;
        while (i < _.flags.items.len) {
            if (std.mem.eql(u8, _.flags.items[i].name, flag_name)) {
                _.flags.items[i].value = value;
                return;
            }
            i += 1;
        }
        try _.flags.append(_.allocator, FlagEntry{ .name = flag_name, .value = value });
    }

    pub fn get(flag_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.flags.items.len) {
            if (std.mem.eql(u8, _.flags.items[i].name, flag_name)) {
                return _.flags.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn isEnabled(flag_name: []const u8): bool {
        if (v := _.get(flag_name)) {
            return std.mem.eql(u8, v, "true");
        }
        return false;
    }

    pub fn flagCount(): usize {
        return _.flags.items.len;
    }

    pub fn finish(): TargetIsa {
        return TargetIsa{
            .triple = _.triple,
            .enabled_flag_count = _.flags.items.len,
        };
    }
}

pub struct TargetIsa {
    pub triple: TargetTriple,
    pub enabled_flag_count: usize,

    pub fn name(): []const u8 {
        return _.triple.arch.tripleName();
    }

    pub fn pointerBytes(): u8 {
        return switch (_.triple.arch) {
            .x86_64, .aarch64, .riscv64, .s390x => 8,
            .unknown => 8,
        };
    }
}

/// Return an `IsaBuilder` configured for the current host with native CPU flags inferred.
pub fn builder(allocator: std.mem.Allocator): !IsaBuilder {
    return builderWithOptions(allocator, true);
}

/// Return an `IsaBuilder` for the current host, optionally inferring native CPU feature flags.
pub fn builderWithOptions(allocator: std.mem.Allocator, infer_flags: bool): !IsaBuilder {
    const triple = TargetTriple.host();
    if (triple.arch == .unknown) {
        return NativeIsaError.UnsupportedArchitecture;
    }
    let isa_builder = IsaBuilder.init(allocator, triple);
    errdefer isa_builder.deinit();
    if (infer_flags) {
        try inferNativeFlags(&isa_builder);
    }
    return isa_builder;
}

/// Infer native ISA feature flags for the current host architecture and enable them on `isa_builder`.
pub fn inferNativeFlags(isa_builder: *IsaBuilder): !void {
    const arch = HostArch.current();
    switch (arch) {
        .x86_64 => {
            if (!core_detect.isX86FeatureDetected("sse2")) {
                return NativeIsaError.Sse2Required;
            }
            if (core_detect.isX86FeatureDetected("cmpxchg16b")) try isa_builder.enable("has_cmpxchg16b");
            if (core_detect.isX86FeatureDetected("sse3")) try isa_builder.enable("has_sse3");
            if (core_detect.isX86FeatureDetected("ssse3")) try isa_builder.enable("has_ssse3");
            if (core_detect.isX86FeatureDetected("sse4.1")) try isa_builder.enable("has_sse41");
            if (core_detect.isX86FeatureDetected("sse4.2")) try isa_builder.enable("has_sse42");
            if (core_detect.isX86FeatureDetected("popcnt")) try isa_builder.enable("has_popcnt");
            if (core_detect.isX86FeatureDetected("avx")) try isa_builder.enable("has_avx");
            if (core_detect.isX86FeatureDetected("avx2")) try isa_builder.enable("has_avx2");
            if (core_detect.isX86FeatureDetected("fma")) try isa_builder.enable("has_fma");
            if (core_detect.isX86FeatureDetected("avxvnni")) try isa_builder.enable("has_avx_vnni");
            if (core_detect.isX86FeatureDetected("avx512vnni")) try isa_builder.enable("has_avx512vnni");
            if (core_detect.isX86FeatureDetected("bmi1")) try isa_builder.enable("has_bmi1");
            if (core_detect.isX86FeatureDetected("bmi2")) try isa_builder.enable("has_bmi2");
            if (core_detect.isX86FeatureDetected("avx512bitalg")) try isa_builder.enable("has_avx512bitalg");
            if (core_detect.isX86FeatureDetected("avx512dq")) try isa_builder.enable("has_avx512dq");
            if (core_detect.isX86FeatureDetected("avx512f")) try isa_builder.enable("has_avx512f");
            if (core_detect.isX86FeatureDetected("avx512vl")) try isa_builder.enable("has_avx512vl");
            if (core_detect.isX86FeatureDetected("avx512vbmi")) try isa_builder.enable("has_avx512vbmi");
            if (core_detect.isX86FeatureDetected("lzcnt")) try isa_builder.enable("has_lzcnt");
        },
        .aarch64 => {
            if (HostOs.current() == .macos) {
                try isa_builder.enable("sign_return_address_with_bkey");
            }
        },
        .riscv64 => {
            try isa_builder.enable("has_m");
            try isa_builder.enable("has_a");
            try isa_builder.enable("has_c");
        },
        .s390x => {},
        .unknown => return NativeIsaError.UnsupportedArchitecture,
    }
}

/// Parse a RISC-V ISA extension string (e.g., `"rv64imafdc_zba_zbb_zbc_zbs"`) and enable matching Cranelift flags.
pub fn parseRiscvIsaString(isa_str: []const u8, isa_builder: *IsaBuilder): !void {
    let it = std.mem.splitScalar(u8, isa_str, '_');
    if (base := it.next()) {
        if (std.mem.indexOfScalar(u8, base, 'm') != null) try isa_builder.enable("has_m");
        if (std.mem.indexOfScalar(u8, base, 'a') != null) try isa_builder.enable("has_a");
        if (std.mem.indexOfScalar(u8, base, 'c') != null) try isa_builder.enable("has_c");
    }
    while (ext := it.next()) {
        if (std.mem.eql(u8, ext, "zba")) try isa_builder.enable("has_zba");
        if (std.mem.eql(u8, ext, "zbb")) try isa_builder.enable("has_zbb");
        if (std.mem.eql(u8, ext, "zbc")) try isa_builder.enable("has_zbc");
        if (std.mem.eql(u8, ext, "zbs")) try isa_builder.enable("has_zbs");
        if (std.mem.eql(u8, ext, "zbkb")) try isa_builder.enable("has_zbkb");
        if (std.mem.eql(u8, ext, "zcb")) try isa_builder.enable("has_zcb");
        if (std.mem.eql(u8, ext, "zfa")) try isa_builder.enable("has_zfa");
        if (std.mem.eql(u8, ext, "zfhmin")) try isa_builder.enable("has_zfhmin");
        if (std.mem.eql(u8, ext, "zfh")) try isa_builder.enable("has_zfh");
        if (std.mem.eql(u8, ext, "zvfh")) try isa_builder.enable("has_zvfh");
        if (std.mem.eql(u8, ext, "zicond")) try isa_builder.enable("has_zicond");
    }
}

/// Check whether a RISC-V extension name is recognized by `parseRiscvIsaString`.
pub fn isKnownRiscvExtension(ext: []const u8): bool {
    const known: [11][]const u8 = .{
        "zba", "zbb", "zbc", "zbs", "zbkb", "zcb", "zfa", "zfhmin", "zfh", "zvfh", "zicond",
    };
    let i: usize = 0;
    while (i < known.len) {
        if (std.mem.eql(u8, ext, known[i])) return true;
        i += 1;
    }
    return false;
}

/// Check whether an x86_64 Cranelift feature flag name is valid.
pub fn isKnownX86Flag(flag_name: []const u8): bool {
    const known: [19][]const u8 = .{
        "has_cmpxchg16b", "has_sse3", "has_ssse3", "has_sse41", "has_sse42",
        "has_popcnt", "has_avx", "has_avx2", "has_fma", "has_avx_vnni",
        "has_avx512vnni", "has_bmi1", "has_bmi2", "has_avx512bitalg",
        "has_avx512dq", "has_avx512f", "has_avx512vl", "has_avx512vbmi", "has_lzcnt",
    };
    let i: usize = 0;
    while (i < known.len) {
        if (std.mem.eql(u8, flag_name, known[i])) return true;
        i += 1;
    }
    return false;
}
