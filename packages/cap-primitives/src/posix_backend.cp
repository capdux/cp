// Real POSIX/Linux capability-safe filesystem backend (mirrors src/rustix/fs/).
// Performs real directory-confined open, create, stat, symlink, rename, remove, readDir, and copy
// using `std.fs.Dir` / `std.posix` while strictly enforcing beneath-root confinement and symlink checks.
const std = @import("std");
import { AmbientAuthority, CapabilityRights } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import {
    AccessMode,
    DirOptions,
    FileTimes,
    FileType,
    FollowSymlinks,
    Metadata,
    OpenOptions,
    Permissions,
    ReadDir,
} from "./fs_types.cp";
import { ManualResolver, prepareParentOp } from "./manually_open.cp";
import { MAX_SYMLINK_EXPANSIONS, isAbsolutePath, isPathBeneathRoot, stripRootPrefix } from "./path_sandbox.cp";
import { PosixStatRaw, computeOFlags, metadataFromZigFileStat } from "./posix_flags.cp";
import { SystemTime } from "./time.cp";

/// Capability-confined directory handle wrapping an open OS directory descriptor (`std.fs.Dir`).
pub struct CapDirHandle {
    dir: std.fs.Dir;
    rights: CapabilityRights = CapabilityRights.full();
    owned: bool = true;

    /// Open a directory using explicit `AmbientAuthority` (mirrors `open_ambient_dir`).
    pub static fn openAmbient(path: []const u8, _auth: AmbientAuthority): CapDirHandle! {
        * = _auth;
        if (path.len == 0) {
            return CapIoError.InvalidInput;
        }
        const d = if (isAbsolutePath(path))
            std.fs.openDirAbsolute(path, .{ .iterate = true }) catch |e| return mapZigFsError(e)
        else
            std.fs.cwd().openDir(path, .{ .iterate = true }) catch |e| return mapZigFsError(e);
        return .{
            .dir = d,
            .rights = CapabilityRights.full(),
            .owned = true,
        };
    }

    pub static fn fromStdDir(dir: std.fs.Dir, rights: CapabilityRights): CapDirHandle {
        return .{
            .dir = dir,
            .rights = rights,
            .owned = true,
        };
    }

    pub fn close(*_) {
        if (_.owned) {
            _.dir.close();
            _.owned = false;
        }
    }

    pub fn fd(): std.posix.fd_t {
        return _.dir.fd;
    }

    pub fn rightsMask(): CapabilityRights {
        return _.rights;
    }

    /// Attenuate rights on a cloned view of this directory handle.
    pub fn tryCloneWithRights(allowed: CapabilityRights): CapDirHandle! {
        const dup_fd = std.posix.dup(_.dir.fd) catch |e| return mapZigFsError(e);
        return .{
            .dir = .{ .fd = dup_fd },
            .rights = _.rights.attenuate(allowed),
            .owned = true,
        };
    }

    pub fn tryClone(): CapDirHandle! {
        return _.tryCloneWithRights(_.rights);
    }

    /// Return metadata for this directory handle itself (`fstat`).
    pub fn dirMetadata(): Metadata! {
        const st = std.posix.fstat(_.dir.fd) catch |e| return mapZigFsError(e);
        return PosixStatRaw.fromZigStat(st).toMetadata();
    }

    /// Return true if this directory handle points to the filesystem root (`/`).
    pub fn isRootDir(): bool! {
        const cur = std.posix.fstat(_.dir.fd) catch |e| return mapZigFsError(e);
        const parent = std.posix.fstatat(_.dir.fd, "..", 0) catch |e| return mapZigFsError(e);
        return cur.dev == parent.dev && cur.ino == parent.ino;
    }

    /// Check whether this directory handle and `other` refer to the same underlying inode.
    pub fn isSameDir(other: CapDirHandle): bool! {
        const m1 = try _.dirMetadata();
        const m2 = try other.dirMetadata();
        return m1.isSameFile(m2);
    }
}

/// Capability-confined file handle wrapping an open OS file descriptor (`std.fs.File`).
pub struct CapFileHandle {
    file: std.fs.File;
    owned: bool = true;

    pub static fn fromStdFile(file: std.fs.File): CapFileHandle {
        return .{ .file = file, .owned = true };
    }

    pub fn close(*_) {
        if (_.owned) {
            _.file.close();
            _.owned = false;
        }
    }

    pub fn fd(): std.posix.fd_t {
        return _.file.handle;
    }

    pub fn read(*_, buf: []u8): usize! {
        return _.file.read(buf) catch |e| return mapZigFsError(e);
    }

