// FrameHeaderBuilder, ZstdStreamSplitter, DecompressedSizeEstimator, WindowSizeTable, and SequenceValidator.
// Mirrors frame-level utilities and header builders in crates.io/ruzstd/src/encoding/frame_header.rs and decoding/frame.rs.

const std = @import("std");
import {
    ZSTD_MAGIC_NUMBER,
    MAX_BLOCK_SIZE,
    MAX_WINDOW_SIZE,
    BlockType,
    BlockHeader,
    Sequence,
} from "./blocks.cp";
import { FrameHeader, isZstdFrame, isSkippableFrame } from "./decoder.cp";
import { writeFrameHeader } from "./encoder.cp";

// ============================================================================
// Window Descriptor Math (RFC 8878 Section 3.1.1.1.2)
// ============================================================================

/// Decode an RFC 8878 1-byte Window_Descriptor into exact byte size.
pub fn decodeWindowDescriptor(wd: u8): u64 {
    const exponent: u6 = @intCast((wd >> 3) & 0x1f);
    const mantissa: u64 = @as(u64, wd & 0x07);
    const base: u64 = @as(u64, 1) << (10 + exponent);
    return base + (base / 8) * mantissa;
}

/// Encode a desired window byte size into the smallest RFC 8878 Window_Descriptor >= `bytes`.
pub fn encodeWindowDescriptorExact(bytes: u64): u8 {
    let target = if (bytes < 1024) 1024 else bytes;
    let exp: u8 = 0;
    while (exp < 31) {
        const next_base: u64 = @as(u64, 1) << @as(u6, @intCast(10 + exp + 1));
        if (next_base > target) { break; }
        exp += 1;
    }
    const base: u64 = @as(u64, 1) << @as(u6, @intCast(10 + exp));
    const step: u64 = base / 8;
    let mant: u8 = 0;
    while (mant < 7 and base + @as(u64, mant) * step < target) {
        mant += 1;
    }
    if (base + @as(u64, mant) * step < target and exp < 31) {
        exp += 1;
        mant = 0;
    }
    return (exp << 3) | (mant & 7);
}

// ============================================================================
// FrameHeaderBuilder
// ============================================================================

/// Fluent builder for RFC 8878 Zstandard frame headers.
pub struct FrameHeaderBuilder {
    window_size: u64,
    content_size: u64?,
    dict_id: u32?,
    write_checksum: bool,

    pub static fn init(): FrameHeaderBuilder {
        return FrameHeaderBuilder {
            window_size: MAX_BLOCK_SIZE,
            content_size: null,
            dict_id: null,
            write_checksum: false,
        };
    }

    pub fn withWindowSize(sz: u64): FrameHeaderBuilder {
        return FrameHeaderBuilder {
            window_size: sz,
            content_size: _.content_size,
            dict_id: _.dict_id,
            write_checksum: _.write_checksum,
        };
    }

    pub fn withContentSize(sz: u64): FrameHeaderBuilder {
        return FrameHeaderBuilder {
            window_size: _.window_size,
            content_size: sz,
            dict_id: _.dict_id,
            write_checksum: _.write_checksum,
        };
    }

    pub fn withDictionaryId(id: u32): FrameHeaderBuilder {
        return FrameHeaderBuilder {
            window_size: _.window_size,
            content_size: _.content_size,
            dict_id: id,
            write_checksum: _.write_checksum,
        };
    }

    pub fn withChecksum(enable: bool): FrameHeaderBuilder {
        return FrameHeaderBuilder {
            window_size: _.window_size,
            content_size: _.content_size,
            dict_id: _.dict_id,
            write_checksum: enable,
        };
    }

    pub fn encodeAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try writeFrameHeader(alloc, &out, _.content_size, _.window_size, _.dict_id, _.write_checksum);
        return try out.toOwnedSlice(alloc);
    }
}

// ============================================================================
// ZstdStreamSplitter (zero-copy multi-frame boundary iterator)
// ============================================================================

/// Byte span of a single frame (standard or skippable) within a concatenated Zstandard stream.
pub struct FrameSpan {
    offset: usize,
    length: usize,
    is_skippable: bool,
    content_size: u64?,
    block_count: usize,
}

