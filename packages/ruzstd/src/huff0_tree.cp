// Canonical length-limited Huff0 tree builder, 4-stream encoder, and literals selector.
// Mirrors crates.io/ruzstd/src/huff0/huff0_encoder.rs.

const std = @import("std");
import { LiteralsBlockType, LiteralsSectionHeader } from "./blocks.cp";
import { HUFFMAN_MAX_BITS, HuffmanTable, HuffmanEncodeTable } from "./huff0.cp";

// ============================================================================
// Length-Limited Huffman Weight Builder (<= 11 bits)
// ============================================================================

/// Result of building canonical Huff0 weights from a byte histogram.
pub struct HuffmanBuildResult {
    weights: [256]u8,
    num_symbols: usize,
    max_num_bits: u8,
    distinct_symbols: usize,
}

/// Build valid RFC 8878 Huffman weights (lengths 1..=11) from raw byte data.
/// Guarantees exact Kraft sum `sum(2^(w_i - 1)) == 2^max_num_bits`.
pub fn buildHuffmanWeightsFromData(data: []const u8): !HuffmanBuildResult {
    let counts: [256]u32 = undefined;
    let i: usize = 0;
    while (i < 256) { counts[i] = 0; i += 1; }

    for (b of data) {
        counts[b] += 1;
    }

    let max_sym: usize = 0;
    let distinct: usize = 0;
    let total: u32 = 0;
    i = 0;
    while (i < 256) {
        if (counts[i] > 0) {
            distinct += 1;
            max_sym = i;
            total += counts[i];
        }
        i += 1;
    }

    if (distinct < 2) {
        return error.EncodingFailed;
    }

    // Build standard binary Huffman tree using O(N^2) min-pair selection (N <= 256)
    let node_freq: [512]u64 = undefined;
    let node_left: [512]i16 = undefined;
    let node_right: [512]i16 = undefined;
    let node_active: [512]bool = undefined;
    let node_depth: [512]u8 = undefined;

    i = 0;
    while (i < 512) {
        node_freq[i] = 0;
        node_left[i] = -1;
        node_right[i] = -1;
        node_active[i] = false;
        node_depth[i] = 0;
        i += 1;
    }

    let active_count: usize = 0;
    i = 0;
    while (i < 256) {
        if (counts[i] > 0) {
            node_freq[i] = @as(u64, counts[i]);
            node_active[i] = true;
            active_count += 1;
        }
        i += 1;
    }

    let next_internal: usize = 256;
    while (active_count > 1 and next_internal < 512) {
        let min1: usize = 512;
        let min2: usize = 512;
        let j: usize = 0;
        while (j < next_internal) {
            if (node_active[j]) {
                if (min1 == 512 or node_freq[j] < node_freq[min1]) {
                    min2 = min1;
                    min1 = j;
                } else if (min2 == 512 or node_freq[j] < node_freq[min2]) {
                    min2 = j;
                }
            }
            j += 1;
        }
        if (min1 == 512 or min2 == 512) { break; }
        node_active[min1] = false;
        node_active[min2] = false;
        node_freq[next_internal] = node_freq[min1] + node_freq[min2];
        node_left[next_internal] = @intCast(min1);
        node_right[next_internal] = @intCast(min2);
        node_active[next_internal] = true;
        next_internal += 1;
        active_count -= 1;
    }

    // BFS/top-down depth assignment from root
    const root: usize = next_internal - 1;
    node_depth[root] = 0;
    let k: usize = next_internal;
    while (k > 256) {
        k -= 1;
        const l = node_left[k];
        const r = node_right[k];
        if (l >= 0) { node_depth[@as(usize, @intCast(l))] = node_depth[k] + 1; }
        if (r >= 0) { node_depth[@as(usize, @intCast(r))] = node_depth[k] + 1; }
    }

    // Extract lengths & clamp to HUFFMAN_MAX_BITS (11)
    let lengths: [256]u8 = undefined;
    let max_len: u8 = 0;
    i = 0;
    while (i < 256) {
        if (counts[i] > 0) {
            let d = node_depth[i];
            if (d == 0) { d = 1; }
            if (d > HUFFMAN_MAX_BITS) { d = HUFFMAN_MAX_BITS; }
            lengths[i] = d;
            if (d > max_len) { max_len = d; }
        } else {
            lengths[i] = 0;
        }
        i += 1;
    }

    // Enforce exact Kraft sum == 2^max_len if clamping occurred
    const target_kraft: u32 = @as(u32, 1) << @as(u5, @intCast(max_len));
    let kraft: u32 = 0;
    i = 0;
    while (i <= max_sym) {
        if (lengths[i] > 0) {
            kraft += @as(u32, 1) << @as(u5, @intCast(max_len - lengths[i]));
        }
        i += 1;
    }

    // If over-subscribed (kraft > target_kraft), lengthen lowest-frequency symbols
    while (kraft > target_kraft) {
        let best_sym: usize = 256;
        i = 0;
        while (i <= max_sym) {
            if (lengths[i] > 0 and lengths[i] < max_len) {
                if (best_sym == 256 or counts[i] < counts[best_sym]) {
                    best_sym = i;
                }
            }
            i += 1;
        }
        if (best_sym == 256) { return error.EncodingFailed; }
        const old_w: u32 = @as(u32, 1) << @as(u5, @intCast(max_len - lengths[best_sym]));
        lengths[best_sym] += 1;
        const new_w: u32 = @as(u32, 1) << @as(u5, @intCast(max_len - lengths[best_sym]));
        kraft -= (old_w - new_w);
    }

    // If under-subscribed (kraft < target_kraft), shorten highest-frequency symbols that fit
    while (kraft < target_kraft) {
        const deficit = target_kraft - kraft;
        let best_sym: usize = 256;
        i = 0;
        while (i <= max_sym) {
            if (lengths[i] > 1) {
                const gain: u32 = @as(u32, 1) << @as(u5, @intCast(max_len - lengths[i]));
                if (gain <= deficit) {
                    if (best_sym == 256 or counts[i] > counts[best_sym]) {
                        best_sym = i;
                    }
                }
            }
            i += 1;
        }
        if (best_sym == 256) { return error.EncodingFailed; }
        const gain: u32 = @as(u32, 1) << @as(u5, @intCast(max_len - lengths[best_sym]));
        lengths[best_sym] -= 1;
        kraft += gain;
    }

    // Convert code lengths -> RFC 8878 weights: weight = max_len + 1 - length (0 if unused)
    let weights: [256]u8 = undefined;
    i = 0;
    while (i < 256) {
        if (lengths[i] > 0) {
            weights[i] = max_len + 1 - lengths[i];
        } else {
            weights[i] = 0;
        }
        i += 1;
    }

    return HuffmanBuildResult {
        weights: weights,
        num_symbols: max_sym + 1,
        max_num_bits: max_len,
        distinct_symbols: distinct,
    };
}

