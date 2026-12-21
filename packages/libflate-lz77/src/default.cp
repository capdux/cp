// Default LZ77 encoder implementation (1:1 port of libflate_lz77/src/default.rs)

const std = @import("std");
import {
    Code,
    PointerCode,
    CompressionLevel,
    MAX_LENGTH,
    MAX_WINDOW_SIZE,
} from "./index.cp";

/// A LZ77 encoder implementation used by default.
pub struct DefaultLz77Encoder {
    window_size: u16,
    max_length: u16,
    buf: std.ArrayList(u8),
    allocator: std.mem.Allocator,

    /// Makes a new encoder instance with default window size and max length.
    pub static fn new(allocator: std.mem.Allocator) -> DefaultLz77Encoder {
        return DefaultLz77EncoderBuilder.new().build(allocator);
    }

    /// Makes a new encoder instance with specified window size.
    ///
    /// Larger window size is preferred to raise compression ratio,
    /// but it may require more working memory to encode and decode data.
    pub static fn withWindowSize(allocator: std.mem.Allocator, size: u16) -> DefaultLz77Encoder {
        return DefaultLz77EncoderBuilder.new()
            .windowSize(@min(size, MAX_WINDOW_SIZE))
            .build(allocator);
    }

    /// Releases the internal input buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Encodes a buffer and writes resulting LZ77 codes to `sink`.
    pub fn encode(*_, input: []const u8, sink: anytype) -> !void {
        try _.buf.appendSlice(_.allocator, input);
        const threshold: usize = @as(usize, @intCast(_.window_size)) * 8;
        if (_.buf.items.len >= threshold) {
            try _.flush(sink);
        }
    }

    /// Flushes the encoder, ensuring that all intermediately buffered codes are consumed by `sink`.
    pub fn flush(*_, sink: anytype) -> !void {
        let prefix_table = try PrefixTable.init(_.allocator, _.buf.items.len);
        defer prefix_table.deinit();

        const data = _.buf.items;
        let i: usize = 0;
        const end: usize = @max(@as(usize, 3), data.len) - 3;
        const win_size: usize = @as(usize, @intCast(_.window_size));
        const max_len: usize = @as(usize, @intCast(_.max_length));

        while (i < end) {
            const key = prefix3(data[i..]);
            const matched = try prefix_table.insert(key, @as(u32, @intCast(i)));
            if (j_u32 := matched) {
                const j: usize = @as(usize, @intCast(j_u32));
                const distance = i - j;
                if (distance <= win_size) {
                    const extra = longestCommonPrefix(data, i + 3, j + 3, max_len);
                    const length: u16 = 3 + extra;
                    try sink.consume(Code {
                        .Pointer = PointerCode {
                            length: length,
                            backward_distance: @as(u16, @intCast(distance)),
                        },
                    });
                    const len_usize: usize = @as(usize, @intCast(length));
                    let offset: usize = 1;
                    while (offset < len_usize) : (offset += 1) {
                        const k = i + offset;
                        if (k >= end) {
                            break;
                        }
                        * = try prefix_table.insert(prefix3(data[k..]), @as(u32, @intCast(k)));
                    }
                    i += len_usize;
                    continue;
                }
            }
            try sink.consume(Code { .Literal = data[i] });
            i += 1;
        }
        while (i < data.len) : (i += 1) {
            try sink.consume(Code { .Literal = data[i] });
        }
        _.buf.clearRetainingCapacity();
    }

    /// Returns the compression level (`CompressionLevel.Balance`).
    pub fn compressionLevel() -> CompressionLevel {
        * = _;
        return CompressionLevel.Balance;
    }

    /// Returns the window size of the encoder.
    pub fn windowSize() -> u16 {
        return _.window_size;
    }

    /// Returns the maximum pointer length of the encoder.
    pub fn maxLength() -> u16 {
        return _.max_length;
    }
}

fn prefix3(input_buf: []const u8) -> [3]u8 {
    return [input_buf[0], input_buf[1], input_buf[2]];
}

