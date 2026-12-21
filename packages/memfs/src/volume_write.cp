// packages/memfs/src/volume_write.cp
// Synchronous write, open/close, mkdir, rmdir, rm, unlink, rename, copyFile, cp, mkdtemp, and truncate operations
// Migrated from @jsonjoy.com/fs-node/lib/volume.js & cp.js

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
    COPYFILE_EXCL,
    DEFAULT_FILE_MODE,
    DEFAULT_DIR_MODE,
    SEP,
    Encoding,
    flagsToNumber,
} from "./constants.cp";
import { FsError, ErrorCode } from "./errors.cp";
import {
    validatePath,
    endsWithSep,
    resolvePath,
    joinPaths,
    splitSteps,
    isSubpath,
    decodeBytes,
} from "./path_util.cp";
import { FsEventType } from "./events.cp";
import { Superblock } from "./superblock.cp";

/// Options for `mkdirSync`
pub struct MkdirOptions {
    pub recursive: bool = false,
    pub mode: u32 = DEFAULT_DIR_MODE,
}

/// Options for `rmdirSync`
pub struct RmdirOptions {
    pub recursive: bool = false,
}

/// Options for `rmSync`
pub struct RmOptions {
    pub recursive: bool = false,
    pub force: bool = false,
}

/// Options for `writeFileSync` / `appendFileSync`
pub struct WriteFileOptions {
    pub encoding: Encoding = Encoding.Utf8,
    pub mode: u32 = DEFAULT_FILE_MODE,
    pub flag: []const u8 = "w",
}

/// Options for `cpSync` (recursive file/directory/symlink copy)
pub struct CpOptions {
    pub recursive: bool = false,
    pub force: bool = true,
    pub error_on_exist: bool = false,
    pub dereference: bool = false,
    pub preserve_timestamps: bool = false,
    pub verbatim_symlinks: bool = false,
}

/// Open a file using a Node.js string flag ("r", "w", "wx", "a", "r+", etc.) and mode
pub fn sbOpenSync(sb: *Superblock, path: []const u8, flag: []const u8, mode: u32): i32! {
    const flags = flagsToNumber(flag) ?? return FsError.InvalidFlag;
    return sb.openFile(path, flags, mode);
}

/// Open a file using numeric POSIX open flags (O_RDONLY | O_CREAT | ...) and mode
pub fn sbOpenSyncFlags(sb: *Superblock, path: []const u8, flags: u32, mode: u32): i32! {
    return sb.openFile(path, flags, mode);
}

/// Close an open file descriptor
pub fn sbCloseSync(sb: *Superblock, fd: i32): void! {
    return sb.closeFile(fd);
}

/// Write `buffer[offset..offset+length]` to open file descriptor `fd`.
/// If `position` is null, writes at the descriptor's current position (or end-of-file if O_APPEND).
pub fn sbWriteSync(
    sb: *Superblock,
    fd: i32,
    buffer: []const u8,
    offset: usize,
    length: usize,
    position: usize?,
): usize! {
    if (offset > buffer.len || offset + length > buffer.len) {
        return sb.recordError(ErrorCode.ERR_OUT_OF_RANGE, "write", "", "");
    }
    const file = try sb.getFileByFdMut(fd, "write");
    try file.ensureWritable();
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "write", "", "");
    if (node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "write", file.path_snapshot, "");
    }
    if (node.isSymlink()) {
        return sb.recordError(ErrorCode.EPERM, "write", file.path_snapshot, "");
    }

    const now = sb.nowMs();
    let write_pos: usize = 0;
    if (file.isAppend()) {
        write_pos = node.getSize();
    } else if (pos := position) {
        write_pos = pos;
    } else {
        write_pos = file.position;
    }

    const slice = buffer[offset..(offset + length)];
    const written = try node.write(sb.alloc, slice, write_pos, now);
    if (file.isAppend()) {
        file.position = write_pos + written;
    } else if (position == null) {
        file.advance(written);
    }
    sb.emitPathEvent(FsEventType.Modify, file.path_snapshot, file.node_ino);
    return written;
}

/// Vectored write of multiple buffers to `fd`
pub fn sbWritevSync(
    sb: *Superblock,
    fd: i32,
    buffers: []const []const u8,
    position: usize?,
): usize! {
    let total: usize = 0;
    let cur_pos = position;
    for (i of 0..buffers.len) {
        const buf = buffers[i];
        const n = try sbWriteSync(sb, fd, buf, 0, buf.len, cur_pos);
        total += n;
        if (p := cur_pos) {
            cur_pos = p + n;
        }
    }
    return total;
}

