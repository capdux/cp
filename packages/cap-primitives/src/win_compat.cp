// Cross-platform Windows path validation, reserved device detection, and attribute/flag mapping
// (mirrors src/windows/fs/ rules so Windows security invariants are enforceable on all hosts).
const std = @import("std");
import { CapErrorKind, CapIoError } from "./errors.cp";
import { OpenOptions } from "./fs_types.cp";

/// Classification of Windows path prefixes.
pub const WinPrefixKind = enum(u8) {
    none,
    verbatim,
    verbatim_unc,
    verbatim_disk,
    device_ns,
    unc,
    disk,
};

/// Parsed Windows path prefix information.
pub struct WinPathPrefix {
    kind: WinPrefixKind = .none;
    drive_letter: u8 = 0;
    prefix_len: usize = 0;

    pub fn isAbsolutePrefix(): bool {
        return _.kind != .none;
    }

    pub fn isVerbatim(): bool {
        return _.kind == .verbatim || _.kind == .verbatim_unc || _.kind == .verbatim_disk;
    }
}

/// Detect whether a Windows path starts with a drive, UNC, verbatim (`\\?\`), or device (`\\.\`) prefix.
pub fn parseWinPrefix(path: []const u8): WinPathPrefix {
    if (path.len >= 4 && path[0] == '\\' && path[1] == '\\' && path[2] == '?' && path[3] == '\\') {
        if (path.len >= 8 && std.ascii.eqlIgnoreCase(path[4..8], "UNC\\")) {
            return .{ .kind = .verbatim_unc, .drive_letter = 0, .prefix_len = 8 };
        }
        if (path.len >= 6 && std.ascii.isAlphabetic(path[4]) && path[5] == ':') {
            return .{ .kind = .verbatim_disk, .drive_letter = std.ascii.toUpper(path[4]), .prefix_len = 6 };
        }
        return .{ .kind = .verbatim, .drive_letter = 0, .prefix_len = 4 };
    }
    if (path.len >= 4 && path[0] == '\\' && path[1] == '\\' && path[2] == '.' && path[3] == '\\') {
        return .{ .kind = .device_ns, .drive_letter = 0, .prefix_len = 4 };
    }
    if (path.len >= 2 && ((path[0] == '\\' && path[1] == '\\') || (path[0] == '/' && path[1] == '/'))) {
        return .{ .kind = .unc, .drive_letter = 0, .prefix_len = 2 };
    }
    if (path.len >= 2 && std.ascii.isAlphabetic(path[0]) && path[1] == ':') {
        return .{ .kind = .disk, .drive_letter = std.ascii.toUpper(path[0]), .prefix_len = 2 };
    }
    return .{};
}

/// Check whether `name` is a reserved Windows DOS device name (CON, PRN, AUX, NUL, COM1-9, LPT1-9),
/// including forms with extensions or trailing spaces/dots (e.g. `CON.txt`, `nul.`).
pub fn isWinReservedDeviceName(name: []const u8): bool {
    if (name.len == 0) {
        return false;
    }
    // Strip trailing dots/spaces first.
    let end = name.len;
    while (end > 0 && (name[end - 1] == ' ' || name[end - 1] == '.')) {
        end -= 1;
    }
    if (end == 0) {
        return false;
    }
    // Base stem before first '.' or ':' (ADS stream).
    let stem_end: usize = 0;
    while (stem_end < end && name[stem_end] != '.' && name[stem_end] != ':') {
        stem_end += 1;
    }
    const stem = name[0..stem_end];
    if (stem.len == 3) {
        if (std.ascii.eqlIgnoreCase(stem, "CON")) return true;
        if (std.ascii.eqlIgnoreCase(stem, "PRN")) return true;
        if (std.ascii.eqlIgnoreCase(stem, "AUX")) return true;
        if (std.ascii.eqlIgnoreCase(stem, "NUL")) return true;
        return false;
    }
    if (stem.len == 4) {
        const d = stem[3];
        if (d >= '1' && d <= '9') {
            if (std.ascii.eqlIgnoreCase(stem[0..3], "COM")) return true;
            if (std.ascii.eqlIgnoreCase(stem[0..3], "LPT")) return true;
        }
    }
    return false;
}

/// Validate a filename component against Windows capability sandbox rules.
pub fn validateWinComponent(name: []const u8): void! {
    if (name.len == 0) {
        return CapIoError.InvalidInput;
    }
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c == 0) return CapIoError.NullByteInPath;
        if (c < 0x20) return CapIoError.InvalidInput;
        if (c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*') {
            return CapIoError.InvalidInput;
        }
        i += 1;
    }
    if (isWinReservedDeviceName(name)) {
        return CapIoError.ReservedDeviceName;
    }
}

/// Validate a full relative path against Windows capability confinement rules.
pub fn validateWinRelativePath(path: []const u8): void! {
    if (path.len == 0) {
        return CapIoError.InvalidInput;
    }
    const prefix = parseWinPrefix(path);
    if (prefix.isAbsolutePrefix()) {
        return CapIoError.AbsolutePathNotAllowed;
    }
    if (path[0] == '/' || path[0] == '\\') {
        return CapIoError.AbsolutePathNotAllowed;
    }

    let depth: i32 = 0;
    let pos: usize = 0;
    while (pos < path.len) {
        while (pos < path.len && (path[pos] == '/' || path[pos] == '\\')) {
            pos += 1;
        }
        if (pos >= path.len) break;
        const start = pos;
        while (pos < path.len && path[pos] != '/' && path[pos] != '\\') {
            pos += 1;
        }
        const seg = path[start..pos];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (depth == 0) {
                return CapIoError.EscapeAttempt;
            }
            depth -= 1;
            continue;
        }
        try validateWinComponent(seg);
        depth += 1;
    }
}