fn longestCommonPrefix(buf: []const u8, i: usize, j: usize, max_len: usize) -> u16 {
    const limit = max_len - 3;
    let count: usize = 0;
    while (count < limit and (i + count) < buf.len and (j + count) < buf.len) : (count += 1) {
        if (buf[i + count] != buf[j + count]) {
            break;
        }
    }
    return @as(u16, @intCast(count));
}

struct LargeBucketEntry {
    key: u8,
    pos: u32,
}

struct LargePrefixTable {
    table: []std.ArrayList(LargeBucketEntry),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator) -> !LargePrefixTable {
        let buckets = try unsafe { allocator.alloc(std.ArrayList(LargeBucketEntry), 65536) };
        let idx: usize = 0;
        while (idx < buckets.len) : (idx += 1) {
            buckets[idx] = .empty;
        }
        return LargePrefixTable {
            table: buckets,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let idx: usize = 0;
        while (idx < _.table.len) : (idx += 1) {
            _.table[idx].deinit(_.allocator);
        }
        unsafe { _.allocator.free(_.table); }
    }

    pub fn insert(*_, key: [3]u8, position: u32) -> !u32? {
        const p0: usize = @as(usize, @intCast(key[0]));
        const p1: usize = @as(usize, @intCast(key[1]));
        const p2: u8 = key[2];
        const bucket_idx: usize = (p0 << 8) + p1;
        let bucket = &_.table[bucket_idx];
        let idx: usize = 0;
        while (idx < bucket.items.len) : (idx += 1) {
            if (bucket.items[idx].key == p2) {
                const old = bucket.items[idx].pos;
                bucket.items[idx].pos = position;
                return old;
            }
        }
        try bucket.append(_.allocator, LargeBucketEntry { key: p2, pos: position });
        return null;
    }
}

union(enum) PrefixTable {
    Small: std.AutoHashMap([3]u8, u32),
    Large: LargePrefixTable,

    pub static fn init(allocator: std.mem.Allocator, bytes: usize) -> !PrefixTable {
        if (bytes < @as(usize, @intCast(MAX_WINDOW_SIZE))) {
            return PrefixTable { .Small = std.AutoHashMap([3]u8, u32).init(allocator) };
        }
        return PrefixTable { .Large = try LargePrefixTable.init(allocator) };
    }

    pub fn deinit(*_) {
        switch (_.*) {
            .Small => |*map| map.deinit(),
            .Large => |*tbl| tbl.deinit(),
        }
    }

    pub fn insert(*_, key: [3]u8, position: u32) -> !u32? {
        switch (_.*) {
            .Small => |*map| {
                const gop = try map.getOrPut(key);
                if (gop.found_existing) {
                    const old = gop.value_ptr.*;
                    gop.value_ptr.* = position;
                    return old;
                }
                gop.value_ptr.* = position;
                return null;
            },
            .Large => |*tbl| return try tbl.insert(key, position),
        }
    }
}

/// Type for constructing instances of [`DefaultLz77Encoder`].
pub struct DefaultLz77EncoderBuilder {
    win_size: u16,
    max_len: u16,

    /// Create a builder with the default parameters for the encoder.
    pub static fn new() -> DefaultLz77EncoderBuilder {
        return DefaultLz77EncoderBuilder {
            win_size: MAX_WINDOW_SIZE,
            max_len: MAX_LENGTH,
        };
    }

    /// Set the size of the sliding search window used during compression.
    pub fn windowSize(size: u16) -> DefaultLz77EncoderBuilder {
        return DefaultLz77EncoderBuilder {
            win_size: @min(size, MAX_WINDOW_SIZE),
            max_len: _.max_len,
        };
    }

    /// Set the maximum length of a pointer command this encoder will emit.
    pub fn maxLength(len: u16) -> DefaultLz77EncoderBuilder {
        return DefaultLz77EncoderBuilder {
            win_size: _.win_size,
            max_len: @min(len, MAX_LENGTH),
        };
    }

    /// Build the encoder with the builder state's parameters.
    pub fn build(allocator: std.mem.Allocator) -> DefaultLz77Encoder {
        return DefaultLz77Encoder {
            window_size: _.win_size,
            max_length: _.max_len,
            buf: .empty,
            allocator: allocator,
        };
    }
}