/// Write `data` to file at `path`, creating or truncating it according to `opts.flag`
pub fn sbWriteFileSync(
    sb: *Superblock,
    path: []const u8,
    data: []const u8,
    opts: WriteFileOptions,
): void! {
    const flags = flagsToNumber(opts.flag) ?? return FsError.InvalidFlag;
    const fd = try sb.openFile(path, flags, opts.mode);
    defer {
        sb.closeFile(fd) catch {};
    }
    if (opts.encoding == Encoding.Utf8 || opts.encoding == Encoding.Buffer || opts.encoding == Encoding.Latin1) {
        * = try sbWriteSync(sb, fd, data, 0, data.len, null);
    } else {
        const decoded = try decodeBytes(sb.alloc, data, opts.encoding);
        defer { unsafe { sb.alloc.free(decoded); } }
        * = try sbWriteSync(sb, fd, decoded, 0, decoded.len, null);
    }
}

/// Append `data` to file at `path`, creating it if it does not exist
pub fn sbAppendFileSync(
    sb: *Superblock,
    path: []const u8,
    data: []const u8,
    mode: u32,
): void! {
    return sbWriteFileSync(sb, path, data, WriteFileOptions{
        .encoding = Encoding.Utf8,
        .mode = if (mode == 0) DEFAULT_FILE_MODE else mode,
        .flag = "a",
    });
}

/// Create a directory at `path`. If `opts.recursive` is true, creates intermediate directories
/// and returns the first created directory path (or null if directory already existed).
pub fn sbMkdirSync(sb: *Superblock, path: []const u8, opts: MkdirOptions): (([]u8)?)! {
    try validatePath(path);
    if (path.len == 0) {
        return sb.recordError(ErrorCode.ENOENT, "mkdir", path, "");
    }
    const perm = (if (opts.mode == 0) DEFAULT_DIR_MODE else (opts.mode & (~S_IFMT))) & (~sb.umask);

    if (!opts.recursive) {
        let pr = try sb.resolveParentAndBase(path, "mkdir");
        defer pr.deinit(sb.alloc);
        if (pr.is_root) {
            return sb.recordError(ErrorCode.EEXIST, "mkdir", path, "");
        }
        const parent = sb.links.getPtr(pr.parent_link_id) ??
            return sb.recordError(ErrorCode.ENOENT, "mkdir", path, "");
        if (parent.hasChild(pr.base_name)) {
            return sb.recordError(ErrorCode.EEXIST, "mkdir", path, "");
        }
        const dir_ino = try sb.createNode(S_IFDIR | perm);
        const link_id = try sb.createChildLink(pr.parent_link_id, pr.base_name, dir_ino);
        sb.emitEvent(FsEventType.Create, link_id);
        return null;
    }

    // Recursive mkdir: walk each step from root
    const abs_path = try resolvePath(sb.alloc, sb.cwd, path);
    defer { unsafe { sb.alloc.free(abs_path); } }

    let steps = try splitSteps(sb.alloc, abs_path);
    defer steps.deinit(sb.alloc);

    let cur_id = sb.root_link_id;
    let first_created: ([]u8)? = null;
    errdefer {
        if (fc := first_created) {
            unsafe { sb.alloc.free(fc); }
        }
    }

    for (idx of 0..steps.items.len) {
        const seg = steps.items[idx];
        const cur_link = sb.links.getPtr(cur_id) ??
            return sb.recordError(ErrorCode.ENOENT, "mkdir", path, "");
        const cur_node = sb.inodes.getPtr(cur_link.node_ino) ??
            return sb.recordError(ErrorCode.ENOENT, "mkdir", path, "");
        if (!cur_node.isDirectory()) {
            return sb.recordError(ErrorCode.ENOTDIR, "mkdir", path, "");
        }

        if (existing_id := cur_link.getChildId(seg)) {
            // Follow symlink if existing child is a symlink
            const ex_link = sb.links.getPtr(existing_id) ??
                return sb.recordError(ErrorCode.ENOENT, "mkdir", path, "");
            const ex_node = sb.inodes.getPtr(ex_link.node_ino) ??
                return sb.recordError(ErrorCode.ENOENT, "mkdir", path, "");
            if (ex_node.isSymlink()) {
                const sub_abs = try ex_link.getPath(sb.alloc);
                defer { unsafe { sb.alloc.free(sub_abs); } }
                const resolved_id = try sb.resolveLinkId(sub_abs, true, "mkdir");
                const rn = sb.inodes.getPtr(sb.links.getPtr(resolved_id).?.node_ino).?;
                if (!rn.isDirectory()) {
                    return sb.recordError(ErrorCode.EEXIST, "mkdir", path, "");
                }
                cur_id = resolved_id;
            } else if (!ex_node.isDirectory()) {
                return sb.recordError(ErrorCode.EEXIST, "mkdir", path, "");
            } else {
                cur_id = existing_id;
            }
        } else {
            const dir_ino = try sb.createNode(S_IFDIR | perm);
            const new_id = try sb.createChildLink(cur_id, seg, dir_ino);
            sb.emitEvent(FsEventType.Create, new_id);
            if (first_created == null) {
                if (nl := sb.links.getPtr(new_id)) {
                    first_created = try nl.getPath(sb.alloc);
                }
            }
            cur_id = new_id;
        }
    }
    return first_created;
}

