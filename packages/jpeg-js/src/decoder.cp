// Baseline JPEG decoder: marker parser, Huffman decoder, bit reader with byte unstuffing,
// subsampled MCU reconstruction (4:4:4, 4:2:2, 4:2:0, grayscale), IDCT, and RGBA/RGB output.
const std = @import("std");
import {
    JpegError,
    DecodeOptions,
    DecodedImage,
    MARKER_SOI,
    MARKER_EOI,
    MARKER_SOF0,
    MARKER_SOF1,
    MARKER_SOF2,
    MARKER_DHT,
    MARKER_DQT,
    MARKER_DRI,
    MARKER_SOS,
    MARKER_APP0,
    MARKER_APP1,
    MARKER_APP14,
    MARKER_COM,
    MARKER_RST0,
    MARKER_RST7,
} from "./tables.cp";
import { dequantizeNatural, idct8x8, ycbcrToRgb, cmykToRgb } from "./dct.cp";

pub struct HuffDecodeTable {
    defined: bool = false,
    min_code: [17]i32 = undefined,
    max_code: [17]i32 = undefined,
    val_ptr: [17]usize = undefined,
    values: [256]u8 = undefined,
    num_values: usize = 0,

    pub static fn initEmpty(): HuffDecodeTable {
        let t = HuffDecodeTable{ .defined = false, .num_values = 0 };
        for (i of 0..17) {
            t.min_code[i] = 0;
            t.max_code[i] = -1;
            t.val_ptr[i] = 0;
        }
        for (i of 0..256) {
            t.values[i] = 0;
        }
        return t;
    }

    pub fn build(*_, counts: *const [16]u8, syms: []const u8): !void {
        if (syms.len > 256) return JpegError.InvalidHuffmanTable;
        _.defined = true;
        _.num_values = syms.len;
        for (i of 0..syms.len) {
            _.values[i] = syms[i];
        }
        let code: i32 = 0;
        let idx: usize = 0;
        for (len of 1..17) {
            const c: usize = counts[len - 1];
            if (c == 0) {
                _.min_code[len] = 0;
                _.max_code[len] = -1;
                _.val_ptr[len] = idx;
            } else {
                _.val_ptr[len] = idx;
                _.min_code[len] = code;
                _.max_code[len] = code + @as(i32, @intCast(c)) - 1;
                code += @as(i32, @intCast(c));
                idx += c;
            }
            code <<= 1;
        }
    }
}

pub struct FrameComponent {
    id: u8 = 0,
    h_samp: u8 = 1,
    v_samp: u8 = 1,
    quant_id: u8 = 0,
    dc_table_id: u8 = 0,
    ac_table_id: u8 = 0,
    pred: i32 = 0,
    blocks_per_line: usize = 0,
    blocks_per_col: usize = 0,
    pixels: []u8 = &.{},
}

/// Bit reader over JPEG entropy-coded scan segment with 0xFF00 byte unstuffing.
pub struct JpegBitReader {
    data: []const u8,
    pos: usize,
    bit_buf: u32 = 0,
    bit_count: u8 = 0,
    hit_marker: u8 = 0,

    pub static fn init(data: []const u8, start_pos: usize): JpegBitReader {
        return JpegBitReader{
            .data = data,
            .pos = start_pos,
            .bit_buf = 0,
            .bit_count = 0,
            .hit_marker = 0,
        };
    }

    pub fn resetBits(*_) {
        _.bit_buf = 0;
        _.bit_count = 0;
        _.hit_marker = 0;
    }

    fn nextByte(*_): !u8 {
        if (_.pos >= _.data.len) return JpegError.UnexpectedEof;
        const b = _.data[_.pos];
        _.pos += 1;
        if (b == 0xFF) {
            if (_.pos >= _.data.len) return 0xFF;
            const next = _.data[_.pos];
            if (next == 0x00) {
                _.pos += 1;
                return 0xFF;
            }
            // Marker encountered in entropy stream (e.g. RST or EOI)
            _.hit_marker = next;
            _.pos += 1;
            return 0;
        }
        return b;
    }