    pub fn readAll(*_, allocator: std.mem.Allocator, max_bytes: usize): ([]u8)! {
        return _.file.readToEndAlloc(allocator, max_bytes) catch |e| return mapZigFsError(e);
    }

    pub fn write(*_, data: []const u8): usize! {
        return _.file.write(data) catch |e| return mapZigFsError(e);
    }

    pub fn writeAll(*_, data: []const u8): void! {
        _.file.writeAll(data) catch |e| return mapZigFsError(e);
    }

    pub fn seekTo(*_, pos: u64): void! {
        _.file.seekTo(pos) catch |e| return mapZigFsError(e);
    }

    pub fn syncAll(*_): void! {
        _.file.sync() catch |e| return mapZigFsError(e);
    }

    pub fn setLen(*_, size: u64): void! {
        _.file.setEndPos(size) catch |e| return mapZigFsError(e);
    }

    pub fn metadata(): Metadata! {
        const st = std.posix.fstat(_.file.handle) catch |e| return mapZigFsError(e);
        return PosixStatRaw.fromZigStat(st).toMetadata();
    }

    pub fn setPermissions(*_, perms: Permissions): void! {
        std.posix.fchmod(_.file.handle, @intCast(perms.unixMode())) catch |e| return mapZigFsError(e);
    }

    pub fn tryClone(): CapFileHandle! {
        const dup_fd = std.posix.dup(_.file.handle) catch |e| return mapZigFsError(e);
        return .{ .file = .{ .handle = dup_fd }, .owned = true };
    }

    /// Check whether this file descriptor is open for reading and/or writing (`is_file_read_write`).
    pub fn isReadWrite(): struct { read: bool, write: bool }! {
        const flags = std.posix.fcntl(_.file.handle, std.posix.F.GETFL, 0) catch |e| return mapZigFsError(e);
        const acc = flags & 0o3;
        return .{
            .read = acc == 0o0 || acc == 0o2,
            .write = acc == 0o1 || acc == 0o2,
        };
    }

    pub fn isSameFile(other: CapFileHandle): bool! {
        const m1 = try _.metadata();
        const m2 = try other.metadata();
        return m1.isSameFile(m2);
    }
}

/// Map Zig `std.fs` / `std.posix` errors into `CapIoError`.
pub fn mapZigFsError(err: anyerror): CapIoError {
    return switch (err) {
        error.FileNotFound => CapIoError.NotFound,
        error.AccessDenied, error.PermissionDenied => CapIoError.PermissionDenied,
        error.PathAlreadyExists => CapIoError.AlreadyExists,
        error.IsDir => CapIoError.IsADirectory,
        error.NotDir => CapIoError.NotADirectory,
        error.DirNotEmpty => CapIoError.DirectoryNotEmpty,
        error.ReadOnlyFileSystem => CapIoError.ReadOnlyFilesystem,
        error.RenameAcrossMountPoints => CapIoError.CrossesDevices,
        error.SymLinkLoop => CapIoError.SymlinkLoop,
        error.NameTooLong => CapIoError.NameTooLong,
        error.InvalidUtf8, error.BadPathName, error.InvalidArgument => CapIoError.InvalidInput,
        error.OutOfMemory => CapIoError.OutOfMemory,
        error.BrokenPipe => CapIoError.BrokenPipe,
        error.WouldBlock => CapIoError.WouldBlock,
        else => CapIoError.IoFailure,
    };
}

/// Resolve a relative path step-by-step beneath `start_dir`, expanding relative symlinks
/// while rejecting any absolute symlink, `..` root escape, or symlink loop.
/// Returns the verified relative path beneath `start_dir` (owned by `allocator`).
pub fn resolvePathBeneathDir(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
    follow_final: FollowSymlinks,
): ([]u8)! {
    let resolver = try ManualResolver.init(allocator, rel_path, follow_final, MAX_SYMLINK_EXPANSIONS);
    defer resolver.deinit();

    let link_buf: [std.fs.max_path_bytes]u8 = undefined;

    while (true) {
        const step = try resolver.nextStep();
        switch (step) {
            .done => {
                return resolver.currentRelPath(allocator);
            },
            .inspect => |info| {
                const cur_dir_rel = try resolver.currentRelPath(allocator);
                defer allocator.free(cur_dir_rel);

                const candidate_rel = if (std.mem.eql(u8, cur_dir_rel, "."))
                    try allocator.dupe(u8, info.name)
                else
                    try std.fmt.allocPrint(allocator, "{s}/{s}", .{ cur_dir_rel, info.name });
                defer allocator.free(candidate_rel);

                if (info.follow_symlink) {
                    // Check if candidate is a symlink using lstat (`AT.SYMLINK_NOFOLLOW`).
                    const st_opt: std.posix.Stat? = std.posix.fstatat(start_dir.fd(), candidate_rel, std.posix.AT.SYMLINK_NOFOLLOW) catch null;
                    if (st := st_opt) {
                        const ft = FileType.fromPosixMode(@intCast(st.mode));
                        if (ft.isSymlink()) {
                            allocator.free(info.name);
                            const target = std.posix.readlinkat(start_dir.fd(), candidate_rel, &link_buf) catch |e| {
                                return mapZigFsError(e);
                            };
                            try resolver.expandSymlink(target);
                            continue;
                        }
                    }
                }

                try resolver.acceptComponent(info.name);
            },
        }
    }
}

