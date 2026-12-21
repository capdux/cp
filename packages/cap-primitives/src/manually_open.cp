// Manual component-by-component capability path resolver & symlink stack
// (mirrors src/fs/manually/open.rs, src/fs/manually/canonicalize.rs, src/fs/via_parent/open_parent.rs).
const std = @import("std");
import { ManagedVec } from "cap:col";

import { CapIoError } from "./errors.cp";
import { FollowSymlinks, OpenOptions } from "./fs_types.cp";
import {
    MAX_SYMLINK_EXPANSIONS,
    PathComponentIter,
    containsNullByte,
    hasTrailingSlash,
    isAbsolutePath,
    validateComponent,
} from "./path_sandbox.cp";

/// Entry in the pending component worklist during manual symlink-aware traversal.
pub struct TraversalFrame {
    allocator: std.mem.Allocator;
    segments: std.ArrayListUnmanaged([]u8);
    trailing_slash: bool;

    pub static fn init(allocator: std.mem.Allocator): TraversalFrame {
        return .{
            .allocator = allocator,
            .segments = .empty,
            .trailing_slash = false,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.segments.items.len) {
            unsafe { _.allocator.free(_.segments.items[i]); }
            i += 1;
        }
        _.segments.deinit(_.allocator);
    }

    pub fn pushSegment(*_, seg: []const u8): void! {
        const dup = try unsafe { _.allocator.dupe(u8, seg) };
        try _.segments.append(_.allocator, dup);
    }

    pub fn popSegment(*_): ([]u8)? {
        if (_.segments.items.len == 0) {
            return null;
        }
        return _.segments.pop();
    }

    pub fn len(): usize {
        return _.segments.items.len;
    }

    pub fn isEmpty(): bool {
        return _.segments.items.len == 0;
    }

    /// Join all resolved segments into a normalized relative path (`"."` when empty).
    pub fn toRelPath(allocator: std.mem.Allocator): ([]u8)! {
        if (_.segments.items.len == 0) {
            return unsafe { allocator.dupe(u8, ".") };
        }
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.segments.items.len) {
            if (i > 0) total += 1;
            total += _.segments.items[i].len;
            i += 1;
        }
        let out = try unsafe { allocator.alloc(u8, total) };
        let cur: usize = 0;
        let j: usize = 0;
        while (j < _.segments.items.len) {
            if (j > 0) {
                out[cur] = '/';
                cur += 1;
            }
            const seg = _.segments.items[j];
            @memcpy(out[cur..cur + seg.len], seg);
            cur += seg.len;
            j += 1;
        }
        return out;
    }
}

/// Step-by-step capability path resolution state machine matching `fs/manually/open.rs`.
/// Tracks:
/// - `resolved`: current stack of verified directory/file components beneath root
/// - `pending`: remaining components to process (stored in reverse order for O(1) pop)
/// - `symlink_count`: total symlink expansions performed so far (capped at `MAX_SYMLINK_EXPANSIONS`)
/// - `must_be_dir`: whether a trailing `/` requires the final entry to be a directory
pub struct ManualResolver {
    allocator: std.mem.Allocator;
    resolved: TraversalFrame;
    pending: std.ArrayListUnmanaged([]u8);
    symlink_count: u32;
    max_symlinks: u32;
    must_be_dir: bool;
    follow_final: FollowSymlinks;

    pub static fn init(
        allocator: std.mem.Allocator,
        rel_path: []const u8,
        follow_final: FollowSymlinks,
        max_symlinks: u32,
    ): ManualResolver! {
        if (containsNullByte(rel_path)) {
            return CapIoError.NullByteInPath;
        }
        if (rel_path.len == 0) {
            return CapIoError.InvalidInput;
        }
        if (isAbsolutePath(rel_path)) {
            return CapIoError.AbsolutePathNotAllowed;
        }

        let res = ManualResolver{
            .allocator = allocator,
            .resolved = TraversalFrame.init(allocator),
            .pending = .empty,
            .symlink_count = 0,
            .max_symlinks = if (max_symlinks == 0) MAX_SYMLINK_EXPANSIONS else max_symlinks,
            .must_be_dir = hasTrailingSlash(rel_path),
            .follow_final = follow_final,
        };
        errdefer res.deinit();

        try res.enqueuePath(rel_path);
        return res;
    }

    pub fn deinit(*_) {
        _.resolved.deinit();
        let i: usize = 0;
        while (i < _.pending.items.len) {
            unsafe { _.allocator.free(_.pending.items[i]); }
            i += 1;
        }
        _.pending.deinit(_.allocator);
    }

    /// Push all components of `sub_path` onto the front of the pending work queue.
    pub fn enqueuePath(*_, sub_path: []const u8): void! {
        if (containsNullByte(sub_path)) {
            return CapIoError.NullByteInPath;
        }
        if (isAbsolutePath(sub_path)) {
            return CapIoError.EscapeAttempt;
        }
        if (hasTrailingSlash(sub_path) && _.pending.items.len == 0) {
            _.must_be_dir = true;
        }

        let tmp = ManagedVec<[]const u8>.init(_.allocator);

        let iter = PathComponentIter.init(sub_path);
        while (comp := iter.next()) {
            switch (comp) {
                .root_dir => return CapIoError.EscapeAttempt,
                .cur_dir => {},
                .parent_dir => try tmp.push(".."),
                .normal => |seg| {
                    try validateComponent(seg);
                    try tmp.push(seg);
                },
            }
        }

        // Push in reverse so `pending.pop()` yields components in left-to-right order.
        let idx: usize = tmp.items.len;
        while (idx > 0) {
            idx -= 1;
            const dup = try unsafe { _.allocator.dupe(u8, tmp.items[idx]) };
            try _.pending.append(_.allocator, dup);
        }
    }

