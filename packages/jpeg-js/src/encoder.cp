// Baseline JFIF JPEG encoder: quantization tables, Annex K Huffman coding, bit writer, and 8x8 MCU loop.
const std = @import("std");
import {
    JpegError,
    RawImageData,
    EncodedJpeg,
    MARKER_SOI,
    MARKER_EOI,
    MARKER_SOF0,
    MARKER_DHT,
    MARKER_DQT,
    MARKER_SOS,
    MARKER_APP0,
    MARKER_COM,
    ZIGZAG,
    STD_LUMINANCE_QUANT,
    STD_CHROMINANCE_QUANT,
    STD_DC_LUMINANCE_BITS,
    STD_DC_LUMINANCE_VALUES,
    STD_DC_CHROMINANCE_BITS,
    STD_DC_CHROMINANCE_VALUES,
    STD_AC_LUMINANCE_BITS,
    STD_AC_LUMINANCE_VALUES,
    STD_AC_CHROMINANCE_BITS,
    STD_AC_CHROMINANCE_VALUES,
    scaleQuantTable,
} from "./tables.cp";
import { fdct8x8, quantizeZigzag, rgbToYCbCr } from "./dct.cp";

pub struct HuffCode {
    code: u16 = 0,
    length: u8 = 0,
}

pub struct HuffEncodeTable {
    codes: [256]HuffCode = undefined,

    pub static fn build(bits: *const [16]u8, values: []const u8): HuffEncodeTable {
        let tbl = HuffEncodeTable{};
        for (i of 0..256) {
            tbl.codes[i] = HuffCode{ .code = 0, .length = 0 };
        }
        let code: u32 = 0;
        let val_idx: usize = 0;
        for (len_idx of 0..16) {
            const count = bits[len_idx];
            const bit_len: u8 = @intCast(len_idx + 1);
            for (j of 0..count) {
                * = j;
                if (val_idx < values.len) {
                    const sym = values[val_idx];
                    tbl.codes[sym] = HuffCode{
                        .code = @intCast(code),
                        .length = bit_len,
                    };
                    val_idx += 1;
                }
                code += 1;
            }
            code <<= 1;
        }
        return tbl;
    }
}

/// Bit-level JPEG entropy writer with automatic 0xFF -> 0xFF 0x00 byte stuffing.
pub struct JpegBitWriter {
    allocator: std.mem.Allocator,
    out: std.ArrayListUnmanaged(u8) = .empty,
    bit_buf: u32 = 0,
    bit_count: u8 = 0,

    pub static fn init(allocator: std.mem.Allocator): JpegBitWriter {
        return JpegBitWriter{
            .allocator = allocator,
            .out = .empty,
            .bit_buf = 0,
            .bit_count = 0,
        };
    }

    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
    }

    pub fn writeByte(*_, b: u8): !void {
        try _.out.append(_.allocator, b);
    }

    pub fn writeU16BE(*_, v: u16): !void {
        try _.out.append(_.allocator, @intCast((v >> 8) & 0xFF));
        try _.out.append(_.allocator, @intCast(v & 0xFF));
    }

    pub fn writeMarker(*_, marker: u8): !void {
        try _.writeByte(0xFF);
        try _.writeByte(marker);
    }

    pub fn writeBits(*_, value: u16, length: u8): !void {
        if (length == 0) return;
        let remaining = length;
        while (remaining > 0) {
            remaining -= 1;
            const bit: u32 = (@as(u32, value) >> @as(u5, @intCast(remaining))) & 1;
            _.bit_buf = (_.bit_buf << 1) | bit;
            _.bit_count += 1;
            if (_.bit_count == 8) {
                const byte: u8 = @intCast(_.bit_buf & 0xFF);
                try _.out.append(_.allocator, byte);
                if (byte == 0xFF) {
                    try _.out.append(_.allocator, 0x00);
                }
                _.bit_buf = 0;
                _.bit_count = 0;
            }
        }
    }

    pub fn flushBits(*_): !void {
        if (_.bit_count > 0) {
            const pad: u8 = @as(u8, 8) - _.bit_count;
            const pad_bits: u16 = (@as(u16, 1) << @as(u4, @intCast(pad))) - 1;
            try _.writeBits(pad_bits, pad);
        }
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.out.toOwnedSlice(_.allocator);
    }
}

