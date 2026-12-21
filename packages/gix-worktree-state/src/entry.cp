// Single-entry checkout, symlink handling, file opening, and executable bit adjustment.
const std = @import("std");
import { exists, isDirectory, mkdir, writeFileSync, remove as fsRemove, rmdir } from "cap:fs";
import { isValidUtf8 } from "cap:utf8";
import {
    EntryMode,
    EntryStat,
    IndexEntry,
    ObjectStore,
    FilterPipeline,
    FilterOutcomeKind,
    FilterDelayMode,
    FsCapabilities,
    ValidateOptions,
    validateEntryPath,
} from "./types.cp";

pub enum ExecutableBitChange: u8 {
    NoChange,
    Set,
    Remove,
}

/// A delayed result of a long-running filter process, which is made available as stream.
pub struct DelayedFilteredStream {
    key: []const u8,
    fs_supports_executable_bit: bool,
    validated_file_path: []u8,
    entry_index: usize,
    entry_path: []const u8,
    processed: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.validated_file_path.len > 0) {
            unsafe { alloc.free(_.validated_file_path); }
            _.validated_file_path = "";
        }
    }
}

pub enum EntryOutcomeKind: u8 {
    Written,
    Delayed,
    DelayedSymlink,
}

pub struct EntryOutcome {
    kind: EntryOutcomeKind,
    bytes: usize,
    delayed: DelayedFilteredStream?,
    entry_index: usize,

    pub static fn written(num_bytes: usize): EntryOutcome {
        return EntryOutcome { kind: EntryOutcomeKind.Written, bytes: num_bytes, delayed: null, entry_index: 0 };
    }

    pub static fn delayedStream(stream: DelayedFilteredStream): EntryOutcome {
        return EntryOutcome { kind: EntryOutcomeKind.Delayed, bytes: 0, delayed: stream, entry_index: stream.entry_index };
    }

    pub static fn delayedSymlink(entry_index: usize): EntryOutcome {
        return EntryOutcome { kind: EntryOutcomeKind.DelayedSymlink, bytes: 0, delayed: null, entry_index: entry_index };
    }

    pub fn asBytes(): usize? {
        if (_.kind == EntryOutcomeKind.Written) return _.bytes;
        return null;
    }
}

pub struct OpenedFile {
    path: []const u8,
    exec_change: ExecutableBitChange,
    create_mode: u32,
}

pub struct EntryChunkOptions {
    fs: FsCapabilities,
    validate: ValidateOptions,
    destination_is_initially_empty: bool,
    overwrite_existing: bool,
    keep_going: bool,
    filter_process_delay: FilterDelayMode,
    delay_symlinks: bool,
}

/// Given the st_mode of a regular file, compute the mode with executable bits safely adjusted.
/// Adds executable bits for whoever has read bits already when `executable` is true;
/// removes all executable bits when false. Clears setuid, setgid, and sticky bits.
pub fn adjustModeExecutableBits(mode: u32, executable: bool): u32 {
    let m: u32 = mode & 0o777;
    if (executable) {
        m |= (m & 0o444) >> 2;
    } else {
        m &= ~@as(u32, 0o111);
    }
    return m;
}

/// Apply chmod on a path using POSIX chmod.
pub fn chmodPath(path: []const u8, mode: u32): !void {
    let zbuf: [4096]u8 = undefined;
    if (path.len >= zbuf.len) return error.NameTooLong;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const rc = unsafe {
        const zpath: [*:0]const u8 = @ptrCast(&zbuf);
        std.c.chmod(zpath, @intCast(mode))
    };
    if (rc != 0) return error.AccessDenied;
}

/// Create directory and all missing parent directories.
pub fn mkdirAll(path: []const u8) {
    if (path.len == 0 || exists(path)) return;
    let buf: [4096]u8 = undefined;
    if (path.len >= buf.len) return;
    @memcpy(buf[0..path.len], path);
    let i: usize = 1;
    while (i < path.len) {
        if (buf[i] == '/') {
            const sub = buf[0..i];
            if (!exists(sub)) mkdir(sub);
        }
        i += 1;
    }
    if (!exists(path)) mkdir(path);
}

