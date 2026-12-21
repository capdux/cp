// Pure CP port of jsPDF 4.2.1 full BMP Decoder (1/4/8/16/24/32-bit, RLE4, RLE8, bitfields, palette, RGB/RGBA).
const std = @import("std");
import { JsPdfError } from "./types.cp";

/// BMP compression methods (BI_RGB, BI_RLE8, BI_RLE4, BI_BITFIELDS).
pub enum BmpCompression {
    Rgb,
    Rle8,
    Rle4,
    Bitfields,
    Unknown,

    pub static fn fromU32(v: u32): BmpCompression {
        return switch (v) {
            0 => .Rgb,
            1 => .Rle8,
            2 => .Rle4,
            3 => .Bitfields,
            else => .Unknown,
        };
    }
}

/// Parsed BMP file & DIB header.
pub struct BmpHeader {
    file_size: u32,
    pixel_offset: u32,
    dib_header_size: u32,
    width: u32,
    height: u32,
    top_down: bool,
    planes: u16,
    bit_count: u16,
    compression: BmpCompression,
    image_size: u32,
    x_ppm: i32,
    y_ppm: i32,
    colors_used: u32,
    important_colors: u32,
    red_mask: u32 = 0x00FF0000,
    green_mask: u32 = 0x0000FF00,
    blue_mask: u32 = 0x000000FF,
    alpha_mask: u32 = 0xFF000000,
}

/// Decoded BMP image containing RGBA pixel buffer (4 bytes per pixel, top-down).
pub struct DecodedBmp {
    header: BmpHeader,
    rgba: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.rgba.len > 0) unsafe { alloc.free(_.rgba); }
    }

    /// Convert RGBA pixels to packed 24-bit RGB buffer for PDF embedding.
    pub fn toRgb(alloc: std.mem.Allocator): ![]u8 {
        const count = @as(usize, _.header.width) * @as(usize, _.header.height);
        let rgb = try unsafe { alloc.alloc(u8, count * 3) };
        let i: usize = 0;
        while (i < count) {
            rgb[i * 3] = _.rgba[i * 4];
            rgb[i * 3 + 1] = _.rgba[i * 4 + 1];
            rgb[i * 3 + 2] = _.rgba[i * 4 + 2];
            i += 1;
        }
        return rgb;
    }
}

fn readU16(data: []const u8, pos: usize): !u16 {
    if (pos + 2 > data.len) return JsPdfError.CorruptImageData;
    return @as(u16, data[pos]) | (@as(u16, data[pos + 1]) << 8);
}

fn readU32(data: []const u8, pos: usize): !u32 {
    if (pos + 4 > data.len) return JsPdfError.CorruptImageData;
    return @as(u32, data[pos]) |
        (@as(u32, data[pos + 1]) << 8) |
        (@as(u32, data[pos + 2]) << 16) |
        (@as(u32, data[pos + 3]) << 24);
}

fn readI32(data: []const u8, pos: usize): !i32 {
    const u = try readU32(data, pos);
    return @bitCast(u);
}

fn maskShift(mask: u32): u5 {
    if (mask == 0) return 0;
    return @intCast(@ctz(mask));
}

fn maskBits(mask: u32): u5 {
    if (mask == 0) return 0;
    const shifted = mask >> maskShift(mask);
    let bits: u5 = 0;
    let m = shifted;
    while ((m & 1) != 0 and bits < 31) {
        bits += 1;
        m >>= 1;
    }
    return bits;
}

fn extractChannel(pixel: u32, mask: u32): u8 {
    if (mask == 0) return 0;
    const shift = maskShift(mask);
    const bits = maskBits(mask);
    if (bits == 0) return 0;
    const raw = (pixel & mask) >> shift;
    const max_val: u32 = (@as(u32, 1) << bits) - 1;
    return @intCast((raw * 255 + max_val / 2) / max_val);
}

