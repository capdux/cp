// True circular fixed-window RingBuffer and BlockDecodingStrategy incremental decoder.
// Mirrors crates.io/ruzstd/src/decoding/{ringbuffer.rs,frame_decoder.rs}.

const std = @import("std");
import { MAX_BLOCK_SIZE, BlockType, BlockHeader } from "./blocks.cp";
import { FrameHeader, isSkippableFrame, decodeLiteralsSection, decodeSequencesSection, executeSequences } from "./decoder.cp";
import { DecodeBuffer, DecoderScratch } from "./ringbuffer.cp";

// ============================================================================
// CircularWindowBuffer (fixed-capacity O(1) wrap-around sliding window)
// ============================================================================

/// True circular sliding window buffer with O(1) head/tail wrap-around and overlapping match copy.
pub struct CircularWindowBuffer {
    storage: []u8,
    capacity: usize,
    head: usize,
    tail: usize,
    count: usize,
    total_pushed: u64,

    pub static fn init(alloc: std.mem.Allocator, capacity: usize): !CircularWindowBuffer {
        const actual_cap = if (capacity < 64) 64 else capacity;
        let mem = try unsafe { alloc.alloc(u8, actual_cap) };
        return CircularWindowBuffer {
            storage: mem,
            capacity: actual_cap,
            head: 0,
            tail: 0,
            count: 0,
            total_pushed: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.storage.len > 0) {
            unsafe { alloc.free(_.storage); }
            _.storage = &.{};
        }
        _.capacity = 0;
        _.head = 0;
        _.tail = 0;
        _.count = 0;
    }

    pub fn clear(*_) {
        _.head = 0;
        _.tail = 0;
        _.count = 0;
        _.total_pushed = 0;
    }

    pub fn len(): usize { return _.count; }
    pub fn cap(): usize { return _.capacity; }
    pub fn isEmpty(): bool { return _.count == 0; }
    pub fn isFull(): bool { return _.count == _.capacity; }
    pub fn freeSpace(): usize { return _.capacity - _.count; }

    /// Push a single byte, overwriting the oldest byte if the window is full.
    pub fn pushByte(*_, b: u8) {
        _.storage[_.tail] = b;
        _.tail = (_.tail + 1) % _.capacity;
        if (_.count == _.capacity) {
            _.head = _.tail;
        } else {
            _.count += 1;
        }
        _.total_pushed += 1;
    }

    /// Push a slice of bytes into the circular window.
    pub fn pushSlice(*_, data: []const u8) {
        for (b of data) {
            _.pushByte(b);
        }
    }

    /// Read the byte located `offset` positions back from the newest byte (`offset == 1` is last pushed).
    pub fn peekBack(offset: usize): !u8 {
        if (offset == 0 or offset > _.count) {
            return error.OffsetExceedsHistory;
        }
        const idx = (_.tail + _.capacity - offset) % _.capacity;
        return _.storage[idx];
    }

    /// Copy `match_len` bytes starting `offset` bytes back from tail, supporting overlapping matches.
    pub fn copyMatch(*_, offset: usize, match_len: usize): !void {
        if (offset == 0 or offset > _.count) {
            return error.OffsetExceedsHistory;
        }
        let i: usize = 0;
        while (i < match_len) {
            const b = try _.peekBack(offset);
            _.pushByte(b);
            i += 1;
        }
    }

    /// Drain up to `dst.len` oldest bytes from the front of the window into `dst`.
    pub fn drainInto(*_, dst: []u8): usize {
        const take = if (dst.len < _.count) dst.len else _.count;
        let i: usize = 0;
        while (i < take) {
            dst[i] = _.storage[_.head];
            _.head = (_.head + 1) % _.capacity;
            i += 1;
        }
        _.count -= take;
        return take;
    }

