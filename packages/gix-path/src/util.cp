// packages/gix-path/src/util.cp — Core path predicates and cross-platform prefix utilities (mirrors gix_path::util)

const std = @import("std");
const builtin = @import("builtin");

/// Return the leading Windows drive prefix including `:`, if present, on any platform.
/// Virtual drives created with `subst` can use any UTF-8 codepoint instead of an ASCII letter.
pub fn windowsDrivePrefix(path: []const u8): ([]const u8)? {
    if (path.len < 2) return null;
    const first_len = std.unicode.utf8ByteSequenceLength(path[0]) catch return null;
    if (first_len >= path.len) return null;
    if (path[first_len] == ':') {
        return path[0 .. first_len + 1];
    }
    return null;
}

/// Return `true` if `path` is absolute on the current platform, or starts with `/`.
pub fn isAbsolute(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (builtin.os.tag == .windows) {
        if (path[0] == '\\') return true;
        if (prefix := windowsDrivePrefix(path)) {
            if (path.len > prefix.len and (path[prefix.len] == '/' or path[prefix.len] == '\\')) {
                return true;
            }
        }
    }
    return false;
}

/// Return `true` if `path` looks absolute on Windows (drive letter + separator or UNC `\\`).
pub fn isWindowsAbsolute(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path.len >= 2 and path[0] == '\\' and path[1] == '\\') return true;
    if (path[0] == '/') return true;
    if (prefix := windowsDrivePrefix(path)) {
        if (path.len > prefix.len and (path[prefix.len] == '/' or path[prefix.len] == '\\')) {
            return true;
        }
    }
    return false;
}

/// Return `true` if `byte` is a path separator on the current platform.
pub fn isNativeSeparator(byte: u8): bool {
    if (builtin.os.tag == .windows) {
        return byte == '/' or byte == '\\';
    }
    return byte == '/';
}

/// Return `true` if `byte` is either `/` or `\`.
pub fn isAnySeparator(byte: u8): bool {
    return byte == '/' or byte == '\\';
}

/// Return `true` if `name` is a single normal path component without separators, `.`, or `..`.
pub fn isBareProgramName(name: []const u8): bool {
    if (name.len == 0) return false;
    if (std.mem.eql(u8, name, ".") or std.mem.eql(u8, name, "..")) return false;
    for (i of 0..name.len) {
        if (name[i] == '/' or name[i] == '\\' or name[i] == 0) return false;
    }
    if (windowsDrivePrefix(name) != null) return false;
    return true;
}

/// Return the last component of `path` (ignoring trailing separators), or `null` if root/empty.
pub fn fileName(path: []const u8): ([]const u8)? {
    if (path.len == 0) return null;
    let end = path.len;
    while (end > 0 and isAnySeparator(path[end - 1])) end -= 1;
    if (end == 0) return null;
    let idx = end;
    while (idx > 0 and !isAnySeparator(path[idx - 1])) idx -= 1;
    const comp = path[idx..end];
    if (comp.len == 0 or std.mem.eql(u8, comp, ".") or std.mem.eql(u8, comp, "..")) return null;
    return comp;
}

/// Return the parent directory of `path`, or `null` if none exists.
pub fn parentDir(path: []const u8): ([]const u8)? {
    if (path.len == 0) return null;
    let end = path.len;
    while (end > 1 and isAnySeparator(path[end - 1])) end -= 1;
    if (end == 1 and isAnySeparator(path[0])) return null;
    let idx = end;
    while (idx > 0) {
        idx -= 1;
        if (isAnySeparator(path[idx])) {
            if (idx == 0) return path[0..1];
            return path[0..idx];
        }
    }
    return null;
}

/// ASCII case-insensitive equality for Windows filenames (`git.exe`, `shims`, etc.).
pub fn eqlIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        const ca = if (a[i] >= 'A' and a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' and b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}