/// Compute JPEG magnitude category (0..11) and bit representation for a signed coefficient.
fn encodeCategoryAndBits(val: i32): struct { cat: u8, bits: u16 } {
    if (val == 0) return .{ .cat = 0, .bits = 0 };
    let abs_v: u32 = if (val < 0) @intCast(-val) else @intCast(val);
    let cat: u8 = 0;
    let tmp = abs_v;
    while (tmp > 0) {
        cat += 1;
        tmp >>= 1;
    }
    const bits: u16 = if (val > 0)
        @intCast(abs_v)
    else
        @intCast(((@as(u32, 1) << @as(u5, @intCast(cat))) - 1) - abs_v);
    return .{ .cat = cat, .bits = bits };
}

pub struct JpegEncoder {
    allocator: std.mem.Allocator,
    quality: u8,
    y_quant: [64]u8,
    uv_quant: [64]u8,
    y_dc_huff: HuffEncodeTable,
    y_ac_huff: HuffEncodeTable,
    uv_dc_huff: HuffEncodeTable,
    uv_ac_huff: HuffEncodeTable,

    pub static fn init(allocator: std.mem.Allocator, quality: u8): JpegEncoder {
        return JpegEncoder{
            .allocator = allocator,
            .quality = quality,
            .y_quant = scaleQuantTable(&STD_LUMINANCE_QUANT, quality),
            .uv_quant = scaleQuantTable(&STD_CHROMINANCE_QUANT, quality),
            .y_dc_huff = HuffEncodeTable.build(&STD_DC_LUMINANCE_BITS, &STD_DC_LUMINANCE_VALUES),
            .y_ac_huff = HuffEncodeTable.build(&STD_AC_LUMINANCE_BITS, &STD_AC_LUMINANCE_VALUES),
            .uv_dc_huff = HuffEncodeTable.build(&STD_DC_CHROMINANCE_BITS, &STD_DC_CHROMINANCE_VALUES),
            .uv_ac_huff = HuffEncodeTable.build(&STD_AC_CHROMINANCE_BITS, &STD_AC_CHROMINANCE_VALUES),
        };
    }

    static fn writeAPP0(bw: *JpegBitWriter): !void {
        try bw.writeMarker(MARKER_APP0);
        try bw.writeU16BE(16);
        try bw.writeByte('J');
        try bw.writeByte('F');
        try bw.writeByte('I');
        try bw.writeByte('F');
        try bw.writeByte(0x00);
        try bw.writeByte(0x01); // version major
        try bw.writeByte(0x01); // version minor
        try bw.writeByte(0x00); // units: aspect ratio
        try bw.writeU16BE(1); // Xdensity
        try bw.writeU16BE(1); // Ydensity
        try bw.writeByte(0); // Xthumbnail
        try bw.writeByte(0); // Ythumbnail
    }

    static fn writeCOM(bw: *JpegBitWriter, comment: []const u8): !void {
        const clamped_len: usize = @min(comment.len, 65533);
        try bw.writeMarker(MARKER_COM);
        try bw.writeU16BE(@intCast(clamped_len + 2));
        for (i of 0..clamped_len) {
            try bw.writeByte(comment[i]);
        }
    }

    fn writeDQT(bw: *JpegBitWriter): !void {
        try bw.writeMarker(MARKER_DQT);
        try bw.writeU16BE(132); // 2 + 2*(1 + 64)
        // Table 0: Luminance (8-bit precision)
        try bw.writeByte(0x00);
        for (k of 0..64) {
            try bw.writeByte(_.y_quant[ZIGZAG[k]]);
        }
        // Table 1: Chrominance (8-bit precision)
        try bw.writeByte(0x01);
        for (k of 0..64) {
            try bw.writeByte(_.uv_quant[ZIGZAG[k]]);
        }
    }