/// Open a file strictly beneath `start_dir` according to `opts`.
pub fn openBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
    opts: OpenOptions,
): CapFileHandle! {
    if (!opts.validate()) {
        return CapIoError.InvalidInput;
    }
    if (opts.read && !start_dir.rights.hasRead()) {
        return CapIoError.PermissionDenied;
    }
    if ((opts.write || opts.append) && !start_dir.rights.hasWrite()) {
        return CapIoError.PermissionDenied;
    }
    if ((opts.create || opts.create_new) && !start_dir.rights.hasCreate()) {
        return CapIoError.PermissionDenied;
    }

    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, opts.follow);
    defer allocator.free(resolved);

    const oflags = try computeOFlags(opts);
    const posix_flags: std.posix.O = @bitCast(oflags.rawBits());
    const fd = std.posix.openat(
        start_dir.fd(),
        resolved,
        posix_flags,
        @intCast(opts.mode),
    ) catch |e| return mapZigFsError(e);

    return CapFileHandle.fromStdFile(.{ .handle = fd });
}

/// Open a subdirectory strictly beneath `start_dir`.
pub fn openDirBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
): CapDirHandle! {
    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, .yes);
    defer allocator.free(resolved);

    const d = start_dir.dir.openDir(resolved, .{ .iterate = true }) catch |e| return mapZigFsError(e);
    return CapDirHandle.fromStdDir(d, start_dir.rights);
}

/// Create a directory strictly beneath `start_dir`.
pub fn createDirBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
    opts: DirOptions,
): void! {
    if (!start_dir.rights.hasCreate()) {
        return CapIoError.PermissionDenied;
    }
    let target = try prepareParentOp(allocator, rel_path);
    defer target.deinit();

    const parent_resolved = try resolvePathBeneathDir(allocator, start_dir, target.parentRel(), .yes);
    defer allocator.free(parent_resolved);

    const full_rel = if (std.mem.eql(u8, parent_resolved, "."))
        try allocator.dupe(u8, target.baseName())
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ parent_resolved, target.baseName() });
    defer allocator.free(full_rel);

    std.posix.mkdirat(start_dir.fd(), full_rel, @intCast(opts.unixMode())) catch |e| return mapZigFsError(e);
}

/// Remove an empty directory strictly beneath `start_dir`.
pub fn removeDirBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
): void! {
    if (!start_dir.rights.hasRemove()) {
        return CapIoError.PermissionDenied;
    }
    let target = try prepareParentOp(allocator, rel_path);
    defer target.deinit();

    const parent_resolved = try resolvePathBeneathDir(allocator, start_dir, target.parentRel(), .yes);
    defer allocator.free(parent_resolved);

    const full_rel = if (std.mem.eql(u8, parent_resolved, "."))
        try allocator.dupe(u8, target.baseName())
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ parent_resolved, target.baseName() });
    defer allocator.free(full_rel);

    std.posix.unlinkat(start_dir.fd(), full_rel, std.posix.AT.REMOVEDIR) catch |e| return mapZigFsError(e);
}

/// Remove a file or symlink strictly beneath `start_dir`.
pub fn removeFileBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
): void! {
    if (!start_dir.rights.hasRemove()) {
        return CapIoError.PermissionDenied;
    }
    let target = try prepareParentOp(allocator, rel_path);
    defer target.deinit();

    const parent_resolved = try resolvePathBeneathDir(allocator, start_dir, target.parentRel(), .yes);
    defer allocator.free(parent_resolved);

    const full_rel = if (std.mem.eql(u8, parent_resolved, "."))
        try allocator.dupe(u8, target.baseName())
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ parent_resolved, target.baseName() });
    defer allocator.free(full_rel);

    std.posix.unlinkat(start_dir.fd(), full_rel, 0) catch |e| return mapZigFsError(e);
}