/// Remove a file or symbolic link (cannot unlink directories)
pub fn sbUnlinkSync(sb: *Superblock, path: []const u8): void! {
    if (endsWithSep(path)) {
        return sb.recordError(ErrorCode.ENOTDIR, "unlink", path, "");
    }
    const link_id = try sb.resolveLinkId(path, false, "unlink");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "unlink", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "unlink", path, "");
    if (node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "unlink", path, "");
    }
    sb.emitEvent(FsEventType.Delete, link_id);
    try sb.detachAndDeleteLink(link_id);
}

/// Remove a directory (must be empty unless `opts.recursive` is true)
pub fn sbRmdirSync(sb: *Superblock, path: []const u8, opts: RmdirOptions): void! {
    const link_id = try sb.resolveLinkId(path, true, "rmdir");
    if (link_id == sb.root_link_id) {
        return sb.recordError(ErrorCode.EBUSY, "rmdir", path, "");
    }
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "rmdir", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "rmdir", path, "");
    if (!node.isDirectory()) {
        return sb.recordError(ErrorCode.ENOTDIR, "rmdir", path, "");
    }
    if (!link.isEmptyDir() && !opts.recursive) {
        return sb.recordError(ErrorCode.ENOTEMPTY, "rmdir", path, "");
    }
    try deleteLinkRecursive(sb, link_id);
}

/// Remove a file, symlink, or directory (`rmSync` with `recursive` and `force`)
pub fn sbRmSync(sb: *Superblock, path: []const u8, opts: RmOptions): void! {
    const link_id = sb.resolveLinkId(path, false, "rm") catch (e) {
        if (opts.force && (e == @as(anyerror, FsError.ENOENT) || e == @as(anyerror, FsError.ENOTDIR))) {
            return;
        }
        return e;
    };
    if (link_id == sb.root_link_id) {
        return sb.recordError(ErrorCode.EBUSY, "rm", path, "");
    }
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "rm", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "rm", path, "");
    if (node.isDirectory()) {
        if (!opts.recursive) {
            return sb.recordError(ErrorCode.ERR_FS_EISDIR, "rm", path, "");
        }
        try deleteLinkRecursive(sb, link_id);
    } else {
        sb.emitEvent(FsEventType.Delete, link_id);
        try sb.detachAndDeleteLink(link_id);
    }
}

fn deleteLinkRecursive(sb: *Superblock, link_id: u64): void! {
    let child_ids = blk: {
        const link = sb.links.getPtr(link_id) ?? return;
        break :blk try link.collectChildIds(sb.alloc);
    };
    defer child_ids.deinit(sb.alloc);

    for (i of 0..child_ids.items.len) {
        try deleteLinkRecursive(sb, child_ids.items[i]);
    }
    sb.emitEvent(FsEventType.Delete, link_id);
    try sb.detachAndDeleteLink(link_id);
}

