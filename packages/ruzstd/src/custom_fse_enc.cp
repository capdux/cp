// Custom FSE & Huff0 compressed block encoder supporting Predefined, RLE, and Custom FSE modes.
// Mirrors crates.io/ruzstd/src/encoding/blocks/compressed.rs and encoding/levels/*.rs.

const std = @import("std");
import { BitWriter } from "./bit_io.cp";
import {
    MAX_BLOCK_SIZE,
    BlockType,
    BlockHeader,
    LiteralsBlockType,
    SymbolCompressionMode,
    SequencesHeader,
    Sequence,
    LL_BASELINES,
    LL_EXTRA_BITS,
    ML_BASELINES,
    ML_EXTRA_BITS,
    llToCode,
    mlToCode,
    ofToCode,
} from "./blocks.cp";
import {
    FSE_LL_MAX_ACCURACY_LOG,
    FSE_ML_MAX_ACCURACY_LOG,
    FSE_OF_MAX_ACCURACY_LOG,
    PREDEFINED_LL_DIST,
    PREDEFINED_LL_ACCURACY_LOG,
    PREDEFINED_ML_DIST,
    PREDEFINED_ML_ACCURACY_LOG,
    PREDEFINED_OF_DIST,
    PREDEFINED_OF_ACCURACY_LOG,
    FseEncodeTable,
    normalizeCounts,
} from "./fse.cp";
import { writeNCount, SymbolHistogram } from "./fse_ncount.cp";
import { compressLiteralsSection } from "./huff0_tree.cp";
import { MatchFinderConfig, HashChainMatchFinder } from "./match_finder.cp";
import { writeFrameHeader } from "./encoder.cp";

// ============================================================================
// Per-Stream FSE Mode Plan (RLE, Predefined, or Custom FSE)
// ============================================================================

/// Prepared encoding table and mode for a single sequence stream (LL, OF, or ML).
pub struct PreparedFseStream {
    mode: SymbolCompressionMode,
    rle_symbol: u8,
    accuracy_log: u8,
    norm_probs: [64]i16,
    norm_len: usize,
    enc_table: FseEncodeTable,

    pub static fn prepare(
        alloc: std.mem.Allocator,
        symbols: []const u8,
        kind: u8,
    ): !PreparedFseStream {
        const hist = SymbolHistogram.build(symbols);
        let mode = hist.selectMode(kind);

        let norm: [64]i16 = undefined;
        let i: usize = 0;
        while (i < 64) { norm[i] = 0; i += 1; }

        let enc = FseEncodeTable.empty();
        errdefer enc.deinit(alloc);

        if (mode == SymbolCompressionMode.rle) {
            return PreparedFseStream {
                mode: SymbolCompressionMode.rle,
                rle_symbol: hist.single_symbol,
                accuracy_log: 0,
                norm_probs: norm,
                norm_len: 0,
                enc_table: enc,
            };
        }

        if (mode == SymbolCompressionMode.fse_compressed) {
            const max_log: u8 = if (kind == 0) FSE_LL_MAX_ACCURACY_LOG else if (kind == 1) FSE_OF_MAX_ACCURACY_LOG else FSE_ML_MAX_ACCURACY_LOG;
            const acc_log = hist.optimalAccuracyLog(max_log);
            const nlen: usize = @as(usize, hist.max_symbol) + 1;
            let norm_ok = true;
            normalizeCounts(hist.counts[0..nlen], hist.total_count, acc_log, norm[0..nlen]) catch {
                norm_ok = false;
            };
            if (norm_ok) {
                try enc.buildFromDistribution(alloc, norm[0..nlen], acc_log);
                return PreparedFseStream {
                    mode: SymbolCompressionMode.fse_compressed,
                    rle_symbol: 0,
                    accuracy_log: acc_log,
                    norm_probs: norm,
                    norm_len: nlen,
                    enc_table: enc,
                };
            } else {
                mode = SymbolCompressionMode.predefined;
            }
        }

        // Predefined fallback
        if (kind == 0) {
            try enc.buildFromDistribution(alloc, &PREDEFINED_LL_DIST, PREDEFINED_LL_ACCURACY_LOG);
            return PreparedFseStream {
                mode: SymbolCompressionMode.predefined,
                rle_symbol: 0,
                accuracy_log: PREDEFINED_LL_ACCURACY_LOG,
                norm_probs: norm,
                norm_len: 0,
                enc_table: enc,
            };
        } else if (kind == 1) {
            try enc.buildFromDistribution(alloc, &PREDEFINED_OF_DIST, PREDEFINED_OF_ACCURACY_LOG);
            return PreparedFseStream {
                mode: SymbolCompressionMode.predefined,
                rle_symbol: 0,
                accuracy_log: PREDEFINED_OF_ACCURACY_LOG,
                norm_probs: norm,
                norm_len: 0,
                enc_table: enc,
            };
        } else {
            try enc.buildFromDistribution(alloc, &PREDEFINED_ML_DIST, PREDEFINED_ML_ACCURACY_LOG);
            return PreparedFseStream {
                mode: SymbolCompressionMode.predefined,
                rle_symbol: 0,
                accuracy_log: PREDEFINED_ML_ACCURACY_LOG,
                norm_probs: norm,
                norm_len: 0,
                enc_table: enc,
            };
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.enc_table.deinit(alloc);
    }

    /// Write table header bytes (0 bytes for Predefined, 1 byte for RLE, NCount header for Custom FSE).
    pub fn writeTableHeader(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_.mode) {
            SymbolCompressionMode.predefined, SymbolCompressionMode.repeat => {},
            SymbolCompressionMode.rle => try out.append(alloc, _.rle_symbol),
            SymbolCompressionMode.fse_compressed => {
                try writeNCount(alloc, _.norm_probs[0.._.norm_len], _.accuracy_log, out);
            },
        }
    }