    static fn writeSOF0(bw: *JpegBitWriter, width: u32, height: u32): !void {
        try bw.writeMarker(MARKER_SOF0);
        try bw.writeU16BE(17); // 8 + 3*3
        try bw.writeByte(8); // 8-bit sample precision
        try bw.writeU16BE(@intCast(height));
        try bw.writeU16BE(@intCast(width));
        try bw.writeByte(3); // 3 components: Y, Cb, Cr
        // Component 1 (Y): 1x1 sampling, quant table 0
        try bw.writeByte(1);
        try bw.writeByte(0x11);
        try bw.writeByte(0);
        // Component 2 (Cb): 1x1 sampling, quant table 1
        try bw.writeByte(2);
        try bw.writeByte(0x11);
        try bw.writeByte(1);
        // Component 3 (Cr): 1x1 sampling, quant table 1
        try bw.writeByte(3);
        try bw.writeByte(0x11);
        try bw.writeByte(1);
    }

    static fn writeSingleDHT(bw: *JpegBitWriter, tc_th: u8, bits: *const [16]u8, values: []const u8): !void {
        try bw.writeMarker(MARKER_DHT);
        try bw.writeU16BE(@intCast(2 + 1 + 16 + values.len));
        try bw.writeByte(tc_th);
        for (i of 0..16) {
            try bw.writeByte(bits[i]);
        }
        for (v of values) {
            try bw.writeByte(v);
        }
    }

    static fn writeDHTs(bw: *JpegBitWriter): !void {
        try JpegEncoder.writeSingleDHT(bw, 0x00, &STD_DC_LUMINANCE_BITS, &STD_DC_LUMINANCE_VALUES);
        try JpegEncoder.writeSingleDHT(bw, 0x10, &STD_AC_LUMINANCE_BITS, &STD_AC_LUMINANCE_VALUES);
        try JpegEncoder.writeSingleDHT(bw, 0x01, &STD_DC_CHROMINANCE_BITS, &STD_DC_CHROMINANCE_VALUES);
        try JpegEncoder.writeSingleDHT(bw, 0x11, &STD_AC_CHROMINANCE_BITS, &STD_AC_CHROMINANCE_VALUES);
    }

    static fn writeSOS(bw: *JpegBitWriter): !void {
        try bw.writeMarker(MARKER_SOS);
        try bw.writeU16BE(12); // 6 + 2*3
        try bw.writeByte(3); // 3 components
        try bw.writeByte(1);
        try bw.writeByte(0x00); // Y: DC 0, AC 0
        try bw.writeByte(2);
        try bw.writeByte(0x11); // Cb: DC 1, AC 1
        try bw.writeByte(3);
        try bw.writeByte(0x11); // Cr: DC 1, AC 1
        try bw.writeByte(0x00); // Ss
        try bw.writeByte(0x3F); // Se
        try bw.writeByte(0x00); // Ah/Al
    }

    static fn encodeBlock(
        bw: *JpegBitWriter,
        block: *const [64]f32,
        quant: *const [64]u8,
        prev_dc: i32,
        dc_huff: *const HuffEncodeTable,
        ac_huff: *const HuffEncodeTable,
    ): !i32 {
        const dct = fdct8x8(block);
        const zz = quantizeZigzag(&dct, quant);

        // Encode DC delta
        const dc_diff = zz[0] - prev_dc;
        const dc_enc = encodeCategoryAndBits(dc_diff);
        const dc_sym = dc_huff.codes[dc_enc.cat];
        try bw.writeBits(dc_sym.code, dc_sym.length);
        if (dc_enc.cat > 0) {
            try bw.writeBits(dc_enc.bits, dc_enc.cat);
        }

        // Encode AC coefficients with zero run-length encoding
        let end_pos: usize = 63;
        while (end_pos > 0 and zz[end_pos] == 0) {
            end_pos -= 1;
        }
        if (end_pos == 0) {
            const eob = ac_huff.codes[0x00];
            try bw.writeBits(eob.code, eob.length);
            return zz[0];
        }

        let i: usize = 1;
        while (i <= end_pos) {
            let zero_run: u8 = 0;
            while (i <= end_pos and zz[i] == 0) {
                zero_run += 1;
                i += 1;
                if (zero_run == 16) {
                    const zrl = ac_huff.codes[0xF0];
                    try bw.writeBits(zrl.code, zrl.length);
                    zero_run = 0;
                }
            }
            if (i <= end_pos) {
                const ac_enc = encodeCategoryAndBits(zz[i]);
                const rle_sym: u8 = (zero_run << 4) | ac_enc.cat;
                const h = ac_huff.codes[rle_sym];
                try bw.writeBits(h.code, h.length);
                try bw.writeBits(ac_enc.bits, ac_enc.cat);
                i += 1;
            }
        }

        if (end_pos < 63) {
            const eob = ac_huff.codes[0x00];
            try bw.writeBits(eob.code, eob.length);
        }

        return zz[0];
    }

