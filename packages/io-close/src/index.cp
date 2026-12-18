// Source: crates.io/io-close@0.3.7 (https://gitlab.com/wufz/io-close, MIT OR Apache-2.0) | Upstream LOC: 250 -> CP LOC: 290 (116.0%)
//
// Explicit error-preserving close utilities for I/O writers containing OS
// resource handles (such as file descriptors). Unlike implicit drop/close
// which silently discards close(2) errors (e.g. deferred EIO/ENOSPC/EDQUOT
// on NFS or disk quota), `close()` flushes buffered data and surfaces the
// first I/O error from either flushing or closing the underlying handle.

const std = @import("std");

/// Errors that may be surfaced when explicitly flushing or closing a handle.
pub const CloseError = error {
    BadFileDescriptor,
    InputOutput,
    NoSpaceLeft,
    DiskQuota,
    AccessDenied,
    BrokenPipe,
    WouldBlock,
    NotOpenForWriting,
    AlreadyClosed,
    Unexpected,
};

/// Map a POSIX errno value from `close(2)` into a `CloseError`.
///
/// Following Linux/POSIX semantics and upstream `io-close`: `EINTR` is NOT
/// treated as an error (the file descriptor state is closed on Linux).
pub fn mapErrno(err: std.posix.E): CloseError? {
    return switch (err) {
        .SUCCESS, .INTR => null,
        .BADF => CloseError.BadFileDescriptor,
        .IO => CloseError.InputOutput,
        .NOSPC => CloseError.NoSpaceLeft,
        .DQUOT => CloseError.DiskQuota,
        .ACCES, .PERM => CloseError.AccessDenied,
        .PIPE => CloseError.BrokenPipe,
        .AGAIN => CloseError.WouldBlock,
        else => CloseError.Unexpected,
    };
}

/// Explicitly close a raw POSIX file descriptor, returning any OS error
/// reported by `close(2)` (treating `EINTR` as success, matching upstream).
pub fn closeRawFd(fd: std.posix.fd_t): CloseError!void {
    const rc = std.c.close(fd);
    if (rc != -1) {
        return;
    }
    const err_no = std.posix.errno(rc);
    if (mapped := mapErrno(err_no)) {
        return mapped;
    }
}

/// Close any writer value that implements a `close(*_)` method.
pub fn closeWriter(writer: anytype): !void {
    try writer.close();
}

/// An OS file writer whose `close()` flushes and checks the `close(2)` return
/// value instead of silently discarding errors.
pub struct ClosableFile {
    pub fd: std.posix.fd_t,
    pub closed: bool,

    /// Wrap an existing raw file descriptor, taking ownership of it.
    pub static fn fromRawFd(fd: std.posix.fd_t): ClosableFile {
        return ClosableFile {
            fd: fd,
            closed: false,
        };
    }

    /// Create (or truncate) a file at `path` for writing.
    pub static fn create(path: []const u8): !ClosableFile {
        let path_buf: [std.fs.max_path_bytes]u8 = undefined;
        if (path.len >= path_buf.len) {
            return error.NameTooLong;
        }
        @memcpy(path_buf[0..path.len], path);
        path_buf[path.len] = 0;
        const path_z: [*:0]const u8 = path_buf[0..path.len :0].ptr;
        const flags: std.c.O = .{
            .ACCMODE = .WRONLY,
            .CREAT = true,
            .TRUNC = true,
        };
        const rc = std.c.open(path_z, flags, @as(std.c.mode_t, 0o666));
        if (rc < 0) {
            const err_no = std.posix.errno(rc);
            if (mapped := mapErrno(err_no)) {
                return mapped;
            }
            return CloseError.Unexpected;
        }
        return ClosableFile {
            fd: rc,
            closed: false,
        };
    }

    /// Returns `true` if this file handle has already been closed.
    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Return the underlying raw file descriptor.
    pub fn rawFd(): std.posix.fd_t {
        return _.fd;
    }

    /// Write all bytes in `data` to the file descriptor.
    pub fn writeAll(*_, data: []const u8): !void {
        if (_.closed) {
            return CloseError.AlreadyClosed;
        }
        let offset: usize = 0;
        while (offset < data.len) {
            const rc = std.c.write(_.fd, data.ptr + offset, data.len - offset);
            if (rc < 0) {
                const err_no = std.posix.errno(rc);
                if (err_no == .INTR) {
                    continue;
                }
                if (mapped := mapErrno(err_no)) {
                    return mapped;
                }
                return CloseError.Unexpected;
            }
            offset += @as(usize, @intCast(rc));
        }
    }

