// Capability-based path normalization, component parsing, and sandbox confinement (mirrors fs/manually/).
const std = @import("std");
import { ManagedVec } from "cap:col";

import { CapIoError } from "./errors.cp";

/// Maximum symlink expansions allowed before returning `SymlinkLoop` (mirrors POSIX SYMLOOP_MAX / MAXSYMLINKS).
pub const MAX_SYMLINK_EXPANSIONS: u32 = 40;

/// Single lexical component of a POSIX/capability path.
pub const PathComponent = union(enum) {
    /// Leading root directory `/` (forbidden in capability-relative paths).
    root_dir: void,
    /// Current directory `.`.
    cur_dir: void,
    /// Parent directory `..`.
    parent_dir: void,
    /// Normal filename segment.
    normal: []const u8,

    pub fn isRoot(): bool {
        return switch (_) {
            .root_dir => true,
            else => false,
        };
    }

    pub fn isParent(): bool {
        return switch (_) {
            .parent_dir => true,
            else => false,
        };
    }

    pub fn isCur(): bool {
        return switch (_) {
            .cur_dir => true,
            else => false,
        };
    }

    pub fn asNormal(): ([]const u8)? {
        return switch (_) {
            .normal => |s| s,
            else => null,
        };
    }
};

/// Zero-allocation lexical path component iterator.
pub struct PathComponentIter {
    path: []const u8;
    pos: usize = 0;
    emitted_root: bool = false;

    pub static fn init(path: []const u8): PathComponentIter {
        return .{
            .path = path,
            .pos = 0,
            .emitted_root = false,
        };
    }

    pub fn next(*_): PathComponent? {
        if (!_.emitted_root && _.pos == 0 && _.path.len > 0 && _.path[0] == '/') {
            _.emitted_root = true;
            while (_.pos < _.path.len && _.path[_.pos] == '/') {
                _.pos += 1;
            }
            return .root_dir;
        }
        _.emitted_root = true;

        while (_.pos < _.path.len && _.path[_.pos] == '/') {
            _.pos += 1;
        }
        if (_.pos >= _.path.len) {
            return null;
        }

        const start = _.pos;
        while (_.pos < _.path.len && _.path[_.pos] != '/') {
            _.pos += 1;
        }
        const seg = _.path[start.._.pos];
        if (std.mem.eql(u8, seg, ".")) {
            return .cur_dir;
        }
        if (std.mem.eql(u8, seg, "..")) {
            return .parent_dir;
        }
        return .{ .normal = seg };
    }
}

/// Returns true if `path` contains an embedded NUL byte (`\0`).
pub fn containsNullByte(path: []const u8): bool {
    return std.mem.indexOfScalar(u8, path, 0) != null;
}

/// Returns true if `path` starts with `/` (POSIX absolute path).
pub fn isAbsolutePath(path: []const u8): bool {
    return path.len > 0 && path[0] == '/';
}

/// Returns true if `path` ends with a trailing directory separator `/`.
pub fn hasTrailingSlash(path: []const u8): bool {
    return path.len > 0 && path[path.len - 1] == '/';
}

/// Validate a single path component for embedded NUL bytes or slashes.
pub fn validateComponent(seg: []const u8): void! {
    if (seg.len == 0) {
        return CapIoError.InvalidInput;
    }
    if (containsNullByte(seg)) {
        return CapIoError.NullByteInPath;
    }
    if (std.mem.indexOfScalar(u8, seg, '/') != null) {
        return CapIoError.InvalidInput;
    }
}

/// Result of lexically resolving a relative path beneath a capability root.
pub struct ResolvedRelPath {
    allocator: std.mem.Allocator;
    /// Normalized relative path (no leading `/`, no `..` escaping root; `"."` for root itself).
    normalized: []u8;
    /// Whether the original path had a trailing slash (requiring the target to be a directory).
    trailing_slash: bool;
    /// Depth beneath the capability root (0 for `"."`).
    depth: usize;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.normalized); }
    }

    pub fn asSlice(): []const u8 {
        return _.normalized;
    }

    pub fn isRoot(): bool {
        return _.depth == 0;
    }

    pub fn requiresDir(): bool {
        return _.trailing_slash;
    }
}

