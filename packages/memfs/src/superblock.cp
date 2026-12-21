// packages/memfs/src/superblock.cp
// Core in-memory POSIX filesystem Superblock: inode table, link tree, FD table, symlink resolution, and event emission
// Migrated from @jsonjoy.com/fs-core/lib/Superblock.js

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import {
    S_IFMT,
    S_IFREG,
    S_IFDIR,
    S_IFLNK,
    O_RDONLY,
    O_WRONLY,
    O_RDWR,
    O_CREAT,
    O_EXCL,
    O_TRUNC,
    O_APPEND,
    O_DIRECTORY,
    O_NOFOLLOW,
    MAX_SYMLINK_HOPS,
    DEFAULT_FILE_MODE,
    DEFAULT_DIR_MODE,
    DEFAULT_UMASK,
    DEFAULT_MAX_FILES,
    DEFAULT_FD_START,
    DEFAULT_EPOCH_MS,
    flagsCanRead,
    flagsCanWrite,
    flagsHasCreate,
    flagsHasExcl,
    flagsHasTrunc,
    flagsHasAppend,
    flagsHasDirectory,
    flagsHasNoFollow,
} from "./constants.cp";
import { FsError, ErrorCode, SystemErrorInfo } from "./errors.cp";
import {
    isAbsolute,
    validatePath,
    endsWithSep,
    normalizePath,
    resolvePath,
    dirname,
    basename,
    splitSteps,
    joinPaths,
} from "./path_util.cp";
import { Node } from "./node.cp";
import { Link } from "./link.cp";
import { File } from "./fd.cp";
import { FsEventType, EventBus } from "./events.cp";

/// Configuration options for creating a Superblock
pub struct SuperblockOptions {
    pub cwd: []const u8 = "/",
    pub uid: u32 = 0,
    pub gid: u32 = 0,
    pub umask: u32 = DEFAULT_UMASK,
    pub max_files: usize = DEFAULT_MAX_FILES,
    pub initial_clock_ms: i64 = DEFAULT_EPOCH_MS,
}

/// Core virtual filesystem superblock managing all inodes, directory links, file descriptors, and change events
pub struct Superblock {
    pub alloc: std.mem.Allocator,
    pub cwd: []u8,
    pub uid: u32,
    pub gid: u32,
    pub umask: u32,
    pub next_ino: u64,
    pub next_link_id: u64,
    pub next_fd: i32,
    pub max_files: usize,
    pub open_files: usize,
    pub root_link_id: u64,
    pub inodes: std.AutoHashMapUnmanaged(u64, Node),
    pub released_inos: std.ArrayListUnmanaged(u64),
    pub links: std.AutoHashMapUnmanaged(u64, Link),
    pub fds: std.AutoHashMapUnmanaged(i32, File),
    pub released_fds: std.ArrayListUnmanaged(i32),
    pub events: EventBus,
    pub last_error: SystemErrorInfo?,
    pub clock_ms: i64,
    pub clock_override: i64?,

    /// Initialize a new empty Superblock with root directory "/"
    pub static fn init(alloc: std.mem.Allocator, opts: SuperblockOptions): Superblock! {
        const norm_cwd = try normalizePath(alloc, if (opts.cwd.len == 0) "/" else opts.cwd);
        errdefer { unsafe { alloc.free(norm_cwd); } }

        let sb = Superblock{
            .alloc = alloc,
            .cwd = norm_cwd,
            .uid = opts.uid,
            .gid = opts.gid,
            .umask = opts.umask,
            .next_ino = 1,
            .next_link_id = 1,
            .next_fd = DEFAULT_FD_START,
            .max_files = if (opts.max_files == 0) DEFAULT_MAX_FILES else opts.max_files,
            .open_files = 0,
            .root_link_id = 0,
            .inodes = std.AutoHashMapUnmanaged(u64, Node).empty,
            .released_inos = std.ArrayListUnmanaged(u64).empty,
            .links = std.AutoHashMapUnmanaged(u64, Link).empty,
            .fds = std.AutoHashMapUnmanaged(i32, File).empty,
            .released_fds = std.ArrayListUnmanaged(i32).empty,
            .events = EventBus.init(4096),
            .last_error = null,
            .clock_ms = opts.initial_clock_ms,
            .clock_override = null,
        };
        try sb.initRoot();
        return sb;
    }

