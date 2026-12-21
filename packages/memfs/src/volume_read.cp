// packages/memfs/src/volume_read.cp
// Synchronous read, stat, directory listing, symlink inspection, realpath, and glob operations on Superblock
// Migrated from @jsonjoy.com/fs-node/lib/volume.js & glob.js

const std = @import("std");
import {
    F_OK,
    O_RDONLY,
    SEP,
    Encoding,
    flagsToNumber,
} from "./constants.cp";
import { FsError, ErrorCode } from "./errors.cp";
import {
    validatePath,
    normalizePath,
    resolvePath,
    splitSteps,
    joinPaths,
    matchGlobSteps,
    encodeBytes,
} from "./path_util.cp";
import { sortStringSlices } from "./link.cp";
import { Stats, StatFs } from "./stats.cp";
import { Dirent, Dir, freeDirentList } from "./dirent.cp";
import { Superblock } from "./superblock.cp";

/// Options for `statSync` / `lstatSync` / `fstatSync`
pub struct StatOptions {
    pub bigint: bool = false,
    pub throw_if_no_entry: bool = true,
}

/// Options for `readdirSync`
pub struct ReaddirOptions {
    pub encoding: Encoding = Encoding.Utf8,
    pub with_file_types: bool = false,
    pub recursive: bool = false,
}

/// Options for `readFileSync`
pub struct ReadFileOptions {
    pub encoding: Encoding = Encoding.Buffer,
    pub flag: []const u8 = "r",
}

/// Options for `opendirSync`
pub struct OpendirOptions {
    pub encoding: Encoding = Encoding.Utf8,
    pub buffer_size: usize = 32,
}

/// Options for `globSync`
pub struct GlobOptions {
    pub cwd: ([]const u8)? = null,
    pub include_dirs: bool = true,
    pub include_files: bool = true,
}

/// Test whether a path exists (follows symlinks; returns false on any error)
pub fn sbExistsSync(sb: *Superblock, path: []const u8): bool {
    if (path.len == 0) return false;
    const lid_opt: u64? = sb.resolveLinkId(path, true, "access") catch null;
    return lid_opt != null;
}

/// Test user permissions for the file or directory at `path` (mode: F_OK | R_OK | W_OK | X_OK)
pub fn sbAccessSync(sb: *Superblock, path: []const u8, mode: u32): void! {
    const link_id = try sb.resolveLinkId(path, true, "access");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "access", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "access", path, "");
    if (mode != F_OK && !node.checkAccess(mode, sb.uid, sb.gid)) {
        return sb.recordError(ErrorCode.EACCES, "access", path, "");
    }
}

/// Return `Stats` for `path`, following symbolic links
pub fn sbStatSync(sb: *Superblock, path: []const u8, opts: StatOptions): (Stats?)! {
    const link_id = sb.resolveLinkId(path, true, "stat") catch (e) {
        if (!opts.throw_if_no_entry && (e == @as(anyerror, FsError.ENOENT) || e == @as(anyerror, FsError.ENOTDIR))) {
            return null;
        }
        return e;
    };
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "stat", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "stat", path, "");
    return Stats.build(node, opts.bigint);
}

/// Return `Stats` for `path`, NOT following a trailing symbolic link
pub fn sbLstatSync(sb: *Superblock, path: []const u8, opts: StatOptions): (Stats?)! {
    const link_id = sb.resolveLinkId(path, false, "lstat") catch (e) {
        if (!opts.throw_if_no_entry && (e == @as(anyerror, FsError.ENOENT) || e == @as(anyerror, FsError.ENOTDIR))) {
            return null;
        }
        return e;
    };
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "lstat", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "lstat", path, "");
    return Stats.build(node, opts.bigint);
}

/// Return `Stats` for an open file descriptor
pub fn sbFstatSync(sb: *Superblock, fd: i32, bigint: bool): Stats! {
    const file = try sb.getFileByFdMut(fd, "fstat");
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "fstat", "", "");
    return Stats.build(node, bigint);
}

/// Return filesystem-level statistics (`StatFs`) for `path`
pub fn sbStatfsSync(sb: *Superblock, path: []const u8, bigint: bool): StatFs! {
    * = try sb.resolveLinkId(path, true, "statfs");
    return StatFs.build(sb.inodeCount(), bigint);
}

