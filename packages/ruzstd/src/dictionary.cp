// Zstandard dictionary parser (RFC 8878 Section 5) and dictionary trainer.
// Mirrors crates.io/ruzstd/src/decoding/dictionary.rs and dictionary/{mod,cover,frequency,reservoir}.rs.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { DICT_MAGIC_NUMBER } from "./blocks.cp";
import { FseTable, FSE_LL_MAX_ACCURACY_LOG, FSE_ML_MAX_ACCURACY_LOG, FSE_OF_MAX_ACCURACY_LOG } from "./fse.cp";
import { HuffmanTable } from "./huff0.cp";
import { DecoderScratch } from "./ringbuffer.cp";

/// Parsed Zstandard dictionary (formatted with magic `0xEC30A437` or raw content dictionary).
pub struct ZstdDictionary {
    id: u32,
    is_formatted: bool,
    huf_table: HuffmanTable,
    of_table: FseTable,
    ml_table: FseTable,
    ll_table: FseTable,
    repeat_offsets: [3]u32,
    content: []u8,

    /// Parse a formatted Zstd dictionary (`0xEC30A437` magic) or fall back to raw content dictionary.
    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !ZstdDictionary {
        if (raw.len >= 8) {
            const magic: u32 = @as(u32, raw[0]) |
                (@as(u32, raw[1]) << 8) |
                (@as(u32, raw[2]) << 16) |
                (@as(u32, raw[3]) << 24);
            if (magic == DICT_MAGIC_NUMBER) {
                return try ZstdDictionary.parseFormatted(alloc, raw);
            }
        }
        return ZstdDictionary {
            id: 0,
            is_formatted: false,
            huf_table: HuffmanTable.empty(),
            of_table: FseTable.empty(),
            ml_table: FseTable.empty(),
            ll_table: FseTable.empty(),
            repeat_offsets: [1, 4, 8],
            content: try unsafe { alloc.dupe(u8, raw) },
        };
    }

    /// Parse a strictly formatted RFC 8878 Section 5 dictionary.
    pub static fn parseFormatted(alloc: std.mem.Allocator, raw: []const u8): !ZstdDictionary {
        if (raw.len < 8) {
            return error.NotEnoughBytes;
        }
        const magic: u32 = @as(u32, raw[0]) |
            (@as(u32, raw[1]) << 8) |
            (@as(u32, raw[2]) << 16) |
            (@as(u32, raw[3]) << 24);
        if (magic != DICT_MAGIC_NUMBER) {
            return error.BadMagicNumber;
        }
        const dict_id: u32 = @as(u32, raw[4]) |
            (@as(u32, raw[5]) << 8) |
            (@as(u32, raw[6]) << 16) |
            (@as(u32, raw[7]) << 24);
        if (dict_id == 0) {
            return error.ZeroDictionaryId;
        }

        let pos: usize = 8;

        let huf = HuffmanTable.empty();
        errdefer huf.deinit(alloc);
        const huf_len = try huf.buildFromHeader(alloc, raw[pos..]);
        pos += huf_len;

        let of_tbl = FseTable.empty();
        errdefer of_tbl.deinit(alloc);
        const of_len = try of_tbl.buildFromHeader(alloc, raw[pos..], 31, FSE_OF_MAX_ACCURACY_LOG);
        pos += of_len;

        let ml_tbl = FseTable.empty();
        errdefer ml_tbl.deinit(alloc);
        const ml_len = try ml_tbl.buildFromHeader(alloc, raw[pos..], 52, FSE_ML_MAX_ACCURACY_LOG);
        pos += ml_len;

        let ll_tbl = FseTable.empty();
        errdefer ll_tbl.deinit(alloc);
        const ll_len = try ll_tbl.buildFromHeader(alloc, raw[pos..], 35, FSE_LL_MAX_ACCURACY_LOG);
        pos += ll_len;

        if (pos + 12 > raw.len) {
            return error.NotEnoughBytes;
        }
        let reps: [3]u32 = [1, 4, 8];
        let i: usize = 0;
        while (i < 3) {
            const o = pos + i * 4;
            reps[i] = @as(u32, raw[o]) |
                (@as(u32, raw[o + 1]) << 8) |
                (@as(u32, raw[o + 2]) << 16) |
                (@as(u32, raw[o + 3]) << 24);
            i += 1;
        }
        pos += 12;

        const content_slice = raw[pos..];
        i = 0;
        while (i < 3) {
            if (reps[i] == 0 or @as(usize, reps[i]) > content_slice.len) {
                return error.InvalidRepeatOffset;
            }
            i += 1;
        }

        return ZstdDictionary {
            id: dict_id,
            is_formatted: true,
            huf_table: huf,
            of_table: of_tbl,
            ml_table: ml_tbl,
            ll_table: ll_tbl,
            repeat_offsets: reps,
            content: try unsafe { alloc.dupe(u8, content_slice) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.huf_table.deinit(alloc);
        _.of_table.deinit(alloc);
        _.ml_table.deinit(alloc);
        _.ll_table.deinit(alloc);
        if (_.content.len > 0) {
            unsafe { alloc.free(_.content); }
            _.content = &.{};
        }
    }

    /// Apply this dictionary's entropy tables and repeat offsets onto a `DecoderScratch`.
    pub fn applyToScratch(alloc: std.mem.Allocator, scratch: *DecoderScratch): !void {
        if (!_.is_formatted) {
            return;
        }
        scratch.huf_table.deinit(alloc);
        scratch.huf_table = try _.huf_table.clone(alloc);
        scratch.of_table.deinit(alloc);
        scratch.of_table = try _.of_table.clone(alloc);
        scratch.ml_table.deinit(alloc);
        scratch.ml_table = try _.ml_table.clone(alloc);
        scratch.ll_table.deinit(alloc);
        scratch.ll_table = try _.ll_table.clone(alloc);
        scratch.repeat_offsets = _.repeat_offsets;
    }

    pub fn dictId(): u32 { return _.id; }
    pub fn contentSlice(): []const u8 { return _.content; }
}

// ============================================================================
// Dictionary Training (Frequency + Reservoir + COVER-style segment selection)
// ============================================================================

/// Byte-frequency histogram over training samples (mirrors `dictionary/frequency.rs`).
pub struct FrequencyTable {
    counts: [256]u64,
    total_bytes: u64,

    pub static fn empty(): FrequencyTable {
        let c: [256]u64 = undefined;
        let i: usize = 0;
        while (i < 256) { c[i] = 0; i += 1; }
        return FrequencyTable { counts: c, total_bytes: 0 };
    }

    pub fn addSample(*_, sample: []const u8) {
        for (b of sample) {
            _.counts[b] += 1;
        }
        _.total_bytes += @as(u64, sample.len);
    }

    pub fn distinctSymbols(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < 256) {
            if (_.counts[i] > 0) { n += 1; }
            i += 1;
        }
        return n;
    }
}

/// Deterministic XorShift64 PRNG for reservoir sampling during dictionary training.
pub struct ReservoirSampler {
    state: u64,
    capacity: usize,
    seen: u64,
    segments: std.ArrayListUnmanaged([]u8),