    /// Initialize with default options (cwd = "/", uid = 0, gid = 0)
    pub static fn initDefault(alloc: std.mem.Allocator): Superblock! {
        return Superblock.init(alloc, .{});
    }

    fn initRoot(*_): void! {
        const now = _.nowMs();
        const root_ino = try _.createNode(S_IFDIR | DEFAULT_DIR_MODE);
        // Root directory has "." and ".." pointing to itself (nlink = 2)
        if (root_node := _.inodes.getPtr(root_ino)) {
            root_node.nlink = 2;
            root_node.atime_ms = now;
            root_node.mtime_ms = now;
            root_node.ctime_ms = now;
            root_node.btime_ms = now;
        }
        const lid = _.next_link_id;
        _.next_link_id += 1;
        const root_link = try Link.initRoot(_.alloc, lid, root_ino);
        try _.links.put(_.alloc, lid, root_link);
        _.root_link_id = lid;
    }

    /// Free all resources owned by this Superblock
    pub fn deinit(*_) {
        _.clearAllInternal();
        _.inodes.deinit(_.alloc);
        _.released_inos.deinit(_.alloc);
        _.links.deinit(_.alloc);
        _.fds.deinit(_.alloc);
        _.released_fds.deinit(_.alloc);
        _.events.deinit(_.alloc);
        if (err_info := _.last_error) {
            let mut_err = err_info;
            mut_err.deinit(_.alloc);
            _.last_error = null;
        }
        unsafe { _.alloc.free(_.cwd); }
        _.cwd = &.{};
    }

    fn clearAllInternal(*_) {
        let fd_it = _.fds.valueIterator();
        while (f := fd_it.next()) {
            f.deinit(_.alloc);
        }
        _.fds.clearRetainingCapacity();
        _.released_fds.clearRetainingCapacity();
        _.open_files = 0;

        let link_it = _.links.valueIterator();
        while (l := link_it.next()) {
            l.deinit(_.alloc);
        }
        _.links.clearRetainingCapacity();

        let node_it = _.inodes.valueIterator();
        while (n := node_it.next()) {
            n.deinit(_.alloc);
        }
        _.inodes.clearRetainingCapacity();
        _.released_inos.clearRetainingCapacity();
    }

    /// Reset the entire filesystem back to a fresh empty root "/"
    pub fn reset(*_): void! {
        _.clearAllInternal();
        _.events.clear(_.alloc);
        _.next_ino = 1;
        _.next_link_id = 1;
        _.next_fd = DEFAULT_FD_START;
        _.root_link_id = 0;
        try _.initRoot();
    }

    // --- Clock & time helpers ---

    /// Return current virtual timestamp in milliseconds (monotonically advances by 1ms on each call unless overridden)
    pub fn nowMs(*_): i64 {
        if (ov := _.clock_override) {
            return ov;
        }
        const cur = _.clock_ms;
        _.clock_ms += 1;
        return cur;
    }

    pub fn setClockOverride(*_, ms: i64?) {
        _.clock_override = ms;
    }

    pub fn advanceClockMs(*_, delta_ms: i64) {
        _.clock_ms += delta_ms;
    }

    // --- Working directory & process credentials ---

    pub fn getCwd(): []const u8 {
        return _.cwd;
    }

    pub fn setCwd(*_, new_cwd: []const u8): void! {
        const resolved = try resolvePath(_.alloc, _.cwd, new_cwd);
        unsafe { _.alloc.free(_.cwd); }
        _.cwd = resolved;
    }