    /// Copy the most recent `n` bytes (or all available) into `out` without draining.
    pub fn snapshotRecent(alloc: std.mem.Allocator, max_bytes: usize): ![]u8 {
        const take = if (max_bytes < _.count) max_bytes else _.count;
        let out = try unsafe { alloc.alloc(u8, take) };
        const start_back = take;
        let i: usize = 0;
        while (i < take) {
            const off = start_back - i;
            out[i] = try _.peekBack(off);
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// BlockDecodingStrategy & IncrementalBlockDecoder (mirrors frame_decoder.rs)
// ============================================================================

/// Controls how many blocks `IncrementalBlockDecoder.decodeBlocks` decodes per call.
pub enum BlockDecodingStrategyKind: u8 {
    all,
    upto_bytes,
    upto_blocks,
}

pub struct BlockDecodingStrategy {
    kind: BlockDecodingStrategyKind,
    limit: usize,

    pub static fn all(): BlockDecodingStrategy {
        return BlockDecodingStrategy { kind: BlockDecodingStrategyKind.all, limit: 0 };
    }

    pub static fn uptoBytes(max_bytes: usize): BlockDecodingStrategy {
        return BlockDecodingStrategy { kind: BlockDecodingStrategyKind.upto_bytes, limit: max_bytes };
    }

    pub static fn uptoBlocks(max_blocks: usize): BlockDecodingStrategy {
        return BlockDecodingStrategy { kind: BlockDecodingStrategyKind.upto_blocks, limit: max_blocks };
    }
}

/// Incremental block-by-block Zstandard frame decoder supporting bounded memory stepping.
pub struct IncrementalBlockDecoder {
    src: []const u8,
    pos: usize,
    header: FrameHeader?,
    scratch: DecoderScratch,
    decode_buf: DecodeBuffer,
    blocks_decoded: usize,
    done: bool,

    pub static fn init(src: []const u8): IncrementalBlockDecoder {
        return IncrementalBlockDecoder {
            src: src,
            pos: 0,
            header: null,
            scratch: DecoderScratch.init(),
            decode_buf: DecodeBuffer.init(MAX_BLOCK_SIZE, false),
            blocks_decoded: 0,
            done: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.scratch.deinit(alloc);
        _.decode_buf.deinit(alloc);
    }

    /// Initialize frame header and internal buffers.
    pub fn readHeader(*_): !FrameHeader {
        if (isSkippableFrame(_.src[_.pos..])) {
            if (_.pos + 8 > _.src.len) { return error.SkippableFrameTooShort; }
            const skip_sz: usize = @as(usize, _.src[_.pos + 4]) |
                (@as(usize, _.src[_.pos + 5]) << 8) |
                (@as(usize, _.src[_.pos + 6]) << 16) |
                (@as(usize, _.src[_.pos + 7]) << 24);
            if (_.pos + 8 + skip_sz > _.src.len) { return error.SkippableFrameTooShort; }
            _.pos += 8 + skip_sz;
            _.done = true;
            return FrameHeader {
                window_size: 0,
                content_size: 0,
                dictionary_id: null,
                has_checksum: false,
                single_segment: true,
                header_bytes: 8 + skip_sz,
            };
        }

        const hdr = try FrameHeader.parse(_.src[_.pos..]);
        _.header = hdr;
        _.pos += hdr.header_bytes;
        _.scratch.reset();
        _.decode_buf.reset(@intCast(hdr.window_size), hdr.has_checksum, "");
        _.blocks_decoded = 0;
        _.done = false;
        return hdr;
    }

    /// Decode blocks according to `strategy`, returning true when the frame is completely finished.
    pub fn decodeBlocks(*_, alloc: std.mem.Allocator, strategy: BlockDecodingStrategy): !bool {
        if (_.done) { return true; }
        const hdr = _.header orelse return error.NotInitialized;

        let blocks_this_call: usize = 0;
        while (!_.done) {
            if (strategy.kind == BlockDecodingStrategyKind.upto_bytes and _.decode_buf.unreadLen() >= strategy.limit) {
                return false;
            }
            if (strategy.kind == BlockDecodingStrategyKind.upto_blocks and blocks_this_call >= strategy.limit) {
                return false;
            }

            if (_.pos + 3 > _.src.len) {
                return error.UnexpectedEof;
            }
            const bh = try BlockHeader.parse(_.src[_.pos..]);
            _.pos += 3;
            const pay_len = bh.compressedPayloadSize();
            if (_.pos + pay_len > _.src.len) {
                return error.UnexpectedEof;
            }
            const payload = _.src[_.pos.._.pos + pay_len];
            _.pos += pay_len;

            switch (bh.block_type) {
                BlockType.raw => try _.decode_buf.push(alloc, payload),
                BlockType.rle => try _.decode_buf.pushRepeated(alloc, payload[0], @as(usize, bh.content_size)),
                BlockType.compressed => {
                    const lit_c = try decodeLiteralsSection(alloc, payload, &_.scratch);
                    try decodeSequencesSection(alloc, payload[lit_c..], &_.scratch);
                    try executeSequences(alloc, &_.scratch, &_.decode_buf);
                },
                BlockType.reserved => return error.ReservedBlockType,
            }

            _.blocks_decoded += 1;
            blocks_this_call += 1;

            if (bh.last_block) {
                if (hdr.has_checksum) {
                    if (_.pos + 4 > _.src.len) { return error.UnexpectedEof; }
                    const expected: u32 = @as(u32, _.src[_.pos]) |
                        (@as(u32, _.src[_.pos + 1]) << 8) |
                        (@as(u32, _.src[_.pos + 2]) << 16) |
                        (@as(u32, _.src[_.pos + 3]) << 24);
                    _.pos += 4;
                    if (_.decode_buf.checksum32() != expected) {
                        return error.ChecksumMismatch;
                    }
                }
                if (exp_sz := hdr.content_size) {
                    if (_.decode_buf.totalDecoded() != exp_sz) {
                        return error.ContentSizeMismatch;
                    }
                }
                _.done = true;
                return true;
            }
        }
        return _.done;
    }

    pub fn read(*_, dst: []u8): usize {
        return _.decode_buf.read(dst);
    }

    pub fn isDone(): bool { return _.done; }
    pub fn blocksDecoded(): usize { return _.blocks_decoded; }
}