    /// Flush is a no-op for an unbuffered OS file descriptor.
    pub fn flush(*_): !void {
        if (_.closed) {
            return CloseError.AlreadyClosed;
        }
    }

    /// Explicitly close the file descriptor and return any `close(2)` error.
    pub fn close(*_): CloseError!void {
        if (_.closed) {
            return CloseError.AlreadyClosed;
        }
        _.closed = true;
        try closeRawFd(_.fd);
    }
}

/// A buffered writer wrapping an inner closable writer `Inner`.
/// `close()` flushes the internal buffer first, then closes `Inner`,
/// propagating the first error encountered.
pub fn ClosableBufWriter(comptime Inner: type, comptime BUF_SIZE: usize): type {
    return struct {
        const Self = @This();

        inner: Inner,
        buf: [BUF_SIZE]u8,
        pos: usize,

        pub static fn init(inner: Inner): Self {
            return Self {
                inner: inner,
                buf: undefined,
                pos: 0,
            };
        }

        pub fn buffered(): []const u8 {
            return _.buf[0.._.pos];
        }

        pub fn writeAll(*_, data: []const u8): !void {
            if (data.len >= BUF_SIZE) {
                try _.flush();
                try _.inner.writeAll(data);
                return;
            }
            if (_.pos + data.len > BUF_SIZE) {
                try _.flush();
            }
            @memcpy(_.buf[_.pos.._.pos + data.len], data);
            _.pos += data.len;
        }

        pub fn flush(*_): !void {
            if (_.pos > 0) {
                const n = _.pos;
                _.pos = 0;
                try _.inner.writeAll(_.buf[0..n]);
            }
            try _.inner.flush();
        }

        /// Flush buffered bytes and return the underlying writer.
        pub fn intoInner(*_): !Inner {
            try _.flush();
            return _.inner;
        }

        /// Flush buffered bytes and explicitly close the underlying writer.
        pub fn close(*_): !void {
            _.flush() catch |flush_err| {
                // Best-effort close to avoid leaking descriptor, preserving first error.
                _.inner.close() catch {};
                return flush_err;
            };
            try _.inner.close();
        }
    };
}

/// A line-buffered writer that flushes whenever a newline (`'\n'`) is written,
/// and flushes + closes the inner writer on `close()`.
pub fn ClosableLineWriter(comptime Inner: type, comptime BUF_SIZE: usize): type {
    return struct {
        const Self = @This();

        buf_writer: ClosableBufWriter(Inner, BUF_SIZE),

        pub static fn init(inner: Inner): Self {
            return Self {
                buf_writer: ClosableBufWriter(Inner, BUF_SIZE).init(inner),
            };
        }

        pub fn writeAll(*_, data: []const u8): !void {
            let last_nl: usize? = null;
            for (i of 0..data.len) {
                if (data[i] == '\n') {
                    last_nl = i;
                }
            }
            if (nl_idx := last_nl) {
                try _.buf_writer.writeAll(data[0..nl_idx + 1]);
                try _.buf_writer.flush();
                if (nl_idx + 1 < data.len) {
                    try _.buf_writer.writeAll(data[nl_idx + 1..]);
                }
            } else {
                try _.buf_writer.writeAll(data);
            }
        }

        pub fn flush(*_): !void {
            try _.buf_writer.flush();
        }

        pub fn close(*_): !void {
            try _.buf_writer.close();
        }
    };
}

/// Adapter for in-memory writers (slices, byte buffers, sinks) whose `close()`
/// never fails and requires no flush.
pub struct SinkCloser {
    pub bytes_written: usize,
    pub closed: bool,

    pub static fn init(): SinkCloser {
        return SinkCloser { bytes_written: 0, closed: false };
    }

    pub fn writeAll(*_, data: []const u8): !void {
        _.bytes_written += data.len;
    }

    pub fn flush(*_): !void {}

    pub fn close(*_): !void {
        _.closed = true;
    }
}

/// Filesystem manipulation operations mirroring `io_close::fs`.
pub const fs = struct {
    /// Write `contents` as the entire contents of the file at `path`, using
    /// `ClosableFile.close()` so any error returned by `close(2)` is surfaced.
    pub static fn write(path: []const u8, contents: []const u8): !void {
        let f = try ClosableFile.create(path);
        f.writeAll(contents) catch |write_err| {
            f.close() catch {};
            return write_err;
        };
        try f.close();
    }
};
