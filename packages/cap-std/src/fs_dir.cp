// Capability-based Dir (mirrors cap-std/src/fs/dir.rs).
const std = @import("std");
import {
    AmbientAuthority,
    CapDirHandle,
    CapIoError,
    CapabilityRights,
    DirBuilder,
    DirOptions,
    FollowSymlinks,
    Metadata,
    OpenOptions,
    Permissions,
    canonicalize as primCanonicalize,
    copy as primCopy,
    createDir as primCreateDir,
    createDirAll as primCreateDirAll,
    createDirWithBuilder as primCreateDirWithBuilder,
    exists as primExists,
    hardLink as primHardLink,
    isDir as primIsDir,
    isFile as primIsFile,
    isSymlink as primIsSymlink,
    metadata as primMetadata,
    open as primOpen,
    openAmbientDir as primOpenAmbientDir,
    openDir as primOpenDir,
    readLink as primReadLink,
    readLinkContents as primReadLinkContents,
    readToEnd as primReadToEnd,
    removeDir as primRemoveDir,
    removeDirAll as primRemoveDirAll,
    removeFile as primRemoveFile,
    rename as primRename,
    setPermissions as primSetPermissions,
    stat as primStat,
    symlink as primSymlink,
    symlinkContents as primSymlinkContents,
    symlinkMetadata as primSymlinkMetadata,
    tryExists as primTryExists,
    writeAll as primWriteAll,
} from "cap-primitives";
import { File } from "./fs_file.cp";
import { CapReadDir } from "./fs_dir_entry.cp";

/// A reference to an open directory on a filesystem (mirrors `cap_std::fs::Dir`).
/// All path-based operations on `Dir` are strictly confined beneath this directory handle.
pub struct Dir {
    allocator: std.mem.Allocator;
    handle: CapDirHandle;

    /// Open a directory using explicit `AmbientAuthority` (`Dir::open_ambient_dir`).
    pub static fn openAmbientDir(allocator: std.mem.Allocator, path: []const u8, auth: AmbientAuthority): Dir! {
        const h = try primOpenAmbientDir(path, auth);
        return .{
            .allocator = allocator,
            .handle = h,
        };
    }

    pub static fn fromHandle(allocator: std.mem.Allocator, handle: CapDirHandle): Dir {
        return .{
            .allocator = allocator,
            .handle = handle,
        };
    }

    pub fn close(*_) {
        _.handle.close();
    }

    pub fn rawFd(): std.posix.fd_t {
        return _.handle.fd();
    }

    pub fn innerHandle(): CapDirHandle {
        return _.handle;
    }

    /// Create a new independently owned handle to the same directory.
    pub fn tryClone(): Dir! {
        const h = try _.handle.tryClone();
        return .{
            .allocator = _.allocator,
            .handle = h,
        };
    }

    /// Attenuate rights on a cloned handle to this directory.
    pub fn tryCloneWithRights(allowed: CapabilityRights): Dir! {
        const h = try _.handle.tryCloneWithRights(allowed);
        return .{
            .allocator = _.allocator,
            .handle = h,
        };
    }

    /// Open a file in read-only mode beneath this directory (`Dir::open`).
    pub fn open(path: []const u8): File! {
        const h = try primOpen(_.allocator, _.handle, path, OpenOptions.readOnly());
        return File.fromHandle(h);
    }

    /// Open a file with custom `OpenOptions` beneath this directory (`Dir::open_with`).
    pub fn openWith(path: []const u8, options: OpenOptions): File! {
        const h = try primOpen(_.allocator, _.handle, path, options);
        return File.fromHandle(h);
    }

    /// Open a file in write-only mode, creating or truncating it (`Dir::create`).
    pub fn create(path: []const u8): File! {
        const h = try primOpen(_.allocator, _.handle, path, OpenOptions.writeCreate());
        return File.fromHandle(h);
    }

    /// Open a subdirectory beneath this directory (`Dir::open_dir`).
    pub fn openDir(path: []const u8): Dir! {
        const h = try primOpenDir(_.allocator, _.handle, path);
        return .{
            .allocator = _.allocator,
            .handle = h,
        };
    }

    /// Create a single new empty directory beneath this directory (`Dir::create_dir`).
    pub fn createDir(path: []const u8): void! {
        return primCreateDir(_.allocator, _.handle, path, DirOptions.init());
    }

    /// Recursively create a directory and all missing parents (`Dir::create_dir_all`).
    pub fn createDirAll(path: []const u8): void! {
        return primCreateDirAll(_.allocator, _.handle, path, DirOptions.init());
    }

    /// Create a directory using a `DirBuilder` (`Dir::create_dir_with`).
    pub fn createDirWith(path: []const u8, builder: DirBuilder): void! {
        return primCreateDirWithBuilder(_.allocator, _.handle, path, builder);
    }

    /// Remove an empty directory (`Dir::remove_dir`).
    pub fn removeDir(path: []const u8): void! {
        return primRemoveDir(_.allocator, _.handle, path);
    }

    /// Recursively remove a directory and all of its contents (`Dir::remove_dir_all`).
    pub fn removeDirAll(path: []const u8): void! {
        return primRemoveDirAll(_.allocator, _.handle, path);
    }

    /// Remove a file or symbolic link (`Dir::remove_file`).
    pub fn removeFile(path: []const u8): void! {
        return primRemoveFile(_.allocator, _.handle, path);
    }

