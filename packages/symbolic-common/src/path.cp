// Cross-platform UNIX & Windows path manipulation utilities (port of symbolic-common/src/path.rs).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isAlpha } from "cap:ascii";

/// Result of splitting a path into optional directory component and filename component.
pub struct PathSplit {
    dir: ([]const u8)?,
    file: []const u8,
}

/// Returns `true` if `path` starts with a Windows drive prefix like `C:\` or `C:/`.
pub fn isWindowsDrivePath(path: []const u8): bool {
    if (path.len < 2) {
        return false;
    }
    return isAlpha(path[0]) && path[1] == ':';
}

/// Returns `true` if `path` starts with a Windows UNC prefix (`\\server\share`).
pub fn isWindowsUncPath(path: []const u8): bool {
    return path.len >= 2 && path[0] == '\\' && path[1] == '\\';
}

/// Returns `true` if `path` looks like a Windows path (drive letter, UNC, or contains `\`).
pub fn isWindowsPath(path: []const u8): bool {
    if (isWindowsDrivePath(path) || isWindowsUncPath(path)) {
        return true;
    }
    for (b of path) {
        if (b == '\\') {
            return true;
        }
    }
    return false;
}

/// Returns `true` if `path` is an absolute UNIX or Windows path.
pub fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) {
        return false;
    }
    if (path[0] == '/' || path[0] == '\\') {
        return true;
    }
    if (path.len >= 3 && isWindowsDrivePath(path) && (path[2] == '\\' || path[2] == '/')) {
        return true;
    }
    return false;
}

/// Returns `true` if byte `b` is a path separator (`/` or `\`).
pub fn isPathSep(b: u8): bool {
    return b == '/' || b == '\\';
}

/// Trim trailing path separators (preserving a single root `/` or `C:\`).
fn trimTrailingSeps(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 1 && isPathSep(s[end - 1])) {
        if (end == 3 && isWindowsDrivePath(s)) {
            break;
        }
        end -= 1;
    }
    return s[0..end];
}

/// Joins two paths across UNIX and Windows conventions, matching `symbolic_common::join_path`.
///
/// - If `other` is absolute, returns a cleaned copy of `other`.
/// - If `base` is empty, returns `other`.
/// - If `other` is empty, returns `base`.
/// - Chooses `\` when `base` is a Windows path and `/` otherwise.
pub fn joinPath(alloc: std.mem.Allocator, base: []const u8, other: []const u8): ![]u8 {
    if (base.len == 0) {
        return try unsafe { alloc.dupe(u8, other) };
    }
    if (other.len == 0) {
        return try unsafe { alloc.dupe(u8, base) };
    }
    if (isAbsolutePath(other)) {
        return try unsafe { alloc.dupe(u8, other) };
    }

    const win = isWindowsPath(base);
    const sep: u8 = if (win) '\\' else '/';
    const trimmed_base = trimTrailingSeps(base);
    let trimmed_other = other;
    while (trimmed_other.len > 0 && isPathSep(trimmed_other[0])) {
        trimmed_other = trimmed_other[1..];
    }

    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice(trimmed_base);
    if (trimmed_base.len > 0 && !isPathSep(trimmed_base[trimmed_base.len - 1])) {
        try buf.appendByte(sep);
    }
    for (b of trimmed_other) {
        if (win && b == '/') {
            try buf.appendByte('\\');
        } else if (!win && b == '\\') {
            try buf.appendByte('/');
        } else {
            try buf.appendByte(b);
        }
    }
    return try buf.toOwnedSlice();
}