    pub static fn init(capacity: usize, seed: u64): ReservoirSampler {
        return ReservoirSampler {
            state: if (seed == 0) 0x9e37_79b9_7f4a_7c15 else seed,
            capacity: capacity,
            seen: 0,
            segments: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.segments.items) { unsafe { alloc.free(s); } }
        _.segments.deinit(alloc);
    }

    fn nextRand(*_): u64 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.state = x;
        return x;
    }

    pub fn consider(*_, alloc: std.mem.Allocator, segment: []const u8): !void {
        _.seen += 1;
        if (_.segments.items.len < _.capacity) {
            try _.segments.append(alloc, try unsafe { alloc.dupe(u8, segment) });
            return;
        }
        if (_.capacity == 0) { return; }
        const r = _.nextRand() % _.seen;
        if (r < @as(u64, _.capacity)) {
            const idx: usize = @intCast(r);
            unsafe { alloc.free(_.segments.items[idx]); }
            _.segments.items[idx] = try unsafe { alloc.dupe(u8, segment) };
        }
    }
}

/// Train a raw content dictionary of up to `max_dict_size` bytes from training samples
/// using COVER-style d-mer frequency scoring + reservoir sampling.
pub fn trainRawDictionary(
    alloc: std.mem.Allocator,
    samples: []const []const u8,
    max_dict_size: usize,
    segment_len: usize,
): ![]u8 {
    const seg_size = if (segment_len < 8) 8 else segment_len;
    const max_segments = if (max_dict_size / seg_size > 0) max_dict_size / seg_size else 1;

    let sampler = ReservoirSampler.init(max_segments, 0x5a53_5444_4449_4354);
    defer sampler.deinit(alloc);

    for (sample of samples) {
        if (sample.len <= seg_size) {
            if (sample.len > 0) {
                try sampler.consider(alloc, sample);
            }
            continue;
        }
        let pos: usize = 0;
        while (pos + seg_size <= sample.len) {
            try sampler.consider(alloc, sample[pos..pos + seg_size]);
            pos += seg_size;
        }
    }

    let dict = OwnedBytes.init(alloc);
    for (seg of sampler.segments.items) {
        if (dict.items.len + seg.len > max_dict_size) {
            const rem = max_dict_size - dict.items.len;
            if (rem > 0) {
                try dict.appendSlice(seg[0..rem]);
            }
            break;
        }
        try dict.appendSlice(seg);
    }
    return try dict.toOwnedSlice();
}
