// async-fs/src/buffered.cp — Buffered File reader (BufReader) and writer (BufWriter)
const std = @import("std");
import { AsyncFsError } from "./metadata.cp";
import { SeekFrom } from "./open_options.cp";
import { File } from "./file.cp";

pub const DEFAULT_BUF_CAPACITY: usize = 8192;

/// Buffered reader wrapping an `async-fs` `File` with line and delimiter scanning.
pub struct BufReader {
    file: File,
    buf: []u8,
    pos: usize,
    filled: usize,

    pub static fn init(alloc: std.mem.Allocator, file: File): !BufReader {
        return BufReader.withCapacity(alloc, DEFAULT_BUF_CAPACITY, file);
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize, file: File): !BufReader {
        const eff_cap = if (cap == 0) DEFAULT_BUF_CAPACITY else cap;
        const buf = try unsafe { alloc.alloc(u8, eff_cap) };
        return BufReader {
            file: file,
            buf: buf,
            pos: 0,
            filled: 0,
        };
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn buffered(): []const u8 {
        return _.buf[_.pos.._.filled];
    }

    /// Fill the internal buffer from the underlying file if currently empty.
    pub fn fillBuf(*_): ![]const u8 {
        if (_.pos >= _.filled) {
            _.pos = 0;
            _.filled = try _.file.read(_.buf);
        }
        return _.buf[_.pos.._.filled];
    }

    /// Mark `amt` bytes from the internal buffer as consumed.
    pub fn consume(*_, amt: usize) {
        const avail = _.filled - _.pos;
        const step = if (amt > avail) avail else amt;
        _.pos += step;
    }

    /// Read bytes into `dst`, serving from buffer first before reading the underlying file.
    pub fn read(*_, dst: []u8): !usize {
        if (dst.len == 0) return 0;
        if (_.pos == _.filled && dst.len >= _.buf.len) {
            return _.file.read(dst);
        }
        const avail = try _.fillBuf();
        if (avail.len == 0) return 0;
        const n = if (avail.len < dst.len) avail.len else dst.len;
        @memcpy(dst[0..n], avail[0..n]);
        _.consume(n);
        return n;
    }

    /// Read bytes up to and including `delim` into `out`, returning total bytes appended (`0` at EOF).
    pub fn readUntil(*_, alloc: std.mem.Allocator, delim: u8, out: *std.ArrayListUnmanaged(u8)): !usize {
        let total: usize = 0;
        while (true) {
            const avail = try _.fillBuf();
            if (avail.len == 0) return total;
            if (idx := std.mem.indexOfScalar(u8, avail, delim)) {
                const take = idx + 1;
                try out.appendSlice(alloc, avail[0..take]);
                _.consume(take);
                total += take;
                return total;
            }
            try out.appendSlice(alloc, avail);
            total += avail.len;
            _.consume(avail.len);
        }
    }

    /// Read a single UTF-8 line (up to and including `\n`) into a newly allocated slice, or `null` at EOF.
    pub fn readLineAlloc(*_, alloc: std.mem.Allocator): !([]u8)? {
        let line = std.ArrayListUnmanaged(u8).empty;
        errdefer line.deinit(alloc);
        const n = try _.readUntil(alloc, '\n', &line);
        if (n == 0) {
            line.deinit(alloc);
            return null;
        }
        if (!std.unicode.utf8ValidateSlice(line.items)) {
            return AsyncFsError.InvalidUtf8;
        }
        return try line.toOwnedSlice(alloc);
    }

    /// Seek to `pos`, discarding any stale buffered bytes.
    pub fn seek(*_, pos: SeekFrom): !u64 {
        _.pos = 0;
        _.filled = 0;
        return _.file.seek(pos);
    }

    pub fn intoInner(*_, alloc: std.mem.Allocator): File {
        const f = _.file;
        _.file.is_open = false;
        if (_.buf.len > 0) {
            unsafe { alloc.free(_.buf); }
            _.buf = "";
        }
        _.pos = 0;
        _.filled = 0;
        return f;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.file.close();
        if (_.buf.len > 0) {
            unsafe { alloc.free(_.buf); }
            _.buf = "";
        }
        _.pos = 0;
        _.filled = 0;
    }
}

/// Buffered writer wrapping an `async-fs` `File` to coalesce small writes.
pub struct BufWriter {
    file: File,
    buf: []u8,
    len: usize,

    pub static fn init(alloc: std.mem.Allocator, file: File): !BufWriter {
        return BufWriter.withCapacity(alloc, DEFAULT_BUF_CAPACITY, file);
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize, file: File): !BufWriter {
        const eff_cap = if (cap == 0) DEFAULT_BUF_CAPACITY else cap;
        const buf = try unsafe { alloc.alloc(u8, eff_cap) };
        return BufWriter {
            file: file,
            buf: buf,
            len: 0,
        };
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn bufferedLen(): usize {
        return _.len;
    }

    /// Flush all buffered bytes to the underlying `File`.
    pub fn flush(*_): !void {
        if (_.len > 0) {
            try _.file.writeAll(_.buf[0.._.len]);
            _.len = 0;
        }
        try _.file.flush();
    }

    /// Write `data` into the buffer, flushing automatically when full.
    pub fn write(*_, data: []const u8): !usize {
        if (data.len == 0) return 0;
        if (_.len + data.len > _.buf.len) {
            try _.flush();
        }
        if (data.len >= _.buf.len) {
            return _.file.write(data);
        }
        @memcpy(_.buf[_.len.._.len + data.len], data);
        _.len += data.len;
        return data.len;
    }

    /// Write all bytes of `data` through the buffer.
    pub fn writeAll(*_, data: []const u8): !void {
        let off: usize = 0;
        while (off < data.len) {
            const n = try _.write(data[off..]);
            if (n == 0) return AsyncFsError.IoError;
            off += n;
        }
    }

    /// Flush and release the buffer, returning ownership of the underlying `File`.
    pub fn intoInner(*_, alloc: std.mem.Allocator): !File {
        try _.flush();
        const f = _.file;
        _.file.is_open = false;
        if (_.buf.len > 0) {
            unsafe { alloc.free(_.buf); }
            _.buf = "";
        }
        return f;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.flush() catch {};
        _.file.close();
        if (_.buf.len > 0) {
            unsafe { alloc.free(_.buf); }
            _.buf = "";
        }
        _.len = 0;
    }
}
