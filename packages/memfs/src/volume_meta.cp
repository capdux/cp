// packages/memfs/src/volume_meta.cp
// Hard links, symbolic links, chmod/chown/utimes (including l* and f* variants), fsync, mountSync, and tree inspection
// Migrated from @jsonjoy.com/fs-node/lib/volume.js & @jsonjoy.com/fs-node-utils/lib/inspect.js

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    S_IFMT,
    DEFAULT_DIR_MODE,
    DEFAULT_FILE_MODE,
    SEP,
} from "./constants.cp";
import { FsError, ErrorCode } from "./errors.cp";
import { validatePath, endsWithSep, joinPaths, resolvePath } from "./path_util.cp";
import { FsEventType } from "./events.cp";
import { Superblock } from "./superblock.cp";
import { sbMkdirSync, sbWriteFileSync, MkdirOptions, WriteFileOptions } from "./volume_write.cp";

/// Create a hard link at `new_path` pointing to the same inode as `existing_path`
pub fn sbLinkSync(sb: *Superblock, existing_path: []const u8, new_path: []const u8): void! {
    const src_id = try sb.resolveLinkId(existing_path, false, "link");
    const src_link = sb.links.getPtr(src_id) ??
        return sb.recordError(ErrorCode.ENOENT, "link", existing_path, new_path);
    const src_ino = src_link.node_ino;
    const src_node = sb.inodes.getPtr(src_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "link", existing_path, new_path);
    if (src_node.isDirectory()) {
        return sb.recordError(ErrorCode.EPERM, "link", existing_path, new_path);
    }

    let pr = try sb.resolveParentAndBase(new_path, "link");
    defer pr.deinit(sb.alloc);
    if (pr.is_root) {
        return sb.recordError(ErrorCode.EEXIST, "link", existing_path, new_path);
    }
    const parent = sb.links.getPtr(pr.parent_link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "link", existing_path, new_path);
    if (parent.hasChild(pr.base_name)) {
        return sb.recordError(ErrorCode.EEXIST, "link", existing_path, new_path);
    }

    const now = sb.nowMs();
    if (node := sb.inodes.getPtr(src_ino)) {
        node.incNlink(now);
    }
    const new_id = try sb.createChildLink(pr.parent_link_id, pr.base_name, src_ino);
    sb.emitEvent(FsEventType.Create, new_id);
}

/// Create a symbolic link at `link_path` pointing to `target`
pub fn sbSymlinkSync(sb: *Superblock, target: []const u8, link_path: []const u8): void! {
    try validatePath(target);
    try validatePath(link_path);
    if (endsWithSep(link_path)) {
        return sb.recordError(ErrorCode.EEXIST, "symlink", target, link_path);
    }
    let pr = try sb.resolveParentAndBase(link_path, "symlink");
    defer pr.deinit(sb.alloc);
    if (pr.is_root) {
        return sb.recordError(ErrorCode.EEXIST, "symlink", target, link_path);
    }
    const parent = sb.links.getPtr(pr.parent_link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "symlink", target, link_path);
    if (parent.hasChild(pr.base_name)) {
        return sb.recordError(ErrorCode.EEXIST, "symlink", target, link_path);
    }

    const sym_ino = try sb.createSymlinkNode(target);
    const new_id = try sb.createChildLink(pr.parent_link_id, pr.base_name, sym_ino);
    sb.emitEvent(FsEventType.Create, new_id);
}

/// Change permissions of `path` (follows symlinks)
pub fn sbChmodSync(sb: *Superblock, path: []const u8, mode: u32): void! {
    const link_id = try sb.resolveLinkId(path, true, "chmod");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "chmod", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "chmod", path, "");
    const now = sb.nowMs();
    node.chmod(mode, now);
    sb.emitEvent(FsEventType.Metadata, link_id);
}

/// Change permissions of `path` without following a trailing symlink
pub fn sbLchmodSync(sb: *Superblock, path: []const u8, mode: u32): void! {
    const link_id = try sb.resolveLinkId(path, false, "lchmod");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "lchmod", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "lchmod", path, "");
    const now = sb.nowMs();
    node.chmod(mode, now);
    sb.emitEvent(FsEventType.Metadata, link_id);
}

