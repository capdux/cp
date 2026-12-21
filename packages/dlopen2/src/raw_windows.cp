// dlopen2::raw::windows — Windows LoadLibraryExW / GetProcAddress / ErrorMode / UTF-16 helpers
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { DlopenError, ErrorDetail, ErrorKind } from "./err.cp";

/// Windows `LoadLibraryExW` flag constants (`<libloaderapi.h>`).
pub const DONT_RESOLVE_DLL_REFERENCES: u32 = 0x00000001;
pub const LOAD_LIBRARY_AS_DATAFILE: u32 = 0x00000002;
pub const LOAD_WITH_ALTERED_SEARCH_PATH: u32 = 0x00000008;
pub const LOAD_IGNORE_CODE_AUTHZ_LEVEL: u32 = 0x00000010;
pub const LOAD_LIBRARY_AS_IMAGE_RESOURCE: u32 = 0x00000020;
pub const LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE: u32 = 0x00000040;
pub const LOAD_LIBRARY_REQUIRE_SIGNED_TARGET: u32 = 0x00000080;
pub const LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR: u32 = 0x00000100;
pub const LOAD_LIBRARY_SEARCH_APPLICATION_DIR: u32 = 0x00000200;
pub const LOAD_LIBRARY_SEARCH_USER_DIRS: u32 = 0x00000400;
pub const LOAD_LIBRARY_SEARCH_SYSTEM32: u32 = 0x00000800;
pub const LOAD_LIBRARY_SEARCH_DEFAULT_DIRS: u32 = 0x00001000;
pub const LOAD_LIBRARY_SAFE_CURRENT_DIRS: u32 = 0x00002000;

/// Windows `SetErrorMode` / `SetThreadErrorMode` flags (`<errhandlingapi.h>`).
pub const SEM_FAILCRITICALERRORS: u32 = 0x0001;
pub const SEM_NOGPFAULTERRORBOX: u32 = 0x0002;
pub const SEM_NOALIGNMENTFAULTEXCEPT: u32 = 0x0004;
pub const SEM_NOOPENFILEERRORBOX: u32 = 0x8000;

/// Windows `GetModuleHandleExW` flags.
pub const GET_MODULE_HANDLE_EX_FLAG_PIN: u32 = 0x00000001;
pub const GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT: u32 = 0x00000002;
pub const GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS: u32 = 0x00000004;

/// Common Win32 error codes relevant to DLL loading.
pub const ERROR_SUCCESS: u32 = 0;
pub const ERROR_FILE_NOT_FOUND: u32 = 2;
pub const ERROR_PATH_NOT_FOUND: u32 = 3;
pub const ERROR_ACCESS_DENIED: u32 = 5;
pub const ERROR_INVALID_HANDLE: u32 = 6;
pub const ERROR_BAD_FORMAT: u32 = 11;
pub const ERROR_MOD_NOT_FOUND: u32 = 126;
pub const ERROR_PROC_NOT_FOUND: u32 = 127;
pub const ERROR_BAD_EXE_FORMAT: u32 = 193;

/// Structured Windows DLL search flags.
pub struct WinLoadFlags {
    pub raw_mask: u32 = 0,

    pub static fn defaultSearch(): WinLoadFlags {
        return .{ .raw_mask = LOAD_LIBRARY_SEARCH_DEFAULT_DIRS };
    }

    pub static fn system32Only(): WinLoadFlags {
        return .{ .raw_mask = LOAD_LIBRARY_SEARCH_SYSTEM32 };
    }

    pub static fn withDllLoadDir(): WinLoadFlags {
        return .{ .raw_mask = LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS };
    }

    pub static fn asDatafile(): WinLoadFlags {
        return .{ .raw_mask = LOAD_LIBRARY_AS_DATAFILE };
    }

    pub fn combined(other: WinLoadFlags): WinLoadFlags {
        return .{ .raw_mask = _.raw_mask | other.raw_mask };
    }

    pub fn hasFlag(flag: u32): bool {
        return (_.raw_mask & flag) == flag;
    }

