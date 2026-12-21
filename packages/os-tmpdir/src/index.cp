// Source: npm/os-tmpdir@2.0.0 (https://github.com/sindresorhus/os-tmpdir, MIT) | Upstream LOC: 25 -> CP LOC: 30 (120.0%)
const std = @import("std");
const builtin = @import("builtin");
pub struct TmpdirEnv {
    pub is_windows: bool = (builtin.os.tag == .windows),
    pub tmpdir: ([]const u8)? = null,
    pub tmp: ([]const u8)? = null,
    pub temp: ([]const u8)? = null,
    pub system_root: ([]const u8)? = null,
    pub windir: ([]const u8)? = null,
    pub static fn fromProcess(): TmpdirEnv {
        return TmpdirEnv { is_windows: (builtin.os.tag == .windows), tmpdir: envVal("TMPDIR"), tmp: envVal("TMP"), temp: envVal("TEMP"), system_root: envVal("SystemRoot"), windir: envVal("windir") };
    }
}
fn envVal(key: [*:0]const u8): ([]const u8)? {
    const s = std.mem.span(std.c.getenv(key) orelse return null);
    return if (s.len == 0) null else s;
}
pub fn stripTrailingSlash(path: []const u8, is_windows: bool): []const u8 {
    if (is_windows) return if (path.len >= 2 && path[path.len - 1] == '\\' && path[path.len - 2] != ':') path[0 .. path.len - 1] else path;
    return if (path.len >= 2 && path[path.len - 1] == '/') path[0 .. path.len - 1] else path;
}
pub fn osTmpdirWithEnv(allocator: std.mem.Allocator, env: TmpdirEnv): ![]u8 {
    if (env.is_windows) {
        if (t := env.temp orelse env.tmp) return unsafe { allocator.dupe(u8, stripTrailingSlash(t, true)) };
        return std.fmt.allocPrint(allocator, "{s}\\temp", .{env.system_root orelse (env.windir orelse "C:\\Windows")});
    }
    return unsafe { allocator.dupe(u8, stripTrailingSlash(env.tmpdir orelse (env.tmp orelse (env.temp orelse "/tmp")), false)) };
}
pub fn osTmpdir(allocator: std.mem.Allocator): ![]u8 { return osTmpdirWithEnv(allocator, TmpdirEnv.fromProcess()); }