/// Read up to `length` bytes from open file descriptor `fd` into `buffer[offset..offset+length]`.
/// If `position` is null, reads from the descriptor's current position and advances it.
pub fn sbReadSync(
    sb: *Superblock,
    fd: i32,
    buffer: []u8,
    offset: usize,
    length: usize,
    position: usize?,
): usize! {
    if (offset > buffer.len || offset + length > buffer.len) {
        return sb.recordError(ErrorCode.ERR_OUT_OF_RANGE, "read", "", "");
    }
    const file = try sb.getFileByFdMut(fd, "read");
    try file.ensureReadable();
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "read", "", "");
    if (node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "read", file.path_snapshot, "");
    }
    if (node.isSymlink()) {
        return sb.recordError(ErrorCode.EPERM, "read", file.path_snapshot, "");
    }
    if (length == 0) return 0;

    const now = sb.nowMs();
    const read_pos = position ?? file.position;
    const n = node.read(buffer[offset..(offset + length)], read_pos, now);
    if (position == null) {
        file.advance(n);
    }
    return n;
}

/// Vectored read from `fd` into multiple buffers sequentially
pub fn sbReadvSync(
    sb: *Superblock,
    fd: i32,
    buffers: []const []u8,
    position: usize?,
): usize! {
    let total: usize = 0;
    let cur_pos = position;
    for (i of 0..buffers.len) {
        const buf = buffers[i];
        const n = try sbReadSync(sb, fd, buf, 0, buf.len, cur_pos);
        total += n;
        if (p := cur_pos) {
            cur_pos = p + n;
        }
        if (n < buf.len) break;
    }
    return total;
}

/// Read the entire contents of a file at `path` as newly allocated bytes
pub fn sbReadFileSync(sb: *Superblock, path: []const u8, opts: ReadFileOptions): ([]u8)! {
    const flags = flagsToNumber(opts.flag) ?? return FsError.InvalidFlag;
    const fd = try sb.openFile(path, flags, 0);
    defer {
        sb.closeFile(fd) catch {};
    }
    const file = try sb.getFileByFdMut(fd, "read");
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "read", path, "");
    if (node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "read", path, "");
    }
    const now = sb.nowMs();
    if (opts.encoding == Encoding.Buffer) {
        return node.getBuffer(sb.alloc, now);
    }
    return node.getString(sb.alloc, opts.encoding, now);
}

/// Read the entire contents of an already-open file descriptor `fd`
pub fn sbReadFileFdSync(sb: *Superblock, fd: i32, enc: Encoding): ([]u8)! {
    const file = try sb.getFileByFdMut(fd, "read");
    try file.ensureReadable();
    const node = sb.inodes.getPtr(file.node_ino) ??
        return sb.recordError(ErrorCode.EBADF, "read", "", "");
    if (node.isDirectory()) {
        return sb.recordError(ErrorCode.EISDIR, "read", file.path_snapshot, "");
    }
    const now = sb.nowMs();
    const bytes = node.viewBytes();
    const start = if (file.position < bytes.len) file.position else bytes.len;
    const slice = bytes[start..bytes.len];
    file.position = bytes.len;
    node.touchAtime(now);
    if (enc == Encoding.Buffer) {
        return unsafe { sb.alloc.dupe(u8, slice) };
    }
    return encodeBytes(sb.alloc, slice, enc);
}

/// Read directory entries as a sorted list of names (supports `recursive` and `encoding`)
pub fn sbReaddirSync(
    sb: *Superblock,
    path: []const u8,
    opts: ReaddirOptions,
): std.ArrayListUnmanaged([]u8)! {
    const link_id = try sb.resolveLinkId(path, true, "scandir");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "scandir", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "scandir", path, "");
    if (!node.isDirectory()) {
        return sb.recordError(ErrorCode.ENOTDIR, "scandir", path, "");
    }
    const now = sb.nowMs();
    node.touchAtime(now);

    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (i of 0..out.items.len) {
            unsafe { sb.alloc.free(out.items[i]); }
        }
        out.deinit(sb.alloc);
    }

    if (!opts.recursive) {
        let names = try link.collectSortedChildNames(sb.alloc);
        defer {
            for (i of 0..names.items.len) {
                unsafe { sb.alloc.free(names.items[i]); }
            }
            names.deinit(sb.alloc);
        }
        for (i of 0..names.items.len) {
            try out.append(sb.alloc, try encodeBytes(sb.alloc, names.items[i], opts.encoding));
        }
        return out;
    }

    try collectRecursiveNames(sb, link_id, "", opts.encoding, *out);
    return out;
}