    /// Resolve a user path (relative or absolute) against this Superblock's cwd
    pub fn resolveUserPath(path: []const u8): ([]u8)! {
        return resolvePath(_.alloc, _.cwd, path);
    }

    // --- Error diagnostics recording ---

    pub fn recordError(
        *_,
        code: ErrorCode,
        syscall: []const u8,
        path: []const u8,
        dest: []const u8,
    ): FsError {
        if (old := _.last_error) {
            let mut_old = old;
            mut_old.deinit(_.alloc);
            _.last_error = null;
        }
        if (info := SystemErrorInfo.init(_.alloc, code, syscall, path, dest) catch null) {
            _.last_error = info;
        }
        return code.toFsError();
    }

    pub fn getLastError(*_): (&SystemErrorInfo)? {
        if (_.last_error != null) {
            return &_.last_error.?;
        }
        return null;
    }

    // --- Inode management ---

    pub fn allocIno(*_): u64 {
        if (_.released_inos.items.len > 0) {
            return _.released_inos.pop().?;
        }
        const ino = _.next_ino;
        _.next_ino += 1;
        return ino;
    }

    pub fn createNode(*_, mode: u32): u64! {
        const ino = _.allocIno();
        const now = _.nowMs();
        const node = Node.init(ino, mode, _.uid, _.gid, now);
        try _.inodes.put(_.alloc, ino, node);
        return ino;
    }

    pub fn createSymlinkNode(*_, target: []const u8): u64! {
        const ino = _.allocIno();
        const now = _.nowMs();
        const node = try Node.initSymlink(_.alloc, ino, target, _.uid, _.gid, now);
        try _.inodes.put(_.alloc, ino, node);
        return ino;
    }

    pub fn getNode(ino: u64): (&Node)? {
        return _.inodes.getPtr(ino);
    }

    pub fn getNodeMut(*_, ino: u64): (*Node)? {
        return _.inodes.getPtr(ino);
    }

    /// Check if any open file descriptor currently references `ino`
    pub fn hasOpenFdForIno(ino: u64): bool {
        let it = _.fds.valueIterator();
        while (f := it.next()) {
            if (!f.closed && f.node_ino == ino) {
                return true;
            }
        }
        return false;
    }

    /// Delete an inode if its nlink has reached 0 and no open FDs reference it
    pub fn tryReclaimNode(*_, ino: u64) {
        if (node := _.inodes.getPtr(ino)) {
            if (node.nlink > 0) return;
            if (_.hasOpenFdForIno(ino)) {
                node.is_deleted = true;
                return;
            }
        } else {
            return;
        }
        if (kv := _.inodes.fetchRemove(ino)) {
            let removed = kv.value;
            removed.deinit(_.alloc);
            _.released_inos.append(_.alloc, ino) catch {};
        }
    }

    // --- Link tree management ---

    pub fn getLink(link_id: u64): (&Link)? {
        return _.links.getPtr(link_id);
    }

    pub fn getLinkMut(*_, link_id: u64): (*Link)? {
        return _.links.getPtr(link_id);
    }

