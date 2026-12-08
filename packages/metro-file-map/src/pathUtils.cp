// Path normalization, RootPathUtils, deterministic string sorting, and root-relative cache keys
// for metro-file-map@0.88.1 (ports of RootPathUtils.js, normalizePathSeparatorsToPosix.js,
// normalizePathSeparatorsToSystem.js, sorting.js, rootRelativeCacheKeys.js).

const std = @import("std");
import { md5 } from "cap:crypto";
import { FileMapError } from "./constants.cp";

/// Convert all backslash path separators to POSIX forward slashes `/`.
pub fn normalizePathSeparatorsToPosix(allocator: std.mem.Allocator, file_path: []const u8): ([]u8)! {
    let out = try allocator.alloc(u8, file_path.len);
    let i: usize = 0;
    while (i < file_path.len) : (i += 1) {
        out[i] = if (file_path[i] == '\\') '/' else file_path[i];
    }
    return out;
}

/// Convert path separators to the host system separator (`/` on POSIX, `\` on Windows).
pub fn normalizePathSeparatorsToSystem(allocator: std.mem.Allocator, file_path: []const u8): ([]u8)! {
    const sep: u8 = std.fs.path.sep;
    let out = try allocator.alloc(u8, file_path.len);
    let i: usize = 0;
    while (i < file_path.len) : (i += 1) {
        const c = file_path[i];
        out[i] = if (c == '/' || c == '\\') sep else c;
    }
    return out;
}

/// Lexicographical comparison for byte strings (matching upstream `sorting.js`).
pub fn compareStrings(a: []const u8, b: []const u8): i32 {
    return switch (std.mem.order(u8, a, b)) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

fn stringLessThan(ctx: void, a: []const u8, b: []const u8): bool {
    * = ctx;
    return std.mem.order(u8, a, b) == .lt;
}

/// Sort a mutable slice of string slices in-place in ascending lexicographical order.
pub fn sortStrings(items: [][]const u8) {
    std.mem.sort([]const u8, items, {}, stringLessThan);
}

/// Binary search for `target` in a sorted slice of strings; returns index if found.
pub fn binarySearchStrings(sorted: []const []const u8, target: []const u8): usize? {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        switch (std.mem.order(u8, sorted[mid], target)) {
            .eq => return mid,
            .lt => lo = mid + 1,
            .gt => hi = mid,
        }
    }
    return null;
}

/// Clean and resolve `.` and `..` segments in a POSIX path, preserving leading `/` if absolute.
pub fn cleanPosixPath(allocator: std.mem.Allocator, raw_path: []const u8): ([]u8)! {
    const posix = try normalizePathSeparatorsToPosix(allocator, raw_path);
    defer allocator.free(posix);

    const is_abs = posix.len > 0 && posix[0] == '/';
    let parts = std.ArrayList([]const u8).empty;
    defer parts.deinit(allocator);

    let it = std.mem.splitScalar(u8, posix, '/');
    while (seg := it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (parts.items.len > 0 && !std.mem.eql(u8, parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                try parts.append(allocator, "..");
            }
        } else {
            try parts.append(allocator, seg);
        }
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (is_abs) try out.append(allocator, '/');
    let i: usize = 0;
    while (i < parts.items.len) : (i += 1) {
        if (i > 0) try out.append(allocator, '/');
        try out.appendSlice(allocator, parts.items[i]);
    }
    if (out.items.len == 0) {
        try out.append(allocator, if (is_abs) '/' else '.');
    }
    return out.toOwnedSlice(allocator);
}

/// Return parent directory of a normalized POSIX path (or `""` for top-level entries).
pub fn dirnamePosix(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        if (idx == 0) return "/";
        return path[0..idx];
    }
    return "";
}

/// Return the base filename of a normalized POSIX path.
pub fn basenamePosix(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[idx + 1 ..];
    }
    return path;
}

