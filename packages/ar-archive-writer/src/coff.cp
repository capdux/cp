// COFF machine types, import types, name types, and ARM64EC symbol mangler/demangler
// 1:1 port of crates.io/ar_archive_writer@0.5.5 src/{coff,mangler}.rs

const std = @import("std");

pub const IMAGE_FILE_MACHINE_I386: u16 = 0x014c;
pub const IMAGE_FILE_MACHINE_ARMNT: u16 = 0x01c4;
pub const IMAGE_FILE_MACHINE_AMD64: u16 = 0x8664;
pub const IMAGE_FILE_MACHINE_ARM64: u16 = 0xaa64;
pub const IMAGE_FILE_MACHINE_ARM64EC: u16 = 0xa641;
pub const IMAGE_FILE_MACHINE_ARM64X: u16 = 0xa64e;

/// COFF PE/OBJ machine architectures supported by `ar_archive_writer`.
pub enum MachineTypes {
    AMD64,
    ARMNT,
    ARM64,
    ARM64EC,
    ARM64X,
    I386,

    pub fn toU16(): u16 {
        return switch (_) {
            .AMD64 => IMAGE_FILE_MACHINE_AMD64,
            .ARMNT => IMAGE_FILE_MACHINE_ARMNT,
            .ARM64 => IMAGE_FILE_MACHINE_ARM64,
            .ARM64EC => IMAGE_FILE_MACHINE_ARM64EC,
            .ARM64X => IMAGE_FILE_MACHINE_ARM64X,
            .I386 => IMAGE_FILE_MACHINE_I386,
        };
    }

    pub static fn fromU16(raw: u16): MachineTypes? {
        return switch (raw) {
            IMAGE_FILE_MACHINE_AMD64 => .AMD64,
            IMAGE_FILE_MACHINE_ARMNT => .ARMNT,
            IMAGE_FILE_MACHINE_ARM64 => .ARM64,
            IMAGE_FILE_MACHINE_ARM64EC => .ARM64EC,
            IMAGE_FILE_MACHINE_ARM64X => .ARM64X,
            IMAGE_FILE_MACHINE_I386 => .I386,
            else => null,
        };
    }
}

pub fn isArm64ec(machine: MachineTypes): bool {
    return machine == .ARM64EC || machine == .ARM64X;
}

pub fn isAnyArm64(machine: MachineTypes): bool {
    return machine == .ARM64 || isArm64ec(machine);
}

pub fn is64BitMachine(machine: MachineTypes): bool {
    return machine == .AMD64 || isAnyArm64(machine);
}

/// COFF short import symbol type (`IMPORT_CODE`, `IMPORT_DATA`, `IMPORT_CONST`).
pub enum ImportType {
    Code,
    Data,
    Const,

    pub fn toU16(): u16 {
        return switch (_) {
            .Code => 0,
            .Data => 1,
            .Const => 2,
        };
    }
}

/// COFF short import name type (`IMPORT_ORDINAL` .. `IMPORT_NAME_EXPORTAS`).
pub enum ImportNameType {
    Ordinal,
    Name,
    NameNoprefix,
    NameUndecorate,
    NameExportas,

    pub fn toU16(): u16 {
        return switch (_) {
            .Ordinal => 0,
            .Name => 1,
            .NameNoprefix => 2,
            .NameUndecorate => 3,
            .NameExportas => 4,
        };
    }
}

/// Error returned when ARM64EC mangling cannot automatically insert `$$h` into a C++ mangled symbol.
pub const ManglerError = error {
    RequiresExplicitArm64ecMangling,
    EmptySymbolName,
};

/// Mangles a function name for ARM64EC (prefixes `#` for C symbols, inserts `$$h@` for MD5 C++ symbols).
/// Returns `null` if the symbol is already ARM64EC-mangled.
pub fn getArm64ecMangledFunctionName(alloc: std.mem.Allocator, name: []const u8): !([]u8)? {
    if (name.len == 0) return ManglerError.EmptySymbolName;
    const first_char = name[0];
    if (first_char != '?') {
        if (first_char == '#') {
            return null;
        }
        return try std.fmt.allocPrint(alloc, "#{s}", .{name});
    }

    if (std.mem.indexOf(u8, name, "$$h") != null) {
        return null;
    }

    if (std.mem.startsWith(u8, name, "??@") && name[name.len - 1] == '@') {
        return try std.fmt.allocPrint(alloc, "{s}$$h@", .{name});
    }

    return ManglerError.RequiresExplicitArm64ecMangling;
}

/// Demangles an ARM64EC-mangled function name (drops leading `#` or removes `$$h` tag).
/// Returns `null` if the symbol is not ARM64EC-mangled.
pub fn getArm64ecDemangledFunctionName(alloc: std.mem.Allocator, name: []const u8): !([]u8)? {
    if (name.len == 0) return null;
    const first_char = name[0];
    if (first_char == '#') {
        return try unsafe { alloc.dupe(u8, name[1..]) };
    }
    if (first_char != '?') {
        return null;
    }

    if (std.mem.startsWith(u8, name, "??@") && std.mem.endsWith(u8, name, "@$$h@")) {
        return try unsafe { alloc.dupe(u8, name[0 .. name.len - 4]) };
    }

    if (idx := std.mem.indexOf(u8, name, "$$h")) {
        const second = name[idx + 3 ..];
        if (second.len > 0) {
            return try std.fmt.allocPrint(alloc, "{s}{s}", .{ name[0..idx], second });
        }
    }
    return null;
}
