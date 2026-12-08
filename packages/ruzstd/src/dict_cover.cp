// COVER dictionary trainer and RFC 8878 Section 5 formatted dictionary serializer.
// Mirrors crates.io/ruzstd/src/dictionary/{cover.rs,mod.rs}.

const std = @import("std");
import { DICT_MAGIC_NUMBER } from "./blocks.cp";
import {
    PREDEFINED_LL_DIST,
    PREDEFINED_LL_ACCURACY_LOG,
    PREDEFINED_ML_DIST,
    PREDEFINED_ML_ACCURACY_LOG,
    PREDEFINED_OF_DIST,
    PREDEFINED_OF_ACCURACY_LOG,
} from "./fse.cp";
import { writeNCount } from "./fse_ncount.cp";
import { HuffmanEncodeTable } from "./huff0.cp";
import { buildHuffmanWeightsFromData } from "./huff0_tree.cp";

/// Parameters controlling COVER-style dictionary training.
pub struct CoverParams {
    segment_size_k: usize,
    dmer_size_d: usize,
    max_dict_size: usize,
    dict_id: u32,

    pub static fn default(max_dict_size: usize): CoverParams {
        return CoverParams {
            segment_size_k: 64,
            dmer_size_d: 8,
            max_dict_size: max_dict_size,
            dict_id: 0x0001_0001,
        };
    }
}

/// Scored candidate segment from the training corpus.
pub struct ScoredSegment {
    sample_idx: usize,
    offset: usize,
    length: usize,
    score: u64,
}

fn fnv1a64(bytes: []const u8): u64 {
    let h: u64 = 0xcbf2_9ce4_8422_2325;
    for (b of bytes) {
        h ^= @as(u64, b);
        h = h *% 0x0100_0000_01b3;
    }
    return h;
}

/// Train a COVER-scored raw dictionary content buffer from a corpus of samples.
pub fn trainCoverContent(
    alloc: std.mem.Allocator,
    samples: []const []const u8,
    params: CoverParams,
): ![]u8 {
    const k = if (params.segment_size_k < 16) 16 else params.segment_size_k;
    const d = if (params.dmer_size_d < 4) 4 else if (params.dmer_size_d > k) k else params.dmer_size_d;

    // 1. Build a fixed-size hash table of d-mer frequencies across all samples
    const ht_size: usize = 4096;
    let dmer_counts = try alloc.alloc(u32, ht_size);
    defer alloc.free(dmer_counts);
    @memset(dmer_counts, 0);

    for (sample of samples) {
        if (sample.len < d) { continue; }
        let p: usize = 0;
        while (p + d <= sample.len) {
            const h: usize = @intCast(fnv1a64(sample[p..p + d]) & (ht_size - 1));
            dmer_counts[h] +|= 1;
            p += 1;
        }
    }

    // 2. Score non-overlapping k-byte candidate segments across samples
    let candidates = std.ArrayListUnmanaged(ScoredSegment).empty;
    defer candidates.deinit(alloc);

    let s_idx: usize = 0;
    while (s_idx < samples.len) {
        const sample = samples[s_idx];
        if (sample.len < d) {
            s_idx += 1;
            continue;
        }
        let pos: usize = 0;
        while (pos < sample.len) {
            const seg_len = if (pos + k <= sample.len) k else sample.len - pos;
            if (seg_len >= d) {
                let score: u64 = 0;
                let p: usize = 0;
                while (p + d <= seg_len) {
                    const h: usize = @intCast(fnv1a64(sample[pos + p..pos + p + d]) & (ht_size - 1));
                    score += @as(u64, dmer_counts[h]);
                    p += 2;
                }
                try candidates.append(alloc, ScoredSegment {
                    sample_idx: s_idx,
                    offset: pos,
                    length: seg_len,
                    score: score,
                });
            }
            pos += k;
        }
        s_idx += 1;
    }

    // 3. Sort candidates descending by score (insertion sort — small candidate counts)
    let i: usize = 1;
    while (i < candidates.items.len) {
        const key = candidates.items[i];
        let j: usize = i;
        while (j > 0 and candidates.items[j - 1].score < key.score) {
            candidates.items[j] = candidates.items[j - 1];
            j -= 1;
        }
        candidates.items[j] = key;
        i += 1;
    }

    // 4. Pack highest-scoring segments into the dictionary buffer (up to max_dict_size)
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (cand of candidates.items) {
        if (out.items.len >= params.max_dict_size) { break; }
        const src = samples[cand.sample_idx][cand.offset..cand.offset + cand.length];
        const rem = params.max_dict_size - out.items.len;
        const take = if (src.len <= rem) src.len else rem;
        try out.appendSlice(alloc, src[0..take]);
    }
    return try out.toOwnedSlice(alloc);
}

