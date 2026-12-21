// High-level capability-based filesystem operations, MaybeOwnedFile, and recursive DirWalker
// (mirrors src/fs/open.rs, create_dir.rs, remove_dir.rs, remove_file.rs, rename.rs, hard_link.rs,
// symlink.rs, read_link.rs, canonicalize.rs, copy.rs, stat.rs, set_permissions.rs, access.rs,
// assert_same_file.rs, maybe_owned_file.rs, file.rs).
const std = @import("std");
import { AmbientAuthority, CapabilityRights, SandboxPolicy } from "./ambient_authority.cp";
import { CapError, CapErrorKind, CapIoError } from "./errors.cp";
import {
    AccessMode,
    Advice,
    DirBuilder,
    DirEntry,
    DirOptions,
    FileTimes,
    FileType,
    FollowSymlinks,
    Metadata,
    OpenOptions,
    Permissions,
    ReadDir,
} from "./fs_types.cp";
import {
    CapDirHandle,
    CapFileHandle,
    canonicalizeBeneath,
    copyBeneath,
    createDirAllBeneath,
    createDirBeneath,
    hardLinkBeneath,
    openBeneath,
    openDirBeneath,
    readDirBeneath,
    readLinkBeneath,
    removeDirAllBeneath,
    removeDirBeneath,
    removeFileBeneath,
    renameBeneath,
    resolvePathBeneathDir,
    setPermissionsBeneath,
    statBeneath,
    symlinkBeneath,
} from "./posix_backend.cp";
import { isAbsolutePath, pathExtension, pathFileName } from "./path_sandbox.cp";
import { SystemTimeSpec } from "./time.cp";

/// A file handle that may either own its descriptor or borrow an existing one
/// (mirrors `cap_primitives::fs::MaybeOwnedFile`).
pub const MaybeOwnedFile = union(enum) {
    owned: CapFileHandle,
    borrowed: std.posix.fd_t,

    pub static fn fromOwned(file: CapFileHandle): MaybeOwnedFile {
        return .{ .owned = file };
    }

    pub static fn fromBorrowed(raw_fd: std.posix.fd_t): MaybeOwnedFile {
        return .{ .borrowed = raw_fd };
    }

    pub fn fd(): std.posix.fd_t {
        return switch (_) {
            .owned => |f| f.fd(),
            .borrowed => |raw| raw,
        };
    }

    pub fn isOwned(): bool {
        return switch (_) {
            .owned => true,
            .borrowed => false,
        };
    }

    pub fn closeIfOwned(*_) {
        switch (_.*) {
            .owned => |*f| f.close(),
            .borrowed => {},
        }
    }
};

/// Open a file relative to `start_dir` with capability confinement (`cap_primitives::fs::open`).
pub fn open(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    options: OpenOptions,
): CapFileHandle! {
    return openBeneath(allocator, start_dir, path, options);
}

/// Open a file using explicit `AmbientAuthority` (`cap_primitives::fs::open_ambient`).
pub fn openAmbient(
    allocator: std.mem.Allocator,
    path: []const u8,
    options: OpenOptions,
    auth: AmbientAuthority,
): CapFileHandle! {
    if (path.len == 0) {
        return CapIoError.InvalidInput;
    }
    if (isAbsolutePath(path)) {
        const slash = std.mem.lastIndexOfScalar(u8, path, '/') orelse return CapIoError.InvalidInput;
        const parent_path = if (slash == 0) "/" else path[0..slash];
        const base = path[slash + 1..];
        if (base.len == 0) {
            return CapIoError.InvalidInput;
        }
        let parent = try CapDirHandle.openAmbient(parent_path, auth);
        defer parent.close();
        return openBeneath(allocator, parent, base, options);
    }
    let cwd_cap = try CapDirHandle.openAmbient(".", auth);
    defer cwd_cap.close();
    return openBeneath(allocator, cwd_cap, path, options);
}

/// Open a directory relative to `start_dir` (`cap_primitives::fs::open_dir`).
pub fn openDir(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): CapDirHandle! {
    return openDirBeneath(allocator, start_dir, path);
}