    /// Create a new child Link under `parent_link_id` pointing to `node_ino`
    pub fn createChildLink(
        *_,
        parent_link_id: u64,
        name: []const u8,
        node_ino: u64,
    ): u64! {
        const now = _.nowMs();
        // Copy parent steps slice before mutating links map
        let parent_steps_copy = ManagedVec<[]u8>.init(_.alloc);
        defer {
            for (i of 0..parent_steps_copy.items.len) {
                unsafe { _.alloc.free(parent_steps_copy.items[i]); }
            }
            parent_steps_copy.deinit();
        }
        let parent_ino: u64 = 0;
        if (parent := _.links.getPtr(parent_link_id)) {
            parent_ino = parent.node_ino;
            for (i of 0..parent.steps.items.len) {
                try parent_steps_copy.push(try unsafe { _.alloc.dupe(u8, parent.steps.items[i]) });
            }
        } else {
            return FsError.ENOENT;
        }

        const child_id = _.next_link_id;
        _.next_link_id += 1;

        const child_link = try Link.initChild(
            _.alloc,
            child_id,
            parent_link_id,
            parent_steps_copy.items,
            name,
            node_ino,
        );
        try _.links.put(_.alloc, child_id, child_link);

        // Attach to parent directory
        if (parent := _.links.getPtr(parent_link_id)) {
            try parent.setChild(_.alloc, name, child_id);
        }

        // Update directory nlink semantics: a directory child adds ".." referencing parent
        const is_dir = if (cn := _.inodes.getPtr(node_ino)) cn.isDirectory() else false;
        if (is_dir) {
            if (cn := _.inodes.getPtr(node_ino)) {
                // New directory gets "." (nlink starts at 1, becomes 2)
                if (cn.nlink < 2) cn.nlink = 2;
            }
            if (pn := _.inodes.getPtr(parent_ino)) {
                pn.incNlink(now);
            }
        }
        if (pn := _.inodes.getPtr(parent_ino)) {
            pn.touchMtime(now);
        }

        return child_id;
    }

    /// Detach a Link from its parent directory and remove it from the links table.
    /// Decrements nlink on the target inode (and parent inode if directory) and reclaims if unreferenced.
    pub fn detachAndDeleteLink(*_, link_id: u64): void! {
        if (link_id == _.root_link_id) {
            return FsError.EBUSY;
        }
        const now = _.nowMs();
        let parent_id_opt: u64? = null;
        let child_name_opt: ([]u8)? = null;
        let target_ino: u64 = 0;

        if (link := _.links.getPtr(link_id)) {
            parent_id_opt = link.parent_id;
            child_name_opt = try unsafe { _.alloc.dupe(u8, link.name) };
            target_ino = link.node_ino;
        } else {
            return FsError.ENOENT;
        }
        const child_name = child_name_opt.?;
        defer { unsafe { _.alloc.free(child_name); } }

        const is_dir = if (tn := _.inodes.getPtr(target_ino)) tn.isDirectory() else false;

        if (pid := parent_id_opt) {
            if (parent := _.links.getPtr(pid)) {
                * = parent.removeChild(_.alloc, child_name);
                if (pn := _.inodes.getPtr(parent.node_ino)) {
                    if (is_dir) {
                        pn.decNlink(now);
                    }
                    pn.touchMtime(now);
                }
            }
        }

        if (kv := _.links.fetchRemove(link_id)) {
            let removed = kv.value;
            removed.deinit(_.alloc);
        }

        if (tn := _.inodes.getPtr(target_ino)) {
            if (is_dir) {
                // Remove both "." and parent's link
                tn.nlink = 0;
            } else {
                tn.decNlink(now);
            }
        }
        _.tryReclaimNode(target_ino);
    }

    /// Recursively rebuild cached `steps` for a Link and all its descendants (used after rename)
    pub fn syncSubtreeSteps(*_, link_id: u64): void! {
        let child_ids = ManagedVec<u64>.init(_.alloc);

        let cur_steps_copy = ManagedVec<[]u8>.init(_.alloc);
        defer {
            for (i of 0..cur_steps_copy.items.len) {
                unsafe { _.alloc.free(cur_steps_copy.items[i]); }
            }
            cur_steps_copy.deinit();
        }

        if (link := _.links.getPtr(link_id)) {
            for (i of 0..link.steps.items.len) {
                try cur_steps_copy.push(try unsafe { _.alloc.dupe(u8, link.steps.items[i]) });
            }
            let it = link.children.valueIterator();
            while (cid := it.next()) {
                try child_ids.push(cid.*);
            }
        } else {
            return;
        }

        for (i of 0..child_ids.items.len) {
            const cid = child_ids.items[i];
            if (child := _.links.getPtr(cid)) {
                const name_copy = try unsafe { _.alloc.dupe(u8, child.name) };
                defer { unsafe { _.alloc.free(name_copy); } }
                try child.rebuildSteps(_.alloc, cur_steps_copy.items, name_copy);
            }
            try _.syncSubtreeSteps(cid);
        }
    }

