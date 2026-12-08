const std = @import("std");
import { startsWith, strEq, trim } from "cap:ascii";
import { exists, mkdir } from "cap:fs";

let g_tmp_seq: u64 = 1;

pub fn getEnv(name: [*:0]const u8): ([]const u8)? {
    if (p := std.c.getenv(name)) return std.mem.span(p);
    return null;
}

pub err ChromeLauncherError {
    ChromePathNotSet,
    InvalidUserDataDirectory,
    UnsupportedPlatform,
    ChromeNotInstalled,
    DebuggerNotReady,
    PortStrictNotFound,
    SpawnFailed,
    OutOfMemory,
}

pub const LaunchErrorCodes = struct {
    pub const ERR_LAUNCHER_PATH_NOT_SET: []const u8 = "ERR_LAUNCHER_PATH_NOT_SET";
    pub const ERR_LAUNCHER_INVALID_USER_DATA_DIRECTORY: []const u8 = "ERR_LAUNCHER_INVALID_USER_DATA_DIRECTORY";
    pub const ERR_LAUNCHER_UNSUPPORTED_PLATFORM: []const u8 = "ERR_LAUNCHER_UNSUPPORTED_PLATFORM";
    pub const ERR_LAUNCHER_NOT_INSTALLED: []const u8 = "ERR_LAUNCHER_NOT_INSTALLED";
};

pub struct LauncherErrorInfo {
    pub code: []const u8,
    pub message: []const u8,
}

pub fn errorInfo(err_val: ChromeLauncherError): LauncherErrorInfo {
    return switch (err_val) {
        error.ChromePathNotSet => LauncherErrorInfo{
            code: LaunchErrorCodes.ERR_LAUNCHER_PATH_NOT_SET,
            message: "The CHROME_PATH environment variable must be set to a Chrome/Chromium executable no older than Chrome stable.",
        },
        error.InvalidUserDataDirectory => LauncherErrorInfo{
            code: LaunchErrorCodes.ERR_LAUNCHER_INVALID_USER_DATA_DIRECTORY,
            message: "userDataDir must be false or a path.",
        },
        error.UnsupportedPlatform => LauncherErrorInfo{
            code: LaunchErrorCodes.ERR_LAUNCHER_UNSUPPORTED_PLATFORM,
            message: "Platform is not supported.",
        },
        error.ChromeNotInstalled => LauncherErrorInfo{
            code: LaunchErrorCodes.ERR_LAUNCHER_NOT_INSTALLED,
            message: "No Chrome installations found.",
        },
        error.DebuggerNotReady => LauncherErrorInfo{
            code: "ERR_LAUNCHER_DEBUGGER_NOT_READY",
            message: "Chrome debugger port did not become ready in time.",
        },
        error.PortStrictNotFound => LauncherErrorInfo{
            code: "ERR_LAUNCHER_PORT_STRICT",
            message: "Found no Chrome at the requested strict port.",
        },
        error.SpawnFailed => LauncherErrorInfo{
            code: "ERR_LAUNCHER_SPAWN_FAILED",
            message: "Failed to spawn Chrome process.",
        },
        error.OutOfMemory => LauncherErrorInfo{
            code: "ERR_OUT_OF_MEMORY",
            message: "Out of memory.",
        },
    };
}

pub enum Platform {
    darwin,
    linux,
    win32,
    wsl,
    other,
}

pub fn isWslEnvironment(): bool {
    const builtin = @import("builtin");
    if (builtin.os.tag != .linux) return false;
    if (getEnv("WSL_DISTRO_NAME") != null) return true;
    if (getEnv("WSL_INTEROP") != null) return true;
    return false;
}

pub fn getPlatform(): Platform {
    const builtin = @import("builtin");
    if (isWslEnvironment()) return .wsl;
    return switch (builtin.os.tag) {
        .macos => .darwin,
        .linux => .linux,
        .windows => .win32,
        else => .other,
    };
}

pub fn platformName(p: Platform): []const u8 {
    return switch (p) {
        .darwin => "darwin",
        .linux => "linux",
        .win32 => "win32",
        .wsl => "wsl",
        .other => "other",
    };
}

pub fn isSupportedPlatform(p: Platform): bool {
    return p == .darwin || p == .linux || p == .win32 || p == .wsl;
}

fn toUpperAscii(c: u8): u8 {
    if (c >= 'a' && c <= 'z') return c - 32;
    return c;
}

