// dtor::platform_matrix — Full 24-platform cfg & linker-section rule matrix (src/macros/features.rs)
const std = @import("std");
import { DtorMechanism, ObjectFormat, TargetEnv, TargetOs, TargetSpec } from "./target.cp";

/// Platform rule describing section names, ABI quirks, and cfg predicates for a target family.
pub struct PlatformRule {
    pub os: TargetOs,
    pub env: TargetEnv,
    pub object_format: ObjectFormat,
    pub init_section: []const u8,
    pub fini_section: []const u8,
    pub process_exit_mech: DtorMechanism,
    pub module_exit_mech: DtorMechanism,
    pub supports_priority: bool,
    pub supports_used_linker: bool,
    pub cfg_expr: []const u8,

    pub fn summary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "{s}({s}): init={s} fini={s} proc={s} mod={s}",
            .{
                _.os.name(),
                _.object_format.name(),
                _.init_section,
                _.fini_section,
                _.process_exit_mech.label(),
                _.module_exit_mech.label(),
            },
        );
    }
}

/// Comprehensive 22-entry platform matrix mirroring `dtor/src/macros/features.rs`.
pub const PLATFORM_MATRIX: [22]PlatformRule = .{
    .{
        .os = .Linux,
        .env = .Gnu,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusCxaAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "all(target_os = \"linux\", target_env = \"gnu\")",
    },
    .{
        .os = .Linux,
        .env = .Musl,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "all(target_os = \"linux\", target_env = \"musl\")",
    },
    .{
        .os = .Android,
        .env = .Android,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusCxaAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"android\"",
    },
    .{
        .os = .MacOs,
        .env = .None,
        .object_format = .MachO,
        .init_section = "__DATA,__mod_init_func,mod_init_funcs",
        .fini_section = "__DATA,__mod_term_func,mod_term_funcs",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .MachOModTermFunc,
        .supports_priority = false,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"macos\"",
    },
    .{
        .os = .Ios,
        .env = .None,
        .object_format = .MachO,
        .init_section = "__DATA,__mod_init_func,mod_init_funcs",
        .fini_section = "__DATA,__mod_term_func,mod_term_funcs",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .MachOModTermFunc,
        .supports_priority = false,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"ios\"",
    },
    .{
        .os = .Tvos,
        .env = .None,
        .object_format = .MachO,
        .init_section = "__DATA,__mod_init_func,mod_init_funcs",
        .fini_section = "__DATA,__mod_term_func,mod_term_funcs",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .MachOModTermFunc,
        .supports_priority = false,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"tvos\"",
    },
    .{
        .os = .Watchos,
        .env = .None,
        .object_format = .MachO,
        .init_section = "__DATA,__mod_init_func,mod_init_funcs",
        .fini_section = "__DATA,__mod_term_func,mod_term_funcs",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .MachOModTermFunc,
        .supports_priority = false,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"watchos\"",
    },
    .{
        .os = .Visionos,
        .env = .None,
        .object_format = .MachO,
        .init_section = "__DATA,__mod_init_func,mod_init_funcs",
        .fini_section = "__DATA,__mod_term_func,mod_term_funcs",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .MachOModTermFunc,
        .supports_priority = false,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"visionos\"",
    },
    .{
        .os = .Windows,
        .env = .Msvc,
        .object_format = .Coff,
        .init_section = ".CRT$XCU",
        .fini_section = ".CRT$XPU",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .WindowsCrtXpu,
        .supports_priority = false,
        .supports_used_linker = true,
        .cfg_expr = "all(target_os = \"windows\", target_env = \"msvc\")",
    },
    .{
        .os = .Windows,
        .env = .Gnu,
        .object_format = .Coff,
        .init_section = ".CRT$XCU",
        .fini_section = ".CRT$XPU",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .WindowsCrtXpu,
        .supports_priority = false,
        .supports_used_linker = true,
        .cfg_expr = "all(target_os = \"windows\", target_env = \"gnu\")",
    },
    .{
        .os = .FreeBsd,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusCxaAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"freebsd\"",
    },
    .{
        .os = .OpenBsd,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusCxaAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"openbsd\"",
    },
    .{
        .os = .NetBsd,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusCxaAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"netbsd\"",
    },
    .{
        .os = .DragonFly,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"dragonfly\"",
    },
    .{
        .os = .Illumos,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"illumos\"",
    },
    .{
        .os = .Solaris,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"solaris\"",
    },
    .{
        .os = .Haiku,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"haiku\"",
    },
    .{
        .os = .Hurd,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"hurd\"",
    },
    .{
        .os = .Fuchsia,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"fuchsia\"",
    },
    .{
        .os = .Redox,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = true,
        .supports_used_linker = true,
        .cfg_expr = "target_os = \"redox\"",
    },
    .{
        .os = .VxWorks,
        .env = .None,
        .object_format = .Elf,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .InitPlusAtexit,
        .module_exit_mech = .ElfFiniArray,
        .supports_priority = false,
        .supports_used_linker = false,
        .cfg_expr = "target_os = \"vxworks\"",
    },
    .{
        .os = .Wasi,
        .env = .None,
        .object_format = .Wasm,
        .init_section = ".init_array",
        .fini_section = ".fini_array",
        .process_exit_mech = .Unsupported,
        .module_exit_mech = .Unsupported,
        .supports_priority = false,
        .supports_used_linker = false,
        .cfg_expr = "target_os = \"wasi\"",
    },
};

/// Query the `PlatformRule` matching a `TargetSpec` (exact OS+env match first, then OS fallback).
pub fn queryPlatformRule(spec: TargetSpec): PlatformRule? {
    for (rule of PLATFORM_MATRIX) {
        if (rule.os == spec.os and rule.env == spec.env) return rule;
    }
    for (rule of PLATFORM_MATRIX) {
        if (rule.os == spec.os) return rule;
    }
    return null;
}

/// Count how many platforms in `PLATFORM_MATRIX` match a given `ObjectFormat`.
pub fn countPlatformsByFormat(fmt: ObjectFormat): usize {
    let count: usize = 0;
    for (rule of PLATFORM_MATRIX) {
        if (rule.object_format == fmt) count += 1;
    }
    return count;
}

/// Emit a multi-target `#[cfg(...)]` linker section attribute block for a function.
pub fn emitMultiTargetCfgBlock(allocator: std.mem.Allocator, at_module_exit: bool): ![]u8 {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);
    for (rule of PLATFORM_MATRIX) {
        if (rule.process_exit_mech == .Unsupported) continue;
        const sec = if (at_module_exit) rule.fini_section else rule.init_section;
        const line = try std.fmt.allocPrint(allocator, "#[cfg_attr({s}, link_section = \"{s}\")]\n", .{ rule.cfg_expr, sec });
        defer allocator.free(line);
        try buf.appendSlice(allocator, line);
    }
    return try buf.toOwnedSlice(allocator);
}
