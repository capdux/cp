// Source: npm/temp-dir@3.0.0 (https://github.com/sindresorhus/temp-dir, MIT) | Upstream LOC: 28 -> CP LOC: 67 (239.3%)

const std = @import("std");

extern fn realpath(path: [*:0]const u8, resolved_path: ([*]u8)?): ([*:0]u8)?;
extern fn free(ptr: (*anyopaque)?);

/// Read a non-empty environment variable slice from the current process.
fn getEnvSlice(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    if (s.len == 0) return null;
    return s;
}

/// Strip trailing `/` separators from a path unless the path is `"/"`.
fn trimTrailingSlashes(path: []const u8): []const u8 {
    let end: usize = path.len;
    while (end > 1 && path[end - 1] == '/') {
        end -= 1;
    }
    return path[0..end];
}

/// Return the raw system temporary directory path (mirrors Node.js `os.tmpdir()`).
/// Checks `TMPDIR`, `TMP`, and `TEMP` in order, falling back to `"/tmp"`.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn osTmpdir(allocator: std.mem.Allocator): ![]u8 {
    if (v := getEnvSlice("TMPDIR")) {
        return try allocator.dupe(u8, trimTrailingSlashes(v));
    }
    if (v := getEnvSlice("TMP")) {
        return try allocator.dupe(u8, trimTrailingSlashes(v));
    }
    if (v := getEnvSlice("TEMP")) {
        return try allocator.dupe(u8, trimTrailingSlashes(v));
    }
    return try allocator.dupe(u8, "/tmp");
}

/// Resolve symlinks in `path` using POSIX `realpath(3)`.
/// Falls back to a copy of `path` if `realpath` cannot resolve it.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn resolveRealpath(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    const path_z = try allocator.dupeZ(u8, path);
    defer allocator.free(path_z);

    if (resolved := realpath(path_z.ptr, null)) {
        defer free(@ptrCast(resolved));
        const slice = std.mem.span(resolved);
        return try allocator.dupe(u8, slice);
    }
    return try allocator.dupe(u8, path);
}

/// Get the real path of the system temp directory.
/// Mirrors `temp-dir@3.0.0`: `await fs.realpath(os.tmpdir())`.
///
/// For example, on macOS `os.tmpdir()` may return `/var/folders/...` (a symlink),
/// whereas `temporaryDirectory()` resolves it to `/private/var/folders/...`.
///
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn temporaryDirectory(allocator: std.mem.Allocator): ![]u8 {
    const raw = try osTmpdir(allocator);
    defer allocator.free(raw);
    return try resolveRealpath(allocator, raw);
}