/// Check whether `path` is a symbolic link using POSIX `readlink`.
pub fn isSymlinkPath(path: []const u8): bool {
    let zbuf: [4096]u8 = undefined;
    let link_buf: [4096]u8 = undefined;
    if (path.len >= zbuf.len) return false;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const rc = unsafe {
        const zpath: [*:0]const u8 = @ptrCast(&zbuf);
        std.c.readlink(zpath, &link_buf, link_buf.len)
    };
    return rc >= 0;
}

/// Read symbolic link target into `out_buf`, returning the slice of target bytes.
pub fn readSymlinkTarget(path: []const u8, out_buf: []u8): ![]const u8 {
    let zbuf: [4096]u8 = undefined;
    if (path.len >= zbuf.len) return error.NameTooLong;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const rc = unsafe {
        const zpath: [*:0]const u8 = @ptrCast(&zbuf);
        std.c.readlink(zpath, out_buf.ptr, out_buf.len)
    };
    if (rc < 0) return error.NotLink;
    const n: usize = @intCast(rc);
    return out_buf[0..n];
}

/// Create a symbolic link at `link_path` pointing to `target`.
pub fn createSymlink(target: []const u8, link_path: []const u8): !void {
    let tbuf: [4096]u8 = undefined;
    let lbuf: [4096]u8 = undefined;
    if (target.len >= tbuf.len || link_path.len >= lbuf.len) return error.NameTooLong;
    @memcpy(tbuf[0..target.len], target);
    tbuf[target.len] = 0;
    @memcpy(lbuf[0..link_path.len], link_path);
    lbuf[link_path.len] = 0;
    const rc = unsafe {
        const zt: [*:0]const u8 = @ptrCast(&tbuf);
        const zl: [*:0]const u8 = @ptrCast(&lbuf);
        std.c.symlink(zt, zl)
    };
    if (rc != 0) return error.PathAlreadyExists;
}

/// Remove a file, symlink, or directory at `path`.
pub fn tryUnlinkPath(path: []const u8): !void {
    if (isSymlinkPath(path)) {
        fsRemove(path);
        return;
    }
    if (exists(path) && isDirectory(path)) {
        rmdir(path);
        return;
    }
    if (exists(path)) {
        fsRemove(path);
    }
}

/// Ensure all parent directories of `rel_path` exist under `root_dir`.
pub fn ensureParentDirs(alloc: std.mem.Allocator, root_dir: []const u8, rel_path: []const u8, overwrite_existing: bool): !void {
    let i: usize = 0;
    while (i < rel_path.len) {
        if (rel_path[i] == '/') {
            const sub_rel = rel_path[0..i];
            const full_sub = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ root_dir, sub_rel });
            defer { unsafe { alloc.free(full_sub); } }

            if (exists(full_sub) || isSymlinkPath(full_sub)) {
                if (!isDirectory(full_sub) || isSymlinkPath(full_sub)) {
                    if (overwrite_existing) {
                        try tryUnlinkPath(full_sub);
                        mkdir(full_sub);
                    } else {
                        return error.NotDir;
                    }
                }
            } else {
                mkdir(full_sub);
            }
        }
        i += 1;
    }
}

/// Validate destination path and prepare write plan according to checkout flags and executable bit rules.
pub fn openFile(
    path: []const u8,
    destination_is_initially_empty: bool,
    overwrite_existing: bool,
    fs_supports_executable_bit: bool,
    entry_mode: EntryMode,
): !OpenedFile {
    const needs_exec = fs_supports_executable_bit && (entry_mode == EntryMode.FileExecutable);
    const exec_change: ExecutableBitChange = if (needs_exec && destination_is_initially_empty)
        ExecutableBitChange.NoChange
    else if (!fs_supports_executable_bit || destination_is_initially_empty)
        ExecutableBitChange.NoChange
    else if (needs_exec)
        ExecutableBitChange.Set
    else
        ExecutableBitChange.Remove;

    const create_mode: u32 = if (needs_exec) 0o755 else 0o644;
    const exclusive = destination_is_initially_empty && !overwrite_existing;

    if (isSymlinkPath(path)) {
        if (overwrite_existing) {
            fsRemove(path);
        } else {
            return error.PathAlreadyExists;
        }
    } else if (exists(path)) {
        if (isDirectory(path)) {
            if (overwrite_existing) {
                try tryUnlinkPath(path);
            } else {
                return error.IsDir;
            }
        } else if (exclusive) {
            return error.PathAlreadyExists;
        }
    }

    return OpenedFile {
        path: path,
        exec_change: exec_change,
        create_mode: create_mode,
    };
}