/// Parse BMP file and DIB header (supports BITMAPINFOHEADER, BITMAPV4HEADER, BITMAPV5HEADER).
pub fn parseBmpHeader(data: []const u8): !BmpHeader {
    if (data.len < 54 or data[0] != 'B' or data[1] != 'M') return JsPdfError.InvalidImage;
    const file_size = try readU32(data, 2);
    const pixel_offset = try readU32(data, 10);
    const dib_size = try readU32(data, 14);
    if (dib_size < 40) return JsPdfError.UnsupportedImageFormat;

    const w_raw = try readI32(data, 18);
    const h_raw = try readI32(data, 22);
    if (w_raw <= 0 or h_raw == 0) return JsPdfError.CorruptImageData;

    const planes = try readU16(data, 26);
    const bit_count = try readU16(data, 28);
    const comp = BmpCompression.fromU32(try readU32(data, 30));
    const image_size = try readU32(data, 34);
    const x_ppm = try readI32(data, 38);
    const y_ppm = try readI32(data, 42);
    const colors_used = try readU32(data, 46);
    const important_colors = try readU32(data, 50);

    let hdr = BmpHeader{
        .file_size = file_size,
        .pixel_offset = pixel_offset,
        .dib_header_size = dib_size,
        .width = @intCast(w_raw),
        .height = @intCast(if (h_raw < 0) -h_raw else h_raw),
        .top_down = h_raw < 0,
        .planes = planes,
        .bit_count = bit_count,
        .compression = comp,
        .image_size = image_size,
        .x_ppm = x_ppm,
        .y_ppm = y_ppm,
        .colors_used = colors_used,
        .important_colors = important_colors,
    };

    if (bit_count == 16 and comp == .Rgb) {
        hdr.red_mask = 0x7C00;
        hdr.green_mask = 0x03E0;
        hdr.blue_mask = 0x001F;
        hdr.alpha_mask = 0x0000;
    } else if (comp == .Bitfields and data.len >= 66) {
        hdr.red_mask = try readU32(data, 54);
        hdr.green_mask = try readU32(data, 58);
        hdr.blue_mask = try readU32(data, 62);
        if (dib_size >= 56 and data.len >= 70) {
            hdr.alpha_mask = try readU32(data, 66);
        } else {
            hdr.alpha_mask = 0;
        }
    }
    return hdr;
}