/// Lexically resolve `rel_path` strictly beneath a capability root directory.
/// Rejects:
/// - Embedded NUL bytes (`NullByteInPath`)
/// - Absolute paths starting with `/` (`AbsolutePathNotAllowed`)
/// - Any `..` traversal that would climb above the capability root (`EscapeAttempt`)
pub fn resolveBeneathLexical(allocator: std.mem.Allocator, rel_path: []const u8): ResolvedRelPath! {
    if (containsNullByte(rel_path)) {
        return CapIoError.NullByteInPath;
    }
    if (rel_path.len == 0) {
        return CapIoError.InvalidInput;
    }
    if (isAbsolutePath(rel_path)) {
        return CapIoError.AbsolutePathNotAllowed;
    }

    const trailing = hasTrailingSlash(rel_path);
    let stack = ManagedVec<[]const u8>.init(allocator);

    let iter = PathComponentIter.init(rel_path);
    while (comp := iter.next()) {
        switch (comp) {
            .root_dir => return CapIoError.AbsolutePathNotAllowed,
            .cur_dir => {},
            .parent_dir => {
                if (stack.items.len == 0) {
                    return CapIoError.EscapeAttempt;
                }
                * = stack.pop();
            },
            .normal => |seg| {
                try validateComponent(seg);
                try stack.push(seg);
            },
        }
    }

    if (stack.items.len == 0) {
        const dot = try unsafe { allocator.dupe(u8, ".") };
        return .{
            .allocator = allocator,
            .normalized = dot,
            .trailing_slash = trailing,
            .depth = 0,
        };
    }

    let total_len: usize = 0;
    let i: usize = 0;
    while (i < stack.items.len) {
        if (i > 0) total_len += 1;
        total_len += stack.items[i].len;
        i += 1;
    }

    let out = try unsafe { allocator.alloc(u8, total_len) };
    let cursor: usize = 0;
    let j: usize = 0;
    while (j < stack.items.len) {
        if (j > 0) {
            out[cursor] = '/';
            cursor += 1;
        }
        const seg = stack.items[j];
        @memcpy(out[cursor..cursor + seg.len], seg);
        cursor += seg.len;
        j += 1;
    }

    return .{
        .allocator = allocator,
        .normalized = out,
        .trailing_slash = trailing,
        .depth = stack.items.len,
    };
}

/// Split a normalized relative path into `(parent, basename)` (mirrors `fs/via_parent.rs`).
pub struct ParentSplit {
    parent: []const u8;
    basename: []const u8;
}

/// Split a relative path into its parent directory and final filename component.
/// Returns `InvalidInput` if the path is empty, `"."`, or ends with `".."`.
pub fn splitParent(norm_rel: []const u8): ParentSplit! {
    if (norm_rel.len == 0 || std.mem.eql(u8, norm_rel, ".")) {
        return CapIoError.InvalidInput;
    }
    let trimmed = norm_rel;
    while (trimmed.len > 1 && trimmed[trimmed.len - 1] == '/') {
        trimmed = trimmed[0..trimmed.len - 1];
    }
    if (trimmed.len == 0 || std.mem.eql(u8, trimmed, ".") || std.mem.eql(u8, trimmed, "..")) {
        return CapIoError.InvalidInput;
    }

    if (slash := std.mem.lastIndexOfScalar(u8, trimmed, '/')) {
        const base = trimmed[slash + 1..];
        if (base.len == 0 || std.mem.eql(u8, base, ".") || std.mem.eql(u8, base, "..")) {
            return CapIoError.InvalidInput;
        }
        return .{
            .parent = trimmed[0..slash],
            .basename = base,
        };
    }

    return .{
        .parent = ".",
        .basename = trimmed,
    };
}

/// Join a capability root absolute path with a validated relative path.
pub fn joinRootAndRel(allocator: std.mem.Allocator, root_path: []const u8, rel_path: []const u8): ([]u8)! {
    let resolved = try resolveBeneathLexical(allocator, rel_path);
    defer resolved.deinit();

    let clean_root = root_path;
    while (clean_root.len > 1 && clean_root[clean_root.len - 1] == '/') {
        clean_root = clean_root[0..clean_root.len - 1];
    }

    if (resolved.isRoot()) {
        return unsafe { allocator.dupe(u8, clean_root) };
    }

    if (std.mem.eql(u8, clean_root, "/")) {
        return std.fmt.allocPrint(allocator, "/{s}", .{resolved.asSlice()});
    }
    return std.fmt.allocPrint(allocator, "{s}/{s}", .{ clean_root, resolved.asSlice() });
}