    pub fn readBit(*_): !u1 {
        if (_.bit_count == 0) {
            const b = try _.nextByte();
            _.bit_buf = b;
            _.bit_count = 8;
        }
        _.bit_count -= 1;
        return @intCast((_.bit_buf >> @as(u5, @intCast(_.bit_count))) & 1);
    }

    pub fn readBits(*_, count: u8): !u16 {
        let v: u16 = 0;
        for (i of 0..count) {
            * = i;
            const bit = try _.readBit();
            v = (v << 1) | @as(u16, bit);
        }
        return v;
    }

    pub fn decodeHuffman(*_, tbl: *const HuffDecodeTable): !u8 {
        if (!tbl.defined) return JpegError.InvalidHuffmanTable;
        let code: i32 = 0;
        for (len of 1..17) {
            const bit = try _.readBit();
            code = (code << 1) | @as(i32, bit);
            if (code <= tbl.max_code[len]) {
                const offset: usize = @intCast(code - tbl.min_code[len]);
                const sym_idx = tbl.val_ptr[len] + offset;
                if (sym_idx >= tbl.num_values) return JpegError.CorruptBitstream;
                return tbl.values[sym_idx];
            }
        }
        return JpegError.CorruptBitstream;
    }

    /// Receive and sign-extend `size` bits per JPEG Annex F.2.2.1.
    pub fn receiveExtend(*_, size: u8): !i32 {
        if (size == 0) return 0;
        const raw: i32 = @intCast(try _.readBits(size));
        const threshold: i32 = @as(i32, 1) << @as(u5, @intCast(size - 1));
        if (raw < threshold) {
            return raw - ((@as(i32, 1) << @as(u5, @intCast(size))) - 1);
        }
        return raw;
    }
}

fn readU16BE(data: []const u8, pos: usize): !u16 {
    if (pos + 2 > data.len) return JpegError.UnexpectedEof;
    return (@as(u16, data[pos]) << 8) | @as(u16, data[pos + 1]);
}

pub struct JpegDecoder {
    allocator: std.mem.Allocator,
    options: DecodeOptions,
    width: u32 = 0,
    height: u32 = 0,
    num_components: u8 = 0,
    max_h: u8 = 1,
    max_v: u8 = 1,
    restart_interval: u16 = 0,
    adobe_transform: i8 = -1,
    quant_tables: [4][64]u16 = undefined,
    quant_defined: [4]bool = [false, false, false, false],
    dc_tables: [4]HuffDecodeTable = undefined,
    ac_tables: [4]HuffDecodeTable = undefined,
    components: [4]FrameComponent = undefined,
    comments: std.ArrayListUnmanaged([]u8) = .empty,
    exif_buffer: ([]u8)? = null,

    pub static fn init(allocator: std.mem.Allocator, opts: DecodeOptions): JpegDecoder {
        let decoder = JpegDecoder{
            .allocator = allocator,
            .options = opts,
            .comments = .empty,
        };
        for (i of 0..4) {
            decoder.dc_tables[i] = HuffDecodeTable.initEmpty();
            decoder.ac_tables[i] = HuffDecodeTable.initEmpty();
            decoder.components[i] = FrameComponent{};
            for (k of 0..64) {
                decoder.quant_tables[i][k] = 1;
            }
        }
        return decoder;
    }

    pub fn deinit(*_) {
        for (i of 0..4) {
            if (_.components[i].pixels.len > 0) {
                unsafe { _.allocator.free(_.components[i].pixels); }
                _.components[i].pixels = &.{};
            }
        }
        for (c of _.comments.items) unsafe { _.allocator.free(c); }
        _.comments.deinit(_.allocator);
        if (ex := _.exif_buffer) unsafe { _.allocator.free(ex); }
    }