fn collectRecursiveNames(
    sb: *Superblock,
    dir_link_id: u64,
    prefix: []const u8,
    enc: Encoding,
    out: *std.ArrayListUnmanaged([]u8),
): void! {
    let child_names = blk: {
        const dir_link = sb.links.getPtr(dir_link_id) ?? return;
        break :blk try dir_link.collectSortedChildNames(sb.alloc);
    };
    defer {
        for (i of 0..child_names.items.len) {
            unsafe { sb.alloc.free(child_names.items[i]); }
        }
        child_names.deinit(sb.alloc);
    }

    for (i of 0..child_names.items.len) {
        const cname = child_names.items[i];
        let rel = std.ArrayListUnmanaged(u8).empty;
        defer rel.deinit(sb.alloc);
        if (prefix.len > 0) {
            try rel.appendSlice(sb.alloc, prefix);
            try rel.append(sb.alloc, SEP);
        }
        try rel.appendSlice(sb.alloc, cname);
        try out.append(sb.alloc, try encodeBytes(sb.alloc, rel.items, enc));

        const child_id_opt = if (dl := sb.links.getPtr(dir_link_id)) dl.getChildId(cname) else null;
        if (cid := child_id_opt) {
            const is_dir = blk: {
                const cl = sb.links.getPtr(cid) ?? break :blk false;
                const cn = sb.inodes.getPtr(cl.node_ino) ?? break :blk false;
                break :blk cn.isDirectory();
            };
            if (is_dir) {
                try collectRecursiveNames(sb, cid, rel.items, enc, out);
            }
        }
    }
}

/// Read directory entries as `Dirent` structs (supports `recursive` and `encoding`)
pub fn sbReaddirWithFileTypesSync(
    sb: *Superblock,
    path: []const u8,
    opts: ReaddirOptions,
): std.ArrayListUnmanaged(Dirent)! {
    const link_id = try sb.resolveLinkId(path, true, "scandir");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "scandir", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "scandir", path, "");
    if (!node.isDirectory()) {
        return sb.recordError(ErrorCode.ENOTDIR, "scandir", path, "");
    }
    const now = sb.nowMs();
    node.touchAtime(now);

    const parent_abs = try link.getPath(sb.alloc);
    defer { unsafe { sb.alloc.free(parent_abs); } }

    let out = std.ArrayListUnmanaged(Dirent).empty;
    errdefer freeDirentList(sb.alloc, *out);

    try collectDirents(sb, link_id, parent_abs, opts.encoding, opts.recursive, *out);
    return out;
}

fn collectDirents(
    sb: *Superblock,
    dir_link_id: u64,
    dir_abs_path: []const u8,
    enc: Encoding,
    recursive: bool,
    out: *std.ArrayListUnmanaged(Dirent),
): void! {
    let child_names = blk: {
        const dir_link = sb.links.getPtr(dir_link_id) ?? return;
        break :blk try dir_link.collectSortedChildNames(sb.alloc);
    };
    defer {
        for (i of 0..child_names.items.len) {
            unsafe { sb.alloc.free(child_names.items[i]); }
        }
        child_names.deinit(sb.alloc);
    }

    for (i of 0..child_names.items.len) {
        const cname = child_names.items[i];
        const child_id_opt = if (dl := sb.links.getPtr(dir_link_id)) dl.getChildId(cname) else null;
        if (cid := child_id_opt) {
            const cl = sb.links.getPtr(cid) ?? continue;
            const cn = sb.inodes.getPtr(cl.node_ino) ?? continue;
            const entry = try Dirent.init(sb.alloc, cname, dir_abs_path, cn.mode, cn.ino, enc);
            try out.append(sb.alloc, entry);

            if (recursive && cn.isDirectory()) {
                const sub_path = try joinPaths(sb.alloc, dir_abs_path, cname);
                defer { unsafe { sb.alloc.free(sub_path); } }
                try collectDirents(sb, cid, sub_path, enc, true, out);
            }
        }
    }
}

/// Open a directory stream (`Dir`) for iterative reading
pub fn sbOpendirSync(sb: *Superblock, path: []const u8, opts: OpendirOptions): Dir! {
    const entries = try sbReaddirWithFileTypesSync(sb, path, ReaddirOptions{
        .encoding = opts.encoding,
        .with_file_types = true,
        .recursive = false,
    });
    const abs = try sb.resolveUserPath(path);
    defer { unsafe { sb.alloc.free(abs); } }
    return Dir.init(sb.alloc, abs, entries, opts.buffer_size);
}

