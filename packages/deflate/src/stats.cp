// DEFLATE stream inspection, Kraft inequality validator, and block statistics.

import {
    MAX_CODE_LENGTH,
    LENGTH_BASE,
    LENGTH_EXTRA_BITS,
    DISTANCE_BASE,
    DISTANCE_EXTRA_BITS,
    fixedLitLenLengths,
    FIXED_CODE_LENGTHS_DISTANCE,
} from "./huffman_table.cp";
import { CODE_LENGTH_ORDER, NUM_CODE_LENGTH_CODES } from "./huffman_lengths.cp";
import { LsbReader, HuffmanDecoder } from "./inflate.cp";
import { isValidZlibHeader } from "./checksum.cp";
import { parseGzipHeader } from "./gzip_header.cp";

const std = @import("std");

/// Summary of all RFC 1951 blocks parsed from a DEFLATE stream.
pub struct DeflateStreamStats {
    pub total_blocks: usize,
    pub stored_blocks: usize,
    pub fixed_blocks: usize,
    pub dynamic_blocks: usize,
    pub literal_count: usize,
    pub match_count: usize,
    pub total_output_bytes: usize,
    pub compressed_bytes: usize,

    pub static fn empty(compressed_bytes: usize): DeflateStreamStats {
        return DeflateStreamStats {
            total_blocks: 0,
            stored_blocks: 0,
            fixed_blocks: 0,
            dynamic_blocks: 0,
            literal_count: 0,
            match_count: 0,
            total_output_bytes: 0,
            compressed_bytes: compressed_bytes,
        };
    }

    /// Compression ratio `compressed_bytes / total_output_bytes` (returns `1.0` for empty input).
    pub fn compressionRatio(): f64 {
        if (_.total_output_bytes == 0) return 1.0;
        return @as(f64, @floatFromInt(_.compressed_bytes)) / @as(f64, @floatFromInt(_.total_output_bytes));
    }
}

/// Verify that a slice of Huffman code lengths satisfies Kraft's inequality (`sum 2^(max_bits - L) <= 2^max_bits`).
pub fn validateKraftInequality(lengths: []const u8, max_bits: u8): bool {
    if (max_bits == 0 or max_bits > 15) return false;
    const limit: u32 = @as(u32, 1) << @as(u5, @intCast(max_bits));
    let sum: u32 = 0;
    for (len of lengths) {
        if (len == 0) continue;
        if (len > max_bits) return false;
        sum += @as(u32, 1) << @as(u5, @intCast(max_bits - len));
        if (sum > limit) return false;
    }
    return true;
}

/// Count how many non-zero symbols exist in a code length table.
pub fn countActiveSymbols(lengths: []const u8): usize {
    let n: usize = 0;
    for (len of lengths) {
        if (len > 0) n += 1;
    }
    return n;
}

/// Compute the maximum non-zero bit length in `lengths`.
pub fn maxBitLength(lengths: []const u8): u8 {
    let m: u8 = 0;
    for (len of lengths) {
        if (len > m) m = len;
    }
    return m;
}