/// Fast path utilities rooted at a fixed `root_dir` (exact port of `RootPathUtils.js`).
pub struct RootPathUtils {
    pub root_dir: []u8 = &.{};
    pub root_parts: [][]const u8 = &.{};

    pub static fn init(allocator: std.mem.Allocator, root_dir: []const u8): RootPathUtils! {
        let cleaned = try cleanPosixPath(allocator, root_dir);
        // Strip trailing slash unless root is "/"
        if (cleaned.len > 1 && cleaned[cleaned.len - 1] == '/') {
            const trimmed = try allocator.dupe(u8, cleaned[0 .. cleaned.len - 1]);
            allocator.free(cleaned);
            cleaned = trimmed;
        }
        let parts = std.ArrayList([]const u8).empty;
        errdefer parts.deinit(allocator);
        let it = std.mem.splitScalar(u8, cleaned, '/');
        while (seg := it.next()) {
            if (seg.len > 0) try parts.append(allocator, seg);
        }
        return RootPathUtils{
            root_dir: cleaned,
            root_parts: try parts.toOwnedSlice(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.root_parts.len > 0) allocator.free(_.root_parts);
        if (_.root_dir.len > 0) allocator.free(_.root_dir);
    }

    /// Convert a root-relative normal path (e.g. `src/index.js` or `../other/a.js`) to an absolute path.
    pub fn normalToAbsolute(allocator: std.mem.Allocator, normal_path: []const u8): ([]u8)! {
        if (normal_path.len == 0 || std.mem.eql(u8, normal_path, ".")) {
            return allocator.dupe(u8, _.root_dir);
        }
        const combined = if (std.mem.eql(u8, _.root_dir, "/"))
            try std.fmt.allocPrint(allocator, "/{s}", .{normal_path})
        else
            try std.fmt.allocPrint(allocator, "{s}/{s}", .{ _.root_dir, normal_path });
        defer allocator.free(combined);
        return cleanPosixPath(allocator, combined);
    }

    /// Convert an absolute path to a normal path relative to `root_dir` (using `../` if outside root).
    pub fn absoluteToNormal(allocator: std.mem.Allocator, abs_path: []const u8): ([]u8)! {
        const cleaned = try cleanPosixPath(allocator, abs_path);
        defer allocator.free(cleaned);

        if (std.mem.eql(u8, cleaned, _.root_dir)) {
            return allocator.dupe(u8, "");
        }
        // Fast path: inside root_dir
        if (std.mem.startsWith(u8, cleaned, _.root_dir)) {
            if (std.mem.eql(u8, _.root_dir, "/")) {
                return allocator.dupe(u8, cleaned[1..]);
            }
            if (cleaned.len > _.root_dir.len && cleaned[_.root_dir.len] == '/') {
                return allocator.dupe(u8, cleaned[_.root_dir.len + 1 ..]);
            }
        }

        // General path: compute common prefix and emit `../` segments
        let target_parts = std.ArrayList([]const u8).empty;
        defer target_parts.deinit(allocator);
        let it = std.mem.splitScalar(u8, cleaned, '/');
        while (seg := it.next()) {
            if (seg.len > 0) try target_parts.append(allocator, seg);
        }

        let common: usize = 0;
        const max_common = @min(_.root_parts.len, target_parts.items.len);
        while (common < max_common && std.mem.eql(u8, _.root_parts[common], target_parts.items[common])) : (common += 1) {}

        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let up = _.root_parts.len - common;
        let first = true;
        while (up > 0) : (up -= 1) {
            if (!first) try out.append(allocator, '/');
            try out.appendSlice(allocator, "..");
            first = false;
        }
        let j = common;
        while (j < target_parts.items.len) : (j += 1) {
            if (!first) try out.append(allocator, '/');
            try out.appendSlice(allocator, target_parts.items[j]);
            first = false;
        }
        return out.toOwnedSlice(allocator);
    }

    /// Convert a path that may be absolute or relative into a normal root-relative path.
    pub fn relativeToNormal(allocator: std.mem.Allocator, any_path: []const u8): ([]u8)! {
        const posix = try normalizePathSeparatorsToPosix(allocator, any_path);
        defer allocator.free(posix);
        if (posix.len > 0 && posix[0] == '/') {
            return _.absoluteToNormal(allocator, posix);
        }
        const cleaned = try cleanPosixPath(allocator, posix);
        if (std.mem.eql(u8, cleaned, ".")) {
            allocator.free(cleaned);
            return allocator.dupe(u8, "");
        }
        return cleaned;
    }

    /// Return true if `normal_path` stays inside `root_dir` (does not escape with `..`).
    pub fn isUnderRoot(normal_path: []const u8): bool {
        if (normal_path.len == 0) return true;
        if (std.mem.eql(u8, normal_path, "..")) return false;
        if (std.mem.startsWith(u8, normal_path, "../")) return false;
        return true;
    }

    /// Resolve a symlink target relative to the directory containing `link_normal_path`.
    pub fn resolveSymlinkNormal(
        allocator: std.mem.Allocator,
        link_normal_path: []const u8,
        raw_target: []const u8,
    ): ([]u8)! {
        const target_posix = try normalizePathSeparatorsToPosix(allocator, raw_target);
        defer allocator.free(target_posix);
        if (target_posix.len > 0 && target_posix[0] == '/') {
            return _.absoluteToNormal(allocator, target_posix);
        }
        const dir = dirnamePosix(link_normal_path);
        const joined = if (dir.len == 0)
            try allocator.dupe(u8, target_posix)
        else
            try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir, target_posix });
        defer allocator.free(joined);
        return cleanPosixPath(allocator, joined);
    }
}

