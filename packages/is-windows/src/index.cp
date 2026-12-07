// Source: npm/is-windows@1.0.2 (https://github.com/jonschlinkert/is-windows, MIT) | Upstream LOC: 27 -> CP LOC: 31 (114.8%)
const std = @import("std");
const builtin = @import("builtin");

pub const WIN32_PLATFORM: []const u8 = "win32";
pub const OSTYPE_MSYS: []const u8 = "msys";
pub const OSTYPE_CYGWIN: []const u8 = "cygwin";

pub fn hostPlatform() -> []const u8 {
    return switch (builtin.os.tag) {
        .windows => "win32", .linux => "linux", .macos => "darwin",
        .freebsd => "freebsd", .openbsd => "openbsd", .netbsd => "netbsd",
        .haiku => "haiku", .solaris => "sunos", else => "unknown",
    };
}
pub fn isWindowsPlatform(platform: ([]const u8)?) -> bool {
    const p = platform orelse return false;
    return std.mem.eql(u8, p, WIN32_PLATFORM);
}
pub fn isMsysOrCygwin(ostype: ([]const u8)?) -> bool {
    const v = ostype orelse return false;
    return std.mem.eql(u8, v, OSTYPE_MSYS) or std.mem.eql(u8, v, OSTYPE_CYGWIN);
}
pub fn isWindowsEnv(platform: ([]const u8)?, ostype: ([]const u8)?) -> bool {
    return isWindowsPlatform(platform) or isMsysOrCygwin(ostype);
}
pub fn isWindows() -> bool {
    if (builtin.os.tag == .windows) return true;
    if (r := std.c.getenv("OSTYPE")) return isMsysOrCygwin(std.mem.span(r));
    return false;
}