/// Inspect a raw RFC 1951 DEFLATE stream without allocating an output buffer, returning block/symbol stats.
pub fn inspectDeflateStream(compressed: []const u8): !DeflateStreamStats {
    let reader = LsbReader.init(compressed);
    let stats = DeflateStreamStats.empty(compressed.len);

    let bfinal: u32 = 0;
    while (bfinal == 0) {
        bfinal = try reader.readBits(1);
        const btype = try reader.readBits(2);
        stats.total_blocks += 1;

        if (btype == 0) {
            stats.stored_blocks += 1;
            const len16 = try reader.readU16Le();
            const nlen16 = try reader.readU16Le();
            if (len16 != ~nlen16) return error.InvalidStoredBlockLength;
            let k: usize = 0;
            while (k < @as(usize, len16)) {
                * = try reader.readAlignedByte();
                k += 1;
            }
            stats.literal_count += @as(usize, len16);
            stats.total_output_bytes += @as(usize, len16);
        } else if (btype == 1) {
            stats.fixed_blocks += 1;
            const flit = fixedLitLenLengths();
            const lit_dec = try HuffmanDecoder.build(flit[0..]);
            const dist_dec = try HuffmanDecoder.build(FIXED_CODE_LENGTHS_DISTANCE[0..]);
            try inspectHuffmanBlock(&reader, &lit_dec, &dist_dec, &stats);
        } else if (btype == 2) {
            stats.dynamic_blocks += 1;
            const hlit: usize = @as(usize, @intCast(try reader.readBits(5))) + 257;
            const hdist: usize = @as(usize, @intCast(try reader.readBits(5))) + 1;
            const hclen: usize = @as(usize, @intCast(try reader.readBits(4))) + 4;
            if (hlit > 286 or hdist > 30) return error.InvalidDynamicHeader;

            let cl_lens: [NUM_CODE_LENGTH_CODES]u8 = unsafe { std.mem.zeroes([NUM_CODE_LENGTH_CODES]u8) };
            let ci: usize = 0;
            while (ci < hclen) {
                cl_lens[@as(usize, CODE_LENGTH_ORDER[ci])] = @truncate(try reader.readBits(3));
                ci += 1;
            }
            const cl_dec = try HuffmanDecoder.build(cl_lens[0..]);

            let all_lens: [286 + 32]u8 = unsafe { std.mem.zeroes([286 + 32]u8) };
            const total = hlit + hdist;
            let idx: usize = 0;
            while (idx < total) {
                const sym = try cl_dec.decode(&reader);
                if (sym <= 15) {
                    all_lens[idx] = @truncate(sym);
                    idx += 1;
                } else if (sym == 16) {
                    if (idx == 0) return error.InvalidDynamicRepeat;
                    const rep: usize = @as(usize, @intCast(try reader.readBits(2))) + 3;
                    const prev = all_lens[idx - 1];
                    let r: usize = 0;
                    while (r < rep and idx < total) {
                        all_lens[idx] = prev;
                        idx += 1;
                        r += 1;
                    }
                } else if (sym == 17) {
                    const rep: usize = @as(usize, @intCast(try reader.readBits(3))) + 3;
                    let r: usize = 0;
                    while (r < rep and idx < total) {
                        all_lens[idx] = 0;
                        idx += 1;
                        r += 1;
                    }
                } else if (sym == 18) {
                    const rep: usize = @as(usize, @intCast(try reader.readBits(7))) + 11;
                    let r: usize = 0;
                    while (r < rep and idx < total) {
                        all_lens[idx] = 0;
                        idx += 1;
                        r += 1;
                    }
                } else {
                    return error.InvalidCodeLengthSymbol;
                }
            }

            const lit_dec = try HuffmanDecoder.build(all_lens[0..hlit]);
            const dist_dec = try HuffmanDecoder.build(all_lens[hlit .. hlit + hdist]);
            try inspectHuffmanBlock(&reader, &lit_dec, &dist_dec, &stats);
        } else {
            return error.ReservedBlockType;
        }
    }
    return stats;
}

fn inspectHuffmanBlock(
    reader: *LsbReader,
    lit_dec: *const HuffmanDecoder,
    dist_dec: *const HuffmanDecoder,
    stats: *DeflateStreamStats,
): !void {
    while (true) {
        const sym = try lit_dec.decode(reader);
        if (sym < 256) {
            stats.literal_count += 1;
            stats.total_output_bytes += 1;
        } else if (sym == 256) {
            break;
        } else if (sym <= 285) {
            const lidx: usize = @as(usize, sym) - 257;
            const extra_l = LENGTH_EXTRA_BITS[lidx];
            const length: usize = @as(usize, LENGTH_BASE[lidx]) + @as(usize, @intCast(try reader.readBits(extra_l)));

            const dsym = try dist_dec.decode(reader);
            if (dsym >= 30) return error.InvalidDistanceCode;
            const didx: usize = @as(usize, dsym);
            const extra_d = DISTANCE_EXTRA_BITS[didx];
            * = try reader.readBits(extra_d);

            stats.match_count += 1;
            stats.total_output_bytes += length;
        } else {
            return error.InvalidLiteralLengthSymbol;
        }
    }
}

/// Inspect an RFC 1950 Zlib stream and return its block/symbol statistics.
pub fn inspectZlibStream(compressed: []const u8): !DeflateStreamStats {
    if (compressed.len < 6) return error.TruncatedZlibStream;
    if (!isValidZlibHeader(compressed[0], compressed[1])) return error.InvalidZlibHeader;
    let stats = try inspectDeflateStream(compressed[2 .. compressed.len - 4]);
    stats.compressed_bytes = compressed.len;
    return stats;
}

/// Inspect an RFC 1952 Gzip stream and return its block/symbol statistics.
pub fn inspectGzipStream(compressed: []const u8): !DeflateStreamStats {
    if (compressed.len < 18) return error.TruncatedGzipStream;
    const parsed = try parseGzipHeader(compressed);
    if (parsed.header_len + 8 > compressed.len) return error.TruncatedGzipStream;
    let stats = try inspectDeflateStream(compressed[parsed.header_len .. compressed.len - 8]);
    stats.compressed_bytes = compressed.len;
    return stats;
}
