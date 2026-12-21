// packages/memfs/src/streams.cp
// In-memory ReadStream and WriteStream implementations backed by Superblock file descriptors
// Migrated from @jsonjoy.com/fs-node/lib/volume.js (ReadStream / WriteStream)

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    DEFAULT_FILE_MODE,
    Encoding,
    flagsToNumber,
} from "./constants.cp";
import { FsError } from "./errors.cp";
import { encodeBytes, decodeBytes } from "./path_util.cp";
import { Superblock } from "./superblock.cp";
import { sbReadSync } from "./volume_read.cp";
import { sbWriteSync } from "./volume_write.cp";

/// Configuration options for `ReadStream`
pub struct ReadStreamOptions {
    pub flags: []const u8 = "r",
    pub encoding: Encoding = Encoding.Buffer,
    pub fd: i32? = null,
    pub mode: u32 = DEFAULT_FILE_MODE,
    pub auto_close: bool = true,
    pub start: usize = 0,
    pub end: usize? = null,
    pub high_water_mark: usize = 65536,
}

/// Configuration options for `WriteStream`
pub struct WriteStreamOptions {
    pub flags: []const u8 = "w",
    pub encoding: Encoding = Encoding.Utf8,
    pub fd: i32? = null,
    pub mode: u32 = DEFAULT_FILE_MODE,
    pub auto_close: bool = true,
    pub start: usize? = null,
    pub high_water_mark: usize = 16384,
}

/// Chunked readable stream over an in-memory file, mirroring Node.js `fs.ReadStream`
pub struct ReadStream {
    pub sb: *Superblock,
    pub path: []u8,
    pub fd: i32?,
    pub flags: []u8,
    pub encoding: Encoding,
    pub mode: u32,
    pub auto_close: bool,
    pub start: usize,
    pub end: usize?,
    pub pos: usize,
    pub high_water_mark: usize,
    pub bytes_read: usize,
    pub paused: bool,
    pub ended: bool,
    pub closed: bool,
    pub destroyed: bool,
    pub owns_fd: bool,

    /// Create and open a ReadStream for `path`
    pub static fn init(sb: *Superblock, path: []const u8, opts: ReadStreamOptions): ReadStream! {
        const owned_path = try unsafe { sb.alloc.dupe(u8, path) };
        errdefer { unsafe { sb.alloc.free(owned_path); } }
        const owned_flags = try unsafe { sb.alloc.dupe(u8, opts.flags) };
        errdefer { unsafe { sb.alloc.free(owned_flags); } }

        let opened_fd: i32? = opts.fd;
        let owns_fd = false;
        if (opened_fd == null) {
            const flag_num = flagsToNumber(opts.flags) ?? return FsError.InvalidFlag;
            opened_fd = try sb.openFile(path, flag_num, opts.mode);
            owns_fd = true;
        }

        const hwm = if (opts.high_water_mark == 0) 65536 else opts.high_water_mark;
        return ReadStream{
            .sb = sb,
            .path = owned_path,
            .fd = opened_fd,
            .flags = owned_flags,
            .encoding = opts.encoding,
            .mode = opts.mode,
            .auto_close = opts.auto_close,
            .start = opts.start,
            .end = opts.end,
            .pos = opts.start,
            .high_water_mark = hwm,
            .bytes_read = 0,
            .paused = false,
            .ended = false,
            .closed = false,
            .destroyed = false,
            .owns_fd = owns_fd,
        };
    }

    pub fn deinit(*_) {
        _.close();
        unsafe { _.sb.alloc.free(_.path); }
        unsafe { _.sb.alloc.free(_.flags); }
        _.path = &.{};
        _.flags = &.{};
    }

