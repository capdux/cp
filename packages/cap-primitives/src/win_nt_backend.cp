// Windows NT status codes, path normalizer, symlink confinement classifier, and FindData layout
// (mirrors src/windows/fs/open_unchecked.rs, dir_entry_inner.rs, stat_impl.rs, symlink.rs).
const std = @import("std");
import { ManagedVec } from "cap:col";

import { CapErrorKind, CapIoError } from "./errors.cp";
import { FileType } from "./fs_types.cp";
import {
    WinFileAttributes,
    WinPrefixKind,
    isWinReservedDeviceName,
    parseWinPrefix,
    validateWinComponent,
} from "./win_compat.cp";
import { WinFileTime, WinFileTypeExt, WinReparseTag } from "./win_fs_ext.cp";

/// Common Windows NTSTATUS codes returned by native NT filesystem calls (`NtCreateFile` etc.).
pub const NtStatus = struct {
    pub const SUCCESS: u32 = 0x0000_0000;
    pub const STATUS_PENDING: u32 = 0x0000_0103;
    pub const STATUS_BUFFER_OVERFLOW: u32 = 0x8000_0005;
    pub const STATUS_NO_MORE_FILES: u32 = 0x8000_0006;
    pub const STATUS_STOPPED_ON_SYMLINK: u32 = 0x8000_002D;
    pub const STATUS_INVALID_HANDLE: u32 = 0xC000_0008;
    pub const STATUS_INVALID_PARAMETER: u32 = 0xC000_000D;
    pub const STATUS_NO_SUCH_FILE: u32 = 0xC000_000F;
    pub const STATUS_END_OF_FILE: u32 = 0xC000_0011;
    pub const STATUS_ACCESS_DENIED: u32 = 0xC000_0022;
    pub const STATUS_OBJECT_NAME_INVALID: u32 = 0xC000_0033;
    pub const STATUS_OBJECT_NAME_NOT_FOUND: u32 = 0xC000_0034;
    pub const STATUS_OBJECT_NAME_COLLISION: u32 = 0xC000_0035;
    pub const STATUS_OBJECT_PATH_INVALID: u32 = 0xC000_0039;
    pub const STATUS_OBJECT_PATH_NOT_FOUND: u32 = 0xC000_003A;
    pub const STATUS_OBJECT_PATH_SYNTAX_BAD: u32 = 0xC000_003B;
    pub const STATUS_SHARING_VIOLATION: u32 = 0xC000_0043;
    pub const STATUS_DELETE_PENDING: u32 = 0xC000_0056;
    pub const STATUS_FILE_IS_A_DIRECTORY: u32 = 0xC000_00BA;
    pub const STATUS_NOT_A_DIRECTORY: u32 = 0xC000_0103;
    pub const STATUS_DIRECTORY_NOT_EMPTY: u32 = 0xC000_0101;
    pub const STATUS_NOT_SAME_DEVICE: u32 = 0xC000_00D4;
    pub const STATUS_REPARSE_POINT_NOT_RESOLVED: u32 = 0xC000_0280;

    pub fn isSuccess(status: u32): bool {
        return status < 0x8000_0000;
    }

    pub fn isError(status: u32): bool {
        return status >= 0xC000_0000;
    }
};

/// Map an NTSTATUS code to `CapErrorKind`.
pub fn ntStatusToCapKind(status: u32): CapErrorKind {
    return switch (status) {
        NtStatus.STATUS_NO_SUCH_FILE,
        NtStatus.STATUS_OBJECT_NAME_NOT_FOUND,
        NtStatus.STATUS_OBJECT_PATH_NOT_FOUND,
        => .not_found,
        NtStatus.STATUS_ACCESS_DENIED,
        NtStatus.STATUS_DELETE_PENDING,
        => .permission_denied,
        NtStatus.STATUS_OBJECT_NAME_COLLISION => .already_exists,
        NtStatus.STATUS_FILE_IS_A_DIRECTORY => .is_a_directory,
        NtStatus.STATUS_NOT_A_DIRECTORY => .not_a_directory,
        NtStatus.STATUS_DIRECTORY_NOT_EMPTY => .directory_not_empty,
        NtStatus.STATUS_NOT_SAME_DEVICE => .crosses_devices,
        NtStatus.STATUS_SHARING_VIOLATION => .resource_busy,
        NtStatus.STATUS_INVALID_HANDLE,
        NtStatus.STATUS_INVALID_PARAMETER,
        NtStatus.STATUS_OBJECT_NAME_INVALID,
        NtStatus.STATUS_OBJECT_PATH_INVALID,
        NtStatus.STATUS_OBJECT_PATH_SYNTAX_BAD,
        => .invalid_input,
        NtStatus.STATUS_REPARSE_POINT_NOT_RESOLVED,
        NtStatus.STATUS_STOPPED_ON_SYMLINK,
        => .filesystem_loop,
        NtStatus.STATUS_END_OF_FILE => .unexpected_eof,
        else => .other,
    };
}