    fn parseDQT(*_, seg: []const u8): !void {
        let p: usize = 0;
        while (p < seg.len) {
            const spec = seg[p];
            p += 1;
            const precision = spec >> 4;
            const id = spec & 0x0F;
            if (id >= 4) return JpegError.InvalidQuantTable;
            if (precision == 0) {
                if (p + 64 > seg.len) return JpegError.InvalidQuantTable;
                for (k of 0..64) {
                    const ku: usize = @intCast(k);
                    _.quant_tables[id][ku] = seg[p + ku];
                }
                p += 64;
            } else if (precision == 1) {
                if (p + 128 > seg.len) return JpegError.InvalidQuantTable;
                for (k of 0..64) {
                    const ku: usize = @intCast(k);
                    _.quant_tables[id][ku] = (@as(u16, seg[p + ku * 2]) << 8) | seg[p + ku * 2 + 1];
                }
                p += 128;
            } else {
                return JpegError.InvalidQuantTable;
            }
            _.quant_defined[id] = true;
        }
    }

    fn parseDHT(*_, seg: []const u8): !void {
        let p: usize = 0;
        while (p < seg.len) {
            if (p + 17 > seg.len) return JpegError.InvalidHuffmanTable;
            const spec = seg[p];
            p += 1;
            const tc = spec >> 4; // 0=DC, 1=AC
            const th = spec & 0x0F;
            if (tc > 1 or th >= 4) return JpegError.InvalidHuffmanTable;

            let counts: [16]u8 = undefined;
            let total: usize = 0;
            for (i of 0..16) {
                const iu: usize = @intCast(i);
                counts[iu] = seg[p + iu];
                total += counts[iu];
            }
            p += 16;
            if (p + total > seg.len) return JpegError.InvalidHuffmanTable;
            const syms = seg[p .. p + total];
            p += total;

            if (tc == 0) {
                try _.dc_tables[th].build(&counts, syms);
            } else {
                try _.ac_tables[th].build(&counts, syms);
            }
        }
    }

    fn parseSOF0(*_, seg: []const u8): !void {
        if (seg.len < 6) return JpegError.InvalidFrameHeader;
        const precision = seg[0];
        if (precision != 8) return JpegError.UnsupportedSof;
        _.height = try readU16BE(seg, 1);
        _.width = try readU16BE(seg, 3);
        _.num_components = seg[5];

        if (_.width == 0 or _.height == 0) return JpegError.InvalidDimensions;
        if (_.num_components == 0 or _.num_components > 4) return JpegError.InvalidComponentCount;

        const pixels: u64 = @as(u64, _.width) * @as(u64, _.height);
        if (pixels > _.options.max_resolution_in_mp * 1_000_000) {
            return JpegError.ResolutionTooLarge;
        }
        const bytes_needed = pixels * 4;
        if (bytes_needed > _.options.max_memory_usage_in_mb * 1024 * 1024) {
            return JpegError.MemoryLimitExceeded;
        }

        if (seg.len < 6 + @as(usize, _.num_components) * 3) return JpegError.InvalidFrameHeader;
        _.max_h = 1;
        _.max_v = 1;
        for (i of 0.._.num_components) {
            const off = 6 + @as(usize, @intCast(i)) * 3;
            const cid = seg[off];
            const samp = seg[off + 1];
            const qid = seg[off + 2];
            const h_s = samp >> 4;
            const v_s = samp & 0x0F;
            if (h_s == 0 or v_s == 0 or qid >= 4) return JpegError.InvalidFrameHeader;
            if (h_s > _.max_h) _.max_h = h_s;
            if (v_s > _.max_v) _.max_v = v_s;
            _.components[i] = FrameComponent{
                .id = cid,
                .h_samp = h_s,
                .v_samp = v_s,
                .quant_id = qid,
            };
        }

        const mcu_w: usize = @as(usize, _.max_h) * 8;
        const mcu_h: usize = @as(usize, _.max_v) * 8;
        const mcus_x: usize = (@as(usize, _.width) + mcu_w - 1) / mcu_w;
        const mcus_y: usize = (@as(usize, _.height) + mcu_h - 1) / mcu_h;

        for (i of 0.._.num_components) {
            const bpl = mcus_x * @as(usize, _.components[i].h_samp);
            const bpc = mcus_y * @as(usize, _.components[i].v_samp);
            _.components[i].blocks_per_line = bpl;
            _.components[i].blocks_per_col = bpc;
            const plane_size = bpl * 8 * bpc * 8;
            _.components[i].pixels = try unsafe { _.allocator.alloc(u8, plane_size) };
            @memset(_.components[i].pixels, 128);
        }
    }

