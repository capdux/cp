// Capability-based File handle (mirrors cap-std/src/fs/file.rs).
const std = @import("std");
import {
    AmbientAuthority,
    CapFileHandle,
    CapIoError,
    Metadata,
    OpenOptions,
    Permissions,
    SeekFrom,
    mapZigFsError,
    openAmbient as primOpenAmbient,
} from "cap-primitives";

/// A reference to an open file on the filesystem (mirrors `cap_std::fs::File`).
pub struct File {
    handle: CapFileHandle;

    pub static fn fromHandle(handle: CapFileHandle): File {
        return .{ .handle = handle };
    }

    pub static fn fromStdFile(file: std.Io.File): File {
        return .{ .handle = CapFileHandle.fromStdFile(file) };
    }

    /// Open a file in read-only mode using explicit `AmbientAuthority`.
    pub static fn openAmbient(allocator: std.mem.Allocator, path: []const u8, auth: AmbientAuthority): File! {
        const h = try primOpenAmbient(allocator, path, OpenOptions.readOnly(), auth);
        return .{ .handle = h };
    }

    /// Create or truncate a file in write-only mode using explicit `AmbientAuthority`.
    pub static fn createAmbient(allocator: std.mem.Allocator, path: []const u8, auth: AmbientAuthority): File! {
        const h = try primOpenAmbient(allocator, path, OpenOptions.writeCreate(), auth);
        return .{ .handle = h };
    }

    /// Open a file with custom `OpenOptions` using explicit `AmbientAuthority`.
    pub static fn openAmbientWith(
        allocator: std.mem.Allocator,
        path: []const u8,
        options: OpenOptions,
        auth: AmbientAuthority,
    ): File! {
        const h = try primOpenAmbient(allocator, path, options, auth);
        return .{ .handle = h };
    }

    pub fn close(*_) {
        _.handle.close();
    }

    pub fn rawFd(): std.posix.fd_t {
        return _.handle.fd();
    }

    pub fn innerHandle(): CapFileHandle {
        return _.handle;
    }

    /// Pull some bytes from this file into `buf`, returning how many bytes were read.
    pub fn read(*_, buf: []u8): usize! {
        return _.handle.read(buf);
    }

    /// Read exact number of bytes to fill `buf`, returning `UnexpectedEof` if EOF is reached early.
    pub fn readExact(*_, buf: []u8): void! {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.handle.read(buf[filled..]);
            if (n == 0) {
                return CapIoError.UnexpectedEof;
            }
            filled += n;
        }
    }

    /// Read all remaining bytes from this file into a newly allocated buffer.
    pub fn readToEnd(*_, allocator: std.mem.Allocator, max_bytes: usize): ([]u8)! {
        return _.handle.readAll(allocator, max_bytes);
    }

    /// Read all remaining bytes and validate UTF-8.
    pub fn readToString(*_, allocator: std.mem.Allocator, max_bytes: usize): ([]u8)! {
        const bytes = try _.handle.readAll(allocator, max_bytes);
        errdefer { unsafe { allocator.free(bytes); } }
        if (!std.unicode.utf8ValidateSlice(bytes)) {
            return CapIoError.InvalidData;
        }
        return bytes;
    }

    /// Write a buffer into this file, returning how many bytes were written.
    pub fn write(*_, data: []const u8): usize! {
        return _.handle.write(data);
    }

    /// Attempt to write an entire buffer into this file.
    pub fn writeAll(*_, data: []const u8): void! {
        return _.handle.writeAll(data);
    }

    /// Positional read at `offset` without moving the file cursor (`pread`).
    pub fn readAt(buf: []u8, offset: u64): usize! {
        const rc = std.c.pread(_.handle.fd(), buf.ptr, buf.len, @intCast(offset));
        if (rc < 0) return CapIoError.IoFailure;
        return @intCast(rc);
    }

    /// Positional write at `offset` without moving the file cursor (`pwrite`).
    pub fn writeAt(data: []const u8, offset: u64): usize! {
        const rc = std.c.pwrite(_.handle.fd(), data.ptr, data.len, @intCast(offset));
        if (rc < 0) return CapIoError.IoFailure;
        return @intCast(rc);
    }

    /// Seek to an offset relative to start, current position, or end of file.
    pub fn seek(*_, pos: SeekFrom): u64! {
        switch (pos) {
            .start => |off| {
                try _.handle.seekTo(off);
                return off;
            },
            .current => |delta| {
                const cur_rc = std.c.lseek(_.handle.fd(), 0, std.c.SEEK.CUR);
                if (cur_rc < 0) return CapIoError.IoFailure;
                const cur: u64 = @intCast(cur_rc);
                const target_i: i128 = @as(i128, cur) + @as(i128, delta);
                if (target_i < 0) return CapIoError.InvalidInput;
                const target: u64 = @intCast(target_i);
                try _.handle.seekTo(target);
                return target;
            },
            .end => |delta| {
                const meta = try _.handle.metadata();
                const target_i: i128 = @as(i128, meta.size()) + @as(i128, delta);
                if (target_i < 0) return CapIoError.InvalidInput;
                const target: u64 = @intCast(target_i);
                try _.handle.seekTo(target);
                return target;
            },
        }
    }

    pub fn streamPosition(): u64! {
        const cur_rc = std.c.lseek(_.handle.fd(), 0, std.c.SEEK.CUR);
        if (cur_rc < 0) return CapIoError.IoFailure;
        return @intCast(cur_rc);
    }

    pub fn rewind(*_): void! {
        try _.handle.seekTo(0);
    }

    /// Synchronize all OS-internal file data and metadata to disk (`fsync`).
    pub fn syncAll(*_): void! {
        return _.handle.syncAll();
    }

    /// Synchronize file data to disk (`fdatasync` / `fsync`).
    pub fn syncData(*_): void! {
        return _.handle.syncAll();
    }

    /// Truncate or extend the underlying file to `size` bytes.
    pub fn setLen(*_, size: u64): void! {
        return _.handle.setLen(size);
    }

    /// Query metadata about the underlying file (`fstat`).
    pub fn metadata(): Metadata! {
        return _.handle.metadata();
    }

    /// Create a new independently owned handle to the same underlying file (`dup`).
    pub fn tryClone(): File! {
        const cloned = try _.handle.tryClone();
        return .{ .handle = cloned };
    }

    /// Change the permissions on the underlying file (`fchmod`).
    pub fn setPermissions(*_, perms: Permissions): void! {
        return _.handle.setPermissions(perms);
    }

    /// Inspect whether this file handle is readable and/or writable.
    pub fn isReadWrite(): struct { read: bool, write: bool }! {
        return _.handle.isReadWrite();
    }

    /// Check whether this file and `other` point to the same underlying inode.
    pub fn isSameFile(other: File): bool! {
        return _.handle.isSameFile(other.handle);
    }
}
