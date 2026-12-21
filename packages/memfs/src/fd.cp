// packages/memfs/src/fd.cp
// Open file descriptor table entry (File) tracking flags, cursor position, inode & link references
// Migrated from @jsonjoy.com/fs-core/lib/File.js

const std = @import("std");
import {
    flagsCanRead,
    flagsCanWrite,
    flagsHasAppend,
    flagsHasTrunc,
    flagsHasDirectory,
} from "./constants.cp";
import { FsError } from "./errors.cp";

/// Represents an open file descriptor in the virtual filesystem
pub struct File {
    pub fd: i32,
    pub link_id: u64,
    pub node_ino: u64,
    pub flags: u32,
    pub position: usize,
    pub closed: bool,
    pub path_snapshot: []u8,

    /// Create a new open File descriptor record
    pub static fn init(
        alloc: std.mem.Allocator,
        fd: i32,
        link_id: u64,
        node_ino: u64,
        flags: u32,
        path_snapshot: []const u8,
    ): File! {
        const owned_path = try unsafe { alloc.dupe(u8, path_snapshot) };
        return File{
            .fd = fd,
            .link_id = link_id,
            .node_ino = node_ino,
            .flags = flags,
            .position = 0,
            .closed = false,
            .path_snapshot = owned_path,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path_snapshot); }
        _.path_snapshot = &.{};
        _.closed = true;
    }

    pub fn canRead(): bool {
        return flagsCanRead(_.flags);
    }

    pub fn canWrite(): bool {
        return flagsCanWrite(_.flags);
    }

    pub fn isAppend(): bool {
        return flagsHasAppend(_.flags);
    }

    pub fn isTrunc(): bool {
        return flagsHasTrunc(_.flags);
    }

    pub fn isDirectoryFlag(): bool {
        return flagsHasDirectory(_.flags);
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Return current cursor position
    pub fn tell(): usize {
        return _.position;
    }

    /// Seek to an explicit byte offset
    pub fn seek(*_, pos: usize) {
        _.position = pos;
    }

    /// Advance cursor position by `delta` bytes
    pub fn advance(*_, delta: usize) {
        _.position += delta;
    }

    /// Close this descriptor record
    pub fn markClosed(*_) {
        _.closed = true;
    }

    /// Validate that this descriptor is open and readable
    pub fn ensureReadable(): void! {
        if (_.closed) return FsError.EBADF;
        if (!_.canRead()) return FsError.EBADF;
    }

    /// Validate that this descriptor is open and writable
    pub fn ensureWritable(): void! {
        if (_.closed) return FsError.EBADF;
        if (!_.canWrite()) return FsError.EBADF;
    }
}
