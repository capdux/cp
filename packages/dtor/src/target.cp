// dtor::target — Cross-platform linker section, object format & destructor mechanism matrix
const std = @import("std");

/// Target operating systems supported by `dtor` (`src/macros/features.rs`).
pub const TargetOs = enum {
    Linux,
    MacOs,
    Ios,
    Tvos,
    Watchos,
    Visionos,
    Windows,
    FreeBsd,
    OpenBsd,
    NetBsd,
    DragonFly,
    Android,
    Illumos,
    Solaris,
    Haiku,
    Hurd,
    Fuchsia,
    Redox,
    VxWorks,
    Emscripten,
    Wasi,
    Unknown,

    pub fn name(): []const u8 {
        return switch (_) {
            .Linux => "linux",
            .MacOs => "macos",
            .Ios => "ios",
            .Tvos => "tvos",
            .Watchos => "watchos",
            .Visionos => "visionos",
            .Windows => "windows",
            .FreeBsd => "freebsd",
            .OpenBsd => "openbsd",
            .NetBsd => "netbsd",
            .DragonFly => "dragonfly",
            .Android => "android",
            .Illumos => "illumos",
            .Solaris => "solaris",
            .Haiku => "haiku",
            .Hurd => "hurd",
            .Fuchsia => "fuchsia",
            .Redox => "redox",
            .VxWorks => "vxworks",
            .Emscripten => "emscripten",
            .Wasi => "wasi",
            .Unknown => "unknown",
        };
    }

    pub static fn parse(s: []const u8): TargetOs {
        if (std.mem.eql(u8, s, "linux")) return .Linux;
        if (std.mem.eql(u8, s, "macos") or std.mem.eql(u8, s, "darwin")) return .MacOs;
        if (std.mem.eql(u8, s, "ios")) return .Ios;
        if (std.mem.eql(u8, s, "tvos")) return .Tvos;
        if (std.mem.eql(u8, s, "watchos")) return .Watchos;
        if (std.mem.eql(u8, s, "visionos")) return .Visionos;
        if (std.mem.eql(u8, s, "windows")) return .Windows;
        if (std.mem.eql(u8, s, "freebsd")) return .FreeBsd;
        if (std.mem.eql(u8, s, "openbsd")) return .OpenBsd;
        if (std.mem.eql(u8, s, "netbsd")) return .NetBsd;
        if (std.mem.eql(u8, s, "dragonfly")) return .DragonFly;
        if (std.mem.eql(u8, s, "android")) return .Android;
        if (std.mem.eql(u8, s, "illumos")) return .Illumos;
        if (std.mem.eql(u8, s, "solaris")) return .Solaris;
        if (std.mem.eql(u8, s, "haiku")) return .Haiku;
        if (std.mem.eql(u8, s, "hurd")) return .Hurd;
        if (std.mem.eql(u8, s, "fuchsia")) return .Fuchsia;
        if (std.mem.eql(u8, s, "redox")) return .Redox;
        if (std.mem.eql(u8, s, "vxworks")) return .VxWorks;
        if (std.mem.eql(u8, s, "emscripten")) return .Emscripten;
        if (std.mem.eql(u8, s, "wasi")) return .Wasi;
        return .Unknown;
    }

    pub fn isApple(): bool {
        return switch (_) {
            .MacOs, .Ios, .Tvos, .Watchos, .Visionos => true,
            else => false,
        };
    }

    pub fn isElfUnix(): bool {
        return switch (_) {
            .Linux, .FreeBsd, .OpenBsd, .NetBsd, .DragonFly, .Android, .Illumos, .Solaris, .Haiku, .Hurd, .Fuchsia, .Redox, .VxWorks => true,
            else => false,
        };
    }
};

/// Target ABI / C library environment.
pub const TargetEnv = enum {
    Gnu,
    Musl,
    Msvc,
    Android,
    None,

    pub fn name(): []const u8 {
        return switch (_) {
            .Gnu => "gnu",
            .Musl => "musl",
            .Msvc => "msvc",
            .Android => "android",
            .None => "",
        };
    }

    pub static fn parse(s: []const u8): TargetEnv {
        if (std.mem.eql(u8, s, "gnu")) return .Gnu;
        if (std.mem.eql(u8, s, "musl")) return .Musl;
        if (std.mem.eql(u8, s, "msvc")) return .Msvc;
        if (std.mem.eql(u8, s, "android")) return .Android;
        return .None;
    }
};

/// Target CPU architecture.
pub const TargetArch = enum {
    X86_64,
    Aarch64,
    X86,
    Arm,
    Riscv64,
    Powerpc64,
    S390x,
    Wasm32,
    Wasm64,
    Unknown,

    pub fn name(): []const u8 {
        return switch (_) {
            .X86_64 => "x86_64",
            .Aarch64 => "aarch64",
            .X86 => "x86",
            .Arm => "arm",
            .Riscv64 => "riscv64",
            .Powerpc64 => "powerpc64",
            .S390x => "s390x",
            .Wasm32 => "wasm32",
            .Wasm64 => "wasm64",
            .Unknown => "unknown",
        };
    }
};

/// Binary object format determining linker section naming conventions.
pub const ObjectFormat = enum {
    Elf,
    MachO,
    Coff,
    Wasm,

    pub fn name(): []const u8 {
        return switch (_) {
            .Elf => "ELF",
            .MachO => "Mach-O",
            .Coff => "PE/COFF",
            .Wasm => "Wasm",
        };
    }
};

