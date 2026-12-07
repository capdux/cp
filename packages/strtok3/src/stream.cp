// Stream reader abstraction with lookahead peek queue (lib/stream/*)
const std = @import("std");
import { StrtokError } from "./errors.cp";

export const DEFAULT_IGNORE_CHUNK_SIZE: usize = 256000;

/// Single-slice sequential byte source.
export struct SliceStreamSource {
    data: []const u8,
    offset: usize = 0,
    closed: bool = false,

    pub static fn init(data: []const u8): SliceStreamSource {
        return SliceStreamSource {
            data: data,
            offset: 0,
            closed: false,
        };
    }

    pub fn pull(*_, out: []u8): usize {
        if (_.closed || _.offset >= _.data.len || out.len == 0) {
            return 0;
        }
        const avail = _.data.len - _.offset;
        const n = if (out.len < avail) out.len else avail;
        @memcpy(out[0..n], _.data[_.offset.._.offset + n]);
        _.offset += n;
        return n;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

/// Multi-chunk sequential byte source simulating chunked Node/Web streams.
export struct ChunkedStreamSource {
    chunks: []const []const u8,
    chunk_idx: usize = 0,
    chunk_off: usize = 0,
    closed: bool = false,

    pub static fn init(chunks: []const []const u8): ChunkedStreamSource {
        return ChunkedStreamSource {
            chunks: chunks,
            chunk_idx: 0,
            chunk_off: 0,
            closed: false,
        };
    }

    pub fn pull(*_, out: []u8): usize {
        if (_.closed || out.len == 0) {
            return 0;
        }
        let written: usize = 0;
        while (written < out.len && _.chunk_idx < _.chunks.len) {
            const cur = _.chunks[_.chunk_idx];
            if (_.chunk_off >= cur.len) {
                _.chunk_idx += 1;
                _.chunk_off = 0;
                continue;
            }
            const avail = cur.len - _.chunk_off;
            const need = out.len - written;
            const n = if (need < avail) need else avail;
            @memcpy(out[written..written + n], cur[_.chunk_off.._.chunk_off + n]);
            written += n;
            _.chunk_off += n;
            if (_.chunk_off >= cur.len) {
                _.chunk_idx += 1;
                _.chunk_off = 0;
            }
        }
        return written;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

export union(enum) StreamSource {
    slice: SliceStreamSource,
    chunked: ChunkedStreamSource,

    pub fn pull(*_, out: []u8): usize {
        return switch (_.*) {
            .slice => |*s| s.pull(out),
            .chunked => |*c| c.pull(out),
        };
    }

    pub fn close(*_) {
        switch (_.*) {
            .slice => |*s| s.close(),
            .chunked => |*c| c.close(),
        }
    }
}

/// Buffered sequential stream reader supporting arbitrary-length peek() and read()
/// with an internal lookahead queue, mirroring strtok3's AbstractStreamReader / StreamReader.
export struct StreamReader {
    allocator: std.mem.Allocator,
    source: StreamSource,
    peek_queue: std.ArrayList(u8),
    peek_head: usize,
    end_of_stream: bool,
    closed: bool,
    aborted: bool,

    pub static fn fromSlice(allocator: std.mem.Allocator, data: []const u8): StreamReader {
        return StreamReader {
            allocator: allocator,
            source: StreamSource { .slice = SliceStreamSource.init(data) },
            peek_queue: std.ArrayList(u8).empty,
            peek_head: 0,
            end_of_stream: false,
            closed: false,
            aborted: false,
        };
    }

    pub static fn fromChunks(allocator: std.mem.Allocator, chunks: []const []const u8): StreamReader {
        return StreamReader {
            allocator: allocator,
            source: StreamSource { .chunked = ChunkedStreamSource.init(chunks) },
            peek_queue: std.ArrayList(u8).empty,
            peek_head: 0,
            end_of_stream: false,
            closed: false,
            aborted: false,
        };
    }

    pub fn deinit(*_) {
        _.peek_queue.deinit(_.allocator);
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn isAborted(): bool {
        return _.aborted;
    }

    pub fn isEndOfStream(): bool {
        return _.end_of_stream && _.bufferedLen() == 0;
    }

    fn bufferedLen(): usize {
        return _.peek_queue.items.len - _.peek_head;
    }

    fn compactQueue(*_) {
        if (_.peek_head == 0) return;
        const rem = _.bufferedLen();
        if (rem == 0) {
            _.peek_queue.clearRetainingCapacity();
            _.peek_head = 0;
            return;
        }
        if (_.peek_head >= 4096 && _.peek_head * 2 >= _.peek_queue.items.len) {
            std.mem.copyForwards(u8, _.peek_queue.items[0..rem], _.peek_queue.items[_.peek_head..]);
            _.peek_queue.shrinkRetainingCapacity(rem);
            _.peek_head = 0;
        }
    }

    /// Reads up to `buffer.len` bytes, consuming buffered peek bytes first.
    /// If `may_be_less` is false and fewer bytes are available, returns StrtokError.EndOfStream.
    pub fn read(*_, buffer: []u8, may_be_less: bool): !usize {
        if (_.aborted) return StrtokError.Aborted;
        if (buffer.len == 0) return 0;

        let total_read: usize = 0;

        // 1. Drain any previously peeked bytes
        const buffered = _.bufferedLen();
        if (buffered > 0) {
            const take = if (buffer.len < buffered) buffer.len else buffered;
            @memcpy(buffer[0..take], _.peek_queue.items[_.peek_head.._.peek_head + take]);
            _.peek_head += take;
            total_read += take;
            _.compactQueue();
        }

        // 2. Pull remaining bytes directly from source
        while (total_read < buffer.len && !_.end_of_stream) {
            const n = _.source.pull(buffer[total_read..]);
            if (n == 0) {
                _.end_of_stream = true;
                break;
            }
            total_read += n;
        }

        if (!may_be_less && total_read < buffer.len) {
            return StrtokError.EndOfStream;
        }
        return total_read;
    }

    /// Peeks up to `buffer.len` bytes without advancing the stream read cursor.
    pub fn peek(*_, buffer: []u8, may_be_less: bool): !usize {
        if (_.aborted) return StrtokError.Aborted;
        if (buffer.len == 0) return 0;

        // Ensure peek_queue holds at least buffer.len unread bytes
        let tmp: [4096]u8 = undefined;
        while (_.bufferedLen() < buffer.len && !_.end_of_stream) {
            const need = buffer.len - _.bufferedLen();
            const want = if (need < tmp.len) need else tmp.len;
            const n = _.source.pull(tmp[0..want]);
            if (n == 0) {
                _.end_of_stream = true;
                break;
            }
            try _.peek_queue.appendSlice(_.allocator, tmp[0..n]);
        }

        const avail = _.bufferedLen();
        const take = if (buffer.len < avail) buffer.len else avail;
        if (take > 0) {
            @memcpy(buffer[0..take], _.peek_queue.items[_.peek_head.._.peek_head + take]);
        }
        if (!may_be_less && take < buffer.len) {
            return StrtokError.EndOfStream;
        }
        return take;
    }

    pub fn abort(*_) {
        _.aborted = true;
        _.closed = true;
        _.source.close();
    }

    pub fn close(*_) {
        _.closed = true;
        _.source.close();
    }
}
