// Length-limited Huffman tree construction, dynamic block header RLE encoding,
// and optimal Stored/Fixed/Dynamic block type selection.
// Ported 1:1 from crates.io/deflate@1.0.0 src/huffman_lengths.rs and src/length_encode.rs.

import { LsbWriter } from "./bitstream.cp";
import {
    NUM_LITERALS_AND_LENGTHS,
    NUM_DISTANCE_CODES,
    END_OF_BLOCK_POSITION,
    LENGTH_EXTRA_BITS,
    DISTANCE_EXTRA_BITS,
    fixedLitLenLengths,
    FIXED_CODE_LENGTHS_DISTANCE,
    createCodesInPlace,
} from "./huffman_table.cp";

const std = @import("std");

pub const MIN_NUM_LITERALS_AND_LENGTHS: usize = 257;
pub const MIN_NUM_DISTANCES: usize = 1;
pub const NUM_CODE_LENGTH_CODES: usize = 19;
pub const MAX_CODE_LENGTH_BITS: u8 = 7;

/// RFC 1951 Section 3.2.7 permutation order for code-length alphabet bit lengths.
pub const CODE_LENGTH_ORDER: [19]u8 = [
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
];

/// Selected DEFLATE block encoding type (`deflate::huffman_lengths::BlockType`).
pub enum BlockType {
    Stored,
    Fixed,
    Dynamic,
}

/// RLE token for encoding Huffman code lengths (RFC 1951 Section 3.2.7).
pub struct EncodedLength {
    pub symbol: u8,     // 0..=15 literal length, 16 repeat prev (3..6), 17 zero (3..10), 18 zero (11..138)
    pub extra_bits: u8,
    pub extra_val: u8,
}

/// Trim trailing zero entries down to `min_length` (`deflate::huffman_lengths::remove_trailing_zeroes`).
pub fn removeTrailingZeroes(input: []const u8, min_length: usize): []const u8 {
    let end = input.len;
    while (end > min_length and input[end - 1] == 0) {
        end -= 1;
    }
    return input[0..end];
}

/// Node used for canonical Huffman tree construction + Kraft-inequality length limiting.
struct SymFreq {
    pub sym: u16,
    pub freq: u32,
}

/// Generate RFC 1951 length-limited Huffman code lengths from symbol frequencies (`gen_huffman_lengths`).
/// Guarantees all non-zero frequencies receive a bit length in `1..=max_bits` and satisfy Kraft's inequality.
pub fn genHuffmanLengths(frequencies: []const u16, max_bits: u8, out_lengths: []u8) {
    let i: usize = 0;
    while (i < out_lengths.len) {
        out_lengths[i] = 0;
        i += 1;
    }

    // Collect active symbols
    let syms: [NUM_LITERALS_AND_LENGTHS]SymFreq = undefined;
    let count: usize = 0;
    let idx: usize = 0;
    while (idx < frequencies.len and idx < out_lengths.len) {
        if (frequencies[idx] > 0) {
            syms[count] = SymFreq { sym: @intCast(idx), freq: @as(u32, frequencies[idx]) };
            count += 1;
        }
        idx += 1;
    }

    if (count == 0) return;
    if (count == 1) {
        out_lengths[@as(usize, syms[0].sym)] = 1;
        return;
    }
    if (count == 2) {
        out_lengths[@as(usize, syms[0].sym)] = 1;
        out_lengths[@as(usize, syms[1].sym)] = 1;
        return;
    }

    // Sort active symbols by ascending frequency (insertion sort, N <= 286)
    let a: usize = 1;
    while (a < count) {
        const key = syms[a];
        let b = a;
        while (b > 0 and syms[b - 1].freq > key.freq) {
            syms[b] = syms[b - 1];
            b -= 1;
        }
        syms[b] = key;
        a += 1;
    }

    // Standard linear-time Moffat/Katajainen in-place Huffman tree builder over sorted frequencies
    let weights: [NUM_LITERALS_AND_LENGTHS * 2]u64 = undefined;
    let parents: [NUM_LITERALS_AND_LENGTHS * 2]u16 = undefined;
    let k: usize = 0;
    while (k < count) {
        weights[k] = @as(u64, syms[k].freq);
        parents[k] = 0;
        k += 1;
    }

    let leaf: usize = 0;
    let internal: usize = count;
    let next_node: usize = count;
    let step: usize = 0;
    while (step < count - 1) {
        let w1: u64 = 0;
        let n1: usize = 0;
        if (leaf < count and (internal >= next_node or weights[leaf] <= weights[internal])) {
            w1 = weights[leaf];
            n1 = leaf;
            leaf += 1;
        } else {
            w1 = weights[internal];
            n1 = internal;
            internal += 1;
        }

        let w2: u64 = 0;
        let n2: usize = 0;
        if (leaf < count and (internal >= next_node or weights[leaf] <= weights[internal])) {
            w2 = weights[leaf];
            n2 = leaf;
            leaf += 1;
        } else {
            w2 = weights[internal];
            n2 = internal;
            internal += 1;
        }

        weights[next_node] = w1 + w2;
        parents[next_node] = 0;
        parents[n1] = @intCast(next_node);
        parents[n2] = @intCast(next_node);
        next_node += 1;
        step += 1;
    }

    // Compute raw depths for each leaf
    let depths: [NUM_LITERALS_AND_LENGTHS]u8 = undefined;
    let max_depth: u8 = 0;
    let li: usize = 0;
    while (li < count) {
        let d: u8 = 0;
        let cur: usize = li;
        while (parents[cur] != 0) {
            cur = @as(usize, parents[cur]);
            d += 1;
        }
        depths[li] = d;
        if (d > max_depth) max_depth = d;
        li += 1;
    }

    // Enforce max_bits limit while preserving Kraft inequality (sum 2^(max_bits - L) == 2^max_bits)
    if (max_depth > max_bits) {
        enforceMaxBitLength(depths[0..count], max_bits);
    }

    let oi: usize = 0;
    while (oi < count) {
        out_lengths[@as(usize, syms[oi].sym)] = depths[oi];
        oi += 1;
    }
}

