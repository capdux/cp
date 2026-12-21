// Source: npm/fd-slicer@1.1.0 (https://github.com/andrewrk/node-fd-slicer, MIT) | Upstream LOC: 296 -> CP LOC: 330 (111.5%)
// Safe byte-range reader/writer over a file descriptor or buffer with reference counting.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FD, pread, pwrite, close } from "cap:sys";

pub const FdSlicerError = error{
    InvalidUnref,
    StreamDestroyed,
    MaxLengthExceeded,
    IoError,
    OutOfMemory,
};

pub type CloseCallback = fn(): void;

pub struct SlicerOptions {
    auto_close: bool = false,
    max_chunk_size: usize = std.math.maxInt(usize),
}

pub struct StreamOptions {
    start: u64 = 0,
    end: u64? = null,
    high_water_mark: usize = 16384,
}

pub struct FdSlicer {
    fd: FD,
    ref_count: i64 = 0,
    auto_close: bool = false,
    closed: bool = false,
    on_close: CloseCallback? = null,

    pub static fn init(fd: FD, options: SlicerOptions): FdSlicer {
        return FdSlicer{
            fd: fd,
            ref_count: 0,
            auto_close: options.auto_close,
            closed: false,
            on_close: null,
        };
    }

    pub fn read(*_, buffer: []u8, offset: usize, length: usize, position: u64): usize ! {
        if (offset > buffer.len) return 0;
        const avail = @min(length, buffer.len - offset);
        if (avail == 0) return 0;
        return pread(_.fd, buffer[offset .. offset + avail], position) catch return FdSlicerError.IoError;
    }

    pub fn write(*_, buffer: []const u8, offset: usize, length: usize, position: u64): usize ! {
        if (offset > buffer.len) return 0;
        const avail = @min(length, buffer.len - offset);
        if (avail == 0) return 0;
        return pwrite(_.fd, buffer[offset .. offset + avail], position) catch return FdSlicerError.IoError;
    }

    pub fn createReadStream(*_, options: StreamOptions): FdReadStream {
        return FdReadStream.init(_, options);
    }

    pub fn createWriteStream(*_, options: StreamOptions): FdWriteStream {
        return FdWriteStream.init(_, options);
    }

    pub fn ref(*_) {
        _.ref_count += 1;
    }

    pub fn unref(*_): void ! {
        _.ref_count -= 1;
        if (_.ref_count > 0) return;
        if (_.ref_count < 0) return FdSlicerError.InvalidUnref;
        if (_.auto_close && !_.closed) {
            close(_.fd);
            _.closed = true;
            if (cb := _.on_close) cb();
        }
    }
}

pub struct FdReadStream {
    context: *FdSlicer,
    start: u64,
    end_offset: u64?,
    pos: u64,
    high_water_mark: usize,
    destroyed: bool = false,

    pub static fn init(context: *FdSlicer, options: StreamOptions): FdReadStream {
        context.ref();
        return FdReadStream{
            context: context,
            start: options.start,
            end_offset: options.end,
            pos: options.start,
            high_water_mark: if (options.high_water_mark > 0) options.high_water_mark else 16384,
            destroyed: false,
        };
    }

    pub fn readChunk(*_, allocator: std.mem.Allocator, max_bytes: usize): ([]u8)? ! {
        if (_.destroyed) return null;
        let to_read: usize = @min(_.high_water_mark, max_bytes);
        if (end_off := _.end_offset) {
            if (_.pos >= end_off) {
                _.destroyed = true;
                try _.context.unref();
                return null;
            }
            const rem: u64 = end_off - _.pos;
            if (rem < @as(u64, to_read)) to_read = @intCast(rem);
        }
        if (to_read == 0) {
            _.destroyed = true;
            try _.context.unref();
            return null;
        }
        const buf = try unsafe { allocator.alloc(u8, to_read) };
        errdefer { unsafe { allocator.free(buf); } }
        const bytes_read = _.context.read(buf, 0, to_read, _.pos) catch |e| {
            _.destroy();
            return e;
        };
        if (bytes_read == 0) {
            unsafe { allocator.free(buf); }
            _.destroyed = true;
            try _.context.unref();
            return null;
        }
        _.pos += @as(u64, bytes_read);
        if (bytes_read < buf.len) {
            const shrunk = try unsafe { allocator.realloc(buf, bytes_read) };
            return shrunk;
        }
        return buf;
    }

    pub fn readAll(*_, allocator: std.mem.Allocator): ([]u8) ! {
        let out = OwnedBytes.init(allocator);
        while (chunk := try _.readChunk(allocator, _.high_water_mark)) {
            defer { unsafe { allocator.free(chunk); } }
            try out.appendSlice(chunk);
        }
        return try out.toOwnedSlice();
    }

    pub fn destroy(*_) {
        if (_.destroyed) return;
        _.destroyed = true;
        _.context.unref() catch {};
    }
}

pub struct FdWriteStream {
    context: *FdSlicer,
    start: u64,
    end_offset: u64?,
    pos: u64,
    bytes_written: u64 = 0,
    progress_count: usize = 0,
    destroyed: bool = false,

