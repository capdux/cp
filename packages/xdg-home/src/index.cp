// Source: crates.io/xdg-home@1.3.0 (https://github.com/zeenix/xdg-home, MIT) | Upstream LOC: 97 -> CP LOC: 102 (105.2%)
const std = @import("std");
const builtin = @import("builtin");

/// POSIX `struct passwd` layout for `getpwuid_r`.
@c struct CPasswd {
    pw_name: ([*:0]u8)? = null,
    pw_passwd: ([*:0]u8)? = null,
    pw_uid: u32 = 0,
    pw_gid: u32 = 0,
    pw_gecos: ([*:0]u8)? = null,
    pw_dir: ([*:0]u8)? = null,
    pw_shell: ([*:0]u8)? = null,
}

@c {
    fn geteuid(): u32;
    fn getpwuid_r(
        uid: u32,
        pwd: *CPasswd,
        buf: [*]u8,
        buflen: usize,
        result: *((*CPasswd)?),
    ): c_int;
}

/// Environment override container for deterministic testing of `homeDirWithEnv`.
pub struct HomeEnv {
    pub home: ([]const u8)? = null,
    pub userprofile: ([]const u8)? = null,

    pub static fn fromProcess(): HomeEnv {
        return HomeEnv {
            home: getEnvSlice("HOME"),
            userprofile: getEnvSlice("USERPROFILE"),
        };
    }
}

fn getEnvSlice(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    return std.mem.span(raw);
}

/// Get the path of the current user's home directory (allocated on `allocator`).
/// Checks `HOME` first, then falls back to platform-specific lookup (`getpwuid_r` on Unix,
/// `USERPROFILE` on Windows).
pub fn homeDir(allocator: std.mem.Allocator): !([]u8)? {
    if (home := getEnvSlice("HOME")) {
        return try unsafe { allocator.dupe(u8, home) };
    }
    if (builtin.os.tag == .windows) {
        return try win32HomeDir(allocator);
    }
    return try unixHomeDir(allocator);
}

/// Resolve home directory using an explicit `HomeEnv` (with optional fallback to OS lookup).
pub fn homeDirWithEnv(allocator: std.mem.Allocator, env: HomeEnv, allow_os_fallback: bool): !([]u8)? {
    if (home := env.home) {
        return try unsafe { allocator.dupe(u8, home) };
    }
    if (builtin.os.tag == .windows) {
        if (up := env.userprofile) {
            return try unsafe { allocator.dupe(u8, up) };
        }
        return null;
    }
    if (allow_os_fallback) {
        return try unixHomeDir(allocator);
    }
    return null;
}

/// Unix fallback: query the effective user's `pw_dir` via `geteuid()` + `getpwuid_r()`.
pub fn unixHomeDir(allocator: std.mem.Allocator): !([]u8)? {
    const uid = geteuid();
    let passwd: CPasswd = std.mem.zeroes(CPasswd);
    let passwd_buf: [1024]u8 = undefined;
    let result: (*CPasswd)? = null;
    const ret = getpwuid_r(uid, &passwd, &passwd_buf, passwd_buf.len, &result);
    if (ret != 0 || result == null || passwd.pw_dir == null) {
        return null;
    }
    const dir_slice = std.mem.span(passwd.pw_dir.?);
    return try unsafe { allocator.dupe(u8, dir_slice) };
}

/// Windows fallback: read `USERPROFILE` environment variable.
pub fn win32HomeDir(allocator: std.mem.Allocator): !([]u8)? {
    if (up := getEnvSlice("USERPROFILE")) {
        if (up.len > 0) {
            return try unsafe { allocator.dupe(u8, up) };
        }
    }
    return null;
}

/// Free a path slice returned by `homeDir`, `homeDirWithEnv`, `unixHomeDir`, or `win32HomeDir`.
pub fn freeHomeDir(allocator: std.mem.Allocator, path: ([]u8)?) {
    if (p := path) unsafe { allocator.free(p); }
}