    fn decodeMcuBlock(
        *_,
        br: *JpegBitReader,
        comp: *FrameComponent,
        block_x: usize,
        block_y: usize,
    ): !void {
        const dc_tbl = &_.dc_tables[comp.dc_table_id];
        const ac_tbl = &_.ac_tables[comp.ac_table_id];
        const q_tbl = &_.quant_tables[comp.quant_id];

        let zz: [64]i32 = undefined;
        for (k of 0..64) zz[k] = 0;

        // Decode DC
        const dc_cat = try br.decodeHuffman(dc_tbl);
        const dc_diff = try br.receiveExtend(dc_cat);
        comp.pred += dc_diff;
        zz[0] = comp.pred;

        // Decode AC
        let k: usize = 1;
        while (k < 64) {
            const rs = try br.decodeHuffman(ac_tbl);
            if (rs == 0x00) break; // EOB
            const run: usize = rs >> 4;
            const size: u8 = rs & 0x0F;
            if (rs == 0xF0) {
                k += 16;
                continue;
            }
            k += run;
            if (k >= 64) {
                if (_.options.tolerant_decoding) break;
                return JpegError.CorruptBitstream;
            }
            zz[k] = try br.receiveExtend(size);
            k += 1;
        }

        const nat = dequantizeNatural(&zz, q_tbl);
        const pixels = idct8x8(&nat);

        const stride = comp.blocks_per_line * 8;
        const base_x = block_x * 8;
        const base_y = block_y * 8;
        for (py of 0..8) {
            const row_off = (base_y + @as(usize, @intCast(py))) * stride + base_x;
            for (px of 0..8) {
                comp.pixels[row_off + @as(usize, @intCast(px))] = pixels[@as(usize, @intCast(py)) * 8 + @as(usize, @intCast(px))];
            }
        }
    }

    fn decodeScan(*_, data: []const u8, seg: []const u8, entropy_start: usize): !usize {
        if (seg.len < 1) return JpegError.InvalidScanHeader;
        const ns = seg[0];
        if (ns == 0 or ns > _.num_components or seg.len < 1 + @as(usize, ns) * 2 + 3) {
            return JpegError.InvalidScanHeader;
        }

        let scan_comp_indices: [4]usize = [0, 0, 0, 0];
        for (i of 0..ns) {
            const cid = seg[1 + @as(usize, @intCast(i)) * 2];
            const td_ta = seg[2 + @as(usize, @intCast(i)) * 2];
            const td = td_ta >> 4;
            const ta = td_ta & 0x0F;
            if (td >= 4 or ta >= 4) return JpegError.InvalidScanHeader;

            let found = false;
            for (ci of 0.._.num_components) {
                if (_.components[ci].id == cid) {
                    _.components[ci].dc_table_id = td;
                    _.components[ci].ac_table_id = ta;
                    _.components[ci].pred = 0;
                    scan_comp_indices[i] = @intCast(ci);
                    found = true;
                    break;
                }
            }
            if (!found) return JpegError.InvalidScanHeader;
        }

        const mcu_w: usize = @as(usize, _.max_h) * 8;
        const mcu_h: usize = @as(usize, _.max_v) * 8;
        const mcus_x: usize = (@as(usize, _.width) + mcu_w - 1) / mcu_w;
        const mcus_y: usize = (@as(usize, _.height) + mcu_h - 1) / mcu_h;

        let br = JpegBitReader.init(data, entropy_start);
        let mcu_count: usize = 0;

        for (my of 0..mcus_y) {
            for (mx of 0..mcus_x) {
                for (si of 0..ns) {
                    const ci = scan_comp_indices[si];
                    const comp = &_.components[ci];
                    for (vy of 0..comp.v_samp) {
                        for (hx of 0..comp.h_samp) {
                            const bx = @as(usize, @intCast(mx)) * @as(usize, comp.h_samp) + @as(usize, @intCast(hx));
                            const by = @as(usize, @intCast(my)) * @as(usize, comp.v_samp) + @as(usize, @intCast(vy));
                            _.decodeMcuBlock(&br, comp, bx, by) catch |e| {
                                if (_.options.tolerant_decoding) return br.pos;
                                return e;
                            };
                        }
                    }
                }
                mcu_count += 1;
                if (_.restart_interval > 0 and (mcu_count % _.restart_interval) == 0) {
                    br.resetBits();
                    for (ci of 0.._.num_components) {
                        _.components[ci].pred = 0;
                    }
                }
            }
        }
        return br.pos;
    }

