// Source: npm/walk-up-path@4.0.0 (https://github.com/isaacs/walk-up-path, ISC) | Upstream LOC: 14 -> CP LOC: 258 (1842.9%)

const std = @import("std");

/// Returns `true` if `ch` is a POSIX or Windows path separator (`/` or `\`).
pub fn isPathSeparator(ch: u8): bool {
    return ch == '/' || ch == '\\';
}

/// Returns `true` if `ch` is an ASCII alphabetic letter (`A-Z` or `a-z`).
fn isAsciiAlpha(ch: u8): bool {
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

/// Returns `true` if `p` starts with a Windows drive prefix such as `C:` or `C:\`.
pub fn hasWindowsDrive(p: []const u8): bool {
    return p.len >= 2 && isAsciiAlpha(p[0]) && p[1] == ':';
}

/// Returns `true` if `p` is an absolute POSIX or Windows path.
pub fn isAbsolutePath(p: []const u8): bool {
    if (p.len == 0) return false;
    if (isPathSeparator(p[0])) return true;
    if (hasWindowsDrive(p) && p.len >= 3 && isPathSeparator(p[2])) return true;
    return false;
}

/// Pure-CP equivalent of Node's `path.dirname(p)`.
/// Returns the parent directory slice of `p`, matching Node's `dirname`
/// semantics (including POSIX `/` root and Windows `C:\` / `C:/` roots).
pub fn dirnamePath(p: []const u8): []const u8 {
    if (p.len == 0) return ".";

    // Determine root prefix length so we never strip past root.
    let root_len: usize = 0;
    if (hasWindowsDrive(p)) {
        if (p.len >= 3 && isPathSeparator(p[2])) {
            root_len = 3;
        } else {
            root_len = 2;
        }
    } else if (isPathSeparator(p[0])) {
        root_len = 1;
    }

    // Strip trailing separators (except root).
    let end: usize = p.len;
    while (end > root_len && isPathSeparator(p[end - 1])) {
        end = end - 1;
    }

    if (end <= root_len) {
        if (root_len > 0) return p[0..root_len];
        return ".";
    }

    // Walk backwards to the last separator before the final component.
    let idx: usize = end;
    while (idx > root_len && !isPathSeparator(p[idx - 1])) {
        idx = idx - 1;
    }

    // Strip any duplicate separators immediately before the final component.
    while (idx > root_len && isPathSeparator(p[idx - 1])) {
        idx = idx - 1;
    }

    if (idx <= root_len) {
        if (root_len > 0) return p[0..root_len];
        return ".";
    }
    return p[0..idx];
}

/// Resolves and normalizes `input_path` against `base_dir` (1:1 with Node's `path.resolve`).
/// Handles `.` and `..` segments, duplicate separators, and trailing separators.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn resolvePathWithBase(allocator: std.mem.Allocator, base_dir: []const u8, input_path: []const u8): ![]u8 {
    let raw: []u8 = undefined;
    let owns_raw = false;
    if (isAbsolutePath(input_path)) {
        raw = try allocator.dupe(u8, input_path);
        owns_raw = true;
    } else if (input_path.len == 0) {
        raw = try allocator.dupe(u8, base_dir);
        owns_raw = true;
    } else {
        raw = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ base_dir, input_path });
        owns_raw = true;
    }
    defer if (owns_raw) allocator.free(raw);

    let sep: u8 = '/';
    let prefix_len: usize = 0;
    if (hasWindowsDrive(raw)) {
        if (raw.len >= 3 && raw[2] == '\\') {
            sep = '\\';
            prefix_len = 3;
        } else if (raw.len >= 3 && raw[2] == '/') {
            prefix_len = 3;
        } else {
            prefix_len = 2;
        }
    } else if (raw.len > 0 && isPathSeparator(raw[0])) {
        prefix_len = 1;
    }

    let parts = std.ArrayList([]const u8).empty;
    defer parts.deinit(allocator);

    let pos: usize = prefix_len;
    while (pos < raw.len) {
        while (pos < raw.len && isPathSeparator(raw[pos])) {
            pos = pos + 1;
        }
        if (pos >= raw.len) break;
        let start = pos;
        while (pos < raw.len && !isPathSeparator(raw[pos])) {
            pos = pos + 1;
        }
        let seg = raw[start..pos];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        } else if (std.mem.eql(u8, seg, "..")) {
            if (parts.items.len > 0) {
                let _popped = parts.pop();
                * = _popped;
            }
        } else {
            try parts.append(allocator, seg);
        }
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    if (prefix_len > 0) {
        try out.appendSlice(allocator, raw[0..prefix_len]);
    } else {
        try out.append(allocator, '/');
    }

    let i: usize = 0;
    while (i < parts.items.len) {
        if (i > 0) {
            try out.append(allocator, sep);
        }
        try out.appendSlice(allocator, parts.items[i]);
        i = i + 1;
    }

    return out.toOwnedSlice(allocator);
}

