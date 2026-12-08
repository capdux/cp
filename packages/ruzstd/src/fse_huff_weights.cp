// FSE-compressed Huff0 weight header encoder and cross-block Treeless literals encoder.
// Mirrors crates.io/ruzstd/src/huff0/huff0_encoder.rs FSE weight compression and treeless reuse.

const std = @import("std");
import { BitWriter } from "./bit_io.cp";
import { LiteralsBlockType, LiteralsSectionHeader } from "./blocks.cp";
import { FSE_HUF_MAX_ACCURACY_LOG, FseEncodeTable, normalizeCounts } from "./fse.cp";
import { writeNCount } from "./fse_ncount.cp";
import { HuffmanEncodeTable } from "./huff0.cp";
import { buildHuffmanWeightsFromData, encodeFourStreamsHuff0 } from "./huff0_tree.cp";

// ============================================================================
// FSE-Compressed Huffman Weights Header Encoder (RFC 8878 Section 4.2.1.2)
// ============================================================================

/// Compress a sequence of Huffman weights (`weights[0..num_weights]`, each in `0..=11`)
/// using two interleaved FSE streams and an FSE NCount header (byte0 < 128).
/// Falls back to `error.EncodingFailed` if FSE compression is not smaller than direct encoding.
pub fn writeFseCompressedHuffWeights(
    alloc: std.mem.Allocator,
    weights: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    if (weights.len < 4 or weights.len > 255) {
        return error.EncodingFailed;
    }

    // 1. Histogram of weight values (0..12)
    let counts: [13]u32 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let max_w: usize = 0;
    let distinct: usize = 0;
    for (w of weights) {
        if (w > 12) { return error.EncodingFailed; }
        if (counts[w] == 0) { distinct += 1; }
        counts[w] += 1;
        if (@as(usize, w) > max_w) { max_w = @as(usize, w); }
    }
    if (distinct < 2) {
        return error.EncodingFailed;
    }

    // 2. Normalize counts to FSE accuracy log (5 or 6)
    const acc_log: u8 = if (weights.len >= 64) FSE_HUF_MAX_ACCURACY_LOG else 5;
    let norm: [13]i16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    try normalizeCounts(counts[0..max_w + 1], @intCast(weights.len), acc_log, norm[0..max_w + 1]);

    let enc = FseEncodeTable.empty();
    defer enc.deinit(alloc);
    try enc.buildFromDistribution(alloc, norm[0..max_w + 1], acc_log);

    // 3. Encode FSE NCount header + interleaved 2-state FSE reverse bitstream
    let payload = std.ArrayListUnmanaged(u8).empty;
    defer payload.deinit(alloc);
    try writeNCount(alloc, norm[0..max_w + 1], acc_log, &payload);

    let bw = BitWriter.init();
    defer bw.deinit(alloc);

    const n = weights.len;
    let st1: usize = 0;
    let st2: usize = 0;
    let idx: usize = n;

    if ((n & 1) == 1) {
        // Odd count: last weight belongs to state 1
        idx -= 1;
        st1 = enc.initState(weights[idx]);
        idx -= 1;
        st2 = enc.initState(weights[idx]);
        // Now idx is even; loop pairs (st1, st2) in reverse
        while (idx >= 2) {
            idx -= 1;
            st1 = try enc.encodeSymbol(alloc, st1, weights[idx], &bw);
            idx -= 1;
            st2 = try enc.encodeSymbol(alloc, st2, weights[idx], &bw);
        }
        try enc.flushState(alloc, st2, &bw);
        try enc.flushState(alloc, st1, &bw);
    } else {
        // Even count: last weight belongs to state 2
        idx -= 1;
        st2 = enc.initState(weights[idx]);
        idx -= 1;
        st1 = enc.initState(weights[idx]);
        while (idx >= 2) {
            idx -= 1;
            st2 = try enc.encodeSymbol(alloc, st2, weights[idx], &bw);
            idx -= 1;
            st1 = try enc.encodeSymbol(alloc, st1, weights[idx], &bw);
        }
        try enc.flushState(alloc, st2, &bw);
        try enc.flushState(alloc, st1, &bw);
    }

    try bw.finishWithSentinel(alloc);
    try payload.appendSlice(alloc, bw.asSlice());

    // Header byte must be < 128 to signal FSE-compressed weights
    if (payload.items.len == 0 or payload.items.len >= 128) {
        return error.EncodingFailed;
    }

    try out.append(alloc, @intCast(payload.items.len));
    try out.appendSlice(alloc, payload.items);
}

// ============================================================================
// Cross-Block Treeless Literals Encoder (reuses Huffman table across blocks)
// ============================================================================

/// Stateful literals encoder that caches the most recent `HuffmanEncodeTable` across blocks
/// and emits `LiteralsBlockType.treeless` whenever reusing the existing tree saves bytes.
pub struct TreelessLiteralsEncoder {
    prev_table: HuffmanEncodeTable?,
    blocks_encoded: usize,
    treeless_hits: usize,
    bytes_saved_by_reuse: usize,

    pub static fn init(): TreelessLiteralsEncoder {
        return TreelessLiteralsEncoder {
            prev_table: null,
            blocks_encoded: 0,
            treeless_hits: 0,
            bytes_saved_by_reuse: 0,
        };
    }

    pub fn reset(*_) {
        _.prev_table = null;
        _.blocks_encoded = 0;
        _.treeless_hits = 0;
        _.bytes_saved_by_reuse = 0;
    }

    pub fn treelessHitCount(): usize {
        return _.treeless_hits;
    }

