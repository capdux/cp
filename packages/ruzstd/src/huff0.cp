// RFC 8878 Huff0 (Huffman) table builder, 1-stream & 4-stream decoder and encoder.
// Mirrors crates.io/ruzstd/src/huff0/{mod.rs,huff0_decoder.rs,huff0_encoder.rs}.

const std = @import("std");
import { BitReaderReversed, BitWriter, highBit32 } from "./bit_io.cp";
import { FseTable, FseDecoder, FSE_HUF_MAX_ACCURACY_LOG } from "./fse.cp";

pub const HUFFMAN_MAX_BITS: u8 = 11;
pub const HUFFMAN_MAX_SYMBOLS: usize = 256;

/// Single lookup entry in a canonical Huff0 decoding table.
pub struct HuffmanDecodeEntry {
    symbol: u8,
    num_bits: u8,
}

/// Canonical Huff0 decoding table (up to 2^11 = 2048 entries).
pub struct HuffmanTable {
    max_num_bits: u8,
    entries: std.ArrayListUnmanaged(HuffmanDecodeEntry),
    weights: [256]u8,
    num_symbols: usize,
    initialized: bool,

    pub static fn empty(): HuffmanTable {
        let w: [256]u8 = undefined;
        let i: usize = 0;
        while (i < 256) { w[i] = 0; i += 1; }
        return HuffmanTable {
            max_num_bits: 0,
            entries: std.ArrayListUnmanaged(HuffmanDecodeEntry).empty,
            weights: w,
            num_symbols: 0,
            initialized: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
        _.initialized = false;
    }

    pub fn clone(alloc: std.mem.Allocator): !HuffmanTable {
        let out = HuffmanTable.empty();
        errdefer out.deinit(alloc);
        out.max_num_bits = _.max_num_bits;
        out.weights = _.weights;
        out.num_symbols = _.num_symbols;
        out.initialized = _.initialized;
        try out.entries.appendSlice(alloc, _.entries.items);
        return out;
    }

    pub fn isInitialized(): bool {
        return _.initialized;
    }

    /// Parse an RFC 8878 Huffman tree description from `src` (direct 4-bit or FSE-compressed weights)
    /// and build the lookup table. Returns bytes consumed from `src`.
    pub fn buildFromHeader(*_, alloc: std.mem.Allocator, src: []const u8): !usize {
        if (src.len == 0) {
            return error.NotEnoughBytes;
        }
        const header_byte = src[0];
        let raw_weights: [256]u8 = undefined;
        let i: usize = 0;
        while (i < 256) { raw_weights[i] = 0; i += 1; }

        let num_read: usize = 0;
        let bytes_consumed: usize = 0;

        if (header_byte >= 128) {
            // Direct representation: 2 weights per byte (high nibble first, then low nibble)
            const num_weights: usize = @as(usize, header_byte) - 127;
            const num_bytes: usize = (num_weights + 1) / 2;
            if (src.len < 1 + num_bytes) {
                return error.NotEnoughBytes;
            }
            let b_idx: usize = 0;
            while (b_idx < num_bytes) {
                const byte_val = src[1 + b_idx];
                if (num_read < num_weights) {
                    raw_weights[num_read] = byte_val >> 4;
                    num_read += 1;
                }
                if (num_read < num_weights) {
                    raw_weights[num_read] = byte_val & 0x0f;
                    num_read += 1;
                }
                b_idx += 1;
            }
            bytes_consumed = 1 + num_bytes;
        } else {
            // FSE-compressed weights (two interleaved FSE states sharing one table)
            const comp_size: usize = @as(usize, header_byte);
            if (src.len < 1 + comp_size or comp_size == 0) {
                return error.NotEnoughBytes;
            }
            const payload = src[1..1 + comp_size];
            let fse_tbl = FseTable.empty();
            defer fse_tbl.deinit(alloc);

            const fse_hdr_len = try fse_tbl.buildFromHeader(alloc, payload, 12, FSE_HUF_MAX_ACCURACY_LOG);
            if (fse_hdr_len >= payload.len) {
                return error.CorruptedFseWeights;
            }
            let br = try BitReaderReversed.init(payload[fse_hdr_len..]);
            let dec1 = try FseDecoder.init(&fse_tbl, &br);
            let dec2 = try FseDecoder.init(&fse_tbl, &br);

            while (num_read < 255) {
                raw_weights[num_read] = dec1.peekSymbol(&fse_tbl);
                num_read += 1;
                if (br.bitsRemaining() < @as(usize, fse_tbl.entries.items[dec1.state].num_bits)) {
                    if (num_read < 255) {
                        raw_weights[num_read] = dec2.peekSymbol(&fse_tbl);
                        num_read += 1;
                    }
                    break;
                }
                try dec1.updateState(&fse_tbl, &br);

                if (num_read >= 255) { break; }
                raw_weights[num_read] = dec2.peekSymbol(&fse_tbl);
                num_read += 1;
                if (br.bitsRemaining() < @as(usize, fse_tbl.entries.items[dec2.state].num_bits)) {
                    if (num_read < 255) {
                        raw_weights[num_read] = dec1.peekSymbol(&fse_tbl);
                        num_read += 1;
                    }
                    break;
                }
                try dec2.updateState(&fse_tbl, &br);
            }
            bytes_consumed = 1 + comp_size;
        }

        try _.buildFromWeights(alloc, raw_weights[0..num_read]);
        return bytes_consumed;
    }

    /// Build canonical Huff0 lookup table from the first `N-1` symbol weights (deducing the last weight).
    pub fn buildFromWeights(*_, alloc: std.mem.Allocator, partial_weights: []const u8): !void {
        if (partial_weights.len == 0 or partial_weights.len >= 256) {
            return error.WeightSumInvalid;
        }
        let weight_sum: u32 = 0;
        let i: usize = 0;
        while (i < 256) { _.weights[i] = 0; i += 1; }

        i = 0;
        while (i < partial_weights.len) {
            const w = partial_weights[i];
            if (w > HUFFMAN_MAX_BITS) {
                return error.MaxBitsExceeded;
            }
            _.weights[i] = w;
            if (w > 0) {
                weight_sum += @as(u32, 1) << @as(u5, @intCast(w - 1));
            }
            i += 1;
        }

        const max_bits: u8 = highBit32(weight_sum) + 1;
        if (max_bits > HUFFMAN_MAX_BITS) {
            return error.MaxBitsExceeded;
        }
        const total_power: u32 = @as(u32, 1) << @as(u5, @intCast(max_bits));
        const left_over: u32 = total_power - weight_sum;
        // left_over must be an exact power of 2
        if (left_over == 0 or (left_over & (left_over - 1)) != 0) {
            return error.WeightSumInvalid;
        }
        const last_weight: u8 = highBit32(left_over) + 1;
        _.weights[partial_weights.len] = last_weight;
        _.num_symbols = partial_weights.len + 1;
        _.max_num_bits = max_bits;

        // Count symbols per weight (1..max_bits)
        let rank_count: [16]u32 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        i = 0;
        while (i < _.num_symbols) {
            const w = _.weights[i];
            if (w > 0) {
                rank_count[w] += 1;
            }
            i += 1;
        }

        // Compute starting table offset for each weight (ascending weight -> longer codes first)
        let rank_idx: [16]usize = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let next_idx: usize = 0;
        let w_iter: usize = 1;
        while (w_iter <= @as(usize, max_bits)) {
            rank_idx[w_iter] = next_idx;
            const span: usize = @as(usize, 1) << @as(u5, @intCast(w_iter - 1));
            next_idx += @as(usize, rank_count[w_iter]) * span;
            w_iter += 1;
        }

        const table_size: usize = @as(usize, 1) << @as(u5, @intCast(max_bits));
        if (next_idx != table_size) {
            return error.WeightSumInvalid;
        }

        _.entries.clearRetainingCapacity();
        try _.entries.resize(alloc, table_size);

        i = 0;
        while (i < _.num_symbols) {
            const w = _.weights[i];
            if (w > 0) {
                const nb: u8 = max_bits + 1 - w;
                const span: usize = @as(usize, 1) << @as(u5, @intCast(w - 1));
                const start = rank_idx[w];
                rank_idx[w] = start + span;
                let k: usize = 0;
                while (k < span) {
                    _.entries.items[start + k] = HuffmanDecodeEntry {
                        symbol: @intCast(i),
                        num_bits: nb,
                    };
                    k += 1;
                }
            }
            i += 1;
        }

        _.initialized = true;
    }

    /// Decode a single Huffman reverse bitstream into `out` until stream exhaustion.
    pub fn decodeSingleStream(alloc: std.mem.Allocator, stream: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
        if (!_.initialized) {
            return error.EmptyTable;
        }
        let br = try BitReaderReversed.init(stream);
        while (br.bitsRemaining() > 0) {
            const peek: usize = @intCast(br.peekBitsZeroPadded(_.max_num_bits));
            const entry = _.entries.items[peek];
            if (entry.num_bits == 0) {
                return error.BitstreamUnderrun;
            }
            try br.consumeBits(entry.num_bits);
            try out.append(alloc, entry.symbol);
        }
    }

    /// Decode a 4-stream Huffman payload (6-byte jump table + 4 streams) into `out`.
    pub fn decodeFourStreams(alloc: std.mem.Allocator, payload: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
        if (payload.len < 6) {
            return error.InvalidJumpTable;
        }
        const s1_len: usize = @as(usize, payload[0]) | (@as(usize, payload[1]) << 8);
        const s2_len: usize = @as(usize, payload[2]) | (@as(usize, payload[3]) << 8);
        const s3_len: usize = @as(usize, payload[4]) | (@as(usize, payload[5]) << 8);

        const s1_start: usize = 6;
        const s2_start = s1_start + s1_len;
        const s3_start = s2_start + s2_len;
        const s4_start = s3_start + s3_len;
        if (s4_start >= payload.len) {
            return error.InvalidJumpTable;
        }

        try _.decodeSingleStream(alloc, payload[s1_start..s2_start], out);
        try _.decodeSingleStream(alloc, payload[s2_start..s3_start], out);
        try _.decodeSingleStream(alloc, payload[s3_start..s4_start], out);
        try _.decodeSingleStream(alloc, payload[s4_start..], out);
    }
}

// ============================================================================
// Huff0 Encoder (canonical code assignment & single-stream / 4-stream encoding)
// ============================================================================

pub struct HuffmanCode {
    code: u16,
    num_bits: u8,
}

/// Canonical Huff0 encoder table derived from symbol weights.
pub struct HuffmanEncodeTable {
    codes: [256]HuffmanCode,
    weights: [256]u8,
    num_symbols: usize,
    max_num_bits: u8,

