// Source: npm/is-windows@1.0.2 (https://github.com/jonschlinkert/is-windows, MIT) | Upstream LOC: 27 -> CP LOC: 65 (240.7%)

const std = @import("std");
const builtin = @import("builtin");

/// Node.js `process.platform` identifier for Windows.
pub const WIN32_PLATFORM: []const u8 = "win32";

/// `OSTYPE` value for MSYS environments on Windows.
pub const OSTYPE_MSYS: []const u8 = "msys";

/// `OSTYPE` value for Cygwin environments on Windows.
pub const OSTYPE_CYGWIN: []const u8 = "cygwin";

/// Return the Node.js-compatible `process.platform` string for the current compile target.
pub fn hostPlatform() -> []const u8 {
    return switch (builtin.os.tag) {
        .windows => "win32",
        .linux => "linux",
        .macos => "darwin",
        .freebsd => "freebsd",
        .openbsd => "openbsd",
        .netbsd => "netbsd",
        .haiku => "haiku",
        .solaris => "sunos",
        else => "unknown",
    };
}

/// Return `true` if `platform` equals `"win32"`.
pub fn isWindowsPlatform(platform: ([]const u8)?) -> bool {
    if (platform == null) {
        return false;
    }
    return std.mem.eql(u8, platform.?, WIN32_PLATFORM);
}

/// Return `true` if `ostype` matches `/^(msys|cygwin)$/`.
pub fn isMsysOrCygwin(ostype: ([]const u8)?) -> bool {
    if (ostype == null) {
        return false;
    }
    const val = ostype.?;
    return std.mem.eql(u8, val, OSTYPE_MSYS) or std.mem.eql(u8, val, OSTYPE_CYGWIN);
}

/// Evaluate the upstream `is-windows` predicate against explicit `platform` and `OSTYPE` values:
/// `platform === 'win32' || /^(msys|cygwin)$/.test(ostype)`.
pub fn isWindowsEnv(platform: ([]const u8)?, ostype: ([]const u8)?) -> bool {
    return isWindowsPlatform(platform) or isMsysOrCygwin(ostype);
}

/// Return `true` if the current host platform is Windows (`win32`, `msys`, or `cygwin`).
/// Mirrors `function isWindows()` from `npm/is-windows@1.0.2`.
pub fn isWindows() -> bool {
    if (builtin.os.tag == .windows) {
        return true;
    }
    const raw = std.c.getenv("OSTYPE");
    if (raw != null) {
        const ostype = std.mem.span(raw.?);
        return isMsysOrCygwin(ostype);
    }
    return false;
}