    /// Check if every byte in `literals` has a non-zero code in `table`.
    fn tableCoversInput(table: *const HuffmanEncodeTable, literals: []const u8): bool {
        for (b of literals) {
            if (table.codes[b].num_bits == 0) {
                return false;
            }
        }
        return true;
    }

    /// Estimate encoded byte length of `literals` using `table`.
    fn estimateEncodedBytes(table: *const HuffmanEncodeTable, literals: []const u8): usize {
        let bits: usize = 0;
        for (b of literals) {
            const nb = table.codes[b].num_bits;
            if (nb == 0) { return 0xffff_ffff; }
            bits += @as(usize, nb);
        }
        return (bits + 7) / 8 + 1;
    }

    /// Encode `literals` into `out`, selecting Raw, RLE, Compressed (new tree), or Treeless (reused tree).
    pub fn encode(*_, alloc: std.mem.Allocator, literals: []const u8, out: *std.ArrayListUnmanaged(u8)): !LiteralsBlockType {
        _.blocks_encoded += 1;

        if (literals.len == 0) {
            try LiteralsSectionHeader.writeRawOrRleHeader(alloc, out, LiteralsBlockType.raw, 0);
            return LiteralsBlockType.raw;
        }

        // 1. Check RLE
        let all_same = literals.len >= 2;
        if (all_same) {
            for (b of literals[1..]) {
                if (b != literals[0]) {
                    all_same = false;
                    break;
                }
            }
        }
        if (all_same) {
            try LiteralsSectionHeader.writeRawOrRleHeader(alloc, out, LiteralsBlockType.rle, @intCast(literals.len));
            try out.append(alloc, literals[0]);
            return LiteralsBlockType.rle;
        }

        const use_four = (literals.len >= 256);

        // 2. Evaluate treeless reuse if a previous Huffman table exists and covers all symbols
        let treeless_buf = std.ArrayListUnmanaged(u8).empty;
        defer treeless_buf.deinit(alloc);
        let has_treeless = false;
        if (prev := _.prev_table) {
            if (literals.len >= 16 and _.tableCoversInput(&prev, literals)) {
                let ok = true;
                if (use_four) {
                    encodeFourStreamsHuff0(alloc, &prev, literals, &treeless_buf) catch { ok = false; };
                } else {
                    prev.encodeSingleStream(alloc, literals, &treeless_buf) catch { ok = false; };
                }
                if (ok and treeless_buf.items.len + 5 < literals.len) {
                    has_treeless = true;
                }
            }
        }

        // 3. Evaluate building a fresh Huffman table
        let fresh_buf = std.ArrayListUnmanaged(u8).empty;
        defer fresh_buf.deinit(alloc);
        let fresh_table_opt: HuffmanEncodeTable? = null;
        let has_fresh = false;

        if (literals.len >= 32) {
            const built = buildHuffmanWeightsFromData(literals) catch null;
            if (b := built) {
                const enc_opt = HuffmanEncodeTable.buildFromWeights(b.weights[0..b.num_symbols], b.max_num_bits) catch null;
                if (e := enc_opt) {
                    let hdr_ok = false;
                    if (b.num_symbols >= 2 and b.num_symbols <= 128) {
                        e.writeDirectHeader(alloc, &fresh_buf) catch {};
                        hdr_ok = (fresh_buf.items.len > 0);
                    } else if (b.num_symbols >= 5) {
                        writeFseCompressedHuffWeights(alloc, b.weights[0..b.num_symbols - 1], &fresh_buf) catch {};
                        hdr_ok = (fresh_buf.items.len > 0);
                    }

                    if (hdr_ok) {
                        let stream_ok = true;
                        if (use_four) {
                            encodeFourStreamsHuff0(alloc, &e, literals, &fresh_buf) catch { stream_ok = false; };
                        } else {
                            e.encodeSingleStream(alloc, literals, &fresh_buf) catch { stream_ok = false; };
                        }
                        if (stream_ok and fresh_buf.items.len + 5 < literals.len) {
                            has_fresh = true;
                            fresh_table_opt = e;
                        }
                    }
                }
            }
        }

        // 4. Pick the smallest among Treeless, Fresh Compressed, and Raw
        if (has_treeless and (!has_fresh or treeless_buf.items.len <= fresh_buf.items.len)) {
            if (has_fresh and fresh_buf.items.len > treeless_buf.items.len) {
                _.bytes_saved_by_reuse += fresh_buf.items.len - treeless_buf.items.len;
            }
            _.treeless_hits += 1;
            try LiteralsSectionHeader.writeCompressedHeader(
                alloc,
                out,
                LiteralsBlockType.treeless,
                @intCast(literals.len),
                @intCast(treeless_buf.items.len),
                use_four,
            );
            try out.appendSlice(alloc, treeless_buf.items);
            return LiteralsBlockType.treeless;
        }

        if (has_fresh) {
            _.prev_table = fresh_table_opt;
            try LiteralsSectionHeader.writeCompressedHeader(
                alloc,
                out,
                LiteralsBlockType.compressed,
                @intCast(literals.len),
                @intCast(fresh_buf.items.len),
                use_four,
            );
            try out.appendSlice(alloc, fresh_buf.items);
            return LiteralsBlockType.compressed;
        }

        try LiteralsSectionHeader.writeRawOrRleHeader(alloc, out, LiteralsBlockType.raw, @intCast(literals.len));
        try out.appendSlice(alloc, literals);
        return LiteralsBlockType.raw;
    }
}