/// Rename an entry from `old_dir/old_path` to `new_dir/new_path` strictly within capabilities.
pub fn renameBeneath(
    allocator: std.mem.Allocator,
    old_dir: CapDirHandle,
    old_path: []const u8,
    new_dir: CapDirHandle,
    new_path: []const u8,
): void! {
    if (!old_dir.rights.hasRename() || !new_dir.rights.hasRename()) {
        return CapIoError.PermissionDenied;
    }
    let old_t = try prepareParentOp(allocator, old_path);
    defer old_t.deinit();
    let new_t = try prepareParentOp(allocator, new_path);
    defer new_t.deinit();

    const old_p = try resolvePathBeneathDir(allocator, old_dir, old_t.parentRel(), .yes);
    defer allocator.free(old_p);
    const new_p = try resolvePathBeneathDir(allocator, new_dir, new_t.parentRel(), .yes);
    defer allocator.free(new_p);

    const old_full = if (std.mem.eql(u8, old_p, "."))
        try allocator.dupe(u8, old_t.baseName())
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ old_p, old_t.baseName() });
    defer allocator.free(old_full);

    const new_full = if (std.mem.eql(u8, new_p, "."))
        try allocator.dupe(u8, new_t.baseName())
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ new_p, new_t.baseName() });
    defer allocator.free(new_full);

    std.posix.renameat(old_dir.fd(), old_full, new_dir.fd(), new_full) catch |e| return mapZigFsError(e);
}

/// Create a symbolic link at `link_path` pointing to `original` (must be relative for capability safety).
pub fn symlinkBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    original: []const u8,
    link_path: []const u8,
): void! {
    if (!start_dir.rights.hasSymlink()) {
        return CapIoError.PermissionDenied;
    }
    if (isAbsolutePath(original)) {
        return CapIoError.EscapeAttempt;
    }
    let target = try prepareParentOp(allocator, link_path);
    defer target.deinit();

    const parent_resolved = try resolvePathBeneathDir(allocator, start_dir, target.parentRel(), .yes);
    defer allocator.free(parent_resolved);

    const full_rel = if (std.mem.eql(u8, parent_resolved, "."))
        try allocator.dupe(u8, target.baseName())
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ parent_resolved, target.baseName() });
    defer allocator.free(full_rel);

    std.posix.symlinkat(original, start_dir.fd(), full_rel) catch |e| return mapZigFsError(e);
}

/// Read the raw target of a symbolic link beneath `start_dir` (rejecting absolute targets in `readLink`).
pub fn readLinkBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
    allow_escape_target: bool,
): ([]u8)! {
    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, .no);
    defer allocator.free(resolved);

    let buf: [std.fs.max_path_bytes]u8 = undefined;
    const target = std.posix.readlinkat(start_dir.fd(), resolved, &buf) catch |e| return mapZigFsError(e);
    if (!allow_escape_target && isAbsolutePath(target)) {
        return CapIoError.EscapeAttempt;
    }
    return allocator.dupe(u8, target);
}

/// Create a hard link from `old_dir/old_path` to `new_dir/new_path`.
pub fn hardLinkBeneath(
    allocator: std.mem.Allocator,
    old_dir: CapDirHandle,
    old_path: []const u8,
    new_dir: CapDirHandle,
    new_path: []const u8,
): void! {
    if (!old_dir.rights.hasHardLink() || !new_dir.rights.hasHardLink()) {
        return CapIoError.PermissionDenied;
    }
    const old_res = try resolvePathBeneathDir(allocator, old_dir, old_path, .no);
    defer allocator.free(old_res);

    let new_t = try prepareParentOp(allocator, new_path);
    defer new_t.deinit();
    const new_p = try resolvePathBeneathDir(allocator, new_dir, new_t.parentRel(), .yes);
    defer allocator.free(new_p);
    const new_full = if (std.mem.eql(u8, new_p, "."))
        try allocator.dupe(u8, new_t.baseName())
    else
        try std.fmt.allocPrint(allocator, "{s}/{s}", .{ new_p, new_t.baseName() });
    defer allocator.free(new_full);

    std.posix.linkat(old_dir.fd(), old_res, new_dir.fd(), new_full, 0) catch |e| return mapZigFsError(e);
}