/// Resolves `input_path` against `"/"` when relative, or normalizes it when absolute.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn resolvePath(allocator: std.mem.Allocator, input_path: []const u8): ![]u8 {
    return resolvePathWithBase(allocator, "/", input_path);
}

/// Generator / iterator yielded by `walkUp(path)`.
/// Walks from the resolved starting path up through each parent directory
/// until reaching the filesystem root (where `dirname(p) == p`).
pub struct WalkUpIterator {
    allocator: std.mem.Allocator,
    resolved: []u8,
    current: ([]const u8)?,
    done: bool,

    /// Creates a new `WalkUpIterator` starting at `input_path` resolved against `base_dir`.
    pub static fn initWithBase(allocator: std.mem.Allocator, base_dir: []const u8, input_path: []const u8): !WalkUpIterator {
        let resolved = try resolvePathWithBase(allocator, base_dir, input_path);
        return WalkUpIterator{
            allocator: allocator,
            resolved: resolved,
            current: resolved,
            done: false,
        };
    }

    /// Creates a new `WalkUpIterator` starting at `input_path`.
    pub static fn init(allocator: std.mem.Allocator, input_path: []const u8): !WalkUpIterator {
        return WalkUpIterator.initWithBase(allocator, "/", input_path);
    }

    /// Releases the internal resolved path buffer.
    pub fn deinit(*_) {
        _.allocator.free(_.resolved);
        _.current = null;
        _.done = true;
    }

    /// Resets the iterator back to the initial resolved starting path.
    pub fn reset(*_) {
        _.current = _.resolved;
        _.done = false;
    }

    /// Yields the next directory path walking up toward the root, or `null` when finished.
    /// Returned slices borrow from `WalkUpIterator` and remain valid until `deinit()`.
    pub fn next(*_): ([]const u8)? {
        if (_.done) return null;
        if (cur := _.current) {
            let pp = dirnamePath(cur);
            if (std.mem.eql(u8, pp, cur)) {
                _.current = null;
                _.done = true;
            } else {
                _.current = pp;
            }
            return cur;
        }
        _.done = true;
        return null;
    }
}

/// Walks up from `input_path` to the root directory (1:1 mirror of `export const walkUp`).
/// Returns a `WalkUpIterator` generator. Call `.deinit()` when done.
pub fn walkUp(allocator: std.mem.Allocator, input_path: []const u8): !WalkUpIterator {
    return WalkUpIterator.init(allocator, input_path);
}

/// Walks up from `input_path` resolved against `base_dir`.
/// Returns a `WalkUpIterator` generator. Call `.deinit()` when done.
pub fn walkUpFrom(allocator: std.mem.Allocator, base_dir: []const u8, input_path: []const u8): !WalkUpIterator {
    return WalkUpIterator.initWithBase(allocator, base_dir, input_path);
}

/// Convenience helper that collects all paths yielded by `walkUp` into an owned slice.
/// Free the returned slice and its elements with `freeWalkUpPaths`.
pub fn walkUpAll(allocator: std.mem.Allocator, input_path: []const u8): ![][]u8 {
    let iter = try walkUp(allocator, input_path);
    defer iter.deinit();

    let list = std.ArrayList([]u8).empty;
    errdefer {
        for (item of list.items) {
            allocator.free(item);
        }
        list.deinit(allocator);
    }

    while (p := iter.next()) {
        let duped = try allocator.dupe(u8, p);
        try list.append(allocator, duped);
    }

    return list.toOwnedSlice(allocator);
}

/// Frees the slice returned by `walkUpAll`.
pub fn freeWalkUpPaths(allocator: std.mem.Allocator, paths: [][]u8) {
    for (item of paths) {
        allocator.free(item);
    }
    allocator.free(paths);
}