/// Write content to `opened.path`, apply executable bit adjustment, and update `entry.stat`.
pub fn finalizeEntry(
    entry: *IndexEntry,
    opened: OpenedFile,
    content: []const u8,
): !void {
    writeFileSync(opened.path, content);

    switch (opened.exec_change) {
        ExecutableBitChange.NoChange => {
            if (opened.create_mode == 0o755) {
                chmodPath(opened.path, 0o755) catch {};
            }
        },
        ExecutableBitChange.Set => {
            chmodPath(opened.path, adjustModeExecutableBits(0o100644, true)) catch {};
        },
        ExecutableBitChange.Remove => {
            chmodPath(opened.path, adjustModeExecutableBits(0o100755, false)) catch {};
        },
    }

    entry.stat = EntryStat.fromSize(content.len);
}

/// Check out a single index entry into `root_dir`.
pub fn checkoutEntry(
    alloc: std.mem.Allocator,
    entry: *IndexEntry,
    entry_index: usize,
    root_dir: []const u8,
    objects: *const ObjectStore,
    filters: *FilterPipeline,
    opts: EntryChunkOptions,
): !EntryOutcome {
    if (!validateEntryPath(entry.path, opts.validate)) {
        return error.InvalidPath;
    }

    try ensureParentDirs(alloc, root_dir, entry.path, opts.overwrite_existing);

    const dest = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ root_dir, entry.path });
    defer { unsafe { alloc.free(dest); } }

    switch (entry.mode) {
        EntryMode.File, EntryMode.FileExecutable => {
            const blob = objects.findBlob(entry.oid) orelse return error.ObjectNotFound;
            const filtered = try filters.convertToWorktree(alloc, blob, entry.path, opts.filter_process_delay);
            defer {
                if (filtered.owned) unsafe { alloc.free(filtered.data); }
            }

            if (filtered.kind == FilterOutcomeKind.Delayed) {
                const owned_dest = try unsafe { alloc.dupe(u8, dest) };
                return EntryOutcome.delayedStream(DelayedFilteredStream {
                    key: filtered.delay_key,
                    fs_supports_executable_bit: opts.fs.executable_bit,
                    validated_file_path: owned_dest,
                    entry_index: entry_index,
                    entry_path: entry.path,
                    processed: false,
                });
            }

            const opened = try openFile(
                dest,
                opts.destination_is_initially_empty,
                opts.overwrite_existing,
                opts.fs.executable_bit,
                entry.mode,
            );
            try finalizeEntry(entry, opened, filtered.data);
            return EntryOutcome.written(filtered.data.len);
        },
        EntryMode.Symlink => {
            const blob = objects.findBlob(entry.oid) orelse return error.ObjectNotFound;
            if (!isValidUtf8(blob)) return error.InvalidUtf8SymlinkTarget;

            if (opts.fs.symlink) {
                if (exists(dest) || isSymlinkPath(dest)) {
                    if (opts.overwrite_existing) {
                        try tryUnlinkPath(dest);
                    } else {
                        return error.PathAlreadyExists;
                    }
                }
                try createSymlink(blob, dest);
            } else {
                const opened = try openFile(
                    dest,
                    opts.destination_is_initially_empty,
                    opts.overwrite_existing,
                    false,
                    entry.mode,
                );
                try finalizeEntry(entry, opened, blob);
            }

            entry.stat.size = @truncate(blob.len);
            return EntryOutcome.written(blob.len);
        },
        EntryMode.Dir, EntryMode.Commit => {
            // Sparse directories and submodules are skipped cleanly.
            return EntryOutcome.written(0);
        },
    }
}