    pub fn describe(allocator: std.mem.Allocator): ![]u8 {
        if (_.raw_mask == 0) return try unsafe { allocator.dupe(u8, "NONE") };
        let buf = OwnedBytes.init(allocator);
        let first = true;
        const FlagEntry = struct { bit: u32, name: []const u8 };
        const entries: [9]FlagEntry = .{
            .{ .bit = DONT_RESOLVE_DLL_REFERENCES, .name = "DONT_RESOLVE_DLL_REFERENCES" },
            .{ .bit = LOAD_LIBRARY_AS_DATAFILE, .name = "LOAD_LIBRARY_AS_DATAFILE" },
            .{ .bit = LOAD_WITH_ALTERED_SEARCH_PATH, .name = "LOAD_WITH_ALTERED_SEARCH_PATH" },
            .{ .bit = LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR, .name = "LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR" },
            .{ .bit = LOAD_LIBRARY_SEARCH_APPLICATION_DIR, .name = "LOAD_LIBRARY_SEARCH_APPLICATION_DIR" },
            .{ .bit = LOAD_LIBRARY_SEARCH_USER_DIRS, .name = "LOAD_LIBRARY_SEARCH_USER_DIRS" },
            .{ .bit = LOAD_LIBRARY_SEARCH_SYSTEM32, .name = "LOAD_LIBRARY_SEARCH_SYSTEM32" },
            .{ .bit = LOAD_LIBRARY_SEARCH_DEFAULT_DIRS, .name = "LOAD_LIBRARY_SEARCH_DEFAULT_DIRS" },
            .{ .bit = LOAD_LIBRARY_SAFE_CURRENT_DIRS, .name = "LOAD_LIBRARY_SAFE_CURRENT_DIRS" },
        };
        for (e of entries) {
            if ((_.raw_mask & e.bit) != 0) {
                if (!first) try buf.appendByte('|');
                try buf.appendSlice(e.name);
                first = false;
            }
        }
        if (first) {
            return try std.fmt.allocPrint(allocator, "0x{x}", .{_.raw_mask});
        }
        return try buf.toOwnedSlice();
    }
}

/// RAII-style Win32 error mode guard (mirrors `dlopen2::raw::windows::ErrorModeGuard`).
/// Prevents Windows from displaying modal error dialogs when a DLL is missing.
pub struct WinErrorModeGuard {
    pub previous_mode: u32,
    pub active_mode: u32,
    pub restored: bool,

    pub static fn enter(current_mode: u32): WinErrorModeGuard {
        const suppressed = current_mode | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX;
        return .{
            .previous_mode = current_mode,
            .active_mode = suppressed,
            .restored = false,
        };
    }

    pub fn restore(*_): u32 {
        _.restored = true;
        _.active_mode = _.previous_mode;
        return _.previous_mode;
    }
}

/// Encode a UTF-8 path string to a NUL-terminated UTF-16LE buffer (`Vec<u16>`).
pub fn utf8ToWideNullTerminated(allocator: std.mem.Allocator, path: []const u8): ![]u16 {
    if (std.mem.indexOfScalar(u8, path, 0) != null) {
        return DlopenError.NullCharacter;
    }
    let out: std.ArrayList(u16) = .empty;
    errdefer out.deinit(allocator);

    let view = std.unicode.Utf8View.init(path) catch return DlopenError.OpeningLibraryError;
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        if (cp <= 0xFFFF) {
            try out.append(allocator, @intCast(cp));
        } else {
            const adj = cp - 0x10000;
            const high: u16 = @intCast(0xD800 + (adj >> 10));
            const low: u16 = @intCast(0xDC00 + (adj & 0x3FF));
            try out.append(allocator, high);
            try out.append(allocator, low);
        }
    }
    try out.append(allocator, 0);
    return try out.toOwnedSlice(allocator);
}

/// Decode a UTF-16LE buffer (stopping at first NUL) back into UTF-8.
pub fn wideToUtf8(allocator: std.mem.Allocator, wide: []const u16): ![]u8 {
    let end: usize = 0;
    while (end < wide.len and wide[end] != 0) : (end += 1) {}
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < end) {
        const unit = wide[i];
        let cp: u21 = 0;
        if (unit >= 0xD800 and unit <= 0xDBFF and i + 1 < end) {
            const low = wide[i + 1];
            if (low >= 0xDC00 and low <= 0xDFFF) {
                cp = 0x10000 + ((@as(u21, unit - 0xD800) << 10) | @as(u21, low - 0xDC00));
                i += 2;
            } else {
                cp = 0xFFFD;
                i += 1;
            }
        } else if (unit >= 0xDC00 and unit <= 0xDFFF) {
            cp = 0xFFFD;
            i += 1;
        } else {
            cp = @intCast(unit);
            i += 1;
        }
        let enc_buf: [4]u8 = std.mem.zeroes([4]u8);
        const n = std.unicode.utf8Encode(cp, &enc_buf) catch 0;
        if (n > 0) try out.appendSlice(enc_buf[0..n]);
    }
    return try out.toOwnedSlice();
}

/// Normalize forward slashes to Windows backslashes for DLL paths.
pub fn normalizeWinDllPath(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = try unsafe { allocator.dupe(u8, path) };
    let idx: usize = 0;
    while (idx < out.len) : (idx += 1) {
        if (out[idx] == '/') out[idx] = '\\';
    }
    return out;
}