/// Rename (move) a file, symlink, or directory from `old_path` to `new_path`
pub fn sbRenameSync(sb: *Superblock, old_path: []const u8, new_path: []const u8): void! {
    const src_id = try sb.resolveLinkId(old_path, false, "rename");
    if (src_id == sb.root_link_id) {
        return sb.recordError(ErrorCode.EBUSY, "rename", old_path, new_path);
    }

    let dst_pr = try sb.resolveParentAndBase(new_path, "rename");
    defer dst_pr.deinit(sb.alloc);
    if (dst_pr.is_root) {
        return sb.recordError(ErrorCode.EBUSY, "rename", old_path, new_path);
    }

    // Prevent moving a directory into a subdirectory of itself
    const src_abs = try sb.links.getPtr(src_id).?.getPath(sb.alloc);
    defer { unsafe { sb.alloc.free(src_abs); } }
    const dst_parent_abs = try sb.links.getPtr(dst_pr.parent_link_id).?.getPath(sb.alloc);
    defer { unsafe { sb.alloc.free(dst_parent_abs); } }
    const dst_abs = try joinPaths(sb.alloc, dst_parent_abs, dst_pr.base_name);
    defer { unsafe { sb.alloc.free(dst_abs); } }

    if (std.mem.eql(u8, src_abs, dst_abs)) {
        return; // No-op rename onto self
    }
    const src_is_dir = sb.inodes.getPtr(sb.links.getPtr(src_id).?.node_ino).?.isDirectory();
    if (src_is_dir && isSubpath(src_abs, dst_abs)) {
        return sb.recordError(ErrorCode.EINVAL, "rename", old_path, new_path);
    }

    // Check if destination already exists
    const existing_dst_id_opt = sb.links.getPtr(dst_pr.parent_link_id).?.getChildId(dst_pr.base_name);
    if (existing_dst_id := existing_dst_id_opt) {
        if (existing_dst_id == src_id) return;
        const dst_link = sb.links.getPtr(existing_dst_id).?;
        const dst_node = sb.inodes.getPtr(dst_link.node_ino).?;
        if (src_is_dir) {
            if (!dst_node.isDirectory()) {
                return sb.recordError(ErrorCode.ENOTDIR, "rename", old_path, new_path);
            }
            if (!dst_link.isEmptyDir()) {
                return sb.recordError(ErrorCode.ENOTEMPTY, "rename", old_path, new_path);
            }
        } else {
            if (dst_node.isDirectory()) {
                return sb.recordError(ErrorCode.EISDIR, "rename", old_path, new_path);
            }
        }
        try sb.detachAndDeleteLink(existing_dst_id);
    }

    // Detach src_id from its old parent (without deleting the Link or decrementing target nlink)
    const now = sb.nowMs();
    const old_parent_id = sb.links.getPtr(src_id).?.parent_id.?;
    const old_name_copy = try unsafe { sb.alloc.dupe(u8, sb.links.getPtr(src_id).?.name) };
    defer { unsafe { sb.alloc.free(old_name_copy); } }

    if (old_parent := sb.links.getPtr(old_parent_id)) {
        * = old_parent.removeChild(sb.alloc, old_name_copy);
        if (opn := sb.inodes.getPtr(old_parent.node_ino)) {
            if (src_is_dir) opn.decNlink(now);
            opn.touchMtime(now);
        }
    }

    // Copy new parent steps before mutating src link
    let dst_parent_steps = ManagedVec<[]u8>.init(sb.alloc);
    defer {
        for (i of 0..dst_parent_steps.items.len) {
            unsafe { sb.alloc.free(dst_parent_steps.items[i]); }
        }
        dst_parent_steps.deinit();
    }
    if (dp := sb.links.getPtr(dst_pr.parent_link_id)) {
        for (i of 0..dp.steps.items.len) {
            try dst_parent_steps.push(try unsafe { sb.alloc.dupe(u8, dp.steps.items[i]) });
        }
    }

    // Re-attach src_id under dst_pr.parent_link_id with new name
    if (src_link := sb.links.getPtr(src_id)) {
        src_link.parent_id = dst_pr.parent_link_id;
        try src_link.rebuildSteps(sb.alloc, dst_parent_steps.items, dst_pr.base_name);
    }
    if (dp := sb.links.getPtr(dst_pr.parent_link_id)) {
        try dp.setChild(sb.alloc, dst_pr.base_name, src_id);
        if (dpn := sb.inodes.getPtr(dp.node_ino)) {
            if (src_is_dir) dpn.incNlink(now);
            dpn.touchMtime(now);
        }
    }

    try sb.syncSubtreeSteps(src_id);
    sb.emitPathEvent(FsEventType.Rename, src_abs, sb.links.getPtr(src_id).?.node_ino);
    sb.emitEvent(FsEventType.Rename, src_id);
}

