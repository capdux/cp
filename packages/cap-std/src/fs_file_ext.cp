// Buffered File readers/writers, bounded readers, chunked copiers, and range readers for cap-std::fs::File.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { CapIoError, SeekFrom, crc32Ieee, fnv1a64 } from "cap-primitives";
import { File } from "./fs_file.cp";

/// Buffered reader wrapping a `cap-std` `File` with line and delimiter reading.
pub struct CapFileBufReader {
    allocator: std.mem.Allocator;
    file: File;
    buf: []u8;
    pos: usize;
    filled: usize;
    eof: bool;
    total_read: u64;

    pub static fn init(allocator: std.mem.Allocator, file: File, capacity: usize): CapFileBufReader! {
        const cap = if (capacity == 0) 8192 else capacity;
        const buf = try unsafe { allocator.alloc(u8, cap) };
        return .{
            .allocator = allocator,
            .file = file,
            .buf = buf,
            .pos = 0,
            .filled = 0,
            .eof = false,
            .total_read = 0,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buf); }
        _.file.close();
    }

    pub fn bytesReadTotal(): u64 {
        return _.total_read;
    }

    pub fn fillBuf(*_): ([]const u8)! {
        if (_.pos >= _.filled && !_.eof) {
            _.pos = 0;
            _.filled = try _.file.read(_.buf);
            _.total_read += @as(u64, @intCast(_.filled));
            if (_.filled == 0) {
                _.eof = true;
            }
        }
        return _.buf[_.pos.._.filled];
    }

    pub fn consume(*_, n: usize) {
        _.pos = @min(_.pos + n, _.filled);
    }

    pub fn read(*_, dst: []u8): usize! {
        if (dst.len == 0) return 0;
        const avail = try _.fillBuf();
        if (avail.len == 0) return 0;
        const n = @min(avail.len, dst.len);
        @memcpy(dst[0..n], avail[0..n]);
        _.consume(n);
        return n;
    }

    pub fn readUntilAlloc(*_, allocator: std.mem.Allocator, delim: u8, max_len: usize): ([]u8)?! {
        let out = OwnedBytes.init(allocator);

        let saw_data = false;
        while (true) {
            const avail = try _.fillBuf();
            if (avail.len == 0) {
                if (!saw_data) {
                    out.deinit();
                    return null;
                }
                const slice = try out.toOwnedSlice();
                return slice;
            }
            saw_data = true;
            if (idx := std.mem.indexOfScalar(u8, avail, delim)) {
                if (out.items.len + idx > max_len) {
                    return CapIoError.InvalidData;
                }
                try out.appendSlice(avail[0..idx]);
                _.consume(idx + 1);
                const slice = try out.toOwnedSlice();
                return slice;
            }
            if (out.items.len + avail.len > max_len) {
                return CapIoError.InvalidData;
            }
            try out.appendSlice(avail);
            _.consume(avail.len);
        }
    }

    pub fn readLineAlloc(*_, allocator: std.mem.Allocator, max_len: usize): ([]u8)?! {
        const line_opt = try _.readUntilAlloc(allocator, '\n', max_len);
        if (line := line_opt) {
            if (line.len > 0 && line[line.len - 1] == '\r') {
                const trimmed = try unsafe { allocator.dupe(u8, line[0..line.len - 1]) };
                unsafe { allocator.free(line); }
                return trimmed;
            }
            return line;
        }
        return null;
    }
}

/// Buffered writer wrapping a `cap-std` `File` with automatic flushing.
pub struct CapFileBufWriter {
    allocator: std.mem.Allocator;
    file: File;
    buf: []u8;
    len: usize;
    total_written: u64;

    pub static fn init(allocator: std.mem.Allocator, file: File, capacity: usize): CapFileBufWriter! {
        const cap = if (capacity == 0) 8192 else capacity;
        const buf = try unsafe { allocator.alloc(u8, cap) };
        return .{
            .allocator = allocator,
            .file = file,
            .buf = buf,
            .len = 0,
            .total_written = 0,
        };
    }