/// Iterates over concatenated Zstandard frames without decompressing payloads.
pub struct ZstdStreamSplitter {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): ZstdStreamSplitter {
        return ZstdStreamSplitter { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.data.len > _.pos) _.data.len - _.pos else 0;
    }

    pub fn next(*_): !(FrameSpan)? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const start = _.pos;

        if (isSkippableFrame(_.data[start..])) {
            if (start + 8 > _.data.len) { return error.SkippableFrameTooShort; }
            const skip_sz: usize = @as(usize, _.data[start + 4]) |
                (@as(usize, _.data[start + 5]) << 8) |
                (@as(usize, _.data[start + 6]) << 16) |
                (@as(usize, _.data[start + 7]) << 24);
            if (start + 8 + skip_sz > _.data.len) { return error.SkippableFrameTooShort; }
            _.pos = start + 8 + skip_sz;
            return FrameSpan {
                offset: start,
                length: 8 + skip_sz,
                is_skippable: true,
                content_size: 0,
                block_count: 0,
            };
        }

        if (!isZstdFrame(_.data[start..])) {
            return error.BadMagicNumber;
        }

        const hdr = try FrameHeader.parse(_.data[start..]);
        let cur = start + hdr.header_bytes;
        let blocks: usize = 0;

        while (true) {
            if (cur + 3 > _.data.len) { return error.UnexpectedEof; }
            const bh = try BlockHeader.parse(_.data[cur..]);
            cur += 3;
            const pay_len = bh.compressedPayloadSize();
            if (cur + pay_len > _.data.len) { return error.UnexpectedEof; }
            cur += pay_len;
            blocks += 1;
            if (bh.last_block) { break; }
        }

        if (hdr.has_checksum) {
            if (cur + 4 > _.data.len) { return error.UnexpectedEof; }
            cur += 4;
        }

        _.pos = cur;
        return FrameSpan {
            offset: start,
            length: cur - start,
            is_skippable: false,
            content_size: hdr.content_size,
            block_count: blocks,
        };
    }
}

/// Compute total known decompressed byte size across all concatenated frames in `data`.
/// Returns `null` if any non-skippable frame omits `Frame_Content_Size`.
pub fn estimateDecompressedSize(data: []const u8): !u64? {
    let splitter = ZstdStreamSplitter.init(data);
    let total: u64 = 0;
    while (span := try splitter.next()) {
        if (span.is_skippable) { continue; }
        if (cs := span.content_size) {
            total += cs;
        } else {
            return null;
        }
    }
    return total;
}

/// Count total standard and skippable frames in a concatenated Zstandard buffer.
pub struct FrameCounts {
    standard_frames: usize,
    skippable_frames: usize,
    total_blocks: usize,
}

pub fn countFrames(data: []const u8): !FrameCounts {
    let splitter = ZstdStreamSplitter.init(data);
    let std_cnt: usize = 0;
    let skip_cnt: usize = 0;
    let blk_cnt: usize = 0;
    while (span := try splitter.next()) {
        if (span.is_skippable) {
            skip_cnt += 1;
        } else {
            std_cnt += 1;
            blk_cnt += span.block_count;
        }
    }
    return FrameCounts {
        standard_frames: std_cnt,
        skippable_frames: skip_cnt,
        total_blocks: blk_cnt,
    };
}

// ============================================================================
// Sequence Validation & Statistics
// ============================================================================

/// Summary of an LZ77 sequence stream before encoding.
pub struct SequenceSummary {
    count: usize,
    total_literals: u64,
    total_matches: u64,
    total_output: u64,
    repeat_offsets: usize,
    max_literal_len: u32,
    max_match_len: u32,
}

/// Validate a sequence list against `literals_len` and summarize its metrics.
pub fn summarizeSequences(sequences: []const Sequence, literals_len: usize): !SequenceSummary {
    let tot_ll: u64 = 0;
    let tot_ml: u64 = 0;
    let rep_cnt: usize = 0;
    let max_ll: u32 = 0;
    let max_ml: u32 = 0;

    for (s of sequences) {
        if (s.of == 0) { return error.ZeroOffset; }
        if (s.of <= 3) { rep_cnt += 1; }
        tot_ll += @as(u64, s.ll);
        tot_ml += @as(u64, s.ml);
        if (s.ll > max_ll) { max_ll = s.ll; }
        if (s.ml > max_ml) { max_ml = s.ml; }
    }
    if (tot_ll > @as(u64, literals_len)) {
        return error.LiteralsExhausted;
    }
    const trailing: u64 = @as(u64, literals_len) - tot_ll;
    return SequenceSummary {
        count: sequences.len,
        total_literals: @as(u64, literals_len),
        total_matches: tot_ml,
        total_output: tot_ll + tot_ml + trailing,
        repeat_offsets: rep_cnt,
        max_literal_len: max_ll,
        max_match_len: max_ml,
    };
}
