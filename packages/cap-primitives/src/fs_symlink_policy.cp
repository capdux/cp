// Symbolic link chain analysis, confinement validation, and relative target rewriting.
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { MAX_SYMLINK_EXPANSIONS, containsNullByte, isAbsolutePath } from "./path_sandbox.cp";
import { diffPathsAlloc, normalizeLexicalAlloc } from "./fs_utf8.cp";

/// Classification of a POSIX symlink target relative to its containing directory depth.
pub const SymlinkSafety = enum(u8) {
    safe_relative,
    escapes_root,
    absolute_target,
    invalid_null,
    empty_target,

    pub fn isAllowed(): bool {
        return _ == .safe_relative;
    }
};

/// Inspect whether a POSIX symlink target stays strictly beneath a capability root
/// when the symlink resides at directory depth `link_dir_depth` (0 = directly in root).
pub fn classifyPosixSymlinkTarget(target: []const u8, link_dir_depth: usize): SymlinkSafety {
    if (target.len == 0) return .empty_target;
    if (containsNullByte(target)) return .invalid_null;
    if (isAbsolutePath(target)) return .absolute_target;

    let depth: i64 = @intCast(link_dir_depth);
    let pos: usize = 0;
    while (pos < target.len) {
        while (pos < target.len && target[pos] == '/') {
            pos += 1;
        }
        if (pos >= target.len) break;
        const start = pos;
        while (pos < target.len && target[pos] != '/') {
            pos += 1;
        }
        const seg = target[start..pos];
        if (std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            depth -= 1;
            if (depth < 0) return .escapes_root;
            continue;
        }
        depth += 1;
    }
    return .safe_relative;
}

/// Convert a capability-relative destination path into a relative symlink target
/// starting from the directory containing `link_rel_path`.
pub fn makeRelativeSymlinkTargetAlloc(
    allocator: std.mem.Allocator,
    link_rel_path: []const u8,
    dest_rel_path: []const u8,
): ([]u8)! {
    if (isAbsolutePath(link_rel_path) || isAbsolutePath(dest_rel_path)) {
        return CapIoError.AbsolutePathNotAllowed;
    }
    const norm_link = try normalizeLexicalAlloc(allocator, link_rel_path);
    defer { unsafe { allocator.free(norm_link); } }
    const norm_dest = try normalizeLexicalAlloc(allocator, dest_rel_path);
    defer { unsafe { allocator.free(norm_dest); } }

    if (std.mem.startsWith(u8, norm_link, "..") || std.mem.startsWith(u8, norm_dest, "..")) {
        return CapIoError.EscapeAttempt;
    }

    const link_dir: []const u8 = if (slash := std.mem.lastIndexOfScalar(u8, norm_link, '/'))
        norm_link[0..slash]
    else
        ".";

    return diffPathsAlloc(allocator, link_dir, norm_dest);
}

/// Cycle detector tracking visited `(dev, ino)` pairs during symlink traversal.
pub struct SymlinkCycleDetector {
    allocator: std.mem.Allocator;
    visited_inodes: std.ArrayListUnmanaged(u64);
    max_hops: u32;

    pub static fn init(allocator: std.mem.Allocator, max_hops: u32): SymlinkCycleDetector {
        return .{
            .allocator = allocator,
            .visited_inodes = .empty,
            .max_hops = if (max_hops == 0) MAX_SYMLINK_EXPANSIONS else max_hops,
        };
    }

    pub fn deinit(*_) {
        _.visited_inodes.deinit(_.allocator);
    }

    pub fn visit(*_, inode: u64): void! {
        if (_.visited_inodes.items.len >= @as(usize, _.max_hops)) {
            return CapIoError.SymlinkLoop;
        }
        let i: usize = 0;
        while (i < _.visited_inodes.items.len) {
            if (_.visited_inodes.items[i] == inode) {
                return CapIoError.SymlinkLoop;
            }
            i += 1;
        }
        try _.visited_inodes.append(_.allocator, inode);
    }

    pub fn hopCount(): usize {
        return _.visited_inodes.items.len;
    }

    pub fn reset(*_) {
        _.visited_inodes.clearRetainingCapacity();
    }
}