/// Open a directory using explicit `AmbientAuthority` (`cap_primitives::fs::open_ambient_dir`).
pub fn openAmbientDir(path: []const u8, auth: AmbientAuthority): CapDirHandle! {
    return CapDirHandle.openAmbient(path, auth);
}

/// Open a directory without following a symlink on the final component.
pub fn openDirNoFollow(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): CapDirHandle! {
    const meta = try statBeneath(allocator, start_dir, path, .no);
    if (meta.isSymlink()) {
        return CapIoError.SymlinkLoop;
    }
    if (!meta.isDir()) {
        return CapIoError.NotADirectory;
    }
    return openDirBeneath(allocator, start_dir, path);
}

/// Create a single directory beneath `start_dir` (`cap_primitives::fs::create_dir`).
pub fn createDir(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    options: DirOptions,
): void! {
    return createDirBeneath(allocator, start_dir, path, options);
}

/// Recursively create directories beneath `start_dir` (`cap_primitives::fs::create_dir_all`).
pub fn createDirAll(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    options: DirOptions,
): void! {
    return createDirAllBeneath(allocator, start_dir, path, options);
}

/// Create directory according to a `DirBuilder` configuration.
pub fn createDirWithBuilder(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    builder: DirBuilder,
): void! {
    if (builder.isRecursive()) {
        return createDirAllBeneath(allocator, start_dir, path, builder.options);
    }
    return createDirBeneath(allocator, start_dir, path, builder.options);
}

/// Remove an empty directory beneath `start_dir` (`cap_primitives::fs::remove_dir`).
pub fn removeDir(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): void! {
    return removeDirBeneath(allocator, start_dir, path);
}

/// Recursively remove a directory tree beneath `start_dir` (`cap_primitives::fs::remove_dir_all`).
pub fn removeDirAll(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): void! {
    return removeDirAllBeneath(allocator, start_dir, path);
}

/// Remove a file or symbolic link beneath `start_dir` (`cap_primitives::fs::remove_file`).
pub fn removeFile(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): void! {
    return removeFileBeneath(allocator, start_dir, path);
}

/// Rename a file or directory between two capability directories (`cap_primitives::fs::rename`).
pub fn rename(
    allocator: std.mem.Allocator,
    old_start: CapDirHandle,
    old_path: []const u8,
    new_start: CapDirHandle,
    new_path: []const u8,
): void! {
    return renameBeneath(allocator, old_start, old_path, new_start, new_path);
}

/// Create a hard link between two capability directories (`cap_primitives::fs::hard_link`).
pub fn hardLink(
    allocator: std.mem.Allocator,
    old_start: CapDirHandle,
    old_path: []const u8,
    new_start: CapDirHandle,
    new_path: []const u8,
): void! {
    return hardLinkBeneath(allocator, old_start, old_path, new_start, new_path);
}

/// Create a capability-safe symbolic link beneath `start_dir` (`cap_primitives::fs::symlink`).
pub fn symlink(
    allocator: std.mem.Allocator,
    original: []const u8,
    start_dir: CapDirHandle,
    link_path: []const u8,
): void! {
    return symlinkBeneath(allocator, start_dir, original, link_path);
}

/// Alias for `symlink` matching `cap_primitives::fs::symlink_contents`.
pub fn symlinkContents(
    allocator: std.mem.Allocator,
    original: []const u8,
    start_dir: CapDirHandle,
    link_path: []const u8,
): void! {
    return symlinkBeneath(allocator, start_dir, original, link_path);
}

/// Read the target of a symbolic link beneath `start_dir`, rejecting absolute escape targets.
pub fn readLink(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): ([]u8)! {
    return readLinkBeneath(allocator, start_dir, path, false);
}

/// Read the raw target of a symbolic link beneath `start_dir` without filtering absolute targets.
pub fn readLinkContents(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): ([]u8)! {
    return readLinkBeneath(allocator, start_dir, path, true);
}

/// Canonicalize a path beneath `start_dir` (`cap_primitives::fs::canonicalize`).
pub fn canonicalize(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): ([]u8)! {
    return canonicalizeBeneath(allocator, start_dir, path);
}