/// Change permissions of an open file descriptor
pub fn sbFchmodSync(sb: *Superblock, fd: i32, mode: u32): void! {
    const file = try sb.getFileByFdMut(fd, "fchmod");
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "fchmod", "", "");
    const now = sb.nowMs();
    node.chmod(mode, now);
    sb.emitPathEvent(FsEventType.Metadata, file.path_snapshot, file.node_ino);
}

/// Change owner uid/gid of `path` (follows symlinks)
pub fn sbChownSync(sb: *Superblock, path: []const u8, uid: u32, gid: u32): void! {
    const link_id = try sb.resolveLinkId(path, true, "chown");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "chown", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "chown", path, "");
    const now = sb.nowMs();
    node.chown(uid, gid, now);
    sb.emitEvent(FsEventType.Metadata, link_id);
}

/// Change owner uid/gid of `path` without following trailing symlink
pub fn sbLchownSync(sb: *Superblock, path: []const u8, uid: u32, gid: u32): void! {
    const link_id = try sb.resolveLinkId(path, false, "lchown");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "lchown", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "lchown", path, "");
    const now = sb.nowMs();
    node.chown(uid, gid, now);
    sb.emitEvent(FsEventType.Metadata, link_id);
}

/// Change owner uid/gid of an open file descriptor
pub fn sbFchownSync(sb: *Superblock, fd: i32, uid: u32, gid: u32): void! {
    const file = try sb.getFileByFdMut(fd, "fchown");
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "fchown", "", "");
    const now = sb.nowMs();
    node.chown(uid, gid, now);
    sb.emitPathEvent(FsEventType.Metadata, file.path_snapshot, file.node_ino);
}

/// Update atime and mtime (in milliseconds since epoch) of `path` (follows symlinks)
pub fn sbUtimesSync(sb: *Superblock, path: []const u8, atime_ms: i64, mtime_ms: i64): void! {
    const link_id = try sb.resolveLinkId(path, true, "utime");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "utime", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "utime", path, "");
    const now = sb.nowMs();
    node.setTimes(atime_ms, mtime_ms, now);
    sb.emitEvent(FsEventType.Metadata, link_id);
}

/// Update atime and mtime of `path` without following trailing symlink
pub fn sbLutimesSync(sb: *Superblock, path: []const u8, atime_ms: i64, mtime_ms: i64): void! {
    const link_id = try sb.resolveLinkId(path, false, "lutime");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "lutime", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "lutime", path, "");
    const now = sb.nowMs();
    node.setTimes(atime_ms, mtime_ms, now);
    sb.emitEvent(FsEventType.Metadata, link_id);
}

/// Update atime and mtime of an open file descriptor
pub fn sbFutimesSync(sb: *Superblock, fd: i32, atime_ms: i64, mtime_ms: i64): void! {
    const file = try sb.getFileByFdMut(fd, "futime");
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "futime", "", "");
    const now = sb.nowMs();
    node.setTimes(atime_ms, mtime_ms, now);
    sb.emitPathEvent(FsEventType.Metadata, file.path_snapshot, file.node_ino);
}

/// Validate open file descriptor for fsync (in-memory filesystem is always synced)
pub fn sbFsyncSync(sb: *Superblock, fd: i32): void! {
    * = try sb.getFileByFdMut(fd, "fsync");
}

/// Validate open file descriptor for fdatasync (in-memory filesystem is always synced)
pub fn sbFdatasyncSync(sb: *Superblock, fd: i32): void! {
    * = try sb.getFileByFdMut(fd, "fdatasync");
}

/// Key-value entry for `mountSync` / flat JSON mounting
pub struct MountEntry {
    pub path: []const u8,
    pub content: ([]const u8)?,
}