    // --- Path & symlink resolution ---

    /// Resolve a path to a Link ID, following all symlinks (including the final component if `follow_last` is true).
    /// Enforces `MAX_SYMLINK_HOPS` (40) and returns `FsError.ELOOP` on cycles.
    /// Returns `FsError.ENOTDIR` if an intermediate component is not a directory, or `FsError.ENOENT` if missing.
    pub fn resolveLinkId(
        *_,
        raw_path: []const u8,
        follow_last: bool,
        syscall: []const u8,
    ): u64! {
        try validatePath(raw_path);
        if (raw_path.len == 0) {
            return _.recordError(ErrorCode.ENOENT, syscall, raw_path, "");
        }
        const must_be_dir = endsWithSep(raw_path);
        const abs_path = try resolvePath(_.alloc, _.cwd, raw_path);
        defer { unsafe { _.alloc.free(abs_path); } }

        const link_id = try _.walkPathSteps(abs_path, follow_last || must_be_dir, 0, syscall);
        if (must_be_dir) {
            if (link := _.links.getPtr(link_id)) {
                if (node := _.inodes.getPtr(link.node_ino)) {
                    if (!node.isDirectory()) {
                        return _.recordError(ErrorCode.ENOTDIR, syscall, raw_path, "");
                    }
                }
            }
        }
        return link_id;
    }

    fn walkPathSteps(
        *_,
        abs_path: []const u8,
        follow_last: bool,
        hops: usize,
        syscall: []const u8,
    ): u64! {
        if (hops > MAX_SYMLINK_HOPS) {
            return _.recordError(ErrorCode.ELOOP, syscall, abs_path, "");
        }
        let steps = try splitSteps(_.alloc, abs_path);
        defer steps.deinit(_.alloc);

        let cur_id = _.root_link_id;
        for (idx of 0..steps.items.len) {
            const seg = steps.items[idx];
            const is_last = idx + 1 == steps.items.len;

            // Current link must be a directory to traverse into `seg`
            const cur_link = _.links.getPtr(cur_id) ??
                return _.recordError(ErrorCode.ENOENT, syscall, abs_path, "");
            const cur_node = _.inodes.getPtr(cur_link.node_ino) ??
                return _.recordError(ErrorCode.ENOENT, syscall, abs_path, "");
            if (!cur_node.isDirectory()) {
                return _.recordError(ErrorCode.ENOTDIR, syscall, abs_path, "");
            }

            const next_id = cur_link.getChildId(seg) ??
                return _.recordError(ErrorCode.ENOENT, syscall, abs_path, "");

            const next_link = _.links.getPtr(next_id) ??
                return _.recordError(ErrorCode.ENOENT, syscall, abs_path, "");
            const next_node = _.inodes.getPtr(next_link.node_ino) ??
                return _.recordError(ErrorCode.ENOENT, syscall, abs_path, "");

            if (next_node.isSymlink() && (!is_last || follow_last)) {
                const target = next_node.getSymlink() ??
                    return _.recordError(ErrorCode.ENOENT, syscall, abs_path, "");

                // Resolve symlink target relative to the directory containing the symlink
                const parent_path = try cur_link.getPath(_.alloc);
                defer { unsafe { _.alloc.free(parent_path); } }

                let resolved_target = if (isAbsolute(target))
                    try normalizePath(_.alloc, target)
                else
                    try joinPaths(_.alloc, parent_path, target);
                defer { unsafe { _.alloc.free(resolved_target); } }

                if (is_last) {
                    return _.walkPathSteps(resolved_target, follow_last, hops + 1, syscall);
                }

                // Append remaining unconsumed path steps after the symlink
                let combined = OwnedBytes.init(_.alloc);
                try combined.appendSlice(resolved_target);
                for (rem of (idx + 1)..steps.items.len) {
                    if (combined.items.len == 0 || combined.items[combined.items.len - 1] != '/') {
                        try combined.appendByte('/');
                    }
                    try combined.appendSlice(steps.items[rem]);
                }
                const next_abs = try normalizePath(_.alloc, combined.items);
                defer { unsafe { _.alloc.free(next_abs); } }
                return _.walkPathSteps(next_abs, follow_last, hops + 1, syscall);
            }

            cur_id = next_id;
        }
        return cur_id;
    }