/// Build a complete RFC 8878 Section 5 formatted Zstandard dictionary (`0xEC30A437` magic)
/// containing a valid direct Huffman table, predefined FSE NCount headers for OF/ML/LL,
/// repeat offsets `[1, 4, 8]`, and the raw dictionary content.
pub fn buildFormattedDictionary(
    alloc: std.mem.Allocator,
    dict_id: u32,
    content: []const u8,
): ![]u8 {
    if (dict_id == 0) {
        return error.ZeroDictionaryId;
    }
    if (content.len < 8) {
        return error.InvalidRepeatOffset;
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    // 1. Magic (4B LE) + Dictionary ID (4B LE)
    try writeU32Le(alloc, &out, DICT_MAGIC_NUMBER);
    try writeU32Le(alloc, &out, dict_id);

    // 2. Huffman table header (direct 4-bit weights; fallback to balanced ASCII weights if content has >=128 byte values)
    let wrote_huf = false;
    const built = buildHuffmanWeightsFromData(content) catch null;
    if (b := built) {
        if (b.num_symbols >= 2 and b.num_symbols <= 128) {
            const enc = HuffmanEncodeTable.buildFromWeights(b.weights[0..b.num_symbols], b.max_num_bits) catch null;
            if (e := enc) {
                try e.writeDirectHeader(alloc, &out);
                wrote_huf = true;
            }
        }
    }
    if (!wrote_huf) {
        // Minimal valid 4-symbol direct Huffman weight table (weights [2, 2, 2, (2)])
        const fallback_w: [4]u8 = [2, 2, 2, 2];
        const enc = try HuffmanEncodeTable.buildFromWeights(&fallback_w, 3);
        try enc.writeDirectHeader(alloc, &out);
    }

    // 3. FSE NCount headers in RFC 8878 Section 5 order: OF, ML, LL
    try writeNCount(alloc, &PREDEFINED_OF_DIST, PREDEFINED_OF_ACCURACY_LOG, &out);
    try writeNCount(alloc, &PREDEFINED_ML_DIST, PREDEFINED_ML_ACCURACY_LOG, &out);
    try writeNCount(alloc, &PREDEFINED_LL_DIST, PREDEFINED_LL_ACCURACY_LOG, &out);

    // 4. Three 32-bit LE repeat offsets (must be > 0 and <= content.len)
    const r1: u32 = 1;
    const r2: u32 = if (content.len >= 4) 4 else 1;
    const r3: u32 = if (content.len >= 8) 8 else r2;
    try writeU32Le(alloc, &out, r1);
    try writeU32Le(alloc, &out, r2);
    try writeU32Le(alloc, &out, r3);

    // 5. Raw dictionary content
    try out.appendSlice(alloc, content);

    return try out.toOwnedSlice(alloc);
}

fn writeU32Le(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): !void {
    try out.append(alloc, @intCast(v & 0xff));
    try out.append(alloc, @intCast((v >> 8) & 0xff));
    try out.append(alloc, @intCast((v >> 16) & 0xff));
    try out.append(alloc, @intCast((v >> 24) & 0xff));
}
