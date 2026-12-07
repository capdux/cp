// Source: npm/os-tmpdir@2.0.0 (https://github.com/sindresorhus/os-tmpdir, MIT) | Upstream LOC: 25 -> CP LOC: 80 (320.0%)

const std = @import("std");
const builtin = @import("builtin");

/// Environment snapshot for deterministic `osTmpdir` resolution (mirrors `process.env`).
pub struct TmpdirEnv {
    pub is_windows: bool = (builtin.os.tag == .windows),
    pub tmpdir: ([]const u8)? = null,
    pub tmp: ([]const u8)? = null,
    pub temp: ([]const u8)? = null,
    pub system_root: ([]const u8)? = null,
    pub windir: ([]const u8)? = null,

    /// Read relevant environment variables from the current process.
    pub static fn fromProcess(): TmpdirEnv {
        return TmpdirEnv {
            is_windows: (builtin.os.tag == .windows),
            tmpdir: getEnvNonEmpty("TMPDIR"),
            tmp: getEnvNonEmpty("TMP"),
            temp: getEnvNonEmpty("TEMP"),
            system_root: getEnvNonEmpty("SystemRoot"),
            windir: getEnvNonEmpty("windir"),
        };
    }
}

fn getEnvNonEmpty(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    if (s.len == 0) return null;
    return s;
}

/// Strip a trailing slash (or trailing backslash on Windows unless preceded by `:`),
/// matching `var trailingSlashRe = isWindows ? /[^:]\\$/ : /.\/$/;` in `os-tmpdir@2.0.0`.
pub fn stripTrailingSlash(path: []const u8, is_windows: bool): []const u8 {
    if (is_windows) {
        if (path.len >= 2 && path[path.len - 1] == '\\' && path[path.len - 2] != ':') {
            return path[0 .. path.len - 1];
        }
    } else {
        if (path.len >= 2 && path[path.len - 1] == '/') {
            return path[0 .. path.len - 1];
        }
    }
    return path;
}

/// Resolve the operating system's default temporary directory using `env`.
/// Mirrors `osTmpdir()` from `os-tmpdir@2.0.0`.
pub fn osTmpdirWithEnv(allocator: std.mem.Allocator, env: TmpdirEnv): ![]u8 {
    if (env.is_windows) {
        if (t := env.temp) {
            return allocator.dupe(u8, stripTrailingSlash(t, true));
        }
        if (t := env.tmp) {
            return allocator.dupe(u8, stripTrailingSlash(t, true));
        }
        const root = env.system_root orelse (env.windir orelse "C:\\Windows");
        const joined = try std.fmt.allocPrint(allocator, "{s}\\temp", .{root});
        return joined;
    } else {
        const raw = env.tmpdir orelse (env.tmp orelse (env.temp orelse "/tmp"));
        return allocator.dupe(u8, stripTrailingSlash(raw, false));
    }
}

/// Resolve the current host's temporary directory (mirrors `osTmpdir()`).
pub fn osTmpdir(allocator: std.mem.Allocator): ![]u8 {
    return osTmpdirWithEnv(allocator, TmpdirEnv.fromProcess());
}