    pub fn deinit(*_) {
        _.flush() catch {};
        unsafe { _.allocator.free(_.buf); }
        _.file.close();
    }

    pub fn bytesWrittenTotal(): u64 {
        return _.total_written;
    }

    pub fn writeAll(*_, data: []const u8): void! {
        if (_.len + data.len <= _.buf.len) {
            @memcpy(_.buf[_.len.._.len + data.len], data);
            _.len += data.len;
            return;
        }
        try _.flush();
        if (data.len >= _.buf.len) {
            try _.file.writeAll(data);
            _.total_written += @as(u64, @intCast(data.len));
        } else {
            @memcpy(_.buf[0..data.len], data);
            _.len = data.len;
        }
    }

    pub fn writeLine(*_, line: []const u8): void! {
        try _.writeAll(line);
        try _.writeAll("\n");
    }

    pub fn flush(*_): void! {
        if (_.len > 0) {
            try _.file.writeAll(_.buf[0.._.len]);
            _.total_written += @as(u64, @intCast(_.len));
            _.len = 0;
        }
    }
}

/// Bounded read adapter limiting total bytes read from a `File` to `limit`.
pub struct BoundedFileReader {
    file: *File;
    remaining: u64;

    pub static fn init(file: *File, limit: u64): BoundedFileReader {
        return .{
            .file = file,
            .remaining = limit,
        };
    }

    pub fn read(*_, buf: []u8): usize! {
        if (_.remaining == 0 || buf.len == 0) {
            return 0;
        }
        const cap: usize = @intCast(@min(_.remaining, @as(u64, @intCast(buf.len))));
        const n = try _.file.read(buf[0..cap]);
        _.remaining -= @as(u64, @intCast(n));
        return n;
    }

    pub fn bytesRemaining(): u64 {
        return _.remaining;
    }
}

/// Integrity digest pair computed while streaming a `File`.
pub struct FileChecksums {
    bytes: u64 = 0;
    fnv1a: u64 = 0;
    crc32: u32 = 0;
}

/// Read an entire `File` from offset 0 and compute both FNV-1a 64-bit and IEEE CRC32 checksums.
pub fn computeFileChecksums(allocator: std.mem.Allocator, file: *File, max_bytes: usize): FileChecksums! {
    try file.rewind();
    const data = try file.readToEnd(allocator, max_bytes);
    defer { unsafe { allocator.free(data); } }
    return .{
        .bytes = @intCast(data.len),
        .fnv1a = fnv1a64(data),
        .crc32 = crc32Ieee(data),
    };
}

/// Read a specific byte range `[offset, offset + len)` from `file` using positional `pread`.
pub fn readFileRangeAlloc(
    allocator: std.mem.Allocator,
    file: File,
    offset: u64,
    length: usize,
): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, length) };
    errdefer { unsafe { allocator.free(out); } }
    let total: usize = 0;
    while (total < length) {
        const n = try file.readAt(out[total..], offset + @as(u64, @intCast(total)));
        if (n == 0) break;
        total += n;
    }
    if (total < length) {
        const shrunk = try unsafe { allocator.dupe(u8, out[0..total]) };
        unsafe { allocator.free(out); }
        return shrunk;
    }
    return out;
}

/// Stream-copy bytes from `src` to `dst` using a configurable chunk buffer.
pub fn copyFileStream(
    allocator: std.mem.Allocator,
    src: *File,
    dst: *File,
    chunk_size: usize,
): u64! {
    const csize = if (chunk_size == 0) 16384 else chunk_size;
    let buf = try unsafe { allocator.alloc(u8, csize) };
    defer { unsafe { allocator.free(buf); } }

    let total: u64 = 0;
    while (true) {
        const n = try src.read(buf);
        if (n == 0) break;
        try dst.writeAll(buf[0..n]);
        total += @as(u64, @intCast(n));
    }
    return total;
}