/// Win32 file attribute bitmask constants (`FILE_ATTRIBUTE_*`).
pub const WinFileAttributes = struct {
    pub const READONLY: u32 = 0x0000_0001;
    pub const HIDDEN: u32 = 0x0000_0002;
    pub const SYSTEM: u32 = 0x0000_0004;
    pub const DIRECTORY: u32 = 0x0000_0010;
    pub const ARCHIVE: u32 = 0x0000_0020;
    pub const DEVICE: u32 = 0x0000_0040;
    pub const NORMAL: u32 = 0x0000_0080;
    pub const TEMPORARY: u32 = 0x0000_0100;
    pub const SPARSE_FILE: u32 = 0x0000_0200;
    pub const REPARSE_POINT: u32 = 0x0000_0400;
    pub const COMPRESSED: u32 = 0x0000_0800;
    pub const OFFLINE: u32 = 0x0000_1000;
    pub const NOT_CONTENT_INDEXED: u32 = 0x0000_2000;
    pub const ENCRYPTED: u32 = 0x0000_4000;

    pub fn isReadonly(attrs: u32): bool {
        return (attrs & READONLY) != 0;
    }

    pub fn isDir(attrs: u32): bool {
        return (attrs & DIRECTORY) != 0;
    }

    pub fn isReparsePoint(attrs: u32): bool {
        return (attrs & REPARSE_POINT) != 0;
    }
};

/// Win32 desired access mask constants (`GENERIC_*` / `FILE_*`).
pub const WinAccessMask = struct {
    pub const FILE_READ_DATA: u32 = 0x0001;
    pub const FILE_WRITE_DATA: u32 = 0x0002;
    pub const FILE_APPEND_DATA: u32 = 0x0004;
    pub const FILE_READ_ATTRIBUTES: u32 = 0x0080;
    pub const FILE_WRITE_ATTRIBUTES: u32 = 0x0100;
    pub const DELETE: u32 = 0x0001_0000;
    pub const SYNCHRONIZE: u32 = 0x0010_0000;
    pub const GENERIC_READ: u32 = 0x8000_0000;
    pub const GENERIC_WRITE: u32 = 0x4000_0000;
    pub const GENERIC_EXECUTE: u32 = 0x2000_0000;
    pub const GENERIC_ALL: u32 = 0x1000_0000;
};

/// Win32 share mode constants (`FILE_SHARE_*`).
pub const WinShareMode = struct {
    pub const NONE: u32 = 0x0;
    pub const READ: u32 = 0x1;
    pub const WRITE: u32 = 0x2;
    pub const DELETE: u32 = 0x4;
    pub const DEFAULT_ALL: u32 = READ | WRITE | DELETE;
};

/// Win32 creation disposition values.
pub const WinCreationDisposition = enum(u32) {
    create_new = 1,
    create_always = 2,
    open_existing = 3,
    open_always = 4,
    truncate_existing = 5,
};

/// Translated Win32 CreateFile flags derived from capability `OpenOptions`.
pub struct WinOpenParams {
    access_mask: u32;
    share_mode: u32;
    creation_disposition: WinCreationDisposition;
    flags_and_attributes: u32;

    pub static fn fromOpenOptions(opts: OpenOptions): WinOpenParams! {
        if (!opts.validate()) {
            return CapIoError.InvalidInput;
        }
        let access: u32 = WinAccessMask.FILE_READ_ATTRIBUTES | WinAccessMask.SYNCHRONIZE;
        if (opts.read) access |= WinAccessMask.GENERIC_READ;
        if (opts.write) access |= WinAccessMask.GENERIC_WRITE;
        if (opts.append) access |= WinAccessMask.FILE_APPEND_DATA;

        const disp: WinCreationDisposition = if (opts.create_new)
            .create_new
        else if (opts.create && opts.truncate)
            .create_always
        else if (opts.create)
            .open_always
        else if (opts.truncate)
            .truncate_existing
        else
            .open_existing;

        let attrs: u32 = WinFileAttributes.NORMAL;
        if (opts.dir_required) {
            // FILE_FLAG_BACKUP_SEMANTICS (0x02000000)
            attrs |= 0x0200_0000;
        }
        if (!opts.follow.shouldFollow()) {
            // FILE_FLAG_OPEN_REPARSE_POINT (0x00200000)
            attrs |= 0x0020_0000;
        }

        return .{
            .access_mask = access,
            .share_mode = WinShareMode.DEFAULT_ALL,
            .creation_disposition = disp,
            .flags_and_attributes = attrs,
        };
    }
}

/// Map common Win32 `GetLastError()` codes to `CapErrorKind`.
pub fn winErrorToCapKind(code: u32): CapErrorKind {
    return switch (code) {
        2, 3 => .not_found,             // ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND
        5 => .permission_denied,        // ERROR_ACCESS_DENIED
        6, 87 => .invalid_input,        // ERROR_INVALID_HANDLE, ERROR_INVALID_PARAMETER
        17 => .crosses_devices,         // ERROR_NOT_SAME_DEVICE
        32, 33 => .resource_busy,       // ERROR_SHARING_VIOLATION, ERROR_LOCK_VIOLATION
        80, 183 => .already_exists,     // ERROR_FILE_EXISTS, ERROR_ALREADY_EXISTS
        123 => .invalid_filename,       // ERROR_INVALID_NAME
        145 => .directory_not_empty,    // ERROR_DIR_NOT_EMPTY
        206 => .invalid_filename,       // ERROR_FILENAME_EXCED_RANGE
        267 => .not_a_directory,        // ERROR_DIRECTORY
        1921 => .filesystem_loop,       // ERROR_CANT_RESOLVE_FILENAME
        else => .other,
    };
}