/// Normalizes a UNIX or Windows path by collapsing duplicate separators, removing `.` segments,
/// and resolving `..` segments where possible (matching `symbolic_common::clean_path`).
pub fn cleanPath(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    if (path.len == 0) {
        return try unsafe { alloc.dupe(u8, "") };
    }

    const win = isWindowsPath(path);
    const sep: u8 = if (win) '\\' else '/';
    let prefix_len: usize = 0;
    let is_abs = false;

    if (isWindowsUncPath(path)) {
        prefix_len = 2;
        is_abs = true;
    } else if (isWindowsDrivePath(path)) {
        prefix_len = 2;
        if (path.len > 2 && isPathSep(path[2])) {
            prefix_len = 3;
            is_abs = true;
        }
    } else if (path[0] == '/' || path[0] == '\\') {
        prefix_len = 1;
        is_abs = true;
    }

    let segments = std.ArrayListUnmanaged([]const u8).empty;
    defer segments.deinit(alloc);

    let i: usize = prefix_len;
    while (i < path.len) {
        while (i < path.len && isPathSep(path[i])) {
            i += 1;
        }
        if (i >= path.len) {
            break;
        }
        const start = i;
        while (i < path.len && !isPathSep(path[i])) {
            i += 1;
        }
        const seg = path[start..i];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (segments.items.len > 0 && !std.mem.eql(u8, segments.items[segments.items.len - 1], "..")) {
                * = segments.pop();
            } else if (!is_abs) {
                try segments.append(alloc, "..");
            }
            continue;
        }
        try segments.append(alloc, seg);
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    if (isWindowsUncPath(path)) {
        try out.appendSlice(alloc, "\\\\");
    } else if (isWindowsDrivePath(path)) {
        try out.append(alloc, path[0]);
        try out.append(alloc, ':');
        if (is_abs) {
            try out.append(alloc, sep);
        }
    } else if (is_abs) {
        try out.append(alloc, sep);
    }

    for (idx of 0..segments.items.len) {
        if (idx > 0) {
            try out.append(alloc, sep);
        }
        try out.appendSlice(alloc, segments.items[idx]);
    }

    if (out.items.len == 0) {
        try out.append(alloc, '.');
    }
    return try out.toOwnedSlice(alloc);
}

/// Splits a byte path into `(dir, filename)` matching `symbolic_common::split_path_bytes`.
pub fn splitPathBytes(path: []const u8): PathSplit {
    if (path.len == 0) {
        return PathSplit { dir: null, file: "" };
    }
    // Find last separator
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (isPathSep(path[i])) {
            const file = path[i + 1..];
            if (i == 0) {
                return PathSplit { dir: path[0..1], file: file };
            }
            // Strip redundant trailing separators on dir
            let d_end = i;
            while (d_end > 1 && isPathSep(path[d_end - 1])) {
                d_end -= 1;
            }
            return PathSplit { dir: path[0..d_end], file: file };
        }
    }
    return PathSplit { dir: null, file: path };
}

/// Splits a UTF-8 path string into `(dir, filename)` matching `symbolic_common::split_path`.
pub fn splitPath(path: []const u8): PathSplit {
    return splitPathBytes(path);
}

/// Returns the filename component of `path`.
pub fn basename(path: []const u8): []const u8 {
    return splitPathBytes(path).file;
}

/// Returns the directory component of `path`, or `null` if none.
pub fn dirname(path: []const u8): ([]const u8)? {
    return splitPathBytes(path).dir;
}

/// Returns the file extension (without leading `.`), or `null` if none.
pub fn fileExtension(path: []const u8): ([]const u8)? {
    const file = basename(path);
    if (file.len <= 1) {
        return null;
    }
    let i: usize = file.len;
    while (i > 1) {
        i -= 1;
        if (file[i] == '.') {
            if (i + 1 < file.len) {
                return file[i + 1..];
            }
            return null;
        }
    }
    return null;
}

/// Shortens `path` to at most `max_len` bytes by replacing leading directory segments
/// with `...` (matching `symbolic_common::shorten_path`).
pub fn shortenPath(alloc: std.mem.Allocator, path: []const u8, max_len: usize): ![]u8 {
    if (path.len <= max_len) {
        return try unsafe { alloc.dupe(u8, path) };
    }

    const win = isWindowsPath(path);
    const sep: u8 = if (win) '\\' else '/';
    const ellipsis: []const u8 = if (win) "...\\" else ".../";

    if (max_len <= ellipsis.len) {
        return try unsafe { alloc.dupe(u8, path[path.len - max_len..]) };
    }

    const budget = max_len - ellipsis.len;
    const min_start = path.len - budget;

    // Look for the first separator at or after min_start
    let cut: usize? = null;
    let i: usize = min_start;
    while (i < path.len) {
        if (isPathSep(path[i])) {
            cut = i + 1;
            break;
        }
        i += 1;
    }

    let tail: []const u8 = undefined;
    if (c := cut) {
        if (c < path.len) {
            tail = path[c..];
        } else {
            tail = path[min_start..];
        }
    } else {
        // Fallback: preserve filename if it fits, else suffix
        const fname = basename(path);
        if (fname.len <= budget) {
            tail = fname;
        } else {
            tail = path[min_start..];
        }
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "...");
    try out.append(alloc, sep);
    try out.appendSlice(alloc, tail);
    return try out.toOwnedSlice(alloc);
}

/// Replaces all Windows backslashes with POSIX forward slashes.
pub fn toPosixSeparators(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, path) };
    for (i of 0..out.len) {
        if (out[i] == '\\') {
            out[i] = '/';
        }
    }
    return out;
}