    /// Resolve the parent directory Link ID and base filename for a target path.
    /// Follows symlinks along the parent path, does NOT follow the final component.
    pub fn resolveParentAndBase(
        *_,
        raw_path: []const u8,
        syscall: []const u8,
    ): ParentResolution! {
        try validatePath(raw_path);
        if (raw_path.len == 0) {
            return _.recordError(ErrorCode.ENOENT, syscall, raw_path, "");
        }
        const abs_path = try resolvePath(_.alloc, _.cwd, raw_path);
        defer { unsafe { _.alloc.free(abs_path); } }

        if (std.mem.eql(u8, abs_path, "/")) {
            return ParentResolution{
                .parent_link_id = _.root_link_id,
                .base_name = try unsafe { _.alloc.dupe(u8, "") },
                .is_root = true,
            };
        }

        const dir_part = dirname(abs_path);
        const base_part = basename(abs_path);
        const parent_id = try _.walkPathSteps(dir_part, true, 0, syscall);

        const parent_link = _.links.getPtr(parent_id) ??
            return _.recordError(ErrorCode.ENOENT, syscall, raw_path, "");
        const parent_node = _.inodes.getPtr(parent_link.node_ino) ??
            return _.recordError(ErrorCode.ENOENT, syscall, raw_path, "");
        if (!parent_node.isDirectory()) {
            return _.recordError(ErrorCode.ENOTDIR, syscall, raw_path, "");
        }

        return ParentResolution{
            .parent_link_id = parent_id,
            .base_name = try unsafe { _.alloc.dupe(u8, base_part) },
            .is_root = false,
        };
    }

    // --- Event emission ---

    pub fn emitEvent(*_, kind: FsEventType, link_id: u64) {
        if (link := _.links.getPtr(link_id)) {
            const full_path = link.getPath(_.alloc) catch return;
            defer { unsafe { _.alloc.free(full_path); } }
            const now = _.nowMs();
            _.events.emit(_.alloc, kind, full_path, link.name, link.node_ino, now) catch {};
        }
    }

    pub fn emitPathEvent(*_, kind: FsEventType, full_path: []const u8, ino: u64) {
        const base = basename(full_path);
        const now = _.nowMs();
        _.events.emit(_.alloc, kind, full_path, base, ino, now) catch {};
    }

    // --- File descriptor table ---

    pub fn allocFd(*_): i32! {
        if (_.open_files >= _.max_files) {
            return _.recordError(ErrorCode.EMFILE, "open", "", "");
        }
        if (_.released_fds.items.len > 0) {
            return _.released_fds.pop().?;
        }
        const fd = _.next_fd;
        _.next_fd += 1;
        return fd;
    }