    /// Expand a symbolic link encountered at the current component.
    /// Rejects absolute targets (`EscapeAttempt`) and symlink loops (`SymlinkLoop`).
    pub fn expandSymlink(*_, target: []const u8): void! {
        _.symlink_count += 1;
        if (_.symlink_count > _.max_symlinks) {
            return CapIoError.SymlinkLoop;
        }
        if (containsNullByte(target)) {
            return CapIoError.NullByteInPath;
        }
        if (isAbsolutePath(target)) {
            return CapIoError.EscapeAttempt;
        }
        try _.enqueuePath(target);
    }

    /// Result of advancing the resolver by one lexical component.
    pub const StepResult = union(enum) {
        /// Inspect component `name` inside the current `resolved` directory.
        /// `is_final` is true when no more pending components remain.
        inspect: struct {
            name: []u8,
            is_final: bool,
            follow_symlink: bool,
        },
        /// Traversal finished; `resolved` holds the canonical relative path beneath root.
        done: void,
    };

    /// Pop and process the next pending component, handling `..` safely without escaping root.
    pub fn nextStep(*_): StepResult! {
        while (_.pending.items.len > 0) {
            const raw = _.pending.pop().?;
            if (std.mem.eql(u8, raw, "..")) {
                unsafe { _.allocator.free(raw); }
                if (prev := _.resolved.popSegment()) {
                    unsafe { _.allocator.free(prev); }
                    continue;
                }
                // Attempted to climb above capability root!
                return CapIoError.EscapeAttempt;
            }
            const is_final = _.pending.items.len == 0;
            const follow = !is_final || _.must_be_dir || _.follow_final.shouldFollow();
            return .{
                .inspect = .{
                    .name = raw,
                    .is_final = is_final,
                    .follow_symlink = follow,
                },
            };
        }
        return .done;
    }

    /// Commit a non-symlink component after the backend verified it exists (or is the final target).
    pub fn acceptComponent(*_, name: []u8): void! {
        try _.resolved.segments.append(_.allocator, name);
    }

    pub fn currentRelPath(allocator: std.mem.Allocator): ([]u8)! {
        return _.resolved.toRelPath(allocator);
    }

    pub fn depth(): usize {
        return _.resolved.len();
    }

    pub fn symlinkExpansions(): u32 {
        return _.symlink_count;
    }

    pub fn requiresDirectory(): bool {
        return _.must_be_dir;
    }
}

/// Parent/child target produced by `prepareParentOp` (mirrors `fs/via_parent/open_parent.rs`).
pub struct ParentOpTarget {
    allocator: std.mem.Allocator;
    parent_rel: []u8;
    basename: []u8;
    trailing_slash: bool;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.parent_rel); }
        unsafe { _.allocator.free(_.basename); }
    }

    pub fn parentRel(): []const u8 {
        return _.parent_rel;
    }

    pub fn baseName(): []const u8 {
        return _.basename;
    }
}

/// Prepare a `via_parent` operation (used by `createDir`, `removeDir`, `removeFile`, `rename`, `symlink`, `hardLink`).
/// Resolves all parent components lexically beneath root and isolates the final basename.
pub fn prepareParentOp(allocator: std.mem.Allocator, rel_path: []const u8): ParentOpTarget! {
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
        return CapIoError.InvalidInput;
    }

    const last = stack.pop().?;
    const basename = try unsafe { allocator.dupe(u8, last) };
    errdefer { unsafe { allocator.free(basename); } }

    if (stack.items.len == 0) {
        const dot = try unsafe { allocator.dupe(u8, ".") };
        return .{
            .allocator = allocator,
            .parent_rel = dot,
            .basename = basename,
            .trailing_slash = trailing,
        };
    }

    let total: usize = 0;
    let i: usize = 0;
    while (i < stack.items.len) {
        if (i > 0) total += 1;
        total += stack.items[i].len;
        i += 1;
    }

    let parent_buf = try unsafe { allocator.alloc(u8, total) };
    let cur: usize = 0;
    let j: usize = 0;
    while (j < stack.items.len) {
        if (j > 0) {
            parent_buf[cur] = '/';
            cur += 1;
        }
        const seg = stack.items[j];
        @memcpy(parent_buf[cur..cur + seg.len], seg);
        cur += seg.len;
        j += 1;
    }

    return .{
        .allocator = allocator,
        .parent_rel = parent_buf,
        .basename = basename,
        .trailing_slash = trailing,
    };
}

/// Check whether `OpenOptions` + `trailing_slash` require opening a directory.
pub fn effectiveDirRequired(opts: OpenOptions, trailing_slash: bool): bool {
    return opts.dir_required || trailing_slash;
}
