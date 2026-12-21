// Pure CP port of jsPDF 4.2.1 WebP VP8 4x4 B-mode intra predictors, deblocking loop filter, and VP8L canonical Huffman tree decoder.
const std = @import("std");
import { JsPdfError } from "./types.cp";
import { clampU8 } from "./webpVp8Tables.cp";
import { Vp8lBitReader } from "./webpDecoder.cp";

/// VP8 4x4 subblock intra-prediction modes (RFC 6386 Section 12.3).
pub enum Vp8BMode {
    DcPred,
    TmPred,
    VePred,
    HePred,
    LdPred,
    RdPred,
    VrPred,
    VlPred,
    HdPred,
    HuPred,
}

fn avg3(a: u8, b: u8, c: u8): u8 {
    return @intCast((@as(u16, a) + 2 * @as(u16, b) + @as(u16, c) + 2) >> 2);
}

fn avg2(a: u8, b: u8): u8 {
    return @intCast((@as(u16, a) + @as(u16, b) + 1) >> 1);
}

/// RFC 6386 Section 12.3: All 10 VP8 4x4 sub-block intra predictors.
/// `above` has 8 samples (A[0..7]), `left` has 4 samples (L[0..3]), `top_left` is P(-1,-1).
pub fn vp8Predict4x4(
    dst: []u8,
    stride: usize,
    above: *const [8]u8,
    left: *const [4]u8,
    top_left: u8,
    mode: Vp8BMode,
) {
    const a0 = above[0];
    const a1 = above[1];
    const a2 = above[2];
    const a3 = above[3];
    const a4 = above[4];
    const a5 = above[5];
    const a6 = above[6];
    const a7 = above[7];
    const l0 = left[0];
    const l1 = left[1];
    const l2 = left[2];
    const l3 = left[3];
    const tl = top_left;

    switch (mode) {
        .DcPred => {
            const sum: u16 = @as(u16, a0) + a1 + a2 + a3 + l0 + l1 + l2 + l3;
            const dc: u8 = @intCast((sum + 4) >> 3);
            let y: usize = 0;
            while (y < 4) {
                @memset(dst[y * stride .. y * stride + 4], dc);
                y += 1;
            }
        },
        .TmPred => {
            let y: usize = 0;
            while (y < 4) {
                let x: usize = 0;
                while (x < 4) {
                    dst[y * stride + x] = clampU8(@as(i32, left[y]) + @as(i32, above[x]) - @as(i32, tl));
                    x += 1;
                }
                y += 1;
            }
        },
        .VePred => {
            const v0 = avg3(tl, a0, a1);
            const v1 = avg3(a0, a1, a2);
            const v2 = avg3(a1, a2, a3);
            const v3 = avg3(a2, a3, a4);
            let y: usize = 0;
            while (y < 4) {
                dst[y * stride + 0] = v0;
                dst[y * stride + 1] = v1;
                dst[y * stride + 2] = v2;
                dst[y * stride + 3] = v3;
                y += 1;
            }
        },
        .HePred => {
            const h0 = avg3(tl, l0, l1);
            const h1 = avg3(l0, l1, l2);
            const h2 = avg3(l1, l2, l3);
            const h3 = avg3(l2, l3, l3);
            @memset(dst[0 * stride .. 0 * stride + 4], h0);
            @memset(dst[1 * stride .. 1 * stride + 4], h1);
            @memset(dst[2 * stride .. 2 * stride + 4], h2);
            @memset(dst[3 * stride .. 3 * stride + 4], h3);
        },
        .LdPred => {
            const d0 = avg3(a0, a1, a2);
            const d1 = avg3(a1, a2, a3);
            const d2 = avg3(a2, a3, a4);
            const d3 = avg3(a3, a4, a5);
            const d4 = avg3(a4, a5, a6);
            const d5 = avg3(a5, a6, a7);
            const d6 = avg3(a6, a7, a7);
            dst[0 * stride + 0] = d0;
            dst[0 * stride + 1] = d1;
            dst[0 * stride + 2] = d2;
            dst[0 * stride + 3] = d3;
            dst[1 * stride + 0] = d1;
            dst[1 * stride + 1] = d2;
            dst[1 * stride + 2] = d3;
            dst[1 * stride + 3] = d4;
            dst[2 * stride + 0] = d2;
            dst[2 * stride + 1] = d3;
            dst[2 * stride + 2] = d4;
            dst[2 * stride + 3] = d5;
            dst[3 * stride + 0] = d3;
            dst[3 * stride + 1] = d4;
            dst[3 * stride + 2] = d5;
            dst[3 * stride + 3] = d6;
        },
        .RdPred => {
            const d0 = avg3(l3, l2, l1);
            const d1 = avg3(l2, l1, l0);
            const d2 = avg3(l1, l0, tl);
            const d3 = avg3(l0, tl, a0);
            const d4 = avg3(tl, a0, a1);
            const d5 = avg3(a0, a1, a2);
            const d6 = avg3(a1, a2, a3);
            dst[0 * stride + 0] = d3;
            dst[0 * stride + 1] = d4;
            dst[0 * stride + 2] = d5;
            dst[0 * stride + 3] = d6;
            dst[1 * stride + 0] = d2;
            dst[1 * stride + 1] = d3;
            dst[1 * stride + 2] = d4;
            dst[1 * stride + 3] = d5;
            dst[2 * stride + 0] = d1;
            dst[2 * stride + 1] = d2;
            dst[2 * stride + 2] = d3;
            dst[2 * stride + 3] = d4;
            dst[3 * stride + 0] = d0;
            dst[3 * stride + 1] = d1;
            dst[3 * stride + 2] = d2;
            dst[3 * stride + 3] = d3;
        },
        .VrPred => {
            const v0 = avg2(tl, a0);
            const v1 = avg2(a0, a1);
            const v2 = avg2(a1, a2);
            const v3 = avg2(a2, a3);
            const m0 = avg3(l0, tl, a0);
            const m1 = avg3(tl, a0, a1);
            const m2 = avg3(a0, a1, a2);
            const m3 = avg3(a1, a2, a3);
            dst[0 * stride + 0] = v0;
            dst[0 * stride + 1] = v1;
            dst[0 * stride + 2] = v2;
            dst[0 * stride + 3] = v3;
            dst[1 * stride + 0] = m0;
            dst[1 * stride + 1] = m1;
            dst[1 * stride + 2] = m2;
            dst[1 * stride + 3] = m3;
            dst[2 * stride + 0] = avg3(l1, l0, tl);
            dst[2 * stride + 1] = v0;
            dst[2 * stride + 2] = v1;
            dst[2 * stride + 3] = v2;
            dst[3 * stride + 0] = avg3(l2, l1, l0);
            dst[3 * stride + 1] = m0;
            dst[3 * stride + 2] = m1;
            dst[3 * stride + 3] = m2;
        },
        .VlPred => {
            dst[0 * stride + 0] = avg2(a0, a1);
            dst[0 * stride + 1] = avg2(a1, a2);
            dst[0 * stride + 2] = avg2(a2, a3);
            dst[0 * stride + 3] = avg2(a3, a4);
            dst[1 * stride + 0] = avg3(a0, a1, a2);
            dst[1 * stride + 1] = avg3(a1, a2, a3);
            dst[1 * stride + 2] = avg3(a2, a3, a4);
            dst[1 * stride + 3] = avg3(a3, a4, a5);
            dst[2 * stride + 0] = avg2(a1, a2);
            dst[2 * stride + 1] = avg2(a2, a3);
            dst[2 * stride + 2] = avg2(a3, a4);
            dst[2 * stride + 3] = avg2(a4, a5);
            dst[3 * stride + 0] = avg3(a1, a2, a3);
            dst[3 * stride + 1] = avg3(a2, a3, a4);
            dst[3 * stride + 2] = avg3(a3, a4, a5);
            dst[3 * stride + 3] = avg3(a4, a5, a6);
        },
        .HdPred => {
            dst[0 * stride + 0] = avg2(l0, tl);
            dst[0 * stride + 1] = avg3(l0, tl, a0);
            dst[0 * stride + 2] = avg3(tl, a0, a1);
            dst[0 * stride + 3] = avg3(a0, a1, a2);
            dst[1 * stride + 0] = avg2(l1, l0);
            dst[1 * stride + 1] = avg3(l1, l0, tl);
            dst[1 * stride + 2] = avg2(l0, tl);
            dst[1 * stride + 3] = avg3(l0, tl, a0);
            dst[2 * stride + 0] = avg2(l2, l1);
            dst[2 * stride + 1] = avg3(l2, l1, l0);
            dst[2 * stride + 2] = avg2(l1, l0);
            dst[2 * stride + 3] = avg3(l1, l0, tl);
            dst[3 * stride + 0] = avg2(l3, l2);
            dst[3 * stride + 1] = avg3(l3, l2, l1);
            dst[3 * stride + 2] = avg2(l2, l1);
            dst[3 * stride + 3] = avg3(l2, l1, l0);
        },
        .HuPred => {
            const h0 = avg2(l0, l1);
            const h1 = avg3(l0, l1, l2);
            const h2 = avg2(l1, l2);
            const h3 = avg3(l1, l2, l3);
            const h4 = avg2(l2, l3);
            const h5 = avg3(l2, l3, l3);
            dst[0 * stride + 0] = h0;
            dst[0 * stride + 1] = h1;
            dst[0 * stride + 2] = h2;
            dst[0 * stride + 3] = h3;
            dst[1 * stride + 0] = h2;
            dst[1 * stride + 1] = h3;
            dst[1 * stride + 2] = h4;
            dst[1 * stride + 3] = h5;
            dst[2 * stride + 0] = h4;
            dst[2 * stride + 1] = h5;
            dst[2 * stride + 2] = l3;
            dst[2 * stride + 3] = l3;
            dst[3 * stride + 0] = l3;
            dst[3 * stride + 1] = l3;
            dst[3 * stride + 2] = l3;
            dst[3 * stride + 3] = l3;
        },
    }
}

