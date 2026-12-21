// Windows MSVC SDK discovery, `%INCLUDE%` environment builder, and `.rc` script generator
// (mirrors upstream `src/windows_msvc.rs` from `crates.io/embed-resource@3.0.12`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import * as compiler_mod from "./compiler.cp";

/// Standard Windows Kits registry subkey paths inspected on MSVC hosts.
pub const WINDOWS_KITS_REGISTRY_KEY: []const u8 = "SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots";
pub const WINDOWS_KITS_ROOT_VALUE: []const u8 = "KitsRoot10";
pub const WINDOWS_KITS_81_ROOT_VALUE: []const u8 = "KitsRoot81";
pub const WINDOWS_KITS_80_ROOT_VALUE: []const u8 = "KitsRoot";

/// Default filesystem search roots for Windows 10/11 Kits when registry lookup is unavailable.
pub const DEFAULT_KIT_ROOTS: [2][]const u8 = .{
    "C:\\Program Files (x86)\\Windows Kits\\10",
    "C:\\Program Files\\Windows Kits\\10",
};

/// Subdirectories under `<kit_root>/Include/<sdk_ver>/` appended to `%INCLUDE%` for `RC.EXE`.
pub const SDK_INCLUDE_SUBDIRS: [4][]const u8 = .{
    "um",
    "shared",
    "ucrt",
    "winrt",
};

/// Discovered MSVC SDK environment (mirrors `VsFindResult` + Windows Kits root discovery).
pub struct MsvcSdkEnv {
    pub kit_root: []const u8,
    pub sdk_version: []const u8,
    pub target_triple: []const u8,

    pub static fn init(kit_root: []const u8, sdk_version: []const u8, target_triple: []const u8): MsvcSdkEnv {
        return MsvcSdkEnv{
            .kit_root = kit_root,
            .sdk_version = sdk_version,
            .target_triple = target_triple,
        };
    }

    /// Resolve the expected `rc.exe` path inside this Windows SDK installation.
    pub fn rcExePath(allocator: std.mem.Allocator): ![]u8 {
        return compiler_mod.formatWindowsSdkToolPath(allocator, _.kit_root, _.sdk_version, _.target_triple, "rc.exe");
    }

    /// Resolve any Windows SDK tool (e.g. `midl.exe`, `mt.exe`, `signtool.exe`).
    pub fn toolPath(allocator: std.mem.Allocator, tool_name: []const u8): ![]u8 {
        return compiler_mod.formatWindowsSdkToolPath(allocator, _.kit_root, _.sdk_version, _.target_triple, tool_name);
    }

    /// Construct a semicolon-delimited `%INCLUDE%` value containing `um`, `shared`, `ucrt`, and `winrt` SDK include paths.
    pub fn buildIncludeEnv(allocator: std.mem.Allocator, existing_include: ([]const u8)?): ![]u8 {
        let out = OwnedBytes.init(allocator);

        if (prev := existing_include) {
            if (prev.len > 0) {
                try out.appendSlice(prev);
                if (prev[prev.len - 1] != ';') {
                    try out.appendByte(';');
                }
            }
        }

        let i: usize = 0;
        while (i < SDK_INCLUDE_SUBDIRS.len) {
            if (i > 0) try out.appendByte(';');
            const seg = try std.fmt.allocPrint(allocator, "{s}\\Include\\{s}\\{s}", .{
                _.kit_root,
                _.sdk_version,
                SDK_INCLUDE_SUBDIRS[i],
            });
            defer { unsafe { allocator.free(seg); } }
            try out.appendSlice(seg);
            i += 1;
        }
        return out.toOwnedSlice();
    }
}

/// Structured Windows `VERSIONINFO` metadata for generating `.rc` resource scripts.
pub struct VersionInfo {
    pub file_version: [4]u16,
    pub product_version: [4]u16,
    pub file_description: []const u8,
    pub product_name: []const u8,
    pub company_name: []const u8,
    pub original_filename: []const u8,
    pub legal_copyright: []const u8,
    pub manifest_path: ([]const u8)?,
    pub icon_path: ([]const u8)?,

    pub static fn init(major: u16, minor: u16, patch: u16, build: u16, product_name: []const u8): VersionInfo {
        return VersionInfo{
            .file_version = .{ major, minor, patch, build },
            .product_version = .{ major, minor, patch, build },
            .file_description = product_name,
            .product_name = product_name,
            .company_name = "",
            .original_filename = "",
            .legal_copyright = "",
            .manifest_path = null,
            .icon_path = null,
        };
    }