/// Copy a single file from `src` to `dest` (respects `COPYFILE_EXCL`)
pub fn sbCopyFileSync(sb: *Superblock, src: []const u8, dest: []const u8, copy_flags: u32): void! {
    const src_id = try sb.resolveLinkId(src, true, "copyfile");
    const src_link = sb.links.getPtr(src_id) ??
        return sb.recordError(ErrorCode.ENOENT, "copyfile", src, dest);
    const src_node = sb.inodes.getPtr(src_link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "copyfile", src, dest);
    if (src_node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "copyfile", src, dest);
    }

    const src_data = try unsafe { sb.alloc.dupe(u8, src_node.viewBytes()) };
    defer { unsafe { sb.alloc.free(src_data); } }
    const src_mode = src_node.getPerm();

    const excl = (copy_flags & COPYFILE_EXCL) != 0;
    const open_flags: u32 = if (excl)
        (O_WRONLY | O_CREAT | O_TRUNC | O_EXCL)
    else
        (O_WRONLY | O_CREAT | O_TRUNC);

    const fd = try sb.openFile(dest, open_flags, src_mode);
    defer {
        sb.closeFile(fd) catch {};
    }
    * = try sbWriteSync(sb, fd, src_data, 0, src_data.len, null);
}

/// Recursive copy (`cpSync`) supporting files, directories, and symbolic links
pub fn sbCpSync(sb: *Superblock, src: []const u8, dest: []const u8, opts: CpOptions): void! {
    const src_abs = try resolvePath(sb.alloc, sb.cwd, src);
    defer { unsafe { sb.alloc.free(src_abs); } }
    const dest_abs = try resolvePath(sb.alloc, sb.cwd, dest);
    defer { unsafe { sb.alloc.free(dest_abs); } }

    if (std.mem.eql(u8, src_abs, dest_abs)) {
        return sb.recordError(ErrorCode.ERR_FS_CP_EINVAL, "cp", src, dest);
    }
    if (isSubpath(src_abs, dest_abs)) {
        return sb.recordError(ErrorCode.ERR_FS_CP_EINVAL, "cp", src, dest);
    }

    const src_id = try sb.resolveLinkId(src_abs, opts.dereference, "cp");
    try cpNodeRecursive(sb, src_id, dest_abs, opts);
}

fn cpNodeRecursive(
    sb: *Superblock,
    src_link_id: u64,
    dest_abs: []const u8,
    opts: CpOptions,
): void! {
    const src_link = sb.links.getPtr(src_link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "cp", "", dest_abs);
    const src_node = sb.inodes.getPtr(src_link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "cp", "", dest_abs);

    const is_dir = src_node.isDirectory();
    const is_lnk = src_node.isSymlink();

    if (is_dir && !opts.recursive) {
        return sb.recordError(ErrorCode.ERR_FS_EISDIR, "cp", "", dest_abs);
    }

    // Check existing destination
    const dst_existing: u64? = sb.resolveLinkId(dest_abs, false, "cp") catch null;
    if (dst_id := dst_existing) {
        const dst_node = sb.inodes.getPtr(sb.links.getPtr(dst_id).?.node_ino).?;
        if (is_dir && !dst_node.isDirectory()) {
            return sb.recordError(ErrorCode.ERR_FS_CP_DIR_TO_NON_DIR, "cp", "", dest_abs);
        }
        if (!is_dir && dst_node.isDirectory()) {
            return sb.recordError(ErrorCode.ERR_FS_CP_NON_DIR_TO_DIR, "cp", "", dest_abs);
        }
        if (!opts.force) {
            if (opts.error_on_exist) {
                return sb.recordError(ErrorCode.ERR_FS_CP_EEXIST, "cp", "", dest_abs);
            }
            if (!is_dir) return;
        }
    }

    if (is_lnk) {
        const target_copy = try unsafe { sb.alloc.dupe(u8, src_node.getSymlink() ?? "") };
        defer { unsafe { sb.alloc.free(target_copy); } }
        if (dst_id := dst_existing) {
            try sb.detachAndDeleteLink(dst_id);
        }
        let pr = try sb.resolveParentAndBase(dest_abs, "cp");
        defer pr.deinit(sb.alloc);
        const sym_ino = try sb.createSymlinkNode(target_copy);
        const new_id = try sb.createChildLink(pr.parent_link_id, pr.base_name, sym_ino);
        sb.emitEvent(FsEventType.Create, new_id);
        return;
    }

    if (!is_dir) {
        const data_copy = try unsafe { sb.alloc.dupe(u8, src_node.viewBytes()) };
        defer { unsafe { sb.alloc.free(data_copy); } }
        const src_perm = src_node.getPerm();
        const src_atime = src_node.atime_ms;
        const src_mtime = src_node.mtime_ms;

        if (dst_id := dst_existing) {
            try sb.detachAndDeleteLink(dst_id);
        }
        const fd = try sb.openFile(dest_abs, O_WRONLY | O_CREAT | O_TRUNC, src_perm);
        defer {
            sb.closeFile(fd) catch {};
        }
        * = try sbWriteSync(sb, fd, data_copy, 0, data_copy.len, null);
        if (opts.preserve_timestamps) {
            const now = sb.nowMs();
            if (f := sb.fds.getPtr(fd)) {
                if (dn := sb.inodes.getPtr(f.node_ino)) {
                    dn.setTimes(src_atime, src_mtime, now);
                }
            }
        }
        return;
    }

    // Directory copy
    const dir_perm = src_node.getPerm();
    if (dst_existing == null) {
        * = try sbMkdirSync(sb, dest_abs, MkdirOptions{ .recursive = true, .mode = dir_perm });
    }

    let child_names = try src_link.collectSortedChildNames(sb.alloc);
    defer {
        for (i of 0..child_names.items.len) {
            unsafe { sb.alloc.free(child_names.items[i]); }
        }
        child_names.deinit(sb.alloc);
    }

    for (i of 0..child_names.items.len) {
        const cname = child_names.items[i];
        const child_id_opt = if (sl := sb.links.getPtr(src_link_id)) sl.getChildId(cname) else null;
        const cid = child_id_opt ?? continue;
        const child_dest = try joinPaths(sb.alloc, dest_abs, cname);
        defer { unsafe { sb.alloc.free(child_dest); } }
        try cpNodeRecursive(sb, cid, child_dest, opts);
    }
}