fn clampI8(v: i32): i32 {
    if (v < -128) return -128;
    if (v > 127) return 127;
    return v;
}

/// RFC 6386 Section 15.2 VP8 simple 4-tap deblocking loop filter along a single edge pixel pair.
pub fn vp8SimpleFilterEdge(p1: *u8, p0: *u8, q0: *u8, q1: *u8, limit: i32) {
    const a: i32 = @intCast(@abs(@as(i32, p0.*) - @as(i32, q0.*)));
    const b: i32 = @intCast(@abs(@as(i32, p1.*) - @as(i32, q1.*)));
    if (a * 2 + (b >> 1) > limit) return;

    const p1s = @as(i32, p1.*) - 128;
    const p0s = @as(i32, p0.*) - 128;
    const q0s = @as(i32, q0.*) - 128;
    const q1s = @as(i32, q1.*) - 128;

    const w = clampI8(clampI8(p1s - q1s) + 3 * (q0s - p0s));
    const f1 = clampI8(w + 4) >> 3;
    const f2 = clampI8(w + 3) >> 3;

    p0.* = clampU8(@as(i32, p0.*) + f2);
    q0.* = clampU8(@as(i32, q0.*) - f1);
}

/// Canonical Huffman symbol table for VP8L lossless WebP decoding.
pub struct Vp8lHuffmanCode {
    max_bits: u5 = 0,
    /// Flat lookup table indexed by LSB-first bit pattern (size = 1 << max_bits).
    symbols: []const u16 = EMPTY_U16,
    lengths: []const u8 = EMPTY_U8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.symbols.len > 0) unsafe { alloc.free(_.symbols); }
        if (_.lengths.len > 0) unsafe { alloc.free(_.lengths); }
    }

    /// Build a canonical LSB-first Huffman decoding table from `code_lengths` (RFC/WebP Lossless Spec).
    pub static fn build(alloc: std.mem.Allocator, code_lengths: []const u8): !Vp8lHuffmanCode {
        let max_len: u8 = 0;
        for (l of code_lengths) {
            if (l > max_len) max_len = l;
        }
        if (max_len == 0) {
            return .{ .max_bits = 0, .symbols = EMPTY_U16, .lengths = EMPTY_U8 };
        }
        if (max_len > 15) return JsPdfError.CorruptImageData;

        let count: [16]u32 = [0; 16];
        for (l of code_lengths) {
            if (l > 0) count[l] += 1;
        }

        let next_code: [16]u32 = [0; 16];
        let code: u32 = 0;
        let bits: usize = 1;
        while (bits <= max_len) {
            code = (code + count[bits - 1]) << 1;
            next_code[bits] = code;
            bits += 1;
        }

        const table_size: usize = @as(usize, 1) << @as(u6, @intCast(max_len));
        let symbols = try unsafe { alloc.alloc(u16, table_size) };
        errdefer { unsafe { alloc.free(symbols); } }
        let lengths = try unsafe { alloc.alloc(u8, table_size) };
        errdefer { unsafe { alloc.free(lengths); } }
        @memset(symbols, 0);
        @memset(lengths, 0);

        let sym: usize = 0;
        while (sym < code_lengths.len) {
            const l = code_lengths[sym];
            if (l > 0) {
                const c = next_code[l];
                next_code[l] += 1;
                // Reverse bits for LSB-first lookup
                let rev: usize = 0;
                let b: u5 = 0;
                while (b < l) {
                    rev = (rev << 1) | ((c >> b) & 1);
                    b += 1;
                }
                const step: usize = @as(usize, 1) << @as(u6, @intCast(l));
                let fill = rev;
                while (fill < table_size) {
                    symbols[fill] = @intCast(sym);
                    lengths[fill] = l;
                    fill += step;
                }
            }
            sym += 1;
        }

        return .{
            .max_bits = @intCast(max_len),
            .symbols = symbols,
            .lengths = lengths,
        };
    }

    /// Decode next symbol from `Vp8lBitReader`.
    pub fn decodeSymbol(reader: *Vp8lBitReader): !u16 {
        if (_.max_bits == 0) return 0;
        // Peek max_bits and consume actual code length
        const saved_pos = reader.byte_pos;
        const saved_buf = reader.bit_buf;
        const saved_cnt = reader.bit_count;

        const bits = reader.readBits(_.max_bits) catch blk: {
            reader.byte_pos = saved_pos;
            reader.bit_buf = saved_buf;
            reader.bit_count = saved_cnt;
            break :blk 0;
        };
        const sym = _.symbols[bits];
        const l = _.lengths[bits];
        if (l == 0) return JsPdfError.CorruptImageData;

        // Rewind and consume exact `l` bits
        reader.byte_pos = saved_pos;
        reader.bit_buf = saved_buf;
        reader.bit_count = saved_cnt;
        * = try reader.readBits(@intCast(l));
        return sym;
    }
}

const EMPTY_U16_ARR: [0]u16 = [];
const EMPTY_U16: []const u16 = &EMPTY_U16_ARR;
const EMPTY_U8_ARR: [0]u8 = [];
const EMPTY_U8: []const u8 = &EMPTY_U8_ARR;