/// Read the raw target string of a symbolic link at `path`
pub fn sbReadlinkSync(sb: *Superblock, path: []const u8, enc: Encoding): ([]u8)! {
    const link_id = try sb.resolveLinkId(path, false, "readlink");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "readlink", path, "");
    const node = sb.inodes.getPtr(link.node_ino) ??
        return sb.recordError(ErrorCode.ENOENT, "readlink", path, "");
    if (!node.isSymlink()) {
        return sb.recordError(ErrorCode.EINVAL, "readlink", path, "");
    }
    const target = node.getSymlink() ??
        return sb.recordError(ErrorCode.EINVAL, "readlink", path, "");
    if (enc == Encoding.Buffer) {
        return unsafe { sb.alloc.dupe(u8, target) };
    }
    return encodeBytes(sb.alloc, target, enc);
}

/// Compute the canonical absolute pathname of `path` by resolving all symbolic links and relative segments
pub fn sbRealpathSync(sb: *Superblock, path: []const u8, enc: Encoding): ([]u8)! {
    const link_id = try sb.resolveLinkId(path, true, "realpath");
    const link = sb.links.getPtr(link_id) ??
        return sb.recordError(ErrorCode.ENOENT, "realpath", path, "");
    const canonical = try link.getPath(sb.alloc);
    if (enc == Encoding.Buffer || enc == Encoding.Utf8) {
        return canonical;
    }
    defer { unsafe { sb.alloc.free(canonical); } }
    return encodeBytes(sb.alloc, canonical, enc);
}

/// Match paths in the virtual filesystem against a glob pattern (`*`, `?`, `[abc]`, `**`)
pub fn sbGlobSync(
    sb: *Superblock,
    pattern: []const u8,
    opts: GlobOptions,
): std.ArrayListUnmanaged([]u8)! {
    try validatePath(pattern);
    const base_cwd = opts.cwd ?? sb.cwd;
    const norm_cwd = try resolvePath(sb.alloc, sb.cwd, base_cwd);
    defer { unsafe { sb.alloc.free(norm_cwd); } }

    const pat_is_abs = pattern.len > 0 && pattern[0] == SEP;
    const norm_pat = if (pat_is_abs)
        try normalizePath(sb.alloc, pattern)
    else
        try normalizePath(sb.alloc, pattern);
    defer { unsafe { sb.alloc.free(norm_pat); } }

    let pat_steps = try splitSteps(sb.alloc, norm_pat);
    defer pat_steps.deinit(sb.alloc);

    const start_path = if (pat_is_abs) "/" else norm_cwd;
    const start_id = try sb.resolveLinkId(start_path, true, "glob");

    let results = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (i of 0..results.items.len) {
            unsafe { sb.alloc.free(results.items[i]); }
        }
        results.deinit(sb.alloc);
    }

    let cur_steps = std.ArrayListUnmanaged([]const u8).empty;
    defer cur_steps.deinit(sb.alloc);

    try walkGlob(sb, start_id, pat_steps.items, pat_is_abs, opts, *cur_steps, *results);
    sortStringSlices(results.items);
    return results;
}

fn walkGlob(
    sb: *Superblock,
    dir_link_id: u64,
    pat_steps: []const []const u8,
    pat_is_abs: bool,
    opts: GlobOptions,
    cur_steps: *std.ArrayListUnmanaged([]const u8),
    results: *std.ArrayListUnmanaged([]u8),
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
        const child_id_opt = if (dl := sb.links.getPtr(dir_link_id)) dl.getChildId(cname) else null;
        const cid = child_id_opt ?? continue;
        const cl = sb.links.getPtr(cid) ?? continue;
        const cn = sb.inodes.getPtr(cl.node_ino) ?? continue;

        try cur_steps.append(sb.alloc, cname);
        defer {
            * = cur_steps.pop();
        }

        const is_dir = cn.isDirectory();
        if (matchGlobSteps(pat_steps, cur_steps.items)) {
            if ((is_dir && opts.include_dirs) || (!is_dir && opts.include_files)) {
                let path_buf = std.ArrayListUnmanaged(u8).empty;
                errdefer path_buf.deinit(sb.alloc);
                if (pat_is_abs) {
                    try path_buf.append(sb.alloc, SEP);
                }
                for (si of 0..cur_steps.items.len) {
                    if (si > 0) try path_buf.append(sb.alloc, SEP);
                    try path_buf.appendSlice(sb.alloc, cur_steps.items[si]);
                }
                try results.append(sb.alloc, try path_buf.toOwnedSlice(sb.alloc));
            }
        }

        if (is_dir) {
            try walkGlob(sb, cid, pat_steps, pat_is_abs, opts, cur_steps, results);
        }
    }
}