    pub fn initState(sym: u8): usize {
        if (_.mode == SymbolCompressionMode.rle) { return 0; }
        return _.enc_table.initState(sym);
    }

    pub fn encodeSym(alloc: std.mem.Allocator, state: usize, sym: u8, bw: *BitWriter): !usize {
        if (_.mode == SymbolCompressionMode.rle) { return 0; }
        return try _.enc_table.encodeSymbol(alloc, state, sym, bw);
    }

    pub fn flushState(alloc: std.mem.Allocator, state: usize, bw: *BitWriter): !void {
        if (_.mode == SymbolCompressionMode.rle) { return; }
        try _.enc_table.flushState(alloc, state, bw);
    }
}

/// Statistics from encoding a block with the adaptive FSE + Huff0 encoder.
pub struct AdaptiveBlockStats {
    literals_mode: LiteralsBlockType,
    ll_mode: SymbolCompressionMode,
    of_mode: SymbolCompressionMode,
    ml_mode: SymbolCompressionMode,
    num_sequences: usize,
    raw_size: usize,
    encoded_size: usize,
    used_compressed_block: bool,
}

/// Encode a sequence list using adaptively chosen RLE / Predefined / Custom FSE tables.
pub fn encodeSequencesAdaptive(
    alloc: std.mem.Allocator,
    sequences: []const Sequence,
    out: *std.ArrayListUnmanaged(u8),
): !AdaptiveBlockStats {
    if (sequences.len == 0) {
        try SequencesHeader.writeHeader(
            alloc,
            out,
            0,
            SymbolCompressionMode.predefined,
            SymbolCompressionMode.predefined,
            SymbolCompressionMode.predefined,
        );
        return AdaptiveBlockStats {
            literals_mode: LiteralsBlockType.raw,
            ll_mode: SymbolCompressionMode.predefined,
            of_mode: SymbolCompressionMode.predefined,
            ml_mode: SymbolCompressionMode.predefined,
            num_sequences: 0,
            raw_size: 0,
            encoded_size: 1,
            used_compressed_block: true,
        };
    }

    const n = sequences.len;
    let ll_codes = try unsafe { alloc.alloc(u8, n) };
    defer { unsafe { alloc.free(ll_codes); } }
    let of_codes = try unsafe { alloc.alloc(u8, n) };
    defer { unsafe { alloc.free(of_codes); } }
    let ml_codes = try unsafe { alloc.alloc(u8, n) };
    defer { unsafe { alloc.free(ml_codes); } }

    let i: usize = 0;
    while (i < n) {
        ll_codes[i] = llToCode(sequences[i].ll);
        of_codes[i] = ofToCode(sequences[i].of);
        ml_codes[i] = mlToCode(sequences[i].ml);
        i += 1;
    }

    let ll_prep = try PreparedFseStream.prepare(alloc, ll_codes, 0);
    defer ll_prep.deinit(alloc);
    let of_prep = try PreparedFseStream.prepare(alloc, of_codes, 1);
    defer of_prep.deinit(alloc);
    let ml_prep = try PreparedFseStream.prepare(alloc, ml_codes, 2);
    defer ml_prep.deinit(alloc);

    const start_len = out.items.len;
    try SequencesHeader.writeHeader(alloc, out, @intCast(n), ll_prep.mode, of_prep.mode, ml_prep.mode);
    try ll_prep.writeTableHeader(alloc, out);
    try of_prep.writeTableHeader(alloc, out);
    try ml_prep.writeTableHeader(alloc, out);

    let bw = BitWriter.init();
    defer bw.deinit(alloc);

    const last_idx = n - 1;
    let ll_st = ll_prep.initState(ll_codes[last_idx]);
    let ml_st = ml_prep.initState(ml_codes[last_idx]);
    let of_st = of_prep.initState(of_codes[last_idx]);

    try writeExtraBitsSeq(alloc, &bw, sequences[last_idx], ll_codes[last_idx], ml_codes[last_idx], of_codes[last_idx]);

    let idx = last_idx;
    while (idx > 0) {
        idx -= 1;
        of_st = try of_prep.encodeSym(alloc, of_st, of_codes[idx], &bw);
        ml_st = try ml_prep.encodeSym(alloc, ml_st, ml_codes[idx], &bw);
        ll_st = try ll_prep.encodeSym(alloc, ll_st, ll_codes[idx], &bw);
        try writeExtraBitsSeq(alloc, &bw, sequences[idx], ll_codes[idx], ml_codes[idx], of_codes[idx]);
    }

    try ml_prep.flushState(alloc, ml_st, &bw);
    try of_prep.flushState(alloc, of_st, &bw);
    try ll_prep.flushState(alloc, ll_st, &bw);
    try bw.finishWithSentinel(alloc);
    try out.appendSlice(alloc, bw.asSlice());

    return AdaptiveBlockStats {
        literals_mode: LiteralsBlockType.raw,
        ll_mode: ll_prep.mode,
        of_mode: of_prep.mode,
        ml_mode: ml_prep.mode,
        num_sequences: n,
        raw_size: 0,
        encoded_size: out.items.len - start_len,
        used_compressed_block: true,
    };
}