/// Check if a Windows DLL path contains directory separators or a drive prefix.
pub fn isExplicitWinPath(path: []const u8): bool {
    if (std.mem.indexOfAny(u8, path, "\\/") != null) return true;
    if (path.len >= 2 and path[1] == ':') return true;
    return false;
}

/// Format a human-readable description for a Win32 DLL error code.
pub fn describeWin32Error(code: u32): []const u8 {
    return switch (code) {
        ERROR_SUCCESS => "The operation completed successfully.",
        ERROR_FILE_NOT_FOUND => "The system cannot find the file specified.",
        ERROR_PATH_NOT_FOUND => "The system cannot find the path specified.",
        ERROR_ACCESS_DENIED => "Access is denied.",
        ERROR_INVALID_HANDLE => "The handle is invalid.",
        ERROR_BAD_FORMAT => "An attempt was made to load a program with an incorrect format.",
        ERROR_MOD_NOT_FOUND => "The specified module could not be found.",
        ERROR_PROC_NOT_FOUND => "The specified procedure could not be found.",
        ERROR_BAD_EXE_FORMAT => "Not a valid Win32 application (architecture mismatch).",
        else => "Unknown Win32 dynamic loader error.",
    };
}

/// Convert a Win32 error code into an `ErrorDetail`.
pub fn win32ErrorDetail(allocator: std.mem.Allocator, kind: ErrorKind, code: u32): !ErrorDetail {
    const msg = try std.fmt.allocPrint(allocator, "Win32 error {d}: {s}", .{ code, describeWin32Error(code) });
    defer { unsafe { allocator.free(msg); } }
    return ErrorDetail.init(allocator, kind, msg);
}

/// Build candidate Windows DLL names for a base name (e.g. `foo` -> `foo.dll`, `libfoo.dll`).
pub fn buildWinCandidateNames(allocator: std.mem.Allocator, base_name: []const u8): ![][]u8 {
    let list: std.ArrayList([]u8) = .empty;
    errdefer {
        for (it of list.items) unsafe { allocator.free(it); }
        list.deinit(allocator);
    }

    if (isExplicitWinPath(base_name)) {
        try list.append(allocator, try normalizeWinDllPath(allocator, base_name));
        return try list.toOwnedSlice(allocator);
    }

    const has_ext = std.mem.endsWith(u8, base_name, ".dll") or std.mem.endsWith(u8, base_name, ".DLL");
    if (has_ext) {
        try list.append(allocator, try unsafe { allocator.dupe(u8, base_name) });
    } else {
        try list.append(allocator, try std.fmt.allocPrint(allocator, "{s}.dll", .{base_name}));
        if (!std.mem.startsWith(u8, base_name, "lib")) {
            try list.append(allocator, try std.fmt.allocPrint(allocator, "lib{s}.dll", .{base_name}));
        }
    }
    return try list.toOwnedSlice(allocator);
}

/// Represents a Windows PE export ordinal or named export lookup key.
pub const WinExportKey = union(enum) {
    name: []const u8,
    ordinal: u16,

    pub static fn fromName(n: []const u8): WinExportKey {
        return .{ .name = n };
    }

    pub static fn fromOrdinal(ord: u16): WinExportKey {
        return .{ .ordinal = ord };
    }

    pub fn isOrdinal(): bool {
        return switch (_) {
            .ordinal => true,
            .name => false,
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .name => |n| try unsafe { allocator.dupe(u8, n) },
            .ordinal => |o| try std.fmt.allocPrint(allocator, "#{d}", .{o}),
        };
    }
};

/// Descriptor for a Windows DLL module loaded via `LoadLibraryExW` semantics.
pub struct WinModuleDescriptor {
    pub path: []u8,
    pub flags: WinLoadFlags,
    pub is_self: bool,
    pub ref_count: u32,

    pub static fn init(allocator: std.mem.Allocator, path: []const u8, flags: WinLoadFlags): !WinModuleDescriptor {
        const norm = try normalizeWinDllPath(allocator, path);
        return .{
            .path = norm,
            .flags = flags,
            .is_self = false,
            .ref_count = 1,
        };
    }

    pub static fn initSelf(allocator: std.mem.Allocator): !WinModuleDescriptor {
        return .{
            .path = try unsafe { allocator.dupe(u8, "") },
            .flags = .{ .raw_mask = 0 },
            .is_self = true,
            .ref_count = 1,
        };
    }

    pub fn addRef(*_) {
        _.ref_count += 1;
    }

    pub fn release(*_): bool {
        if (_.ref_count > 0) _.ref_count -= 1;
        return _.ref_count == 0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
    }
}