/// Copy file contents between two capability directories (`cap_primitives::fs::copy`).
pub fn copy(
    allocator: std.mem.Allocator,
    src_start: CapDirHandle,
    src_path: []const u8,
    dst_start: CapDirHandle,
    dst_path: []const u8,
): u64! {
    return copyBeneath(allocator, src_start, src_path, dst_start, dst_path);
}

/// Query metadata beneath `start_dir` with explicit symlink-following behavior (`cap_primitives::fs::stat`).
pub fn stat(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    follow: FollowSymlinks,
): Metadata! {
    return statBeneath(allocator, start_dir, path, follow);
}

/// Query metadata following symlinks (`metadata`).
pub fn metadata(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): Metadata! {
    return statBeneath(allocator, start_dir, path, .yes);
}

/// Query metadata without following the final symlink (`symlink_metadata`).
pub fn symlinkMetadata(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): Metadata! {
    return statBeneath(allocator, start_dir, path, .no);
}

/// Update permissions on a path beneath `start_dir` (`cap_primitives::fs::set_permissions`).
pub fn setPermissions(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    perms: Permissions,
): void! {
    return setPermissionsBeneath(allocator, start_dir, path, perms);
}

/// Read directory entries beneath `start_dir` (`cap_primitives::fs::read_dir`).
pub fn readDir(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): ReadDir! {
    return readDirBeneath(allocator, start_dir, path);
}

/// Check accessibility of a path beneath `start_dir` (`cap_primitives::fs::access`).
pub fn access(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    mode: AccessMode,
    follow: FollowSymlinks,
): void! {
    const meta = try statBeneath(allocator, start_dir, path, follow);
    const perm_bits = meta.perms().unixMode();
    if (mode.read && (perm_bits & 0o444) == 0) {
        return CapIoError.PermissionDenied;
    }
    if (mode.write && (perm_bits & 0o222) == 0) {
        return CapIoError.PermissionDenied;
    }
    if (mode.execute && (perm_bits & 0o111) == 0) {
        return CapIoError.PermissionDenied;
    }
}

/// Return true if `path` exists beneath `start_dir` (errors are mapped to false).
pub fn exists(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): bool {
    const m = statBeneath(allocator, start_dir, path, .yes) catch {
        return false;
    };
    * = m;
    return true;
}

/// Checked existence probe: returns `false` on `NotFound`, propagates sandbox/permission errors.
pub fn tryExists(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): bool! {
    const m = statBeneath(allocator, start_dir, path, .yes) catch |e| {
        if (e == CapIoError.NotFound) {
            return false;
        }
        return e;
    };
    * = m;
    return true;
}

/// Return true if `path` exists beneath `start_dir` and is a directory.
pub fn isDir(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): bool {
    const m = statBeneath(allocator, start_dir, path, .yes) catch {
        return false;
    };
    return m.isDir();
}

/// Return true if `path` exists beneath `start_dir` and is a regular file.
pub fn isFile(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): bool {
    const m = statBeneath(allocator, start_dir, path, .yes) catch {
        return false;
    };
    return m.isFile();
}

/// Return true if `path` exists beneath `start_dir` and is a symbolic link (without following it).
pub fn isSymlink(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
): bool {
    const m = statBeneath(allocator, start_dir, path, .no) catch {
        return false;
    };
    return m.isSymlink();
}

/// Convenience helper: read an entire file beneath `start_dir` into an allocated byte slice.
pub fn readToEnd(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    max_bytes: usize,
): ([]u8)! {
    let f = try openBeneath(allocator, start_dir, path, OpenOptions.readOnly());
    defer f.close();
    return f.readAll(allocator, max_bytes);
}

/// Convenience helper: write `contents` to a file beneath `start_dir`, creating or truncating it.
pub fn writeAll(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    contents: []const u8,
): void! {
    let f = try openBeneath(allocator, start_dir, path, OpenOptions.writeCreate());
    defer f.close();
    try f.writeAll(contents);
}