    fn assemblePixels(*_): ![]u8 {
        const w: usize = _.width;
        const h: usize = _.height;
        const bpp: usize = if (_.options.format_as_rgba) 4 else 3;
        let out = try unsafe { _.allocator.alloc(u8, w * h * bpp) };
        errdefer { unsafe { _.allocator.free(out); } }

        const max_h: usize = _.max_h;
        const max_v: usize = _.max_v;
        const use_ycbcr = _.options.color_transform orelse (_.adobe_transform != 0);

        for (y of 0..h) {
            for (x of 0..w) {
                const dst = (@as(usize, @intCast(y)) * w + @as(usize, @intCast(x))) * bpp;
                if (_.num_components == 1) {
                    const c0 = &_.components[0];
                    const sy = (@as(usize, @intCast(y)) * @as(usize, c0.v_samp)) / max_v;
                    const sx = (@as(usize, @intCast(x)) * @as(usize, c0.h_samp)) / max_h;
                    const g = c0.pixels[sy * (c0.blocks_per_line * 8) + sx];
                    out[dst] = g;
                    out[dst + 1] = g;
                    out[dst + 2] = g;
                    if (bpp == 4) out[dst + 3] = 255;
                } else if (_.num_components == 3) {
                    const c0 = &_.components[0];
                    const c1 = &_.components[1];
                    const c2 = &_.components[2];

                    const y0 = (@as(usize, @intCast(y)) * @as(usize, c0.v_samp)) / max_v;
                    const x0 = (@as(usize, @intCast(x)) * @as(usize, c0.h_samp)) / max_h;
                    const v0 = c0.pixels[y0 * (c0.blocks_per_line * 8) + x0];

                    const y1 = (@as(usize, @intCast(y)) * @as(usize, c1.v_samp)) / max_v;
                    const x1 = (@as(usize, @intCast(x)) * @as(usize, c1.h_samp)) / max_h;
                    const v1 = c1.pixels[y1 * (c1.blocks_per_line * 8) + x1];

                    const y2 = (@as(usize, @intCast(y)) * @as(usize, c2.v_samp)) / max_v;
                    const x2 = (@as(usize, @intCast(x)) * @as(usize, c2.h_samp)) / max_h;
                    const v2 = c2.pixels[y2 * (c2.blocks_per_line * 8) + x2];

                    if (use_ycbcr) {
                        const rgb = ycbcrToRgb(v0, v1, v2);
                        out[dst] = rgb.r;
                        out[dst + 1] = rgb.g;
                        out[dst + 2] = rgb.b;
                    } else {
                        out[dst] = v0;
                        out[dst + 1] = v1;
                        out[dst + 2] = v2;
                    }
                    if (bpp == 4) out[dst + 3] = 255;
                } else if (_.num_components == 4) {
                    const c0 = &_.components[0];
                    const c1 = &_.components[1];
                    const c2 = &_.components[2];
                    const c3 = &_.components[3];
                    const sy = @as(usize, @intCast(y));
                    const sx = @as(usize, @intCast(x));
                    const v0 = c0.pixels[sy * (c0.blocks_per_line * 8) + sx];
                    const v1 = c1.pixels[sy * (c1.blocks_per_line * 8) + sx];
                    const v2 = c2.pixels[sy * (c2.blocks_per_line * 8) + sx];
                    const v3 = c3.pixels[sy * (c3.blocks_per_line * 8) + sx];
                    const rgb = cmykToRgb(v0, v1, v2, v3);
                    out[dst] = rgb.r;
                    out[dst + 1] = rgb.g;
                    out[dst + 2] = rgb.b;
                    if (bpp == 4) out[dst + 3] = 255;
                }
            }
        }
        return out;
    }