    /// Encode raw RGBA image data (4 bytes per pixel) into a baseline JFIF JPEG buffer.
    pub fn encodeImage(img: RawImageData): !EncodedJpeg {
        if (img.width == 0 or img.height == 0 or img.width > 65535 or img.height > 65535) {
            return JpegError.InvalidDimensions;
        }
        const expected_bytes: usize = @as(usize, img.width) * @as(usize, img.height) * 4;
        if (img.data.len < expected_bytes) {
            return JpegError.InvalidPixelBuffer;
        }

        let bw = JpegBitWriter.init(_.allocator);
        errdefer bw.deinit();

        try bw.writeMarker(MARKER_SOI);
        try JpegEncoder.writeAPP0(&bw);
        for (comment of img.comments) {
            try JpegEncoder.writeCOM(&bw, comment);
        }
        try _.writeDQT(&bw);
        try JpegEncoder.writeSOF0(&bw, img.width, img.height);
        try JpegEncoder.writeDHTs(&bw);
        try JpegEncoder.writeSOS(&bw);

        let dc_y: i32 = 0;
        let dc_cb: i32 = 0;
        let dc_cr: i32 = 0;

        let y_block: [64]f32 = undefined;
        let cb_block: [64]f32 = undefined;
        let cr_block: [64]f32 = undefined;

        const w: usize = img.width;
        const h: usize = img.height;

        let by: usize = 0;
        while (by < h) {
            let bx: usize = 0;
            while (bx < w) {
                for (py of 0..8) {
                    const sy = @min(by + @as(usize, @intCast(py)), h - 1);
                    for (px of 0..8) {
                        const sx = @min(bx + @as(usize, @intCast(px)), w - 1);
                        const idx = (sy * w + sx) * 4;
                        const ycc = rgbToYCbCr(img.data[idx], img.data[idx + 1], img.data[idx + 2]);
                        const bi = @as(usize, @intCast(py)) * 8 + @as(usize, @intCast(px));
                        y_block[bi] = ycc.y;
                        cb_block[bi] = ycc.cb;
                        cr_block[bi] = ycc.cr;
                    }
                }

                dc_y = try JpegEncoder.encodeBlock(&bw, &y_block, &_.y_quant, dc_y, &_.y_dc_huff, &_.y_ac_huff);
                dc_cb = try JpegEncoder.encodeBlock(&bw, &cb_block, &_.uv_quant, dc_cb, &_.uv_dc_huff, &_.uv_ac_huff);
                dc_cr = try JpegEncoder.encodeBlock(&bw, &cr_block, &_.uv_quant, dc_cr, &_.uv_dc_huff, &_.uv_ac_huff);

                bx += 8;
            }
            by += 8;
        }

        try bw.flushBits();
        try bw.writeMarker(MARKER_EOI);

        return EncodedJpeg{
            .width = img.width,
            .height = img.height,
            .data = try bw.toOwnedSlice(),
            .allocator = _.allocator,
        };
    }
}

/// Top-level `encode(imgData, quality)` matching jpeg-js.
pub fn encode(allocator: std.mem.Allocator, img: RawImageData, quality: u8): !EncodedJpeg {
    const enc = JpegEncoder.init(allocator, quality);
    return enc.encodeImage(img);
}