/// Create a unique temporary directory with `prefix` + 6 random alphanumeric chars
pub fn sbMkdtempSync(sb: *Superblock, prefix: []const u8): ([]u8)! {
    try validatePath(prefix);
    if (prefix.len == 0) {
        return sb.recordError(ErrorCode.ERR_INVALID_ARG_VALUE, "mkdtemp", prefix, "");
    }
    const chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    let attempt: u64 = 0;
    while (attempt < 1000) {
        let seed: u64 = @as(u64, @bitCast(sb.nowMs())) ^ (sb.next_ino *% 2654435761) ^ (attempt *% 40503);
        let candidate = OwnedBytes.init(sb.alloc);
        try candidate.appendSlice(prefix);
        for (_k of 0..6) {
            seed = seed *% 6364136223846793005 +% 1442695040888963407;
            const idx: usize = @intCast((seed >> 33) % chars.len);
            try candidate.appendByte(chars[idx]);
        }
        const cand_slice = try candidate.toOwnedSlice();
        const mk_ok: bool = blk: {
            * = sbMkdirSync(sb, cand_slice, MkdirOptions{ .recursive = false, .mode = 0o700 }) catch (e) {
                if (e != @as(anyerror, FsError.EEXIST)) {
                    unsafe { sb.alloc.free(cand_slice); }
                    return e;
                }
                break :blk false;
            };
            break :blk true;
        };
        if (mk_ok) {
            return cand_slice;
        }
        unsafe { sb.alloc.free(cand_slice); }
        attempt += 1;
    }
    return sb.recordError(ErrorCode.EEXIST, "mkdtemp", prefix, "");
}

/// Truncate or extend a file at `path` to `len` bytes
pub fn sbTruncateSync(sb: *Superblock, path: []const u8, new_len: usize): void! {
    const link_id = try sb.resolveLinkId(path, true, "truncate");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "truncate", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "truncate", path, "");
    if (node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "truncate", path, "");
    }
    const now = sb.nowMs();
    try node.truncate(sb.alloc, new_len, now);
    sb.emitEvent(FsEventType.Modify, link_id);
}

/// Truncate or extend an open file descriptor `fd` to `len` bytes
pub fn sbFtruncateSync(sb: *Superblock, fd: i32, new_len: usize): void! {
    const file = try sb.getFileByFdMut(fd, "ftruncate");
    try file.ensureWritable();
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "ftruncate", "", "");
    if (node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "ftruncate", file.path_snapshot, "");
    }
    const now = sb.nowMs();
    try node.truncate(sb.alloc, new_len, now);
    sb.emitPathEvent(FsEventType.Modify, file.path_snapshot, file.node_ino);
}