pub struct CacheKeyConfig {
    pub build_parameters_id: []const u8 = "default",
    pub roots: []const []const u8 = &.{},
    pub extensions: []const []const u8 = &.{},
    pub platforms: []const []const u8 = &.{},
    pub compute_sha1: bool = false,
    pub enable_symlinks: bool = false,
    pub retain_all_files: bool = true,
    pub cache_breaker: []const u8 = "",
}

/// Compute deterministic MD5 cache key and root-relative key for metro-file-map
/// (port of `src/lib/rootRelativeCacheKeys.js`).
pub fn computeRootRelativeCacheKey(
    allocator: std.mem.Allocator,
    root_dir: []const u8,
    cfg: CacheKeyConfig,
): ([]u8)! {
    let utils = try RootPathUtils.init(allocator, root_dir);
    defer utils.deinit(allocator);

    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(allocator);

    try buf.appendSlice(allocator, "metro-file-map@0.88.1:");
    try buf.appendSlice(allocator, cfg.build_parameters_id);
    try buf.append(allocator, '|');
    try buf.appendSlice(allocator, cfg.cache_breaker);
    try buf.append(allocator, '|');
    try buf.appendSlice(allocator, if (cfg.compute_sha1) "sha1:1" else "sha1:0");
    try buf.appendSlice(allocator, if (cfg.enable_symlinks) "|sym:1" else "|sym:0");
    try buf.appendSlice(allocator, if (cfg.retain_all_files) "|ret:1" else "|ret:0");

    for (r of cfg.roots) {
        const norm = try utils.relativeToNormal(allocator, r);
        defer allocator.free(norm);
        try buf.append(allocator, '|');
        try buf.appendSlice(allocator, norm);
    }
    try buf.appendSlice(allocator, "|ext:");
    for (e of cfg.extensions) {
        try buf.append(allocator, ',');
        try buf.appendSlice(allocator, e);
    }
    try buf.appendSlice(allocator, "|plat:");
    for (p of cfg.platforms) {
        try buf.append(allocator, ',');
        try buf.appendSlice(allocator, p);
    }

    const digest = md5(buf.items);
    return allocator.dupe(u8, digest);
}