    pub static fn buildFromWeights(weights: []const u8, max_bits: u8): !HuffmanEncodeTable {
        let codes: [256]HuffmanCode = undefined;
        let w_arr: [256]u8 = undefined;
        let i: usize = 0;
        while (i < 256) {
            codes[i] = HuffmanCode { code: 0, num_bits: 0 };
            w_arr[i] = if (i < weights.len) weights[i] else 0;
            i += 1;
        }

        let rank_count: [16]u32 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        i = 0;
        while (i < weights.len and i < 256) {
            const w = weights[i];
            if (w > 0) {
                rank_count[w] += 1;
            }
            i += 1;
        }

        let rank_code: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let next_idx: u32 = 0;
        let w_iter: usize = 1;
        while (w_iter <= @as(usize, max_bits)) {
            rank_code[w_iter] = @intCast(next_idx >> @as(u5, @intCast(w_iter - 1)));
            const span: u32 = @as(u32, 1) << @as(u5, @intCast(w_iter - 1));
            next_idx += rank_count[w_iter] * span;
            w_iter += 1;
        }

        i = 0;
        while (i < weights.len and i < 256) {
            const w = weights[i];
            if (w > 0) {
                const nb: u8 = max_bits + 1 - w;
                codes[i] = HuffmanCode { code: rank_code[w], num_bits: nb };
                rank_code[w] += 1;
            }
            i += 1;
        }

        return HuffmanEncodeTable {
            codes: codes,
            weights: w_arr,
            num_symbols: weights.len,
            max_num_bits: max_bits,
        };
    }

