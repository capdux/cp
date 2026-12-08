// Sliding-window RingBuffer, DecodeBuffer (with cap:xxhash XXH64), and DecoderScratch.
// Mirrors crates.io/ruzstd/src/decoding/{ringbuffer.rs,decode_buffer.rs,scratch.rs}.

const std = @import("std");
import { FseTable } from "./fse.cp";
import { HuffmanTable } from "./huff0.cp";
import { Sequence } from "./blocks.cp";

// ============================================================================
// RingBuffer (sliding window history buffer for LZ77 match execution)
// ============================================================================

/// Circular sliding-window byte buffer supporting overlapping LZ77 repeat-offset copies.
pub struct RingBuffer {
    buf: std.ArrayListUnmanaged(u8),
    window_size: usize,
    total_written: u64,

    pub static fn init(window_size: usize): RingBuffer {
        return RingBuffer {
            buf: std.ArrayListUnmanaged(u8).empty,
            window_size: window_size,
            total_written: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn reset(*_, new_window_size: usize) {
        _.buf.clearRetainingCapacity();
        _.window_size = new_window_size;
        _.total_written = 0;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn totalWritten(): u64 {
        return _.total_written;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    /// Append raw literal bytes into the buffer.
    pub fn pushBytes(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        try _.buf.appendSlice(alloc, data);
        _.total_written += @as(u64, data.len);
    }

    /// Append `count` copies of a single byte (for RLE blocks).
    pub fn pushRepeated(*_, alloc: std.mem.Allocator, byte_val: u8, count: usize): !void {
        try _.buf.appendNTimes(alloc, byte_val, count);
        _.total_written += @as(u64, count);
    }

    /// Copy `match_len` bytes from `offset` bytes before the current end of the buffer,
    /// falling back into `dict_content` if `offset` extends before the start of `buf`.
    /// Properly handles overlapping matches (`offset < match_len`).
    pub fn repeatOffset(
        *_,
        alloc: std.mem.Allocator,
        offset: usize,
        match_len: usize,
        dict_content: []const u8,
    ): !void {
        if (offset == 0) {
            return error.ZeroOffset;
        }
        const cur_len = _.buf.items.len;
        if (offset > cur_len + dict_content.len) {
            return error.OffsetExceedsHistory;
        }

        try _.buf.ensureUnusedCapacity(alloc, match_len);

        if (offset > cur_len) {
            // Starts inside the dictionary content
            const dict_back = offset - cur_len;
            const dict_start = dict_content.len - dict_back;
            const from_dict = if (match_len < dict_back) match_len else dict_back;
            try _.buf.appendSlice(alloc, dict_content[dict_start..dict_start + from_dict]);
            _.total_written += @as(u64, from_dict);

            const rem = match_len - from_dict;
            if (rem > 0) {
                try _.repeatFromSelf(alloc, offset, rem);
            }
            return;
        }

        try _.repeatFromSelf(alloc, offset, match_len);
    }

    fn repeatFromSelf(*_, alloc: std.mem.Allocator, offset: usize, match_len: usize): !void {
        if (offset >= match_len) {
            const start = _.buf.items.len - offset;
            // Safe non-overlapping slice copy (capacity already ensured)
            const old_len = _.buf.items.len;
            try _.buf.resize(alloc, old_len + match_len);
            let i: usize = 0;
            while (i < match_len) {
                _.buf.items[old_len + i] = _.buf.items[start + i];
                i += 1;
            }
            _.total_written += @as(u64, match_len);
            return;
        }

        // Overlapping match: copy byte-by-byte so repeated patterns expand cleanly
        let i: usize = 0;
        while (i < match_len) {
            const src_idx = _.buf.items.len - offset;
            const b = _.buf.items[src_idx];
            try _.buf.append(alloc, b);
            i += 1;
        }
        _.total_written += @as(u64, match_len);
    }
}

// ============================================================================
// DecodeBuffer (RingBuffer + incremental XXH64 content checksum via cap:xxhash)
// ============================================================================

/// Manages decoded output bytes, streaming read cursor, dictionary history, and XXH64 checksum.
pub struct DecodeBuffer {
    ring: RingBuffer,
    dict_content: []const u8,
    read_pos: usize,
    checksum_enabled: bool,
    hasher: std.hash.XxHash64,

    pub static fn init(window_size: usize, checksum_enabled: bool): DecodeBuffer {
        return DecodeBuffer {
            ring: RingBuffer.init(window_size),
            dict_content: "",
            read_pos: 0,
            checksum_enabled: checksum_enabled,
            hasher: std.hash.XxHash64.init(0),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ring.deinit(alloc);
    }

    pub fn reset(*_, window_size: usize, checksum_enabled: bool, dict_content: []const u8) {
        _.ring.reset(window_size);
        _.dict_content = dict_content;
        _.read_pos = 0;
        _.checksum_enabled = checksum_enabled;
        _.hasher = std.hash.XxHash64.init(0);
    }

    pub fn push(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        try _.ring.pushBytes(alloc, data);
        if (_.checksum_enabled and data.len > 0) {
            _.hasher.update(data);
        }
    }

    pub fn pushRepeated(*_, alloc: std.mem.Allocator, byte_val: u8, count: usize): !void {
        const start = _.ring.len();
        try _.ring.pushRepeated(alloc, byte_val, count);
        if (_.checksum_enabled and count > 0) {
            _.hasher.update(_.ring.buf.items[start..start + count]);
        }
    }

    pub fn repeat(*_, alloc: std.mem.Allocator, offset: usize, match_len: usize): !void {
        const start = _.ring.len();
        try _.ring.repeatOffset(alloc, offset, match_len, _.dict_content);
        if (_.checksum_enabled and match_len > 0) {
            _.hasher.update(_.ring.buf.items[start..start + match_len]);
        }
    }

    /// Return the lower 32 bits of the XXH64 digest (RFC 8878 Content_Checksum format).
    pub fn checksum32(*_): u32 {
        return @truncate(_.hasher.final());
    }

    pub fn totalDecoded(): u64 {
        return _.ring.totalWritten();
    }

    pub fn unreadLen(): usize {
        const total = _.ring.len();
        return if (total > _.read_pos) total - _.read_pos else 0;
    }

    /// Copy up to `dst.len` unread decoded bytes into `dst`, advancing `read_pos`.
    pub fn read(*_, dst: []u8): usize {
        const avail = _.unreadLen();
        const to_copy = if (dst.len < avail) dst.len else avail;
        if (to_copy > 0) {
            @memcpy(dst[0..to_copy], _.ring.buf.items[_.read_pos.._.read_pos + to_copy]);
            _.read_pos += to_copy;
        }
        return to_copy;
    }

    /// Return all decoded bytes accumulated in this frame.
    pub fn allBytes(): []const u8 {
        return _.ring.asSlice();
    }
}

// ============================================================================
// DecoderScratch (reusable per-frame tables, literals, sequences, repeat offsets)
// ============================================================================

/// Reusable scratch state across blocks within a single Zstandard frame.
pub struct DecoderScratch {
    huf_table: HuffmanTable,
    ll_table: FseTable,
    ml_table: FseTable,
    of_table: FseTable,
    literals_buf: std.ArrayListUnmanaged(u8),
    sequences: std.ArrayListUnmanaged(Sequence),
    repeat_offsets: [3]u32,

    pub static fn init(): DecoderScratch {
        return DecoderScratch {
            huf_table: HuffmanTable.empty(),
            ll_table: FseTable.empty(),
            ml_table: FseTable.empty(),
            of_table: FseTable.empty(),
            literals_buf: std.ArrayListUnmanaged(u8).empty,
            sequences: std.ArrayListUnmanaged(Sequence).empty,
            repeat_offsets: [1, 4, 8],
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.huf_table.deinit(alloc);
        _.ll_table.deinit(alloc);
        _.ml_table.deinit(alloc);
        _.of_table.deinit(alloc);
        _.literals_buf.deinit(alloc);
        _.sequences.deinit(alloc);
    }

    pub fn reset(*_) {
        _.huf_table.initialized = false;
        _.ll_table.initialized = false;
        _.ml_table.initialized = false;
        _.of_table.initialized = false;
        _.literals_buf.clearRetainingCapacity();
        _.sequences.clearRetainingCapacity();
        _.repeat_offsets[0] = 1;
        _.repeat_offsets[1] = 4;
        _.repeat_offsets[2] = 8;
    }

    /// Resolve an RFC 8878 offset value (1..3 = repeat offsets, >=4 = raw offset - 3)
    /// and update `repeat_offsets` in place.
    pub fn resolveOffset(*_, raw_of: u32, ll: u32): !u32 {
        if (raw_of > 3) {
            const actual = raw_of - 3;
            _.repeat_offsets[2] = _.repeat_offsets[1];
            _.repeat_offsets[1] = _.repeat_offsets[0];
            _.repeat_offsets[0] = actual;
            return actual;
        }
        if (raw_of == 0) {
            return error.ZeroOffset;
        }
        // Repeat offset logic (RFC 8878 Section 3.1.1.5)
        let idx: u32 = raw_of;
        if (ll == 0) {
            idx += 1;
        }
        let actual: u32 = 0;
        if (idx == 1) {
            actual = _.repeat_offsets[0];
        } else if (idx == 2) {
            actual = _.repeat_offsets[1];
            _.repeat_offsets[1] = _.repeat_offsets[0];
            _.repeat_offsets[0] = actual;
        } else if (idx == 3) {
            actual = _.repeat_offsets[2];
            _.repeat_offsets[2] = _.repeat_offsets[1];
            _.repeat_offsets[1] = _.repeat_offsets[0];
            _.repeat_offsets[0] = actual;
        } else {
            // idx == 4 (raw_of == 3 and ll == 0) => repeat_offsets[0] - 1
            if (_.repeat_offsets[0] <= 1) {
                return error.ZeroOffset;
            }
            actual = _.repeat_offsets[0] - 1;
            _.repeat_offsets[2] = _.repeat_offsets[1];
            _.repeat_offsets[1] = _.repeat_offsets[0];
            _.repeat_offsets[0] = actual;
        }
        return actual;
    }
}