/// Convenience helper: append `contents` to a file beneath `start_dir`, creating it if missing.
pub fn appendAll(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    path: []const u8,
    contents: []const u8,
): void! {
    let opts = OpenOptions.init();
    * = opts.setWrite(true).setAppend(true).setCreate(true);
    let f = try openBeneath(allocator, start_dir, path, opts);
    defer f.close();
    try f.writeAll(contents);
}

/// Verify that two open file handles refer to the exact same inode (`assert_same_file`).
pub fn assertSameFile(a: CapFileHandle, b: CapFileHandle): void! {
    const same = try a.isSameFile(b);
    if (!same) {
        return CapIoError.InvalidInput;
    }
}

/// Open-unchecked error classification matching `cap_primitives::fs::OpenUncheckedError`.
pub const OpenUncheckedError = union(enum) {
    symlink: CapError,
    not_found: CapError,
    other: CapError,

    pub fn isSymlink(): bool {
        return switch (_) {
            .symlink => true,
            else => false,
        };
    }

    pub fn isNotFound(): bool {
        return switch (_) {
            .not_found => true,
            else => false,
        };
    }

    pub fn intoCapError(): CapError {
        return switch (_) {
            .symlink => |e| e,
            .not_found => |e| e,
            .other => |e| e,
        };
    }
};

/// Result item produced by `collectTree` when walking a capability directory recursively.
pub struct WalkEntry {
    rel_path: []u8;
    file_type: FileType;
    depth: usize;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rel_path); }
    }

    pub fn relPath(): []const u8 {
        return _.rel_path;
    }

    pub fn fileName(): ([]const u8)? {
        return pathFileName(_.rel_path);
    }

    pub fn extension(): ([]const u8)? {
        return pathExtension(_.rel_path);
    }
}

/// Recursively collect all entries beneath `start_dir/rel_root` up to `max_depth` (0 = unlimited).
/// Does not follow directory symlinks to prevent cycles or escapes.
pub fn collectTree(
    allocator: std.mem.Allocator,
    start_dir: CapDirHandle,
    rel_root: []const u8,
    max_depth: usize,
): std.ArrayListUnmanaged(WalkEntry)! {
    let results: std.ArrayListUnmanaged(WalkEntry) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < results.items.len) {
            results.items[i].deinit(allocator);
            i += 1;
        }
        results.deinit(allocator);
    }

    let stack_paths: std.ArrayListUnmanaged([]u8) = .empty;
    let stack_depths: std.ArrayListUnmanaged(usize) = .empty;
    defer {
        let i: usize = 0;
        while (i < stack_paths.items.len) {
            unsafe { allocator.free(stack_paths.items[i]); }
            i += 1;
        }
        stack_paths.deinit(allocator);
        stack_depths.deinit(allocator);
    }

    const start_copy = try unsafe { allocator.dupe(u8, rel_root) };
    try stack_paths.append(allocator, start_copy);
    try stack_depths.append(allocator, 0);

    while (stack_paths.items.len > 0) {
        const cur_rel = stack_paths.pop().?;
        const cur_depth = stack_depths.pop().?;
        defer { unsafe { allocator.free(cur_rel); } }

        let rd = try readDirBeneath(allocator, start_dir, cur_rel);
        defer rd.deinit();

        while (ent := rd.next()) {
            const child_rel = if (std.mem.eql(u8, cur_rel, "."))
                try unsafe { allocator.dupe(u8, ent.fileName()) }
            else
                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ cur_rel, ent.fileName() });
            errdefer { unsafe { allocator.free(child_rel); } }

            try results.append(allocator, .{
                .rel_path = child_rel,
                .file_type = ent.fileType(),
                .depth = cur_depth + 1,
            });

            if (ent.fileType().isDir() && (max_depth == 0 || cur_depth + 1 < max_depth)) {
                const next_copy = try unsafe { allocator.dupe(u8, child_rel) };
                try stack_paths.append(allocator, next_copy);
                try stack_depths.append(allocator, cur_depth + 1);
            }
        }
    }

    return results;
}

/// Free all entries in a list returned by `collectTree`.
pub fn freeWalkEntries(allocator: std.mem.Allocator, list: *std.ArrayListUnmanaged(WalkEntry)) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(allocator);
        i += 1;
    }
    list.deinit(allocator);
}
