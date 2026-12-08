// Streaming I/O primitives for TAR entries: SliceReader, ChunkedReader, EntryIo, SparseReader.
const std = @import("std");
import { SparseExtent, SparseMap } from "./sparse.cp";

/// Streaming byte reader over an in-memory slice with cursor tracking and skipping.
pub const SliceReader = struct {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): SliceReader {
        return SliceReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.pos <= _.data.len) _.data.len - _.pos else 0;
    }

    pub fn position(): usize {
        return _.pos;
    }

    pub fn read(*_, dst: []u8): usize {
        const avail = _.remaining();
        const n = @min(avail, dst.len);
        if (n > 0) {
            @memcpy(dst[0..n], _.data[_.pos .. _.pos + n]);
            _.pos += n;
        }
        return n;
    }

    pub fn readExact(*_, dst: []u8): !void {
        if (_.remaining() < dst.len) return error.UnexpectedEof;
        @memcpy(dst, _.data[_.pos .. _.pos + dst.len]);
        _.pos += dst.len;
    }

    pub fn skip(*_, n: usize): !void {
        if (_.remaining() < n) return error.UnexpectedEof;
        _.pos += n;
    }

    pub fn peek(n: usize): ([]const u8)? {
        if (_.remaining() < n) return null;
        return _.data[_.pos .. _.pos + n];
    }
};

/// Reader that caps each `read()` call to at most `max_chunk` bytes (useful for testing
/// incremental/async streaming parsers against fragmented reads).
pub const ChunkedReader = struct {
    inner: SliceReader,
    max_chunk: usize,
    read_calls: usize,

    pub static fn init(data: []const u8, max_chunk: usize): ChunkedReader {
        return ChunkedReader {
            inner: SliceReader.init(data),
            max_chunk: @max(@as(usize, 1), max_chunk),
            read_calls: 0,
        };
    }

    pub fn read(*_, dst: []u8): usize {
        _.read_calls += 1;
        const cap = @min(dst.len, _.max_chunk);
        return _.inner.read(dst[0..cap]);
    }

    pub fn readAll(*_, allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let tmp: [256]u8 = undefined;
        while (true) {
            const n = _.read(&tmp);
            if (n == 0) break;
            out.appendSlice(allocator, tmp[0..n])?;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn remaining(): usize {
        return _.inner.remaining();
    }
};

/// Segment kind for streaming `EntryIo` (mirrors upstream `EntryIo::Pad` / `EntryIo::Data`).
pub const EntryIoSegment = union(enum) {
    /// Emits `remaining` zero bytes (sparse hole padding).
    Pad: u64,
    /// Emits bytes from a packed data slice.
    Data: []const u8,
};

/// Streaming entry payload reader that seamlessly interleaves sparse zero holes (`Pad`)
/// and packed data extents (`Data`) without allocating the full expanded file in memory.
pub const EntryIo = struct {
    allocator: std.mem.Allocator,
    segments: std.ArrayListUnmanaged(EntryIoSegment),
    seg_index: usize,
    seg_offset: u64,
    total_read: u64,

    pub static fn fromSlice(allocator: std.mem.Allocator, data: []const u8): !EntryIo {
        let segs = std.ArrayListUnmanaged(EntryIoSegment).empty;
        errdefer segs.deinit(allocator);
        if (data.len > 0) {
            segs.append(allocator, EntryIoSegment { .Data = data })?;
        }
        return EntryIo {
            allocator: allocator,
            segments: segs,
            seg_index: 0,
            seg_offset: 0,
            total_read: 0,
        };
    }

    pub static fn fromSparseMap(
        allocator: std.mem.Allocator,
        map: *const SparseMap,
        packed_data: []const u8,
    ): !EntryIo {
        let segs = std.ArrayListUnmanaged(EntryIoSegment).empty;
        errdefer segs.deinit(allocator);

        let logical_pos: u64 = 0;
        let packed_pos: usize = 0;
        for (ext in map.extents.items) {
            if (ext.offset > logical_pos) {
                segs.append(allocator, EntryIoSegment { .Pad = ext.offset - logical_pos })?;
                logical_pos = ext.offset;
            }
            const len_usize: usize = @intCast(ext.numbytes);
            if (packed_pos + len_usize > packed_data.len) return error.SparseMapMalformed;
            segs.append(allocator, EntryIoSegment { .Data = packed_data[packed_pos .. packed_pos + len_usize] })?;
            packed_pos += len_usize;
            logical_pos += ext.numbytes;
        }
        if (map.real_size > logical_pos) {
            segs.append(allocator, EntryIoSegment { .Pad = map.real_size - logical_pos })?;
        }

        return EntryIo {
            allocator: allocator,
            segments: segs,
            seg_index: 0,
            seg_offset: 0,
            total_read: 0,
        };
    }

    pub fn deinit(*_) {
        _.segments.deinit(_.allocator);
    }

    pub fn read(*_, dst: []u8): usize {
        let written: usize = 0;
        while (written < dst.len and _.seg_index < _.segments.items.len) {
            const seg = _.segments.items[_.seg_index];
            switch (seg) {
                .Pad => {
                    const rem = seg.Pad - _.seg_offset;
                    if (rem == 0) {
                        _.seg_index += 1;
                        _.seg_offset = 0;
                        continue;
                    }
                    const want = dst.len - written;
                    const n: usize = @intCast(@min(@as(u64, want), rem));
                    @memset(dst[written .. written + n], 0);
                    written += n;
                    _.seg_offset += @as(u64, @intCast(n));
                    _.total_read += @as(u64, @intCast(n));
                    if (_.seg_offset >= seg.Pad) {
                        _.seg_index += 1;
                        _.seg_offset = 0;
                    }
                },
                .Data => {
                    const data_slice = seg.Data;
                    const off_usize: usize = @intCast(_.seg_offset);
                    if (off_usize >= data_slice.len) {
                        _.seg_index += 1;
                        _.seg_offset = 0;
                        continue;
                    }
                    const avail = data_slice.len - off_usize;
                    const n = @min(dst.len - written, avail);
                    @memcpy(dst[written .. written + n], data_slice[off_usize .. off_usize + n]);
                    written += n;
                    _.seg_offset += @as(u64, @intCast(n));
                    _.total_read += @as(u64, @intCast(n));
                    if (_.seg_offset >= @as(u64, data_slice.len)) {
                        _.seg_index += 1;
                        _.seg_offset = 0;
                    }
                },
            }
        }
        return written;
    }

    pub fn readAll(*_, allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let buf: [512]u8 = undefined;
        while (true) {
            const n = _.read(&buf);
            if (n == 0) break;
            out.appendSlice(allocator, buf[0..n])?;
        }
        return out.toOwnedSlice(allocator);
    }
};