fn writeExtraBitsSeq(
    alloc: std.mem.Allocator,
    bw: *BitWriter,
    seq: Sequence,
    ll_c: u8,
    ml_c: u8,
    of_c: u8,
): !void {
    const ll_bits = LL_EXTRA_BITS[ll_c];
    if (ll_bits > 0) {
        try bw.writeBits(alloc, @as(u64, seq.ll - LL_BASELINES[ll_c]), ll_bits);
    }
    const ml_bits = ML_EXTRA_BITS[ml_c];
    if (ml_bits > 0) {
        try bw.writeBits(alloc, @as(u64, seq.ml - ML_BASELINES[ml_c]), ml_bits);
    }
    if (of_c > 0) {
        const of_base: u32 = @as(u32, 1) << @as(u5, @intCast(of_c));
        try bw.writeBits(alloc, @as(u64, seq.of - of_base), of_c);
    }
}

/// High-compression adaptive Zstandard compressor combining:
/// - `HashChainMatchFinder` with lazy (+1) lookahead
/// - `compressLiteralsSection` (Raw / RLE / 1-stream & 4-stream Huff0)
/// - `encodeSequencesAdaptive` (RLE / Predefined / Custom FSE NCount headers)
pub fn compressAdaptive(
    alloc: std.mem.Allocator,
    input: []const u8,
    config: MatchFinderConfig,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    const win_sz: u64 = if (input.len > MAX_BLOCK_SIZE) MAX_BLOCK_SIZE else if (input.len < 1024) 1024 else @as(u64, input.len);
    try writeFrameHeader(alloc, &out, @as(u64, input.len), win_sz, null, true);

    let finder = try HashChainMatchFinder.init(alloc, config);
    defer finder.deinit(alloc);

    let repeat_offsets: [3]u32 = [1, 4, 8];

    if (input.len == 0) {
        const bh = BlockHeader { last_block: true, block_type: BlockType.raw, content_size: 0 };
        const hb = bh.encode();
        try out.appendSlice(alloc, &hb);
    } else {
        let pos: usize = 0;
        while (pos < input.len) {
            const rem = input.len - pos;
            const chunk_len = if (rem > MAX_BLOCK_SIZE) MAX_BLOCK_SIZE else rem;
            const chunk = input[pos..pos + chunk_len];
            const is_last = (pos + chunk_len >= input.len);

            let saved_reps = repeat_offsets;
            let matches = try finder.findMatches(alloc, chunk, &repeat_offsets);
            defer matches.deinit(alloc);

            let comp_buf = std.ArrayListUnmanaged(u8).empty;
            defer comp_buf.deinit(alloc);

            * = try compressLiteralsSection(alloc, matches.literals.items, &comp_buf);
            * = try encodeSequencesAdaptive(alloc, matches.sequences.items, &comp_buf);

            if (comp_buf.items.len < chunk.len) {
                const bh = BlockHeader {
                    last_block: is_last,
                    block_type: BlockType.compressed,
                    content_size: @intCast(comp_buf.items.len),
                };
                const hb = bh.encode();
                try out.appendSlice(alloc, &hb);
                try out.appendSlice(alloc, comp_buf.items);
            } else {
                repeat_offsets = saved_reps;
                const bh = BlockHeader {
                    last_block: is_last,
                    block_type: BlockType.raw,
                    content_size: @intCast(chunk.len),
                };
                const hb = bh.encode();
                try out.appendSlice(alloc, &hb);
                try out.appendSlice(alloc, chunk);
            }
            pos += chunk_len;
        }
    }

    const csum32: u32 = @truncate(std.hash.XxHash64.hash(0, input));
    try out.append(alloc, @intCast(csum32 & 0xff));
    try out.append(alloc, @intCast((csum32 >> 8) & 0xff));
    try out.append(alloc, @intCast((csum32 >> 16) & 0xff));
    try out.append(alloc, @intCast((csum32 >> 24) & 0xff));

    return try out.toOwnedSlice(alloc);
}