/// Classification of a Windows symbolic link target for capability safety.
pub const WinSymlinkTargetKind = enum(u8) {
    relative_safe,
    relative_escaping,
    drive_absolute,
    unc_network,
    device_namespace,
    root_relative,
    reserved_device,
    invalid,
};

/// Classify a Windows symlink target relative to a directory at depth `dir_depth` beneath capability root.
pub fn classifyWinSymlinkTarget(target: []const u8, dir_depth: usize): WinSymlinkTargetKind {
    if (target.len == 0) {
        return .invalid;
    }
    const prefix = parseWinPrefix(target);
    switch (prefix.kind) {
        .disk, .verbatim_disk => return .drive_absolute,
        .unc, .verbatim_unc => return .unc_network,
        .device_ns, .verbatim => return .device_namespace,
        .none => {},
    }
    if (target[0] == '/' || target[0] == '\\') {
        return .root_relative;
    }

    let depth: i64 = @intCast(dir_depth);
    let pos: usize = 0;
    while (pos < target.len) {
        while (pos < target.len && (target[pos] == '/' || target[pos] == '\\')) {
            pos += 1;
        }
        if (pos >= target.len) break;
        const start = pos;
        while (pos < target.len && target[pos] != '/' && target[pos] != '\\') {
            pos += 1;
        }
        const seg = target[start..pos];
        if (std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            depth -= 1;
            if (depth < 0) return .relative_escaping;
            continue;
        }
        if (isWinReservedDeviceName(seg)) {
            return .reserved_device;
        }
        validateWinComponent(seg) catch {
            return .invalid;
        };
        depth += 1;
    }
    return .relative_safe;
}

/// Normalize a Windows relative path into canonical backslash-separated form without escaping root.
pub fn normalizeWinRelPathAlloc(allocator: std.mem.Allocator, raw_path: []const u8): ([]u8)! {
    if (raw_path.len == 0) {
        return CapIoError.InvalidInput;
    }
    const prefix = parseWinPrefix(raw_path);
    if (prefix.isAbsolutePrefix() || raw_path[0] == '/' || raw_path[0] == '\\') {
        return CapIoError.AbsolutePathNotAllowed;
    }

    let stack = ManagedVec<[]const u8>.init(allocator);

    let pos: usize = 0;
    while (pos < raw_path.len) {
        while (pos < raw_path.len && (raw_path[pos] == '/' || raw_path[pos] == '\\')) {
            pos += 1;
        }
        if (pos >= raw_path.len) break;
        const start = pos;
        while (pos < raw_path.len && raw_path[pos] != '/' && raw_path[pos] != '\\') {
            pos += 1;
        }
        const seg = raw_path[start..pos];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (stack.items.len == 0) {
                return CapIoError.EscapeAttempt;
            }
            * = stack.pop();
            continue;
        }
        try validateWinComponent(seg);
        try stack.push(seg);
    }

    if (stack.items.len == 0) {
        return unsafe { allocator.dupe(u8, ".") };
    }

    let total: usize = 0;
    let i: usize = 0;
    while (i < stack.items.len) {
        if (i > 0) total += 1;
        total += stack.items[i].len;
        i += 1;
    }

    let out = try unsafe { allocator.alloc(u8, total) };
    let cur: usize = 0;
    let j: usize = 0;
    while (j < stack.items.len) {
        if (j > 0) {
            out[cur] = '\\';
            cur += 1;
        }
        const seg = stack.items[j];
        @memcpy(out[cur..cur + seg.len], seg);
        cur += seg.len;
        j += 1;
    }
    return out;
}

/// Portable representation of `WIN32_FIND_DATAW` directory entry record (`windows/fs/dir_entry_inner.rs`).
pub struct WinFindData {
    file_attributes: u32 = WinFileAttributes.NORMAL;
    creation_time: WinFileTime = .{};
    last_access_time: WinFileTime = .{};
    last_write_time: WinFileTime = .{};
    file_size: u64 = 0;
    reparse_tag: u32 = WinReparseTag.NONE;
    file_name: []u8;

    pub static fn init(
        allocator: std.mem.Allocator,
        name: []const u8,
        attrs: u32,
        reparse_tag: u32,
        file_size: u64,
    ): WinFindData! {
        const dup = try unsafe { allocator.dupe(u8, name) };
        return .{
            .file_attributes = attrs,
            .creation_time = .{},
            .last_access_time = .{},
            .last_write_time = .{},
            .file_size = file_size,
            .reparse_tag = reparse_tag,
            .file_name = dup,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.file_name); }
    }

    pub fn fileType(): FileType {
        return WinFileTypeExt.init(_.file_attributes, _.reparse_tag).toFileType();
    }

    pub fn isDotOrDotDot(): bool {
        return std.mem.eql(u8, _.file_name, ".") || std.mem.eql(u8, _.file_name, "..");
    }

    pub fn isHidden(): bool {
        return (_.file_attributes & WinFileAttributes.HIDDEN) != 0;
    }

    pub fn isSystem(): bool {
        return (_.file_attributes & WinFileAttributes.SYSTEM) != 0;
    }
}