    pub static fn init(context: *FdSlicer, options: StreamOptions): FdWriteStream {
        context.ref();
        return FdWriteStream{
            context: context,
            start: options.start,
            end_offset: options.end,
            pos: options.start,
            bytes_written: 0,
            progress_count: 0,
            destroyed: false,
        };
    }

    pub fn writeChunk(*_, data: []const u8): usize ! {
        if (_.destroyed) return FdSlicerError.StreamDestroyed;
        if (end_off := _.end_offset) {
            if (_.pos + @as(u64, data.len) > end_off) {
                _.destroy();
                return FdSlicerError.MaxLengthExceeded;
            }
        }
        const written = _.context.write(data, 0, data.len, _.pos) catch |e| {
            _.destroy();
            return e;
        };
        _.bytes_written += @as(u64, written);
        _.pos += @as(u64, written);
        _.progress_count += 1;
        return written;
    }

    pub fn finish(*_) {
        _.destroy();
    }

    pub fn destroy(*_) {
        if (_.destroyed) return;
        _.destroyed = true;
        _.context.unref() catch {};
    }
}

pub struct BufferSlicer {
    buffer: []u8,
    ref_count: i64 = 0,
    max_chunk_size: usize = std.math.maxInt(usize),

    pub static fn init(buffer: []u8, options: SlicerOptions): BufferSlicer {
        return BufferSlicer{
            buffer: buffer,
            ref_count: 0,
            max_chunk_size: if (options.max_chunk_size > 0) options.max_chunk_size else std.math.maxInt(usize),
        };
    }

    pub fn read(*_, dst: []u8, offset: usize, length: usize, position: usize): usize {
        if (position >= _.buffer.len || offset >= dst.len) return 0;
        const avail_src = _.buffer.len - position;
        const avail_dst = dst.len - offset;
        const to_copy = @min(length, @min(avail_src, avail_dst));
        @memcpy(dst[offset .. offset + to_copy], _.buffer[position .. position + to_copy]);
        return to_copy;
    }

    pub fn write(*_, src: []const u8, offset: usize, length: usize, position: usize): usize {
        if (position >= _.buffer.len || offset >= src.len) return 0;
        const avail_src = src.len - offset;
        const avail_dst = _.buffer.len - position;
        const to_copy = @min(length, @min(avail_src, avail_dst));
        @memcpy(_.buffer[position .. position + to_copy], src[offset .. offset + to_copy]);
        return to_copy;
    }

    pub fn createReadStream(*_, options: StreamOptions): BufferReadStream {
        const start_idx: usize = @min(@as(usize, @intCast(options.start)), _.buffer.len);
        const end_idx: usize = if (e := options.end) @min(@as(usize, @intCast(e)), _.buffer.len) else _.buffer.len;
        return BufferReadStream{
            slicer: _,
            start: start_idx,
            end_offset: if (end_idx >= start_idx) end_idx else start_idx,
            pos: start_idx,
            destroyed: false,
        };
    }

    pub fn createWriteStream(*_, options: StreamOptions): BufferWriteStream {
        const start_idx: usize = @min(@as(usize, @intCast(options.start)), _.buffer.len);
        const end_idx: usize = if (e := options.end) @min(@as(usize, @intCast(e)), _.buffer.len) else _.buffer.len;
        return BufferWriteStream{
            slicer: _,
            start: start_idx,
            end_offset: end_idx,
            pos: start_idx,
            bytes_written: 0,
            progress_count: 0,
            destroyed: false,
        };
    }

    pub fn ref(*_) {
        _.ref_count += 1;
    }

    pub fn unref(*_): void ! {
        _.ref_count -= 1;
        if (_.ref_count < 0) return FdSlicerError.InvalidUnref;
    }
}

pub struct BufferReadStream {
    slicer: *BufferSlicer,
    start: usize,
    end_offset: usize,
    pos: usize,
    destroyed: bool = false,

    pub fn readChunk(*_): ([]const u8)? {
        if (_.destroyed || _.pos >= _.end_offset) return null;
        const remaining = _.end_offset - _.pos;
        const chunk_len = @min(remaining, _.slicer.max_chunk_size);
        const slice = _.slicer.buffer[_.pos .. _.pos + chunk_len];
        _.pos += chunk_len;
        return slice;
    }

    pub fn destroy(*_) {
        _.destroyed = true;
    }
}

pub struct BufferWriteStream {
    slicer: *BufferSlicer,
    start: usize,
    end_offset: usize,
    pos: usize,
    bytes_written: usize = 0,
    progress_count: usize = 0,
    destroyed: bool = false,

    pub fn writeChunk(*_, data: []const u8): usize ! {
        if (_.destroyed) return FdSlicerError.StreamDestroyed;
        const end = _.pos + data.len;
        if (end > _.end_offset) {
            _.destroyed = true;
            return FdSlicerError.MaxLengthExceeded;
        }
        @memcpy(_.slicer.buffer[_.pos .. end], data);
        _.bytes_written += data.len;
        _.pos = end;
        _.progress_count += 1;
        return data.len;
    }

    pub fn destroy(*_) {
        _.destroyed = true;
    }
}

pub fn createFromFd(fd: FD, options: SlicerOptions): FdSlicer {
    return FdSlicer.init(fd, options);
}

pub fn createFromBuffer(buffer: []u8, options: SlicerOptions): BufferSlicer {
    return BufferSlicer.init(buffer, options);
}