// ============================================================================
// 4-Stream Huff0 Encoder & Complete Literals Section Compressor
// ============================================================================

/// Encode `input` into a 4-stream Huff0 payload (6-byte LE jump table + 4 streams).
pub fn encodeFourStreamsHuff0(
    alloc: std.mem.Allocator,
    enc: *const HuffmanEncodeTable,
    input: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    const seg = (input.len + 3) / 4;
    const s1_end = if (seg < input.len) seg else input.len;
    const s2_end = if (seg * 2 < input.len) seg * 2 else input.len;
    const s3_end = if (seg * 3 < input.len) seg * 3 else input.len;

    let b1 = std.ArrayListUnmanaged(u8).empty;
    defer b1.deinit(alloc);
    let b2 = std.ArrayListUnmanaged(u8).empty;
    defer b2.deinit(alloc);
    let b3 = std.ArrayListUnmanaged(u8).empty;
    defer b3.deinit(alloc);
    let b4 = std.ArrayListUnmanaged(u8).empty;
    defer b4.deinit(alloc);

    try enc.encodeSingleStream(alloc, input[0..s1_end], &b1);
    try enc.encodeSingleStream(alloc, input[s1_end..s2_end], &b2);
    try enc.encodeSingleStream(alloc, input[s2_end..s3_end], &b3);
    try enc.encodeSingleStream(alloc, input[s3_end..], &b4);

    if (b1.items.len > 65535 or b2.items.len > 65535 or b3.items.len > 65535) {
        return error.EncodingFailed;
    }

    const l1: u16 = @intCast(b1.items.len);
    const l2: u16 = @intCast(b2.items.len);
    const l3: u16 = @intCast(b3.items.len);

    try out.append(alloc, @intCast(l1 & 0xff));
    try out.append(alloc, @intCast((l1 >> 8) & 0xff));
    try out.append(alloc, @intCast(l2 & 0xff));
    try out.append(alloc, @intCast((l2 >> 8) & 0xff));
    try out.append(alloc, @intCast(l3 & 0xff));
    try out.append(alloc, @intCast((l3 >> 8) & 0xff));

    try out.appendSlice(alloc, b1.items);
    try out.appendSlice(alloc, b2.items);
    try out.appendSlice(alloc, b3.items);
    try out.appendSlice(alloc, b4.items);
}

/// Compress a literals slice into a complete RFC 8878 Literals Section (choosing Raw, RLE,
/// 1-stream Huff0, or 4-stream Huff0 based on actual compressed size).
pub fn compressLiteralsSection(
    alloc: std.mem.Allocator,
    literals: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): !LiteralsBlockType {
    if (literals.len == 0) {
        try LiteralsSectionHeader.writeRawOrRleHeader(alloc, out, LiteralsBlockType.raw, 0);
        return LiteralsBlockType.raw;
    }

    // Check RLE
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

    // Try Huff0 compression for literals >= 32 bytes when max symbol < 128 (direct weight header)
    if (literals.len >= 32) {
        const built = buildHuffmanWeightsFromData(literals) catch null;
        if (b := built) {
            if (b.num_symbols >= 2 and b.num_symbols <= 128) {
                const enc = HuffmanEncodeTable.buildFromWeights(b.weights[0..b.num_symbols], b.max_num_bits) catch null;
                if (e := enc) {
                    let payload = std.ArrayListUnmanaged(u8).empty;
                    defer payload.deinit(alloc);

                    e.writeDirectHeader(alloc, &payload) catch {};
                    const use_four = (literals.len >= 256);
                    let ok = true;
                    if (use_four) {
                        encodeFourStreamsHuff0(alloc, &e, literals, &payload) catch { ok = false; };
                    } else {
                        e.encodeSingleStream(alloc, literals, &payload) catch { ok = false; };
                    }

                    if (ok and payload.items.len + 5 < literals.len) {
                        try LiteralsSectionHeader.writeCompressedHeader(
                            alloc,
                            out,
                            LiteralsBlockType.compressed,
                            @intCast(literals.len),
                            @intCast(payload.items.len),
                            use_four,
                        );
                        try out.appendSlice(alloc, payload.items);
                        return LiteralsBlockType.compressed;
                    }
                }
            }
        }
    }

    // Fallback to Raw literals
    try LiteralsSectionHeader.writeRawOrRleHeader(alloc, out, LiteralsBlockType.raw, @intCast(literals.len));
    try out.appendSlice(alloc, literals);
    return LiteralsBlockType.raw;
}