/// Stat an entry strictly beneath `start_dir` with explicit symlink follow policy.
pub fn statBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
    follow: FollowSymlinks,
): Metadata! {
    if (!start_dir.rights.hasStat()) {
        return CapIoError.PermissionDenied;
    }
    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, follow);
    defer allocator.free(resolved);

    const flags: u32 = if (follow.shouldFollow()) 0 else std.posix.AT.SYMLINK_NOFOLLOW;
    const st = std.posix.fstatat(start_dir.fd(), resolved, flags) catch |e| return mapZigFsError(e);
    return PosixStatRaw.fromZigStat(st).toMetadata();
}

/// Set permissions on an entry strictly beneath `start_dir`.
pub fn setPermissionsBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
    perms: Permissions,
): void! {
    if (!start_dir.rights.hasSetPermissions()) {
        return CapIoError.PermissionDenied;
    }
    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, .yes);
    defer allocator.free(resolved);

    std.posix.fchmodat(start_dir.fd(), resolved, @intCast(perms.unixMode()), 0) catch |e| return mapZigFsError(e);
}

/// List all entries in a directory strictly beneath `start_dir`.
pub fn readDirBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
): ReadDir! {
    if (!start_dir.rights.hasReadDir()) {
        return CapIoError.PermissionDenied;
    }
    let sub = try openDirBeneath(allocator, start_dir, rel_path);
    defer sub.close();

    let result = ReadDir.init(allocator);
    errdefer result.deinit();

    let iter = sub.dir.iterate();
    while (entry := iter.next() catch |e| return mapZigFsError(e)) {
        const ft: FileType = switch (entry.kind) {
            .file => FileType.file(),
            .directory => FileType.dir(),
            .sym_link => FileType.symlink(),
            .block_device => .{ .kind = .block_device },
            .character_device => .{ .kind = .char_device },
            .named_pipe => .{ .kind = .fifo },
            .unix_domain_socket => .{ .kind = .socket },
            else => .{ .kind = .unknown },
        };
        try result.append(entry.name, ft, 0);
    }

    return result;
}

/// Canonicalize a relative path strictly beneath `start_dir`, returning its canonical relative path.
pub fn canonicalizeBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
): ([]u8)! {
    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, .yes);
    errdefer allocator.free(resolved);
    // Verify the resolved target actually exists.
    * = std.posix.fstatat(start_dir.fd(), resolved, 0) catch |e| return mapZigFsError(e);
    return resolved;
}

/// Copy a file from `src_dir/src_path` to `dst_dir/dst_path`, returning bytes copied.
pub fn copyBeneath(
    allocator: std.mem.Allocator,
    src_dir: CapDirHandle,
    src_path: []const u8,
    dst_dir: CapDirHandle,
    dst_path: []const u8,
): u64! {
    let src_file = try openBeneath(allocator, src_dir, src_path, OpenOptions.readOnly());
    defer src_file.close();

    let dst_file = try openBeneath(allocator, dst_dir, dst_path, OpenOptions.writeCreate());
    defer dst_file.close();

    let buf: [8192]u8 = undefined;
    let total: u64 = 0;
    while (true) {
        const n = try src_file.read(&buf);
        if (n == 0) break;
        try dst_file.writeAll(buf[0..n]);
        total += @as(u64, @intCast(n));
    }
    return total;
}

/// Recursively remove a directory tree strictly beneath `start_dir`.
pub fn removeDirAllBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
): void! {
    if (!start_dir.rights.hasRemove()) {
        return CapIoError.PermissionDenied;
    }
    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, .no);
    defer allocator.free(resolved);
    if (std.mem.eql(u8, resolved, ".")) {
        return CapIoError.InvalidInput;
    }
    start_dir.dir.deleteTree(resolved) catch |e| return mapZigFsError(e);
}

/// Recursively create directories strictly beneath `start_dir`.
pub fn createDirAllBeneath(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_path: []const u8,
    opts: DirOptions,
): void! {
    if (!start_dir.rights.hasCreate()) {
        return CapIoError.PermissionDenied;
    }
    const resolved = try resolvePathBeneathDir(allocator, start_dir, rel_path, .yes);
    defer allocator.free(resolved);
    if (std.mem.eql(u8, resolved, ".")) {
        return;
    }

    let pos: usize = 0;
    while (pos < resolved.len) {
        let next_slash = std.mem.indexOfScalarPos(u8, resolved, pos, '/') orelse resolved.len;
        const prefix = resolved[0..next_slash];
        std.posix.mkdirat(start_dir.fd(), prefix, @intCast(opts.unixMode())) catch |e| {
            if (e != error.PathAlreadyExists) {
                return mapZigFsError(e);
            }
        };
        pos = next_slash + 1;
    }
}