    /// Close the underlying file descriptor if owned and not yet closed
    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        if (_.owns_fd) {
            if (fd := _.fd) {
                _.sb.closeFile(fd) catch {};
                _.fd = null;
            }
        }
    }

    /// Destroy the stream immediately
    pub fn destroy(*_) {
        _.destroyed = true;
        _.ended = true;
        _.close();
    }

    pub fn pause(*_) {
        _.paused = true;
    }

    pub fn resumeStream(*_) {
        _.paused = false;
    }

    pub fn isPaused(): bool {
        return _.paused;
    }

    pub fn isEnded(): bool {
        return _.ended;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn isDestroyed(): bool {
        return _.destroyed;
    }

    /// Read the next chunk (up to `high_water_mark` bytes, respecting `start`..=`end` inclusive).
    /// Returns `null` on EOF.
    pub fn readChunk(*_): (([]u8)?)! {
        if (_.destroyed) return FsError.StreamDestroyed;
        if (_.ended || _.closed) return null;
        const fd = _.fd ?? return FsError.StreamClosed;

        let to_read = _.high_water_mark;
        if (end_pos := _.end) {
            if (_.pos > end_pos) {
                _.ended = true;
                if (_.auto_close) _.close();
                return null;
            }
            const remaining = end_pos - _.pos + 1;
            if (remaining < to_read) {
                to_read = remaining;
            }
        }

        let buf = try unsafe { _.sb.alloc.alloc(u8, to_read) };
        errdefer { unsafe { _.sb.alloc.free(buf); } }

        const n = try sbReadSync(_.sb, fd, buf, 0, to_read, _.pos);
        if (n == 0) {
            unsafe { _.sb.alloc.free(buf); }
            _.ended = true;
            if (_.auto_close) _.close();
            return null;
        }

        _.pos += n;
        _.bytes_read += n;

        if (end_pos := _.end) {
            if (_.pos > end_pos) {
                _.ended = true;
                if (_.auto_close) _.close();
            }
        }

        if (_.encoding == Encoding.Buffer || _.encoding == Encoding.Utf8 || _.encoding == Encoding.Latin1) {
            if (n == to_read) return buf;
            const trimmed = try unsafe { _.sb.alloc.dupe(u8, buf[0..n]) };
            unsafe { _.sb.alloc.free(buf); }
            return trimmed;
        }
        const encoded = try encodeBytes(_.sb.alloc, buf[0..n], _.encoding);
        unsafe { _.sb.alloc.free(buf); }
        return encoded;
    }

    /// Drain all remaining chunks into a single newly allocated buffer
    pub fn readAll(*_): ([]u8)! {
        let out = OwnedBytes.init(_.sb.alloc);

        while (true) {
            const chunk_opt = try _.readChunk();
            if (chunk := chunk_opt) {
                defer { unsafe { _.sb.alloc.free(chunk); } }
                try out.appendSlice(chunk);
            } else {
                break;
            }
        }
        return out.toOwnedSlice();
    }

    /// Pipe all remaining bytes from this ReadStream into a WriteStream; returns total bytes piped
    pub fn pipeTo(*_, dest: *WriteStream, end_dest: bool): usize! {
        let total: usize = 0;
        while (true) {
            const chunk_opt = try _.readChunk();
            if (chunk := chunk_opt) {
                defer { unsafe { _.sb.alloc.free(chunk); } }
                * = try dest.write(chunk);
                total += chunk.len;
            } else {
                break;
            }
        }
        if (end_dest) {
            try dest.end(null);
        }
        return total;
    }
}

/// Buffered writable stream over an in-memory file, mirroring Node.js `fs.WriteStream`
pub struct WriteStream {
    pub sb: *Superblock,
    pub path: []u8,
    pub fd: i32?,
    pub flags: []u8,
    pub encoding: Encoding,
    pub mode: u32,
    pub auto_close: bool,
    pub pos: usize?,
    pub high_water_mark: usize,
    pub bytes_written: usize,
    pub corked: u32,
    pub pending_buf: std.ArrayListUnmanaged(u8),
    pub ended: bool,
    pub closed: bool,
    pub destroyed: bool,
    pub owns_fd: bool,