    /// Open a file by path with POSIX flags and mode, returning the allocated file descriptor
    pub fn openFile(
        *_,
        raw_path: []const u8,
        flags: u32,
        mode: u32,
    ): i32! {
        try validatePath(raw_path);
        if (raw_path.len == 0) {
            return _.recordError(ErrorCode.ENOENT, "open", raw_path, "");
        }

        const follow_last = !flagsHasNoFollow(flags);
        const can_create = flagsHasCreate(flags);
        const excl = flagsHasExcl(flags);
        const trunc = flagsHasTrunc(flags);
        const want_dir = flagsHasDirectory(flags);
        const want_write = flagsCanWrite(flags);

        let link_id: u64 = 0;
        let created_new = false;

        const resolved_id: u64 = _.resolveLinkId(raw_path, follow_last, "open") catch (e) blk: {
            if (e == @as(anyerror, FsError.ENOENT) && can_create) {
                if (endsWithSep(raw_path)) {
                    return _.recordError(ErrorCode.EISDIR, "open", raw_path, "");
                }
                let pr = try _.resolveParentAndBase(raw_path, "open");
                defer pr.deinit(_.alloc);
                if (pr.is_root) {
                    return _.recordError(ErrorCode.EISDIR, "open", raw_path, "");
                }
                const effective_perm = (if (mode == 0) DEFAULT_FILE_MODE else (mode & (~S_IFMT))) & (~_.umask);
                const new_ino = try _.createNode(S_IFREG | effective_perm);
                link_id = try _.createChildLink(pr.parent_link_id, pr.base_name, new_ino);
                created_new = true;
                break :blk 0;
            }
            return e;
        };
        if (!created_new) {
            if (can_create && excl) {
                return _.recordError(ErrorCode.EEXIST, "open", raw_path, "");
            }
            link_id = resolved_id;
        }

        const link = _.links.getPtr(link_id) ??
            return _.recordError(ErrorCode.ENOENT, "open", raw_path, "");
        const node = _.inodes.getPtr(link.node_ino) ??
            return _.recordError(ErrorCode.ENOENT, "open", raw_path, "");

        if (flagsHasNoFollow(flags) && node.isSymlink()) {
            return _.recordError(ErrorCode.ELOOP, "open", raw_path, "");
        }
        if (want_dir && !node.isDirectory()) {
            return _.recordError(ErrorCode.ENOTDIR, "open", raw_path, "");
        }
        if (node.isDirectory() && (want_write || trunc)) {
            return _.recordError(ErrorCode.EISDIR, "open", raw_path, "");
        }

        if (trunc && !created_new && node.isFile()) {
            const now = _.nowMs();
            try node.truncate(_.alloc, 0, now);
            _.emitEvent(FsEventType.Modify, link_id);
        } else if (created_new) {
            _.emitEvent(FsEventType.Create, link_id);
        }

        const fd = try _.allocFd();
        const path_snap = try link.getPath(_.alloc);
        defer { unsafe { _.alloc.free(path_snap); } }

        let file = try File.init(_.alloc, fd, link_id, link.node_ino, flags, path_snap);
        if (flagsHasAppend(flags)) {
            file.position = node.getSize();
        }
        try _.fds.put(_.alloc, fd, file);
        _.open_files += 1;
        return fd;
    }

    /// Close an open file descriptor and reclaim its inode if unlinked
    pub fn closeFile(*_, fd: i32): void! {
        let node_ino: u64 = 0;
        if (kv := _.fds.fetchRemove(fd)) {
            let file = kv.value;
            node_ino = file.node_ino;
            file.deinit(_.alloc);
            if (_.open_files > 0) {
                _.open_files -= 1;
            }
            _.released_fds.append(_.alloc, fd) catch {};
        } else {
            return _.recordError(ErrorCode.EBADF, "close", "", "");
        }
        _.tryReclaimNode(node_ino);
    }

    pub fn getFileByFd(fd: i32): (&File)! {
        if (f := _.fds.getPtr(fd)) {
            if (!f.closed) return f;
        }
        return FsError.EBADF;
    }

    pub fn getFileByFdMut(*_, fd: i32, syscall: []const u8): (*File)! {
        if (f := _.fds.getPtr(fd)) {
            if (!f.closed) return f;
        }
        return _.recordError(ErrorCode.EBADF, syscall, "", "");
    }

    // --- Inspection counters ---

    pub fn inodeCount(): usize {
        return _.inodes.count();
    }

    pub fn linkCount(): usize {
        return _.links.count();
    }

    pub fn openFdCount(): usize {
        return _.open_files;
    }
}

/// Result of resolving a path into its parent directory link and base entry name
pub struct ParentResolution {
    pub parent_link_id: u64,
    pub base_name: []u8,
    pub is_root: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.base_name); }
        _.base_name = &.{};
    }
}