    /// Render a valid Windows `.rc` script containing `VS_VERSION_INFO`, optional `RT_MANIFEST`, and optional `ICON`.
    pub fn renderRcScript(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        try out.appendSlice(allocator, "#pragma code_page(65001)\n");
        if (icon := _.icon_path) {
            const line = try std.fmt.allocPrint(allocator, "1 ICON \"{s}\"\n", .{icon});
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(allocator, line);
        }
        if (manifest := _.manifest_path) {
            const line = try std.fmt.allocPrint(allocator, "1 24 \"{s}\"\n", .{manifest});
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(allocator, line);
        }

        const fv = _.file_version;
        const pv = _.product_version;
        const header = try std.fmt.allocPrint(
            allocator,
            "1 VERSIONINFO\nFILEVERSION {d},{d},{d},{d}\nPRODUCTVERSION {d},{d},{d},{d}\nBEGIN\n  BLOCK \"StringFileInfo\"\n  BEGIN\n    BLOCK \"040904B0\"\n    BEGIN\n",
            .{ fv[0], fv[1], fv[2], fv[3], pv[0], pv[1], pv[2], pv[3] },
        );
        defer { unsafe { allocator.free(header); } }
        try out.appendSlice(allocator, header);

        try appendRcValue(allocator, &out, "FileDescription", _.file_description);
        try appendRcValue(allocator, &out, "ProductName", _.product_name);
        if (_.company_name.len > 0) try appendRcValue(allocator, &out, "CompanyName", _.company_name);
        if (_.original_filename.len > 0) try appendRcValue(allocator, &out, "OriginalFilename", _.original_filename);
        if (_.legal_copyright.len > 0) try appendRcValue(allocator, &out, "LegalCopyright", _.legal_copyright);

        const ver_str = try std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{ fv[0], fv[1], fv[2], fv[3] });
        defer { unsafe { allocator.free(ver_str); } }
        try appendRcValue(allocator, &out, "FileVersion", ver_str);
        try appendRcValue(allocator, &out, "ProductVersion", ver_str);

        try out.appendSlice(allocator, "    END\n  END\n  BLOCK \"VarFileInfo\"\n  BEGIN\n    VALUE \"Translation\", 0x0409, 0x04B0\n  END\nEND\n");
        return out.toOwnedSlice(allocator);
    }
}

fn appendRcValue(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), key: []const u8, val: []const u8): !void {
    const line = try std.fmt.allocPrint(allocator, "      VALUE \"{s}\", \"{s}\"\n", .{ key, val });
    defer { unsafe { allocator.free(line); } }
    try out.appendSlice(allocator, line);
}

/// Inspect a `.rc` file's raw text and collect all quoted `#include "..."` local header dependencies.
pub fn extractLocalIncludes(allocator: std.mem.Allocator, rc_source: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let deps: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer deps.deinit(allocator);

    let pos: usize = 0;
    while (pos < rc_source.len) {
        const line_end = std.mem.indexOfScalarPos(u8, rc_source, pos, '\n') orelse rc_source.len;
        const line = std.mem.trim(u8, rc_source[pos..line_end], " \t\r");
        if (std.mem.startsWith(u8, line, "#include")) {
            const rest = std.mem.trim(u8, line["#include".len..], " \t");
            if (rest.len >= 2 and rest[0] == '"') {
                if (close_q := std.mem.indexOfScalarPos(u8, rest, 1, '"')) {
                    try deps.append(allocator, rest[1..close_q]);
                }
            }
        }
        pos = if (line_end < rc_source.len) line_end + 1 else rc_source.len;
    }
    return deps;
}

/// Format `cargo:rerun-if-changed=` directives for a `.rc` file and all its local `#include` headers.
pub fn buildRerunDirectives(
    allocator: std.mem.Allocator,
    resource_file: []const u8,
    rc_source: []const u8,
): !std.ArrayListUnmanaged([]u8) {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            unsafe { allocator.free(out.items[k]); }
            k += 1;
        }
        out.deinit(allocator);
    }

    try out.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rerun-if-changed={s}", .{resource_file}));
    let includes = try extractLocalIncludes(allocator, rc_source);
    defer includes.deinit(allocator);

    const base_dir = compiler_mod.resourceDirOrCurrent(resource_file);
    let i: usize = 0;
    while (i < includes.items.len) {
        if (std.mem.eql(u8, base_dir, ".")) {
            try out.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rerun-if-changed={s}", .{includes.items[i]}));
        } else {
            try out.append(allocator, try std.fmt.allocPrint(allocator, "cargo:rerun-if-changed={s}/{s}", .{ base_dir, includes.items[i] }));
        }
        i += 1;
    }
    return out;
}

/// Normalize backslashes to forward slashes for cross-platform Cargo metadata consistency.
pub fn normalizePathSlashes(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    let out = try unsafe { allocator.dupe(u8, raw_path) };
    let i: usize = 0;
    while (i < out.len) {
        if (out[i] == '\\') out[i] = '/';
        i += 1;
    }
    return out;
}