/// Clamp depths (sorted from least-frequent at index 0 to most-frequent at count-1)
/// to `<= max_bits` while keeping the Kraft sum exact (`<= 2^max_bits`).
fn enforceMaxBitLength(depths: []u8, max_bits: u8) {
    const limit: u32 = @as(u32, 1) << @as(u5, @intCast(max_bits));
    let kraft: u32 = 0;
    let i: usize = 0;
    while (i < depths.len) {
        if (depths[i] > max_bits) depths[i] = max_bits;
        kraft += @as(u32, 1) << @as(u5, @intCast(max_bits - depths[i]));
        i += 1;
    }

    // If over-subscribed (kraft > limit), lengthen shorter codes (higher-frequency symbols)
    while (kraft > limit) {
        let j: usize = depths.len;
        let changed = false;
        while (j > 0) {
            j -= 1;
            if (depths[j] < max_bits) {
                const old_w: u32 = @as(u32, 1) << @as(u5, @intCast(max_bits - depths[j]));
                depths[j] += 1;
                const new_w: u32 = @as(u32, 1) << @as(u5, @intCast(max_bits - depths[j]));
                kraft -= (old_w - new_w);
                changed = true;
                if (kraft <= limit) break;
            }
        }
        if (!changed) break;
    }

    // If under-subscribed (kraft < limit), shorten longer codes (preferring higher-frequency symbols)
    while (kraft < limit) {
        let j: usize = depths.len;
        let changed = false;
        while (j > 0) {
            j -= 1;
            if (depths[j] > 1) {
                const add: u32 = @as(u32, 1) << @as(u5, @intCast(max_bits - depths[j]));
                if (kraft + add <= limit) {
                    depths[j] -= 1;
                    kraft += add;
                    changed = true;
                    break;
                }
            }
        }
        if (!changed) break;
    }
}