    pub fn decodeBytes(*_, data: []const u8): !DecodedImage {
        if (data.len < 2 or data[0] != 0xFF or data[1] != MARKER_SOI) {
            return JpegError.InvalidSoi;
        }
        let pos: usize = 2;
        let saw_sos = false;

        while (pos < data.len) {
            // Find next 0xFF marker prefix
            while (pos < data.len and data[pos] != 0xFF) {
                pos += 1;
            }
            while (pos < data.len and data[pos] == 0xFF) {
                pos += 1;
            }
            if (pos >= data.len) break;
            const marker = data[pos];
            pos += 1;

            if (marker == MARKER_EOI) break;
            if (marker == 0x00 or (marker >= MARKER_RST0 and marker <= MARKER_RST7)) continue;

            const seg_len = try readU16BE(data, pos);
            if (seg_len < 2 or pos + seg_len > data.len) return JpegError.UnexpectedEof;
            const seg = data[pos + 2 .. pos + seg_len];
            pos += seg_len;

            if (marker == MARKER_DQT) {
                try _.parseDQT(seg);
            } else if (marker == MARKER_DHT) {
                try _.parseDHT(seg);
            } else if (marker == MARKER_SOF0 or marker == MARKER_SOF1) {
                try _.parseSOF0(seg);
            } else if (marker == MARKER_SOF2) {
                return JpegError.UnsupportedSof;
            } else if (marker == MARKER_DRI) {
                if (seg.len >= 2) {
                    _.restart_interval = try readU16BE(seg, 0);
                }
            } else if (marker == MARKER_COM) {
                const dup = try unsafe { _.allocator.dupe(u8, seg) };
                try _.comments.append(_.allocator, dup);
            } else if (marker == MARKER_APP1) {
                if (seg.len >= 6 and std.mem.startsWith(u8, seg, "Exif\x00\x00")) {
                    if (old := _.exif_buffer) unsafe { _.allocator.free(old); }
                    _.exif_buffer = try unsafe { _.allocator.dupe(u8, seg) };
                }
            } else if (marker == MARKER_APP14) {
                if (seg.len >= 12 and std.mem.startsWith(u8, seg, "Adobe")) {
                    _.adobe_transform = @intCast(seg[11]);
                }
            } else if (marker == MARKER_APP0) {
                // Standard JFIF header; no extra state required
            } else if (marker == MARKER_SOS) {
                pos = try _.decodeScan(data, seg, pos);
                saw_sos = true;
                break;
            }
        }

        if (!saw_sos or _.width == 0 or _.height == 0) {
            return JpegError.CorruptBitstream;
        }

        const pixel_buf = try _.assemblePixels();
        let out_comments = _.comments;
        _.comments = .empty;
        const out_exif = _.exif_buffer;
        _.exif_buffer = null;

        return DecodedImage{
            .width = _.width,
            .height = _.height,
            .data = pixel_buf,
            .comments = out_comments,
            .exif_buffer = out_exif,
            .allocator = _.allocator,
        };
    }
}

/// Top-level `decode(jpegData, opts)` matching jpeg-js.
pub fn decode(allocator: std.mem.Allocator, data: []const u8, opts: DecodeOptions): !DecodedImage {
    let decoder = JpegDecoder.init(allocator, opts);
    defer decoder.deinit();
    return decoder.decodeBytes(data);
}