/// Destructor registration mechanism selected for a target triple.
pub const DtorMechanism = enum {
    /// Register via `atexit(3)` from an `.init_array` / `.CRT$XCU` constructor.
    InitPlusAtexit,
    /// Register via `__cxa_atexit` with `__dso_handle` for DSO/module-unload safety.
    InitPlusCxaAtexit,
    /// Direct linker section entry in `.fini_array` (ELF).
    ElfFiniArray,
    /// Direct linker section entry in `__DATA,__mod_term_func` (Mach-O).
    MachOModTermFunc,
    /// Direct linker section entry in `.CRT$XPU` (Windows PE/COFF).
    WindowsCrtXpu,
    /// Custom user-provided linker section (`#[dtor(link_section = "...")]`).
    CustomLinkSection,
    /// Unsupported target platform.
    Unsupported,

    pub fn label(): []const u8 {
        return switch (_) {
            .InitPlusAtexit => "init+atexit",
            .InitPlusCxaAtexit => "init+__cxa_atexit",
            .ElfFiniArray => ".fini_array",
            .MachOModTermFunc => "__DATA,__mod_term_func",
            .WindowsCrtXpu => ".CRT$XPU",
            .CustomLinkSection => "custom_link_section",
            .Unsupported => "unsupported",
        };
    }
};

/// Full target descriptor used for compile-time feature and section resolution.
pub struct TargetSpec {
    pub os: TargetOs,
    pub env: TargetEnv,
    pub arch: TargetArch,
    pub pointer_width: u8 = 64,
    pub has_used_linker: bool = true,

    pub static fn linuxGnu(): TargetSpec {
        return .{ .os = .Linux, .env = .Gnu, .arch = .X86_64, .pointer_width = 64, .has_used_linker = true };
    }

    pub static fn linuxMusl(): TargetSpec {
        return .{ .os = .Linux, .env = .Musl, .arch = .X86_64, .pointer_width = 64, .has_used_linker = true };
    }

    pub static fn macosAarch64(): TargetSpec {
        return .{ .os = .MacOs, .env = .None, .arch = .Aarch64, .pointer_width = 64, .has_used_linker = true };
    }

    pub static fn windowsMsvc(): TargetSpec {
        return .{ .os = .Windows, .env = .Msvc, .arch = .X86_64, .pointer_width = 64, .has_used_linker = true };
    }

    pub static fn windowsGnu(): TargetSpec {
        return .{ .os = .Windows, .env = .Gnu, .arch = .X86_64, .pointer_width = 64, .has_used_linker = true };
    }

    pub static fn freebsd(): TargetSpec {
        return .{ .os = .FreeBsd, .env = .None, .arch = .X86_64, .pointer_width = 64, .has_used_linker = true };
    }

    pub static fn wasm32Wasi(): TargetSpec {
        return .{ .os = .Wasi, .env = .None, .arch = .Wasm32, .pointer_width = 32, .has_used_linker = false };
    }

    pub fn objectFormat(): ObjectFormat {
        if (_.os.isApple()) return .MachO;
        if (_.os == .Windows) return .Coff;
        if (_.os == .Wasi or _.os == .Emscripten) return .Wasm;
        return .Elf;
    }

    pub fn initSectionName(): []const u8 {
        return switch (_.objectFormat()) {
            .Elf => ".init_array",
            .MachO => "__DATA,__mod_init_func,mod_init_funcs",
            .Coff => ".CRT$XCU",
            .Wasm => ".init_array",
        };
    }

    pub fn finiSectionName(): []const u8 {
        return switch (_.objectFormat()) {
            .Elf => ".fini_array",
            .MachO => "__DATA,__mod_term_func,mod_term_funcs",
            .Coff => ".CRT$XPU",
            .Wasm => ".fini_array",
        };
    }

    pub fn defaultExitMechanism(at_module_exit: bool): DtorMechanism {
        if (_.os == .Unknown) return .Unsupported;
        if (at_module_exit) {
            return switch (_.objectFormat()) {
                .Elf => .ElfFiniArray,
                .MachO => .MachOModTermFunc,
                .Coff => .WindowsCrtXpu,
                .Wasm => .Unsupported,
            };
        }
        return switch (_.objectFormat()) {
            .Elf => if (_.env == .Gnu or _.os == .FreeBsd or _.os == .Android) .InitPlusCxaAtexit else .InitPlusAtexit,
            .MachO => .InitPlusAtexit,
            .Coff => .InitPlusAtexit,
            .Wasm => .Unsupported,
        };
    }

    pub fn cAbiString(): []const u8 {
        return "extern \"C\"";
    }

    pub fn formatTriple(allocator: std.mem.Allocator): ![]u8 {
        if (_.env == .None) {
            return try std.fmt.allocPrint(allocator, "{s}-unknown-{s}", .{ _.arch.name(), _.os.name() });
        }
        return try std.fmt.allocPrint(allocator, "{s}-unknown-{s}-{s}", .{ _.arch.name(), _.os.name(), _.env.name() });
    }
}

/// Priority-annotated ELF/PE section name generator (e.g. `.fini_array.00101` or `.CRT$XPU`).
pub fn formatPrioritySection(allocator: std.mem.Allocator, target: TargetSpec, priority: u16?): ![]u8 {
    const base = target.finiSectionName();
    if (prio := priority) {
        if (target.objectFormat() == .Elf) {
            return try std.fmt.allocPrint(allocator, "{s}.{d:0>5}", .{ base, prio });
        }
    }
    return try unsafe { allocator.dupe(u8, base) };
}