/// Full BMP decoder supporting 1, 4, 8, 16, 24, 32-bit, RLE8, RLE4, and BI_BITFIELDS.
pub fn decodeBmpFull(alloc: std.mem.Allocator, data: []const u8): !DecodedBmp {
    const hdr = try parseBmpHeader(data);
    const w: usize = hdr.width;
    const h: usize = hdr.height;
    let rgba = try unsafe { alloc.alloc(u8, w * h * 4) };
    errdefer { unsafe { alloc.free(rgba); } }
    @memset(rgba, 0);

    const palette_offset: usize = 14 + hdr.dib_header_size;
    const palette_count: usize = if (hdr.bit_count <= 8)
        (if (hdr.colors_used > 0) hdr.colors_used else (@as(usize, 1) << @as(u6, @intCast(hdr.bit_count))))
    else
        0;

    if (hdr.compression == .Rle8 and hdr.bit_count == 8) {
        try decodeBmpRle8(data, hdr, palette_offset, palette_count, rgba);
        return .{ .header = hdr, .rgba = rgba };
    }
    if (hdr.compression == .Rle4 and hdr.bit_count == 4) {
        try decodeBmpRle4(data, hdr, palette_offset, palette_count, rgba);
        return .{ .header = hdr, .rgba = rgba };
    }

    const row_bytes = ((w * hdr.bit_count + 31) / 32) * 4;
    let y: usize = 0;
    while (y < h) {
        const src_y = if (hdr.top_down) y else (h - 1 - y);
        const row_start = @as(usize, hdr.pixel_offset) + src_y * row_bytes;
        if (row_start + row_bytes > data.len) break;

        let x: usize = 0;
        while (x < w) {
            const dst = (y * w + x) * 4;
            switch (hdr.bit_count) {
                1 => {
                    const byte_val = data[row_start + (x / 8)];
                    const bit_idx: u3 = @intCast(7 - (x % 8));
                    const idx: usize = (byte_val >> bit_idx) & 1;
                    writePalettePixel(data, palette_offset, palette_count, idx, rgba, dst);
                },
                4 => {
                    const byte_val = data[row_start + (x / 2)];
                    const idx: usize = if ((x % 2) == 0) (byte_val >> 4) & 0x0F else byte_val & 0x0F;
                    writePalettePixel(data, palette_offset, palette_count, idx, rgba, dst);
                },
                8 => {
                    const idx: usize = data[row_start + x];
                    writePalettePixel(data, palette_offset, palette_count, idx, rgba, dst);
                },
                16 => {
                    const px: u32 = try readU16(data, row_start + x * 2);
                    rgba[dst] = extractChannel(px, hdr.red_mask);
                    rgba[dst + 1] = extractChannel(px, hdr.green_mask);
                    rgba[dst + 2] = extractChannel(px, hdr.blue_mask);
                    rgba[dst + 3] = if (hdr.alpha_mask != 0) extractChannel(px, hdr.alpha_mask) else 255;
                },
                24 => {
                    const sp = row_start + x * 3;
                    rgba[dst] = data[sp + 2];
                    rgba[dst + 1] = data[sp + 1];
                    rgba[dst + 2] = data[sp];
                    rgba[dst + 3] = 255;
                },
                32 => {
                    const px = try readU32(data, row_start + x * 4);
                    if (hdr.compression == .Bitfields) {
                        rgba[dst] = extractChannel(px, hdr.red_mask);
                        rgba[dst + 1] = extractChannel(px, hdr.green_mask);
                        rgba[dst + 2] = extractChannel(px, hdr.blue_mask);
                        rgba[dst + 3] = if (hdr.alpha_mask != 0) extractChannel(px, hdr.alpha_mask) else 255;
                    } else {
                        const sp = row_start + x * 4;
                        rgba[dst] = data[sp + 2];
                        rgba[dst + 1] = data[sp + 1];
                        rgba[dst + 2] = data[sp];
                        rgba[dst + 3] = if (data[sp + 3] == 0) 255 else data[sp + 3];
                    }
                },
                else => return JsPdfError.UnsupportedImageFormat,
            }
            x += 1;
        }
        y += 1;
    }

    return .{ .header = hdr, .rgba = rgba };
}

fn writePalettePixel(
    data: []const u8,
    palette_offset: usize,
    palette_count: usize,
    idx: usize,
    rgba: []u8,
    dst: usize,
) {
    if (idx < palette_count and palette_offset + idx * 4 + 3 <= data.len) {
        const po = palette_offset + idx * 4;
        rgba[dst] = data[po + 2];
        rgba[dst + 1] = data[po + 1];
        rgba[dst + 2] = data[po];
        rgba[dst + 3] = 255;
    } else {
        rgba[dst + 3] = 255;
    }
}

fn decodeBmpRle8(
    data: []const u8,
    hdr: BmpHeader,
    palette_offset: usize,
    palette_count: usize,
    rgba: []u8,
): !void {
    const w: usize = hdr.width;
    const h: usize = hdr.height;
    let pos: usize = hdr.pixel_offset;
    let x: usize = 0;
    let y: usize = 0;

    while (pos + 1 < data.len and y < h) {
        const count = data[pos];
        const val = data[pos + 1];
        pos += 2;

        if (count > 0) {
            const dst_y = if (hdr.top_down) y else (h - 1 - y);
            let i: usize = 0;
            while (i < count and x < w) {
                writePalettePixel(data, palette_offset, palette_count, val, rgba, (dst_y * w + x) * 4);
                x += 1;
                i += 1;
            }
        } else {
            if (val == 0) {
                x = 0;
                y += 1;
            } else if (val == 1) {
                break;
            } else if (val == 2) {
                if (pos + 1 >= data.len) break;
                x += data[pos];
                y += data[pos + 1];
                pos += 2;
            } else {
                const dst_y = if (hdr.top_down) y else (h - 1 - y);
                let i: usize = 0;
                while (i < val and pos < data.len) {
                    if (x < w) {
                        writePalettePixel(data, palette_offset, palette_count, data[pos], rgba, (dst_y * w + x) * 4);
                        x += 1;
                    }
                    pos += 1;
                    i += 1;
                }
                if ((val % 2) == 1 and pos < data.len) pos += 1; // word align
            }
        }
    }
}