    /// Create and open a WriteStream for `path`
    pub static fn init(sb: *Superblock, path: []const u8, opts: WriteStreamOptions): WriteStream! {
        const owned_path = try unsafe { sb.alloc.dupe(u8, path) };
        errdefer { unsafe { sb.alloc.free(owned_path); } }
        const owned_flags = try unsafe { sb.alloc.dupe(u8, opts.flags) };
        errdefer { unsafe { sb.alloc.free(owned_flags); } }

        let opened_fd: i32? = opts.fd;
        let owns_fd = false;
        if (opened_fd == null) {
            const flag_num = flagsToNumber(opts.flags) ?? return FsError.InvalidFlag;
            opened_fd = try sb.openFile(path, flag_num, opts.mode);
            owns_fd = true;
        }

        const hwm = if (opts.high_water_mark == 0) 16384 else opts.high_water_mark;
        return WriteStream{
            .sb = sb,
            .path = owned_path,
            .fd = opened_fd,
            .flags = owned_flags,
            .encoding = opts.encoding,
            .mode = opts.mode,
            .auto_close = opts.auto_close,
            .pos = opts.start,
            .high_water_mark = hwm,
            .bytes_written = 0,
            .corked = 0,
            .pending_buf = std.ArrayListUnmanaged(u8).empty,
            .ended = false,
            .closed = false,
            .destroyed = false,
            .owns_fd = owns_fd,
        };
    }

    pub fn deinit(*_) {
        _.close();
        _.pending_buf.deinit(_.sb.alloc);
        unsafe { _.sb.alloc.free(_.path); }
        unsafe { _.sb.alloc.free(_.flags); }
        _.path = &.{};
        _.flags = &.{};
    }

    /// Buffer subsequent writes until `uncork()` or `flush()` is called
    pub fn cork(*_) {
        _.corked += 1;
    }

    /// Decrement cork counter and flush buffered data when uncorked completely
    pub fn uncork(*_): void! {
        if (_.corked > 0) {
            _.corked -= 1;
        }
        if (_.corked == 0) {
            try _.flush();
        }
    }

    /// Write raw bytes to the stream (returns true if internal buffer is below highWaterMark)
    pub fn write(*_, chunk: []const u8): bool! {
        if (_.destroyed) return FsError.StreamDestroyed;
        if (_.ended || _.closed) return FsError.StreamClosed;

        if (_.corked > 0) {
            try _.pending_buf.appendSlice(_.sb.alloc, chunk);
            return _.pending_buf.items.len < _.high_water_mark;
        }
        try _.writeImmediate(chunk);
        return true;
    }

    /// Write an encoded string chunk according to `enc`
    pub fn writeEncoded(*_, text: []const u8, enc: Encoding): bool! {
        if (enc == Encoding.Utf8 || enc == Encoding.Buffer || enc == Encoding.Latin1) {
            return _.write(text);
        }
        const decoded = try decodeBytes(_.sb.alloc, text, enc);
        defer { unsafe { _.sb.alloc.free(decoded); } }
        return _.write(decoded);
    }

    fn writeImmediate(*_, data: []const u8): void! {
        if (data.len == 0) return;
        const fd = _.fd ?? return FsError.StreamClosed;
        const written = try sbWriteSync(_.sb, fd, data, 0, data.len, _.pos);
        _.bytes_written += written;
        if (p := _.pos) {
            _.pos = p + written;
        }
    }

    /// Flush any corked pending bytes to the underlying file descriptor
    pub fn flush(*_): void! {
        if (_.pending_buf.items.len == 0) return;
        const data = try unsafe { _.sb.alloc.dupe(u8, _.pending_buf.items) };
        defer { unsafe { _.sb.alloc.free(data); } }
        _.pending_buf.clearRetainingCapacity();
        try _.writeImmediate(data);
    }

    /// Finish writing (optionally writing a final chunk), flush buffers, and auto-close if enabled
    pub fn end(*_, final_chunk: ([]const u8)?): void! {
        if (_.destroyed) return FsError.StreamDestroyed;
        if (_.ended) return;
        if (chunk := final_chunk) {
            try _.pending_buf.appendSlice(_.sb.alloc, chunk);
        }
        _.corked = 0;
        try _.flush();
        _.ended = true;
        if (_.auto_close) {
            _.close();
        }
    }

    /// Close the underlying file descriptor
    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        if (_.owns_fd) {
            if (fd := _.fd) {
                _.sb.closeFile(fd) catch {};
                _.fd = null;
            }
        }
    }

    /// Destroy the stream immediately, discarding any buffered data
    pub fn destroy(*_) {
        _.destroyed = true;
        _.ended = true;
        _.pending_buf.clearRetainingCapacity();
        _.close();
    }

    pub fn isEnded(): bool {
        return _.ended;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn isDestroyed(): bool {
        return _.destroyed;
    }

    pub fn pendingBytes(): usize {
        return _.pending_buf.items.len;
    }
}
