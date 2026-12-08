// async-fs/src/file.cp — Buffered async-fs File handle with read, write, seek, sync, metadata
const std = @import("std");
import {
    FD,
    open as sysOpen,
    close as sysClose,
    read as sysRead,
    write as sysWrite,
    pread as sysPread,
    pwrite as sysPwrite,
    lseek as sysLseek,
    ftruncate as sysFtruncate,
    fchmod as sysFchmod,
    fsync as sysFsync,
    fdatasync as sysFdatasync,
    fstat as sysFstat,
    dupFd as sysDupFd,
    O_RDONLY,
    O_WRONLY,
    O_CREAT,
    O_TRUNC,
    O_CLOEXEC,
} from "cap:sys";
import { AsyncFsError, Metadata, Permissions } from "./metadata.cp";
import { OpenOptions, SeekFrom } from "./open_options.cp";

/// Open file handle mirroring `async_fs::File`.
pub struct File {
    fd: FD,
    is_open: bool,

    pub static fn fromFd(fd: FD): File {
        return File { fd: fd, is_open: fd.isValid() };
    }

    pub static fn fromRawFd(raw: i32): File {
        return File { fd: FD { raw: raw }, is_open: raw >= 0 };
    }

    /// Open a file in read-only mode (`async_fs::File::open`).
    pub static fn open(path: []const u8): !File {
        const fd = try sysOpen(path, O_RDONLY | O_CLOEXEC, 0);
        return File { fd: fd, is_open: true };
    }

    /// Open a file in write-only mode, creating it if missing and truncating if existing (`async_fs::File::create`).
    pub static fn create(path: []const u8): !File {
        const fd = try sysOpen(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0o666);
        return File { fd: fd, is_open: true };
    }

    /// Open a file using custom `OpenOptions`.
    pub static fn openWithOptions(path: []const u8, opts: OpenOptions): !File {
        const flags = try opts.toPosixFlags();
        const fd = try sysOpen(path, flags, opts.creationMode());
        return File { fd: fd, is_open: true };
    }

    pub fn asRawFd(): i32 {
        return _.fd.raw;
    }

    pub fn intoRawFd(*_): i32 {
        const raw = _.fd.raw;
        _.fd = FD.invalid;
        _.is_open = false;
        return raw;
    }

    pub fn isOpen(): bool {
        return _.is_open;
    }

    /// Read some bytes into `buf`, returning the number of bytes read (`0` on EOF).
    pub fn read(buf: []u8): !usize {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysRead(_.fd, buf);
    }

    /// Read the exact number of bytes required to fill `buf`, or return `UnexpectedEof`.
    pub fn readExact(buf: []u8): !void {
        let off: usize = 0;
        while (off < buf.len) {
            const n = try _.read(buf[off..]);
            if (n == 0) return AsyncFsError.UnexpectedEof;
            off += n;
        }
    }

    /// Read all remaining bytes from the current position until EOF.
    pub fn readToEnd(alloc: std.mem.Allocator): ![]u8 {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let chunk: [8192]u8 = undefined;
        while (true) {
            const n = try _.read(&chunk);
            if (n == 0) break;
            try out.appendSlice(alloc, chunk[0..n]);
        }
        return out.toOwnedSlice(alloc);
    }

    /// Read all remaining bytes and validate UTF-8 (`AsyncReadExt::read_to_string`).
    pub fn readToString(alloc: std.mem.Allocator): ![]u8 {
        const bytes = try _.readToEnd(alloc);
        errdefer alloc.free(bytes);
        if (!std.unicode.utf8ValidateSlice(bytes)) {
            return AsyncFsError.InvalidUtf8;
        }
        return bytes;
    }

    /// Write a slice of bytes, returning how many bytes were written.
    pub fn write(data: []const u8): !usize {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysWrite(_.fd, data);
    }

    /// Write the entire `data` slice until all bytes are written.
    pub fn writeAll(data: []const u8): !void {
        let off: usize = 0;
        while (off < data.len) {
            const n = try _.write(data[off..]);
            if (n == 0) return AsyncFsError.IoError;
            off += n;
        }
    }

    /// Positional read without modifying the file offset.
    pub fn readAt(buf: []u8, offset: u64): !usize {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysPread(_.fd, buf, @intCast(offset));
    }

    /// Positional write without modifying the file offset.
    pub fn writeAt(data: []const u8, offset: u64): !usize {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysPwrite(_.fd, data, @intCast(offset));
    }

    /// Flush any buffered writes (no-op for unbuffered FD, validates open state).
    pub fn flush(): !void {
        if (!_.is_open) return AsyncFsError.ClosedFile;
    }

    /// Seek to an offset in the file and return the new absolute position.
    pub fn seek(pos: SeekFrom): !u64 {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysLseek(_.fd, pos.offset, pos.whence.toPosix());
    }

    /// Return the current cursor position in the file.
    pub fn streamPosition(): !u64 {
        return _.seek(SeekFrom.current(0));
    }

    /// Rewind the file cursor to byte offset 0.
    pub fn rewind(): !void {
        * = try _.seek(SeekFrom.start(0));
    }

    /// Sync all OS-internal metadata and data to disk (`fsync`).
    pub fn syncAll(): !void {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysFsync(_.fd);
    }

    /// Sync file data to disk without necessarily syncing metadata (`fdatasync`).
    pub fn syncData(): !void {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysFdatasync(_.fd);
    }

    /// Truncate or extend the underlying file to `size` bytes (`ftruncate`).
    pub fn setLen(size: u64): !void {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysFtruncate(_.fd, size);
    }

    /// Query `Metadata` for this open file (`fstat`).
    pub fn metadata(): !Metadata {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        const st = try sysFstat(_.fd);
        return Metadata.fromStat(st);
    }

    /// Change permissions on this open file (`fchmod`).
    pub fn setPermissions(perm: Permissions): !void {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        return sysFchmod(_.fd, perm.mode());
    }

    /// Duplicate the underlying file descriptor into an independent `File` handle.
    pub fn tryClone(): !File {
        if (!_.is_open) return AsyncFsError.ClosedFile;
        const dup = try sysDupFd(_.fd);
        return File.fromFd(dup);
    }

    /// Close the underlying file descriptor.
    pub fn close(*_) {
        if (_.is_open) {
            sysClose(_.fd);
            _.fd = FD.invalid;
            _.is_open = false;
        }
    }
}