/// Resolve a symlink target relative to the directory containing the symlink, strictly confined beneath root.
/// `current_dir_rel` is the normalized relative directory containing the symlink (`"."` for root).
/// `link_target` is the raw target string returned by `readlink`.
pub fn resolveSymlinkTargetBeneath(
    allocator: std.mem.Allocator,
    current_dir_rel: []const u8,
    link_target: []const u8,
): ResolvedRelPath! {
    if (containsNullByte(link_target)) {
        return CapIoError.NullByteInPath;
    }
    if (isAbsolutePath(link_target)) {
        // Absolute symlinks escape capability confinement!
        return CapIoError.EscapeAttempt;
    }
    if (std.mem.eql(u8, current_dir_rel, ".") || current_dir_rel.len == 0) {
        return resolveBeneathLexical(allocator, link_target);
    }
    const combined = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ current_dir_rel, link_target });
    defer { unsafe { allocator.free(combined); } }
    return resolveBeneathLexical(allocator, combined);
}

/// Verify whether `candidate_abs` is strictly within or equal to `root_abs` (both canonicalized absolute paths).
pub fn isPathBeneathRoot(root_abs: []const u8, candidate_abs: []const u8): bool {
    let root = root_abs;
    while (root.len > 1 && root[root.len - 1] == '/') {
        root = root[0..root.len - 1];
    }
    let cand = candidate_abs;
    while (cand.len > 1 && cand[cand.len - 1] == '/') {
        cand = cand[0..cand.len - 1];
    }

    if (std.mem.eql(u8, root, "/")) {
        return cand.len > 0 && cand[0] == '/';
    }
    if (!std.mem.startsWith(u8, cand, root)) {
        return false;
    }
    if (cand.len == root.len) {
        return true;
    }
    return cand[root.len] == '/';
}

/// Strip `root_abs` prefix from `candidate_abs`, returning a relative path (or `"."` if equal).
pub fn stripRootPrefix(allocator: std.mem.Allocator, root_abs: []const u8, candidate_abs: []const u8): ([]u8)! {
    if (!isPathBeneathRoot(root_abs, candidate_abs)) {
        return CapIoError.EscapeAttempt;
    }
    let root = root_abs;
    while (root.len > 1 && root[root.len - 1] == '/') {
        root = root[0..root.len - 1];
    }
    let cand = candidate_abs;
    while (cand.len > 1 && cand[cand.len - 1] == '/') {
        cand = cand[0..cand.len - 1];
    }
    if (cand.len == root.len) {
        return unsafe { allocator.dupe(u8, ".") };
    }
    if (std.mem.eql(u8, root, "/")) {
        return unsafe { allocator.dupe(u8, cand[1..]) };
    }
    return unsafe { allocator.dupe(u8, cand[root.len + 1..]) };
}

/// Compute the file extension of a path (excluding the leading `.`), or null if none.
pub fn pathExtension(path: []const u8): ([]const u8)? {
    const slash = std.mem.lastIndexOfScalar(u8, path, '/');
    const name = if (s := slash) path[s + 1..] else path;
    if (name.len == 0) return null;
    const dot = std.mem.lastIndexOfScalar(u8, name, '.') orelse return null;
    if (dot == 0 || dot + 1 >= name.len) return null;
    return name[dot + 1..];
}

/// Return the filename component of a path, or null if it ends in `/` or `..`.
pub fn pathFileName(path: []const u8): ([]const u8)? {
    let trimmed = path;
    while (trimmed.len > 1 && trimmed[trimmed.len - 1] == '/') {
        trimmed = trimmed[0..trimmed.len - 1];
    }
    if (trimmed.len == 0 || std.mem.eql(u8, trimmed, "/") || std.mem.eql(u8, trimmed, ".")) {
        return null;
    }
    const slash = std.mem.lastIndexOfScalar(u8, trimmed, '/');
    const name = if (s := slash) trimmed[s + 1..] else trimmed;
    if (name.len == 0 || std.mem.eql(u8, name, "..")) {
        return null;
    }
    return name;
}