/// Mount a slice of flat path -> optional content entries under `mount_point`.
/// `content == null` creates an empty directory; non-null creates/overwrites a file (creating parent dirs).
pub fn sbMountSync(
    sb: *Superblock,
    mount_point: []const u8,
    entries: []const MountEntry,
): void! {
    const base = try resolvePath(sb.alloc, sb.cwd, if (mount_point.len == 0) "/" else mount_point);
    defer { unsafe { sb.alloc.free(base); } }

    if (!std.mem.eql(u8, base, "/")) {
        const created = try sbMkdirSync(sb, base, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
        if (c := created) unsafe { sb.alloc.free(c); }
    }

    for (i of 0..entries.len) {
        const ent = entries[i];
        const full_path = try joinPaths(sb.alloc, base, ent.path);
        defer { unsafe { sb.alloc.free(full_path); } }

        if (content := ent.content) {
            // Ensure parent directory exists
            const parent_dir = parentOfPath(full_path);
            if (parent_dir.len > 0 && !std.mem.eql(u8, parent_dir, "/")) {
                const c2 = try sbMkdirSync(sb, parent_dir, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
                if (p := c2) unsafe { sb.alloc.free(p); }
            }
            try sbWriteFileSync(sb, full_path, content, WriteFileOptions{});
        } else {
            const c3 = try sbMkdirSync(sb, full_path, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
            if (p := c3) unsafe { sb.alloc.free(p); }
        }
    }
}

fn parentOfPath(abs_path: []const u8): []const u8 {
    if (abs_path.len <= 1) return "/";
    let i = abs_path.len - 1;
    while (i > 0 && abs_path[i] != SEP) {
        i -= 1;
    }
    if (i == 0) return "/";
    return abs_path[0..i];
}

/// Render a pretty ASCII directory tree of the virtual filesystem starting at `root_path`
/// (similar to memfs `toTreeSync` / `@jsonjoy.com/fs-node-utils/lib/inspect.js`)
pub fn sbToTreeString(sb: *Superblock, root_path: []const u8): ([]u8)! {
    const target = if (root_path.len == 0) "/" else root_path;
    const link_id = try sb.resolveLinkId(target, true, "inspect");
    const root_link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "inspect", target, "");

    let out = OwnedBytes.init(sb.alloc);

    const root_abs = try root_link.getPath(sb.alloc);
    defer { unsafe { sb.alloc.free(root_abs); } }
    try out.appendSlice(root_abs);
    try out.appendByte('\n');

    try renderTreeChildren(sb, link_id, "", *out);
    return out.toOwnedSlice();
}

fn renderTreeChildren(
    sb: *Superblock,
    dir_link_id: u64,
    prefix: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): void! {
    let child_names = blk: {
        const dl = sb.links.getPtr(dir_link_id) ?? return;
        break :blk try dl.collectSortedChildNames(sb.alloc);
    };
    defer {
        for (i of 0..child_names.items.len) {
            unsafe { sb.alloc.free(child_names.items[i]); }
        }
        child_names.deinit(sb.alloc);
    }

    for (i of 0..child_names.items.len) {
        const cname = child_names.items[i];
        const is_last = i + 1 == child_names.items.len;
        const connector = if (is_last) "`-- " else "|-- ";
        try out.appendSlice(sb.alloc, prefix);
        try out.appendSlice(sb.alloc, connector);
        try out.appendSlice(sb.alloc, cname);

        const child_id_opt = if (dl := sb.links.getPtr(dir_link_id)) dl.getChildId(cname) else null;
        if (cid := child_id_opt) {
            const cl = sb.links.getPtr(cid) ?? continue;
            const cn = sb.inodes.getPtr(cl.node_ino) ?? continue;
            if (cn.isDirectory()) {
                try out.append(sb.alloc, '/');
                try out.append(sb.alloc, '\n');
                let next_prefix = std.ArrayListUnmanaged(u8).empty;
                defer next_prefix.deinit(sb.alloc);
                try next_prefix.appendSlice(sb.alloc, prefix);
                try next_prefix.appendSlice(sb.alloc, if (is_last) "    " else "|   ");
                try renderTreeChildren(sb, cid, next_prefix.items, out);
            } else if (cn.isSymlink()) {
                try out.appendSlice(sb.alloc, " -> ");
                try out.appendSlice(sb.alloc, cn.getSymlink() ?? "");
                try out.append(sb.alloc, '\n');
            } else {
                try out.append(sb.alloc, '\n');
            }
        } else {
            try out.append(sb.alloc, '\n');
        }
    }
}