    /// Rename a file or directory to a new name in `to_dir` (`Dir::rename`).
    pub fn rename(old_path: []const u8, to_dir: Dir, new_path: []const u8): void! {
        return primRename(_.allocator, _.handle, old_path, to_dir.handle, new_path);
    }

    /// Create a hard link from `old_path` in this dir to `new_path` in `to_dir` (`Dir::hard_link`).
    pub fn hardLink(old_path: []const u8, to_dir: Dir, new_path: []const u8): void! {
        return primHardLink(_.allocator, _.handle, old_path, to_dir.handle, new_path);
    }

    /// Create a capability-safe symbolic link (`Dir::symlink`).
    pub fn symlink(original: []const u8, link_path: []const u8): void! {
        return primSymlink(_.allocator, original, _.handle, link_path);
    }

    /// Create a capability-safe symbolic link (`Dir::symlink_contents`).
    pub fn symlinkContents(original: []const u8, link_path: []const u8): void! {
        return primSymlinkContents(_.allocator, original, _.handle, link_path);
    }

    /// Read a symbolic link target, rejecting targets that escape capability confinement (`Dir::read_link`).
    pub fn readLink(path: []const u8): ([]u8)! {
        return primReadLink(_.allocator, _.handle, path);
    }

    /// Read raw symbolic link contents (`Dir::read_link_contents`).
    pub fn readLinkContents(path: []const u8): ([]u8)! {
        return primReadLinkContents(_.allocator, _.handle, path);
    }

    /// Return the canonical relative form of `path` beneath this directory (`Dir::canonicalize`).
    pub fn canonicalize(path: []const u8): ([]u8)! {
        return primCanonicalize(_.allocator, _.handle, path);
    }

    /// Copy the contents of a file in this dir to `to_dir/to_path` (`Dir::copy`).
    pub fn copy(src_path: []const u8, to_dir: Dir, to_path: []const u8): u64! {
        return primCopy(_.allocator, _.handle, src_path, to_dir.handle, to_path);
    }

    /// Query metadata for `path` following symlinks (`Dir::metadata`).
    pub fn metadata(path: []const u8): Metadata! {
        return primMetadata(_.allocator, _.handle, path);
    }

    /// Query metadata for `path` without following the final symlink (`Dir::symlink_metadata`).
    pub fn symlinkMetadata(path: []const u8): Metadata! {
        return primSymlinkMetadata(_.allocator, _.handle, path);
    }

    /// Query metadata for this directory handle itself (`Dir::dir_metadata`).
    pub fn dirMetadata(): Metadata! {
        return _.handle.dirMetadata();
    }

    /// Change permissions on `path` beneath this directory (`Dir::set_permissions`).
    pub fn setPermissions(path: []const u8, perms: Permissions): void! {
        return primSetPermissions(_.allocator, _.handle, path, perms);
    }

    /// Iterate over entries in subdirectory `path` (`Dir::read_dir`).
    pub fn readDir(path: []const u8): CapReadDir! {
        return CapReadDir.init(_.allocator, _.handle, path);
    }

    /// Iterate over entries in this directory itself (`Dir::entries`).
    pub fn entries(): CapReadDir! {
        return CapReadDir.init(_.allocator, _.handle, ".");
    }

    /// Return true if `path` exists beneath this directory (`Dir::exists`).
    pub fn exists(path: []const u8): bool {
        return primExists(_.allocator, _.handle, path);
    }

    /// Checked existence test (`Dir::try_exists`).
    pub fn tryExists(path: []const u8): bool! {
        return primTryExists(_.allocator, _.handle, path);
    }

    /// Return true if `path` is a regular file (`Dir::is_file`).
    pub fn isFile(path: []const u8): bool {
        return primIsFile(_.allocator, _.handle, path);
    }

    /// Return true if `path` is a directory (`Dir::is_dir`).
    pub fn isDir(path: []const u8): bool {
        return primIsDir(_.allocator, _.handle, path);
    }

    /// Return true if `path` is a symbolic link (`Dir::is_symlink`).
    pub fn isSymlink(path: []const u8): bool {
        return primIsSymlink(_.allocator, _.handle, path);
    }

    /// Read the entire contents of a file into a bytes slice (`Dir::read`).
    pub fn read(path: []const u8): ([]u8)! {
        return primReadToEnd(_.allocator, _.handle, path, 64 * 1024 * 1024);
    }

    /// Read the entire contents of a file into a validated UTF-8 string (`Dir::read_to_string`).
    pub fn readToString(path: []const u8): ([]u8)! {
        const bytes = try primReadToEnd(_.allocator, _.handle, path, 64 * 1024 * 1024);
        errdefer { unsafe { _.allocator.free(bytes); } }
        if (!std.unicode.utf8ValidateSlice(bytes)) {
            return CapIoError.InvalidData;
        }
        return bytes;
    }

    /// Write a slice as the entire contents of a file (`Dir::write`).
    pub fn write(path: []const u8, contents: []const u8): void! {
        return primWriteAll(_.allocator, _.handle, path, contents);
    }

    /// Check if this directory handle points to the filesystem root (`/`).
    pub fn isRootDir(): bool! {
        return _.handle.isRootDir();
    }

    /// Check if this directory and `other` point to the same underlying directory inode.
    pub fn isSameDir(other: Dir): bool! {
        return _.handle.isSameDir(other.handle);
    }
}