    /// Write direct 4-bit Huffman weight header (valid when `num_symbols <= 128`).
    pub fn writeDirectHeader(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.num_symbols < 2 or _.num_symbols > 128) {
            return error.EncodingFailed;
        }
        const n_written = _.num_symbols - 1;
        try out.append(alloc, @intCast(127 + n_written));
        let i: usize = 0;
        while (i < n_written) {
            const hi: u8 = _.weights[i];
            const lo: u8 = if (i + 1 < n_written) _.weights[i + 1] else 0;
            try out.append(alloc, (hi << 4) | (lo & 0x0f));
            i += 2;
        }
    }

    /// Encode `input` bytes into a single Huff0 reverse bitstream (written backward with sentinel).
    pub fn encodeSingleStream(alloc: std.mem.Allocator, input: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
        let bw = BitWriter.init();
        defer bw.deinit(alloc);

        // Write symbols in reverse order so BitReaderReversed reads them forward
        let i: usize = input.len;
        while (i > 0) {
            i -= 1;
            const c = _.codes[input[i]];
            if (c.num_bits == 0) {
                return error.EncodingFailed;
            }
            try bw.writeBits(alloc, @as(u64, c.code), c.num_bits);
        }
        try bw.finishWithSentinel(alloc);
        try out.appendSlice(alloc, bw.asSlice());
    }
}