pub fn isWin32DrivePath(dir: []const u8): bool {
    if (dir.len < 3) return false;
    const c0 = dir[0];
    const is_alpha = (c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z');
    return is_alpha && dir[1] == ':' && dir[2] == '\\';
}

pub fn toWinDirFormat(allocator: std.mem.Allocator, dir: []const u8): ![]u8 {
    if (dir.len >= 7 && startsWith(dir, "/mnt/") && dir[5] >= 'a' && dir[5] <= 'z' && dir[6] == '/') {
        const rest = dir[7..];
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.append(allocator, toUpperAscii(dir[5]));
        try out.append(allocator, ':');
        try out.append(allocator, '\\');
        for (ch of rest) {
            try out.append(allocator, if (ch == '/') '\\' else ch);
        }
        return try out.toOwnedSlice(allocator);
    }
    return try allocator.dupe(u8, dir);
}

pub fn toWin32Path(allocator: std.mem.Allocator, dir: []const u8): ![]u8 {
    if (isWin32DrivePath(dir)) {
        return try allocator.dupe(u8, dir);
    }
    return try toWinDirFormat(allocator, dir);
}

pub fn toWSLPath(allocator: std.mem.Allocator, dir: []const u8, fallback: []const u8): ![]u8 {
    if (dir.len >= 3 && ((dir[0] >= 'a' && dir[0] <= 'z') || (dir[0] >= 'A' && dir[0] <= 'Z')) && dir[1] == ':' && (dir[2] == '\\' || dir[2] == '/')) {
        const drive = if (dir[0] >= 'A' && dir[0] <= 'Z') dir[0] + 32 else dir[0];
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "/mnt/");
        try out.append(allocator, drive);
        try out.append(allocator, '/');
        for (ch of dir[3..]) {
            try out.append(allocator, if (ch == '\\') '/' else ch);
        }
        return try out.toOwnedSlice(allocator);
    }
    return try allocator.dupe(u8, fallback);
}

pub fn getLocalAppDataPath(allocator: std.mem.Allocator, path_env: []const u8): ![]u8 {
    // Match /mnt/<drive>/Users/<user>/AppData/
    const marker = "/Users/";
    if (idx := std.mem.indexOf(u8, path_env, "/mnt/")) {
        const sub = path_env[idx..];
        if (sub.len > 7 && sub[6] == '/') {
            const drive = sub[5];
            if (u_idx := std.mem.indexOf(u8, sub, marker)) {
                const after_user = sub[u_idx + marker.len ..];
                let end: usize = 0;
                while (end < after_user.len && after_user[end] != '/' && after_user[end] != ':') {
                    end += 1;
                }
                const user = after_user[0..end];
                return try std.fmt.allocPrint(allocator, "/mnt/{c}/Users/{s}/AppData/Local", .{ drive, user });
            }
        }
    }
    return try allocator.dupe(u8, "/mnt/c/Users/Default/AppData/Local");
}

pub fn getWSLLocalAppDataPath(allocator: std.mem.Allocator, path_env: []const u8): ![]u8 {
    return try getLocalAppDataPath(allocator, path_env);
}

pub fn makeUnixTmpDir(allocator: std.mem.Allocator): ![]u8 {
    const tmp_base = getEnv("TMPDIR") orelse "/tmp";
    const seq = g_tmp_seq;
    g_tmp_seq += 1;
    const rand_id: u64 = (seq *% 2654435761) ^ 0x5A5A1234;
    const dir_path = try std.fmt.allocPrint(allocator, "{s}/lighthouse.{x}", .{ trim(tmp_base), rand_id });
    errdefer allocator.free(dir_path);
    if (!exists(dir_path)) {
        mkdir(dir_path);
    }
    return dir_path;
}

pub fn makeWin32TmpDir(allocator: std.mem.Allocator): ![]u8 {
    const tmp_base = getEnv("TEMP") orelse (getEnv("TMP") orelse "C:\\Windows\\temp");
    const seq = g_tmp_seq;
    g_tmp_seq += 1;
    const rand_id: u64 = (seq *% 2654435761) ^ 0x5A5A1234;
    return try std.fmt.allocPrint(allocator, "{s}\\lighthouse.{x}", .{ tmp_base, rand_id });
}

pub fn makeTmpDir(allocator: std.mem.Allocator): ![]u8 {
    return switch (getPlatform()) {
        .darwin, .linux => try makeUnixTmpDir(allocator),
        .wsl, .win32 => try makeWin32TmpDir(allocator),
        .other => error.UnsupportedPlatform,
    };
}