/// RLE-encode combined literal/length + distance code lengths into RFC 1951 code-length symbols (`0..=18`).
pub fn encodeLengths(
    allocator: std.mem.Allocator,
    lit_lengths: []const u8,
    dist_lengths: []const u8,
    cl_freqs: *[NUM_CODE_LENGTH_CODES]u16,
): !std.ArrayListUnmanaged(EncodedLength) {
    let i: usize = 0;
    while (i < NUM_CODE_LENGTH_CODES) {
        cl_freqs[i] = 0;
        i += 1;
    }

    // Combine into a contiguous temporary array
    let combined: [NUM_LITERALS_AND_LENGTHS + NUM_DISTANCE_CODES]u8 = undefined;
    const total = lit_lengths.len + dist_lengths.len;
    std.mem.copyForwards(u8, combined[0..lit_lengths.len], lit_lengths);
    std.mem.copyForwards(u8, combined[lit_lengths.len..total], dist_lengths);

    let out = std.ArrayListUnmanaged(EncodedLength).empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < total) {
        const val = combined[pos];
        let run: usize = 1;
        while (pos + run < total and combined[pos + run] == val) {
            run += 1;
        }

        if (val == 0) {
            let rem = run;
            while (rem > 0) {
                if (rem >= 11) {
                    const take = @min(rem, 138);
                    try out.append(allocator, EncodedLength { symbol: 18, extra_bits: 7, extra_val: @intCast(take - 11) });
                    cl_freqs[18] +|= 1;
                    rem -= take;
                } else if (rem >= 3) {
                    const take = @min(rem, 10);
                    try out.append(allocator, EncodedLength { symbol: 17, extra_bits: 3, extra_val: @intCast(take - 3) });
                    cl_freqs[17] +|= 1;
                    rem -= take;
                } else {
                    try out.append(allocator, EncodedLength { symbol: 0, extra_bits: 0, extra_val: 0 });
                    cl_freqs[0] +|= 1;
                    rem -= 1;
                }
            }
        } else {
            try out.append(allocator, EncodedLength { symbol: val, extra_bits: 0, extra_val: 0 });
            cl_freqs[@as(usize, val)] +|= 1;
            let rem = run - 1;
            while (rem > 0) {
                if (rem >= 3) {
                    const take = @min(rem, 6);
                    try out.append(allocator, EncodedLength { symbol: 16, extra_bits: 2, extra_val: @intCast(take - 3) });
                    cl_freqs[16] +|= 1;
                    rem -= take;
                } else {
                    try out.append(allocator, EncodedLength { symbol: val, extra_bits: 0, extra_val: 0 });
                    cl_freqs[@as(usize, val)] +|= 1;
                    rem -= 1;
                }
            }
        }
        pos += run;
    }
    return out;
}

/// Precomputed dynamic Huffman block header ready to emit to an `LsbWriter`.
pub struct DynamicBlockHeader {
    pub hlit: u8,
    pub hdist: u8,
    pub hclen: u8,
    pub cl_lengths: [NUM_CODE_LENGTH_CODES]u8,
    pub cl_codes: [NUM_CODE_LENGTH_CODES]u16,
    pub encoded: std.ArrayListUnmanaged(EncodedLength),
    pub allocator: std.mem.Allocator,
    pub header_bits: usize,

    pub fn deinit(*_) {
        _.encoded.deinit(_.allocator);
    }

    /// Emit HLIT, HDIST, HCLEN, code-length code lengths, and encoded lit/dist lengths into `writer`.
    pub fn writeTo(writer: *LsbWriter): !void {
        try writer.writeBits(@as(u16, _.hlit), 5);
        try writer.writeBits(@as(u16, _.hdist), 5);
        try writer.writeBits(@as(u16, _.hclen), 4);

        const num_cl: usize = @as(usize, _.hclen) + 4;
        let i: usize = 0;
        while (i < num_cl) {
            const sym = CODE_LENGTH_ORDER[i];
            try writer.writeBits(@as(u16, _.cl_lengths[@as(usize, sym)]), 3);
            i += 1;
        }

        for (tok of _.encoded.items) {
            const sym_idx: usize = @as(usize, tok.symbol);
            try writer.writeBits(_.cl_codes[sym_idx], _.cl_lengths[sym_idx]);
            if (tok.extra_bits > 0) {
                try writer.writeBits(@as(u16, tok.extra_val), tok.extra_bits);
            }
        }
    }
}

