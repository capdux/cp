// Pure CP port of jsPDF 4.2.1 baseline JPEGEncoder (RGB -> YCbCr, FDCT, Quantization, ZigZag, Huffman, JFIF).
const std = @import("std");
import { JsPdfError } from "./types.cp";

/// Standard JPEG zigzag scan order (64 entries).
pub const JPEG_ZIGZAG: [64]u8 = [
    0,  1,  5,  6,  14, 15, 27, 28,
    2,  4,  7,  13, 16, 26, 29, 42,
    3,  8,  12, 17, 25, 30, 41, 43,
    9,  11, 18, 24, 31, 40, 44, 53,
    10, 19, 23, 32, 39, 45, 52, 54,
    20, 22, 33, 38, 46, 51, 55, 60,
    21, 34, 37, 47, 50, 56, 59, 61,
    35, 36, 48, 49, 57, 58, 62, 63,
];

/// Standard Annex K.1 luminance quantization table.
pub const STD_Y_QUANT_TABLE: [64]u8 = [
    16, 11, 10, 16, 24,  40,  51,  61,
    12, 12, 14, 19, 26,  58,  60,  55,
    14, 13, 16, 24, 40,  57,  69,  56,
    14, 17, 22, 29, 51,  87,  80,  62,
    18, 22, 37, 56, 68,  109, 103, 77,
    24, 35, 55, 64, 81,  104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101,
    72, 92, 95, 98, 112, 100, 103, 99,
];

/// Standard Annex K.2 chrominance quantization table.
pub const STD_UV_QUANT_TABLE: [64]u8 = [
    17, 18, 24, 47, 99, 99, 99, 99,
    18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99,
    47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
];

/// AAN FDCT scale factors.
const AAN_SCALE_FACTOR: [8]f64 = [
    1.0, 1.387039845, 1.306562965, 1.175875602,
    1.0, 0.785694958, 0.541196100, 0.275899379,
];

// Standard JPEG Huffman tables (Annex K.3)
const STD_DC_LUM_NRCODES: [16]u8 = [ 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0 ];
const STD_DC_LUM_VALUES: [12]u8 = [ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 ];
const STD_DC_CHR_NRCODES: [16]u8 = [ 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0 ];
const STD_DC_CHR_VALUES: [12]u8 = [ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 ];

const STD_AC_LUM_NRCODES: [16]u8 = [ 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D ];
const STD_AC_LUM_VALUES: [162]u8 = [
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12,
    0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
    0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08,
    0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0,
    0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16,
    0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
    0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
    0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79,
    0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98,
    0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
    0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6,
    0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5,
    0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4,
    0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA,
    0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
    0xF9, 0xFA,
];

const STD_AC_CHR_NRCODES: [16]u8 = [ 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77 ];
const STD_AC_CHR_VALUES: [162]u8 = [
    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21,
    0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
    0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
    0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0,
    0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34,
    0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
    0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38,
    0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
    0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
    0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
    0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78,
    0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96,
    0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5,
    0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4,
    0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3,
    0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2,
    0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
    0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9,
    0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
    0xF9, 0xFA,
];

/// Huffman code entry (bits + bit length).
pub struct HuffCode {
    code: u16 = 0,
    len: u8 = 0,
}

/// Pure CP Baseline JPEG Encoder (1:1 port of jsPDF `JPEGEncoder`).
pub struct JpegEncoder {
    y_table: [64]u8 = [0; 64],
    uv_table: [64]u8 = [0; 64],
    fdtbl_y: [64]f64 = [0.0; 64],
    fdtbl_uv: [64]f64 = [0.0; 64],
    ydc_ht: [256]HuffCode = [HuffCode{}; 256],
    uvdc_ht: [256]HuffCode = [HuffCode{}; 256],
    yac_ht: [256]HuffCode = [HuffCode{}; 256],
    uvac_ht: [256]HuffCode = [HuffCode{}; 256],
    bit_buf: u32 = 0,
    bit_pos: u8 = 0,

