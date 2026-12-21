// dtor::features — Complete target feature detection matrix & C runtime support declarations (src/macros/features.rs)
const std = @import("std");
import { DtorMechanism, ObjectFormat, TargetArch, TargetEnv, TargetOs, TargetSpec } from "./target.cp";

/// Capability flags computed for a target triple (`dtor::macros::features`).
pub struct TargetCapabilities {
    pub target: TargetSpec,
    pub supports_atexit: bool,
    pub supports_cxa_atexit: bool,
    pub supports_fini_array: bool,
    pub supports_mod_term_func: bool,
    pub supports_crt_xpu: bool,
    pub supports_used_linker: bool,
    pub supports_dso_handle: bool,
    pub requires_ctor_shim: bool,

    pub static fn detect(spec: TargetSpec): TargetCapabilities {
        const fmt = spec.objectFormat();
        const is_elf = fmt == .Elf;
        const is_macho = fmt == .MachO;
        const is_coff = fmt == .Coff;
        const has_cxa = is_elf and (spec.env == .Gnu or spec.os == .FreeBsd or spec.os == .Android or spec.os == .NetBsd or spec.os == .OpenBsd);

        return .{
            .target = spec,
            .supports_atexit = is_elf or is_macho or is_coff,
            .supports_cxa_atexit = has_cxa,
            .supports_fini_array = is_elf,
            .supports_mod_term_func = is_macho,
            .supports_crt_xpu = is_coff,
            .supports_used_linker = spec.has_used_linker and (is_elf or is_macho or is_coff),
            .supports_dso_handle = has_cxa,
            .requires_ctor_shim = is_elf or is_macho or is_coff,
        };
    }

    pub fn isSupported(): bool {
        return _.supports_atexit or _.supports_fini_array or _.supports_mod_term_func or _.supports_crt_xpu;
    }

    pub fn preferredProcessExitMechanism(): DtorMechanism {
        if (_.supports_cxa_atexit) return .InitPlusCxaAtexit;
        if (_.supports_atexit) return .InitPlusAtexit;
        return .Unsupported;
    }

    pub fn preferredModuleExitMechanism(): DtorMechanism {
        if (_.supports_fini_array) return .ElfFiniArray;
        if (_.supports_mod_term_func) return .MachOModTermFunc;
        if (_.supports_crt_xpu) return .WindowsCrtXpu;
        return .Unsupported;
    }

    pub fn formatReport(allocator: std.mem.Allocator): ![]u8 {
        const triple = try _.target.formatTriple(allocator);
        defer { unsafe { allocator.free(triple); } }
        return try std.fmt.allocPrint(
            allocator,
            "target={s} format={s} process_exit={s} module_exit={s} used_linker={}",
            .{
                triple,
                _.target.objectFormat().name(),
                _.preferredProcessExitMechanism().label(),
                _.preferredModuleExitMechanism().label(),
                _.supports_used_linker,
            },
        );
    }
}

/// Built-in catalog of all standard tier-1/tier-2 targets tested by `dtor`.
pub const StandardTargetEntry = struct {
    pub triple: []const u8,
    pub os: TargetOs,
    pub env: TargetEnv,
    pub arch: TargetArch,
    pub expected_format: ObjectFormat,
};

pub const STANDARD_TARGETS: [14]StandardTargetEntry = .{
    .{ .triple = "x86_64-unknown-linux-gnu", .os = .Linux, .env = .Gnu, .arch = .X86_64, .expected_format = .Elf },
    .{ .triple = "aarch64-unknown-linux-gnu", .os = .Linux, .env = .Gnu, .arch = .Aarch64, .expected_format = .Elf },
    .{ .triple = "x86_64-unknown-linux-musl", .os = .Linux, .env = .Musl, .arch = .X86_64, .expected_format = .Elf },
    .{ .triple = "aarch64-apple-darwin", .os = .MacOs, .env = .None, .arch = .Aarch64, .expected_format = .MachO },
    .{ .triple = "x86_64-apple-darwin", .os = .MacOs, .env = .None, .arch = .X86_64, .expected_format = .MachO },
    .{ .triple = "aarch64-apple-ios", .os = .Ios, .env = .None, .arch = .Aarch64, .expected_format = .MachO },
    .{ .triple = "x86_64-pc-windows-msvc", .os = .Windows, .env = .Msvc, .arch = .X86_64, .expected_format = .Coff },
    .{ .triple = "x86_64-pc-windows-gnu", .os = .Windows, .env = .Gnu, .arch = .X86_64, .expected_format = .Coff },
    .{ .triple = "x86_64-unknown-freebsd", .os = .FreeBsd, .env = .None, .arch = .X86_64, .expected_format = .Elf },
    .{ .triple = "x86_64-unknown-openbsd", .os = .OpenBsd, .env = .None, .arch = .X86_64, .expected_format = .Elf },
    .{ .triple = "x86_64-unknown-netbsd", .os = .NetBsd, .env = .None, .arch = .X86_64, .expected_format = .Elf },
    .{ .triple = "aarch64-linux-android", .os = .Android, .env = .Android, .arch = .Aarch64, .expected_format = .Elf },
    .{ .triple = "x86_64-unknown-illumos", .os = .Illumos, .env = .None, .arch = .X86_64, .expected_format = .Elf },
    .{ .triple = "wasm32-wasip1", .os = .Wasi, .env = .None, .arch = .Wasm32, .expected_format = .Wasm },
};

/// Look up a `TargetSpec` from the built-in catalog by target triple.
pub fn lookupStandardTarget(triple: []const u8): TargetSpec? {
    for (entry of STANDARD_TARGETS) {
        if (std.mem.eql(u8, entry.triple, triple)) {
            return TargetSpec{
                .os = entry.os,
                .env = entry.env,
                .arch = entry.arch,
                .pointer_width = if (entry.arch == .Wasm32 or entry.arch == .X86 or entry.arch == .Arm) 32 else 64,
                .has_used_linker = entry.expected_format != .Wasm,
            };
        }
    }
    return null;
}

/// Generate a complete Rust `cfg(...)` predicate matching all ELF platforms supported by `dtor`.
pub fn elfCfgPredicate(): []const u8 {
    return "any(target_os = \"linux\", target_os = \"android\", target_os = \"freebsd\", target_os = \"netbsd\", target_os = \"openbsd\", target_os = \"dragonfly\", target_os = \"illumos\", target_os = \"solaris\", target_os = \"haiku\", target_os = \"hurd\", target_os = \"fuchsia\", target_os = \"redox\")";
}

/// Generate a complete Rust `cfg(...)` predicate matching all Apple Mach-O platforms supported by `dtor`.
pub fn appleCfgPredicate(): []const u8 {
    return "any(target_os = \"macos\", target_os = \"ios\", target_os = \"tvos\", target_os = \"watchos\", target_os = \"visionos\")";
}

/// Generate a complete Rust `cfg(...)` predicate matching Windows PE/COFF platforms.
pub fn windowsCfgPredicate(): []const u8 {
    return "target_os = \"windows\"";
}