/// Build a `DynamicBlockHeader` from lit/len and distance code lengths and compute its exact bit cost.
pub fn buildDynamicBlockHeader(
    allocator: std.mem.Allocator,
    lit_lengths_full: []const u8,
    dist_lengths_full: []const u8,
): !DynamicBlockHeader {
    const lit_trimmed = removeTrailingZeroes(lit_lengths_full, MIN_NUM_LITERALS_AND_LENGTHS);
    const dist_trimmed = removeTrailingZeroes(dist_lengths_full, MIN_NUM_DISTANCES);

    let cl_freqs: [NUM_CODE_LENGTH_CODES]u16 = undefined;
    let encoded = try encodeLengths(allocator, lit_trimmed, dist_trimmed, &cl_freqs);
    errdefer encoded.deinit(allocator);

    let cl_lengths: [NUM_CODE_LENGTH_CODES]u8 = undefined;
    genHuffmanLengths(cl_freqs[0..], MAX_CODE_LENGTH_BITS, cl_lengths[0..]);

    let cl_codes: [NUM_CODE_LENGTH_CODES]u16 = unsafe { std.mem.zeroes([NUM_CODE_LENGTH_CODES]u16) };
    createCodesInPlace(cl_codes[0..], cl_lengths[0..]);

    let num_cl: usize = NUM_CODE_LENGTH_CODES;
    while (num_cl > 4 and cl_lengths[@as(usize, CODE_LENGTH_ORDER[num_cl - 1])] == 0) {
        num_cl -= 1;
    }

    let bits: usize = 5 + 5 + 4 + num_cl * 3;
    for (tok of encoded.items) {
        bits += @as(usize, cl_lengths[@as(usize, tok.symbol)]) + @as(usize, tok.extra_bits);
    }

    return DynamicBlockHeader {
        hlit: @intCast(lit_trimmed.len - 257),
        hdist: @intCast(dist_trimmed.len - 1),
        hclen: @intCast(num_cl - 4),
        cl_lengths: cl_lengths,
        cl_codes: cl_codes,
        encoded: encoded,
        allocator: allocator,
        header_bits: bits,
    };
}

/// Calculate exact payload bit length of a block under a given pair of lit/len and distance code lengths.
pub fn calculatePayloadBits(
    lit_freqs: []const u16,
    dist_freqs: []const u16,
    lit_lengths: []const u8,
    dist_lengths: []const u8,
): usize {
    let bits: usize = 0;
    let i: usize = 0;
    while (i < 257 and i < lit_freqs.len) {
        bits += @as(usize, lit_freqs[i]) * @as(usize, lit_lengths[i]);
        i += 1;
    }
    while (i < NUM_LITERALS_AND_LENGTHS and i < lit_freqs.len) {
        const f = @as(usize, lit_freqs[i]);
        if (f > 0) {
            const extra = @as(usize, LENGTH_EXTRA_BITS[i - 257]);
            bits += f * (@as(usize, lit_lengths[i]) + extra);
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < NUM_DISTANCE_CODES and j < dist_freqs.len) {
        const f = @as(usize, dist_freqs[j]);
        if (f > 0) {
            const extra = @as(usize, DISTANCE_EXTRA_BITS[j]);
            bits += f * (@as(usize, dist_lengths[j]) + extra);
        }
        j += 1;
    }
    return bits;
}

/// Choose the smallest encoding among `Stored`, `Fixed`, and `Dynamic` for the current block.
pub fn selectBestBlockType(
    raw_input_len: usize,
    pending_bits: u8,
    lit_freqs: []const u16,
    dist_freqs: []const u16,
    dyn_lit_lengths: []const u8,
    dyn_dist_lengths: []const u8,
    dyn_header_bits: usize,
): BlockType {
    const fixed_lit = fixedLitLenLengths();
    const fixed_bits = 3 + calculatePayloadBits(lit_freqs, dist_freqs, fixed_lit[0..], FIXED_CODE_LENGTHS_DISTANCE[0..]);
    const dynamic_bits = 3 + dyn_header_bits + calculatePayloadBits(lit_freqs, dist_freqs, dyn_lit_lengths, dyn_dist_lengths);

    // Stored block cost: 3 header bits + padding to byte boundary + 32 bits (LEN + NLEN) + raw bytes
    const align_pad: usize = (8 - ((@as(usize, pending_bits) + 3) % 8)) % 8;
    const stored_bits: usize = if (raw_input_len <= 65535) (3 + align_pad + 32 + raw_input_len * 8) else (fixed_bits + dynamic_bits + 1);

    if (stored_bits < fixed_bits and stored_bits < dynamic_bits) {
        return BlockType.Stored;
    }
    if (fixed_bits <= dynamic_bits) {
        return BlockType.Fixed;
    }
    return BlockType.Dynamic;
}