    pub static fn init(quality_in: u8): JpegEncoder {
        let enc = JpegEncoder{};
        enc.initQuantTables(quality_in);
        enc.computeHuffmanTable(&STD_DC_LUM_NRCODES, &STD_DC_LUM_VALUES, &enc.ydc_ht);
        enc.computeHuffmanTable(&STD_DC_CHR_NRCODES, &STD_DC_CHR_VALUES, &enc.uvdc_ht);
        enc.computeHuffmanTable(&STD_AC_LUM_NRCODES, &STD_AC_LUM_VALUES, &enc.yac_ht);
        enc.computeHuffmanTable(&STD_AC_CHR_NRCODES, &STD_AC_CHR_VALUES, &enc.uvac_ht);
        return enc;
    }

    fn initQuantTables(*_, quality_in: u8) {
        const q: i32 = if (quality_in < 1) 1 else if (quality_in > 100) 100 else @as(i32, quality_in);
        const sf: i32 = if (q < 50) @divTrunc(5000, q) else 200 - q * 2;
        let i: usize = 0;
        while (i < 64) {
            let yv = @divTrunc(@as(i32, STD_Y_QUANT_TABLE[i]) * sf + 50, 100);
            if (yv < 1) yv = 1;
            if (yv > 255) yv = 255;
            _.y_table[JPEG_ZIGZAG[i]] = @intCast(yv);

            let uvv = @divTrunc(@as(i32, STD_UV_QUANT_TABLE[i]) * sf + 50, 100);
            if (uvv < 1) uvv = 1;
            if (uvv > 255) uvv = 255;
            _.uv_table[JPEG_ZIGZAG[i]] = @intCast(uvv);
            i += 1;
        }
        let row: usize = 0;
        let k: usize = 0;
        while (row < 8) {
            let col: usize = 0;
            while (col < 8) {
                const factor = AAN_SCALE_FACTOR[row] * AAN_SCALE_FACTOR[col] * 8.0;
                _.fdtbl_y[k] = 1.0 / (@as(f64, @floatFromInt(_.y_table[JPEG_ZIGZAG[k]])) * factor);
                _.fdtbl_uv[k] = 1.0 / (@as(f64, @floatFromInt(_.uv_table[JPEG_ZIGZAG[k]])) * factor);
                k += 1;
                col += 1;
            }
            row += 1;
        }
    }

    fn computeHuffmanTable(nrcodes: []const u8, values: []const u8, out_table: *[256]HuffCode) {
        let code_val: u16 = 0;
        let pos_in_val: usize = 0;
        let bits: usize = 0;
        while (bits < 16) {
            let count: usize = 0;
            while (count < nrcodes[bits]) {
                if (pos_in_val < values.len) {
                    const sym = values[pos_in_val];
                    out_table[sym] = .{ .code = code_val, .len = @intCast(bits + 1) };
                    pos_in_val += 1;
                }
                code_val += 1;
                count += 1;
            }
            code_val <<= 1;
            bits += 1;
        }
    }