fn decodeBmpRle4(
    data: []const u8,
    hdr: BmpHeader,
    palette_offset: usize,
    palette_count: usize,
    rgba: []u8,
): !void {
    const w: usize = hdr.width;
    const h: usize = hdr.height;
    let pos: usize = hdr.pixel_offset;
    let x: usize = 0;
    let y: usize = 0;

    while (pos + 1 < data.len and y < h) {
        const count = data[pos];
        const val = data[pos + 1];
        pos += 2;

        if (count > 0) {
            const hi: usize = (val >> 4) & 0x0F;
            const lo: usize = val & 0x0F;
            const dst_y = if (hdr.top_down) y else (h - 1 - y);
            let i: usize = 0;
            while (i < count and x < w) {
                const c_idx = if ((i % 2) == 0) hi else lo;
                writePalettePixel(data, palette_offset, palette_count, c_idx, rgba, (dst_y * w + x) * 4);
                x += 1;
                i += 1;
            }
        } else {
            if (val == 0) {
                x = 0;
                y += 1;
            } else if (val == 1) {
                break;
            } else if (val == 2) {
                if (pos + 1 >= data.len) break;
                x += data[pos];
                y += data[pos + 1];
                pos += 2;
            } else {
                const dst_y = if (hdr.top_down) y else (h - 1 - y);
                const byte_count = (val + 1) / 2;
                let i: usize = 0;
                while (i < val and pos + (i / 2) < data.len) {
                    const b = data[pos + (i / 2)];
                    const c_idx: usize = if ((i % 2) == 0) (b >> 4) & 0x0F else b & 0x0F;
                    if (x < w) {
                        writePalettePixel(data, palette_offset, palette_count, c_idx, rgba, (dst_y * w + x) * 4);
                        x += 1;
                    }
                    i += 1;
                }
                pos += byte_count;
                if ((byte_count % 2) == 1 and pos < data.len) pos += 1;
            }
        }
    }
}

/// Encode raw RGB (3 bytes/pixel) into an uncompressed 24-bit BMP binary (useful for tests & round-trips).
pub fn encodeBmp24(alloc: std.mem.Allocator, rgb: []const u8, width: u32, height: u32): ![]u8 {
    const w: usize = width;
    const h: usize = height;
    if (rgb.len < w * h * 3) return JsPdfError.CorruptImageData;
    const row_bytes = ((w * 3 + 3) / 4) * 4;
    const pixel_bytes = row_bytes * h;
    const file_size: u32 = @intCast(54 + pixel_bytes);

    let out = try unsafe { alloc.alloc(u8, file_size) };
    @memset(out, 0);

    // BITMAPFILEHEADER
    out[0] = 'B';
    out[1] = 'M';
    std.mem.writeInt(u32, out[2..6], file_size, .little);
    std.mem.writeInt(u32, out[10..14], 54, .little);

    // BITMAPINFOHEADER
    std.mem.writeInt(u32, out[14..18], 40, .little);
    std.mem.writeInt(i32, out[18..22], @intCast(width), .little);
    std.mem.writeInt(i32, out[22..26], @intCast(height), .little);
    std.mem.writeInt(u16, out[26..28], 1, .little);
    std.mem.writeInt(u16, out[28..30], 24, .little);
    std.mem.writeInt(u32, out[34..38], @intCast(pixel_bytes), .little);

    let y: usize = 0;
    while (y < h) {
        const dst_row = 54 + (h - 1 - y) * row_bytes;
        let x: usize = 0;
        while (x < w) {
            const sp = (y * w + x) * 3;
            const dp = dst_row + x * 3;
            out[dp] = rgb[sp + 2]; // B
            out[dp + 1] = rgb[sp + 1]; // G
            out[dp + 2] = rgb[sp]; // R
            x += 1;
        }
        y += 1;
    }
    return out;
}