    fn writeBits(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), code: u16, length: u8): !void {
        if (length == 0) return;
        let remaining = length;
        while (remaining > 0) {
            const bit: u32 = (@as(u32, code) >> @as(u5, @intCast(remaining - 1))) & 1;
            _.bit_buf = (_.bit_buf << 1) | bit;
            _.bit_pos += 1;
            remaining -= 1;
            if (_.bit_pos == 8) {
                const byte: u8 = @truncate(_.bit_buf & 0xFF);
                try out.append(alloc, byte);
                if (byte == 0xFF) try out.append(alloc, 0x00); // JPEG byte stuffing
                _.bit_buf = 0;
                _.bit_pos = 0;
            }
        }
    }

    fn flushBits(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.bit_pos > 0) {
            const pad_bits = 8 - _.bit_pos;
            const ones: u16 = (@as(u16, 1) << @as(u4, @intCast(pad_bits))) - 1;
            try _.writeBits(alloc, out, ones, pad_bits);
        }
    }

    fn writeU16BE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u16): !void {
        try out.append(alloc, @truncate((v >> 8) & 0xFF));
        try out.append(alloc, @truncate(v & 0xFF));
    }

    fn encodeNumber(val: i32): [2]u16 {
        let abs_v: u32 = @intCast(if (val < 0) -val else val);
        let cat: u16 = 0;
        let tmp = abs_v;
        while (tmp > 0) {
            cat += 1;
            tmp >>= 1;
        }
        const bits: u16 = if (val >= 0) @intCast(abs_v) else @intCast(((@as(u32, 1) << @as(u5, @intCast(cat))) - 1) - abs_v);
        return .{ bits, cat };
    }

    /// AAN Forward 2D DCT + quantization on an 8x8 block.
    fn fdctQuant(block: *[64]f64, fdtbl: *const [64]f64, out_du: *[64]i32) {
        // Pass 1: rows
        let row: usize = 0;
        while (row < 8) {
            const off = row * 8;
            const tmp0 = block[off + 0] + block[off + 7];
            const tmp7 = block[off + 0] - block[off + 7];
            const tmp1 = block[off + 1] + block[off + 6];
            const tmp6 = block[off + 1] - block[off + 6];
            const tmp2 = block[off + 2] + block[off + 5];
            const tmp5 = block[off + 2] - block[off + 5];
            const tmp3 = block[off + 3] + block[off + 4];
            const tmp4 = block[off + 3] - block[off + 4];

            const tmp10 = tmp0 + tmp3;
            const tmp13 = tmp0 - tmp3;
            const tmp11 = tmp1 + tmp2;
            const tmp12 = tmp1 - tmp2;

            block[off + 0] = tmp10 + tmp11;
            block[off + 4] = tmp10 - tmp11;

            const z1 = (tmp12 + tmp13) * 0.707106781;
            block[off + 2] = tmp13 + z1;
            block[off + 6] = tmp13 - z1;

            const tmp10b = tmp4 + tmp5;
            const tmp11b = tmp5 + tmp6;
            const tmp12b = tmp6 + tmp7;
            const z5 = (tmp10b - tmp12b) * 0.382683433;
            const z2 = 0.541196100 * tmp10b + z5;
            const z4 = 1.306562965 * tmp12b + z5;
            const z3 = tmp11b * 0.707106781;
            const z11 = tmp7 + z3;
            const z13 = tmp7 - z3;

            block[off + 5] = z13 + z2;
            block[off + 3] = z13 - z2;
            block[off + 1] = z11 + z4;
            block[off + 7] = z11 - z4;
            row += 1;
        }

        // Pass 2: columns
        let col: usize = 0;
        while (col < 8) {
            const tmp0 = block[col + 0] + block[col + 56];
            const tmp7 = block[col + 0] - block[col + 56];
            const tmp1 = block[col + 8] + block[col + 48];
            const tmp6 = block[col + 8] - block[col + 48];
            const tmp2 = block[col + 16] + block[col + 40];
            const tmp5 = block[col + 16] - block[col + 40];
            const tmp3 = block[col + 24] + block[col + 32];
            const tmp4 = block[col + 24] - block[col + 32];

            const tmp10 = tmp0 + tmp3;
            const tmp13 = tmp0 - tmp3;
            const tmp11 = tmp1 + tmp2;
            const tmp12 = tmp1 - tmp2;

            block[col + 0] = tmp10 + tmp11;
            block[col + 32] = tmp10 - tmp11;

            const z1 = (tmp12 + tmp13) * 0.707106781;
            block[col + 16] = tmp13 + z1;
            block[col + 48] = tmp13 - z1;

            const tmp10b = tmp4 + tmp5;
            const tmp11b = tmp5 + tmp6;
            const tmp12b = tmp6 + tmp7;
            const z5 = (tmp10b - tmp12b) * 0.382683433;
            const z2 = 0.541196100 * tmp10b + z5;
            const z4 = 1.306562965 * tmp12b + z5;
            const z3 = tmp11b * 0.707106781;
            const z11 = tmp7 + z3;
            const z13 = tmp7 - z3;

            block[col + 40] = z13 + z2;
            block[col + 24] = z13 - z2;
            block[col + 8] = z11 + z4;
            block[col + 56] = z11 - z4;
            col += 1;
        }

        // Quantize and reorder into zigzag
        let i: usize = 0;
        while (i < 64) {
            const val = block[i] * fdtbl[i];
            const rounded: i32 = @intFromFloat(if (val >= 0.0) val + 0.5 else val - 0.5);
            out_du[JPEG_ZIGZAG[i]] = rounded;
            i += 1;
        }
    }

    fn processDU(
        *_,
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        block: *[64]f64,
        fdtbl: *const [64]f64,
        prev_dc: i32,
        dc_ht: *const [256]HuffCode,
        ac_ht: *const [256]HuffCode,
    ): !i32 {
        let du: [64]i32 = [0; 64];
        fdctQuant(block, fdtbl, &du);

        // Encode DC difference
        const diff = du[0] - prev_dc;
        if (diff == 0) {
            try _.writeBits(alloc, out, dc_ht[0].code, dc_ht[0].len);
        } else {
            const enc_num = encodeNumber(diff);
            const cat: u8 = @intCast(enc_num[1]);
            try _.writeBits(alloc, out, dc_ht[cat].code, dc_ht[cat].len);
            try _.writeBits(alloc, out, enc_num[0], cat);
        }

        // Encode AC coefficients
        let end0: usize = 63;
        while (end0 > 0 and du[end0] == 0) {
            end0 -= 1;
        }
        if (end0 == 0) {
            try _.writeBits(alloc, out, ac_ht[0x00].code, ac_ht[0x00].len); // EOB
            return du[0];
        }

        let i: usize = 1;
        while (i <= end0) {
            const start = i;
            while (du[i] == 0 and i <= end0) {
                i += 1;
            }
            let nrzeroes = i - start;
            while (nrzeroes >= 16) {
                try _.writeBits(alloc, out, ac_ht[0xF0].code, ac_ht[0xF0].len); // ZRL
                nrzeroes -= 16;
            }
            const enc_num = encodeNumber(du[i]);
            const cat: u8 = @intCast(enc_num[1]);
            const sym: u8 = @intCast((nrzeroes << 4) | cat);
            try _.writeBits(alloc, out, ac_ht[sym].code, ac_ht[sym].len);
            try _.writeBits(alloc, out, enc_num[0], cat);
            i += 1;
        }
        if (end0 != 63) {
            try _.writeBits(alloc, out, ac_ht[0x00].code, ac_ht[0x00].len); // EOB
        }
        return du[0];
    }

    /// Encode raw RGB (3 bytes/pixel) or RGBA (4 bytes/pixel) pixel buffer into a complete JFIF JPEG binary.
    pub fn encodeRgb(
        *_,
        alloc: std.mem.Allocator,
        pixels: []const u8,
        width: u32,
        height: u32,
        bytes_per_pixel: u8,
    ): ![]u8 {
        if (width == 0 or height == 0 or (bytes_per_pixel != 3 and bytes_per_pixel != 4)) {
            return JsPdfError.InvalidImage;
        }
        const expected_len = @as(usize, width) * @as(usize, height) * @as(usize, bytes_per_pixel);
        if (pixels.len < expected_len) return JsPdfError.CorruptImageData;

        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        _.bit_buf = 0;
        _.bit_pos = 0;

        // SOI + APP0 (JFIF)
        try writeU16BE(alloc, &out, 0xFFD8);
        try writeU16BE(alloc, &out, 0xFFE0);
        try writeU16BE(alloc, &out, 16);
        try out.appendSlice(alloc, "JFIF\x00");
        try out.appendSlice(alloc, "\x01\x01\x00\x00\x01\x00\x01\x00\x00");

        // DQT (Y & UV)
        try writeU16BE(alloc, &out, 0xFFDB);
        try writeU16BE(alloc, &out, 132);
        try out.append(alloc, 0);
        try out.appendSlice(alloc, &_.y_table);
        try out.append(alloc, 1);
        try out.appendSlice(alloc, &_.uv_table);

        // SOF0 (Baseline DCT)
        try writeU16BE(alloc, &out, 0xFFC0);
        try writeU16BE(alloc, &out, 17);
        try out.append(alloc, 8);
        try writeU16BE(alloc, &out, @intCast(height));
        try writeU16BE(alloc, &out, @intCast(width));
        try out.append(alloc, 3);
        try out.appendSlice(alloc, "\x01\x11\x00\x02\x11\x01\x03\x11\x01");

        // DHT (Y DC, Y AC, UV DC, UV AC)
        try writeU16BE(alloc, &out, 0xFFC4);
        const dht_len: u16 = 2 + (1 + 16 + 12) + (1 + 16 + 162) + (1 + 16 + 12) + (1 + 16 + 162);
        try writeU16BE(alloc, &out, dht_len);
        try out.append(alloc, 0x00);
        try out.appendSlice(alloc, &STD_DC_LUM_NRCODES);
        try out.appendSlice(alloc, &STD_DC_LUM_VALUES);
        try out.append(alloc, 0x10);
        try out.appendSlice(alloc, &STD_AC_LUM_NRCODES);
        try out.appendSlice(alloc, &STD_AC_LUM_VALUES);
        try out.append(alloc, 0x01);
        try out.appendSlice(alloc, &STD_DC_CHR_NRCODES);
        try out.appendSlice(alloc, &STD_DC_CHR_VALUES);
        try out.append(alloc, 0x11);
        try out.appendSlice(alloc, &STD_AC_CHR_NRCODES);
        try out.appendSlice(alloc, &STD_AC_CHR_VALUES);

        // SOS
        try writeU16BE(alloc, &out, 0xFFDA);
        try writeU16BE(alloc, &out, 12);
        try out.append(alloc, 3);
        try out.appendSlice(alloc, "\x01\x00\x02\x11\x03\x11\x00\x3f\x00");

        // Encode 8x8 MCUs
        let dcy: i32 = 0;
        let dcu: i32 = 0;
        let dcv: i32 = 0;
        let ydu: [64]f64 = [0.0; 64];
        let udu: [64]f64 = [0.0; 64];
        let vdu: [64]f64 = [0.0; 64];

        let ypos: usize = 0;
        while (ypos < height) {
            let xpos: usize = 0;
            while (xpos < width) {
                let row: usize = 0;
                while (row < 8) {
                    const py = @min(ypos + row, height - 1);
                    let col: usize = 0;
                    while (col < 8) {
                        const px = @min(xpos + col, width - 1);
                        const p_off = (py * width + px) * bytes_per_pixel;
                        const r: f64 = @floatFromInt(pixels[p_off]);
                        const g: f64 = @floatFromInt(pixels[p_off + 1]);
                        const b: f64 = @floatFromInt(pixels[p_off + 2]);
                        const idx = row * 8 + col;
                        ydu[idx] = 0.299 * r + 0.587 * g + 0.114 * b - 128.0;
                        udu[idx] = -0.16874 * r - 0.33126 * g + 0.5 * b;
                        vdu[idx] = 0.5 * r - 0.41869 * g - 0.08131 * b;
                        col += 1;
                    }
                    row += 1;
                }
                dcy = try _.processDU(alloc, &out, &ydu, &_.fdtbl_y, dcy, &_.ydc_ht, &_.yac_ht);
                dcu = try _.processDU(alloc, &out, &udu, &_.fdtbl_uv, dcu, &_.uvdc_ht, &_.uvac_ht);
                dcv = try _.processDU(alloc, &out, &vdu, &_.fdtbl_uv, dcv, &_.uvdc_ht, &_.uvac_ht);
                xpos += 8;
            }
            ypos += 8;
        }

        try _.flushBits(alloc, &out);
        try writeU16BE(alloc, &out, 0xFFD9); // EOI
        return out.toOwnedSlice(alloc);
    }
}
