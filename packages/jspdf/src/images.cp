// Pure CP port of jsPDF 4.2.1 image embedding: JPEG, PNG (with cap:zlib inflate & SMask), BMP, GIF (LZW), WebP, and cap:base64 data URI decoding.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    decompressZlib,
    compressZlib,
} from "cap:deflate";
import {
    decodeAlloc,
    encodeAlloc,
    Base64Variant,
} from "cap:base64";
import { JsPdfError } from "./types.cp";
import { unfilterPngScanline } from "./filters.cp";

/// Supported image formats matching jsPDF `addImage`.
pub enum ImageFormat {
    Jpeg,
    Png,
    Bmp,
    Gif,
    Webp,
    Unknown,

    pub fn asString(): []const u8 {
        return switch (_) {
            .Jpeg => "JPEG",
            .Png => "PNG",
            .Bmp => "BMP",
            .Gif => "GIF",
            .Webp => "WEBP",
            .Unknown => "UNKNOWN",
        };
    }

    pub static fn fromString(s: []const u8): ImageFormat {
        if (std.ascii.eqlIgnoreCase(s, "JPEG") or std.ascii.eqlIgnoreCase(s, "JPG")) return .Jpeg;
        if (std.ascii.eqlIgnoreCase(s, "PNG")) return .Png;
        if (std.ascii.eqlIgnoreCase(s, "BMP")) return .Bmp;
        if (std.ascii.eqlIgnoreCase(s, "GIF")) return .Gif;
        if (std.ascii.eqlIgnoreCase(s, "WEBP")) return .Webp;
        return .Unknown;
    }
}

/// PDF image color space.
pub enum ImageColorSpace {
    DeviceGray,
    DeviceRGB,
    DeviceCMYK,
    Indexed,

    pub fn pdfName(): []const u8 {
        return switch (_) {
            .DeviceGray => "/DeviceGray",
            .DeviceRGB => "/DeviceRGB",
            .DeviceCMYK => "/DeviceCMYK",
            .Indexed => "/Indexed",
        };
    }

    pub fn components(): u8 {
        return switch (_) {
            .DeviceGray => 1,
            .DeviceRGB => 3,
            .DeviceCMYK => 4,
            .Indexed => 1,
        };
    }
}

/// Compression hint for embedded images.
pub enum ImageCompression {
    None,
    Fast,
    Medium,
    Slow,
}

/// Parsed image metadata returned by `getImageProperties`.
pub struct ImageProperties {
    width: u32,
    height: u32,
    format: ImageFormat,
    color_space: ImageColorSpace = ImageColorSpace.DeviceRGB,
    bits_per_component: u8 = 8,
    has_alpha: bool = false,
}

/// Embedded PDF Image XObject resource.
pub struct ImageResource {
    alias: []u8,
    index: usize,
    width: u32,
    height: u32,
    format: ImageFormat,
    color_space: ImageColorSpace,
    bits_per_component: u8,
    filter: []const u8,
    data: []u8,
    smask: ([]u8)? = null,
    palette: ([]u8)? = null,
    object_number: u32 = 0,
    smask_object_number: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.alias.len > 0) unsafe { alloc.free(_.alias); }
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        if (sm := _.smask) unsafe { alloc.free(sm); }
        if (pal := _.palette) unsafe { alloc.free(pal); }
    }
}

/// Detect image format from magic header bytes.
pub fn detectImageFormat(data: []const u8): ImageFormat {
    if (data.len >= 3 and data[0] == 0xFF and data[1] == 0xD8 and data[2] == 0xFF) {
        return .Jpeg;
    }
    if (data.len >= 8 and
        data[0] == 0x89 and data[1] == 0x50 and data[2] == 0x4E and data[3] == 0x47 and
        data[4] == 0x0D and data[5] == 0x0A and data[6] == 0x1A and data[7] == 0x0A)
    {
        return .Png;
    }
    if (data.len >= 2 and data[0] == 'B' and data[1] == 'M') {
        return .Bmp;
    }
    if (data.len >= 6 and (std.mem.eql(u8, data[0..6], "GIF87a") or std.mem.eql(u8, data[0..6], "GIF89a"))) {
        return .Gif;
    }
    if (data.len >= 12 and std.mem.eql(u8, data[0..4], "RIFF") and std.mem.eql(u8, data[8..12], "WEBP")) {
        return .Webp;
    }
    return .Unknown;
}

/// Decode a data URI (`data:image/png;base64,...`) or raw base64 string into bytes using `cap:base64`.
pub fn decodeImageDataUri(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let b64_payload = input;
    if (std.mem.startsWith(u8, input, "data:")) {
        if (comma := std.mem.indexOfScalar(u8, input, ',')) {
            b64_payload = input[comma + 1 ..];
        } else {
            return JsPdfError.InvalidBase64;
        }
    }
    // Strip ASCII whitespace before decoding
    let clean = OwnedBytes.init(alloc);
    for (c of b64_payload) {
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n') continue;
        try clean.appendByte(c);
    }
    return decodeAlloc(alloc, clean.items, Base64Variant.Standard) catch return JsPdfError.InvalidBase64;
}

/// Encode raw bytes to a `data:image/<fmt>;base64,...` URI using `cap:base64`.
pub fn encodeDataUri(alloc: std.mem.Allocator, mime: []const u8, raw_bytes: []const u8): ![]u8 {
    const b64 = encodeAlloc(alloc, raw_bytes, Base64Variant.Standard) catch return JsPdfError.InvalidBase64;
    defer { unsafe { alloc.free(b64); } }
    return std.fmt.allocPrint(alloc, "data:{s};base64,{s}", .{ mime, b64 });
}

fn readU16BE(data: []const u8, pos: usize): !u16 {
    if (pos + 2 > data.len) return JsPdfError.CorruptImageData;
    return (@as(u16, data[pos]) << 8) | @as(u16, data[pos + 1]);
}

fn readU32BE(data: []const u8, pos: usize): !u32 {
    if (pos + 4 > data.len) return JsPdfError.CorruptImageData;
    return (@as(u32, data[pos]) << 24) |
        (@as(u32, data[pos + 1]) << 16) |
        (@as(u32, data[pos + 2]) << 8) |
        @as(u32, data[pos + 3]);
}

fn readU16LE(data: []const u8, pos: usize): !u16 {
    if (pos + 2 > data.len) return JsPdfError.CorruptImageData;
    return @as(u16, data[pos]) | (@as(u16, data[pos + 1]) << 8);
}

fn readU32LE(data: []const u8, pos: usize): !u32 {
    if (pos + 4 > data.len) return JsPdfError.CorruptImageData;
    return @as(u32, data[pos]) |
        (@as(u32, data[pos + 1]) << 8) |
        (@as(u32, data[pos + 2]) << 16) |
        (@as(u32, data[pos + 3]) << 24);
}

fn readI32LE(data: []const u8, pos: usize): !i32 {
    const u = try readU32LE(data, pos);
    return @bitCast(u);
}

// ---------------------------------------------------------------------------
// JPEG Header & SOF Dimension Parser
// ---------------------------------------------------------------------------

/// Parse JPEG SOF0..SOF15 markers to extract width, height, precision, and color space.
pub fn parseJpegInfo(data: []const u8): !ImageProperties {
    if (data.len < 4 or data[0] != 0xFF or data[1] != 0xD8) {
        return JsPdfError.InvalidImage;
    }
    let pos: usize = 2;
    while (pos + 4 <= data.len) {
        if (data[pos] != 0xFF) {
            pos += 1;
            continue;
        }
        while (pos < data.len and data[pos] == 0xFF) {
            pos += 1;
        }
        if (pos >= data.len) break;
        const marker = data[pos];
        pos += 1;

        // Standalone markers without length
        if (marker == 0xD8 or marker == 0xD9 or (marker >= 0xD0 and marker <= 0xD7) or marker == 0x01) {
            continue;
        }
        if (pos + 2 > data.len) break;
        const seg_len = try readU16BE(data, pos);
        if (seg_len < 2 or pos + seg_len > data.len) return JsPdfError.CorruptImageData;

        // SOF0..SOF3, SOF5..SOF7, SOF9..SOF11, SOF13..SOF15
        const is_sof = (marker >= 0xC0 and marker <= 0xC3) or
            (marker >= 0xC5 and marker <= 0xC7) or
            (marker >= 0xC9 and marker <= 0xCB) or
            (marker >= 0xCD and marker <= 0xCF);
        if (is_sof) {
            if (seg_len < 8) return JsPdfError.CorruptImageData;
            const bits = data[pos + 2];
            const height = try readU16BE(data, pos + 3);
            const width = try readU16BE(data, pos + 5);
            const num_comp = data[pos + 7];
            const cs: ImageColorSpace = switch (num_comp) {
                1 => .DeviceGray,
                3 => .DeviceRGB,
                4 => .DeviceCMYK,
                else => .DeviceRGB,
            };
            return .{
                .width = width,
                .height = height,
                .format = .Jpeg,
                .color_space = cs,
                .bits_per_component = bits,
                .has_alpha = false,
            };
        }
        pos += seg_len;
    }
    return JsPdfError.CorruptImageData;
}

// ---------------------------------------------------------------------------
// PNG Chunk Parser + cap:zlib Inflate + Unfilter + SMask Alpha Extraction
// ---------------------------------------------------------------------------

/// Decoded PNG intermediate representation.
pub struct DecodedPng {
    width: u32,
    height: u32,
    bit_depth: u8,
    color_type: u8,
    interlace_method: u8,
    color_space: ImageColorSpace,
    rgb_or_gray: []u8,
    alpha: ([]u8)? = null,
    palette: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.rgb_or_gray.len > 0) unsafe { alloc.free(_.rgb_or_gray); }
        if (a := _.alpha) unsafe { alloc.free(a); }
        if (p := _.palette) unsafe { alloc.free(p); }
    }
}

/// Parse PNG IHDR header only (fast metadata extraction).
pub fn parsePngInfo(data: []const u8): !ImageProperties {
    if (data.len < 33) return JsPdfError.InvalidImage;
    if (data[0] != 0x89 or data[1] != 0x50 or data[2] != 0x4E or data[3] != 0x47) {
        return JsPdfError.InvalidImage;
    }
    if (!std.mem.eql(u8, data[12..16], "IHDR")) return JsPdfError.CorruptImageData;
    const width = try readU32BE(data, 16);
    const height = try readU32BE(data, 20);
    const bit_depth = data[24];
    const color_type = data[25];
    const cs: ImageColorSpace = switch (color_type) {
        0, 4 => .DeviceGray,
        2, 6 => .DeviceRGB,
        3 => .Indexed,
        else => return JsPdfError.UnsupportedImageFormat,
    };
    const has_alpha = color_type == 4 or color_type == 6;
    return .{
        .width = width,
        .height = height,
        .format = .Png,
        .color_space = cs,
        .bits_per_component = bit_depth,
        .has_alpha = has_alpha,
    };
}

/// Full PNG decoder: parses IHDR, PLTE, tRNS, concatenates IDAT chunks, inflates via `cap:zlib`,
/// reverses PNG scanline filters, and separates color vs alpha (SMask) planes.
pub fn decodePng(alloc: std.mem.Allocator, data: []const u8): !DecodedPng {
    const info = try parsePngInfo(data);
    const color_type = data[25];
    const bit_depth = data[24];
    const interlace = data[28];

    if (bit_depth != 8) return JsPdfError.UnsupportedImageFormat;
    if (interlace != 0) return JsPdfError.UnsupportedImageFormat;

    let idat = OwnedBytes.init(alloc);
    let palette_buf: ([]u8)? = null;
    errdefer if (p := palette_buf) unsafe { alloc.free(p); }
    let trns_buf: ([]u8)? = null;
    defer if (t := trns_buf) unsafe { alloc.free(t); }

    let pos: usize = 8;
    while (pos + 12 <= data.len) {
        const chunk_len = try readU32BE(data, pos);
        const chunk_type = data[pos + 4 .. pos + 8];
        const data_start = pos + 8;
        const data_end = data_start + chunk_len;
        if (data_end + 4 > data.len) return JsPdfError.CorruptImageData;

        if (std.mem.eql(u8, chunk_type, "IDAT")) {
            try idat.appendSlice(data[data_start..data_end]);
        } else if (std.mem.eql(u8, chunk_type, "PLTE")) {
            if (p := palette_buf) unsafe { alloc.free(p); }
            palette_buf = try unsafe { alloc.dupe(u8, data[data_start..data_end]) };
        } else if (std.mem.eql(u8, chunk_type, "tRNS")) {
            if (t := trns_buf) unsafe { alloc.free(t); }
            trns_buf = try unsafe { alloc.dupe(u8, data[data_start..data_end]) };
        } else if (std.mem.eql(u8, chunk_type, "IEND")) {
            break;
        }
        pos = data_end + 4;
    }

    if (idat.items.len == 0) return JsPdfError.CorruptImageData;

    const raw = decompressZlib(alloc, idat.items) catch return JsPdfError.DecompressionFailed;
    defer { unsafe { alloc.free(raw); } }

    const bpp: usize = switch (color_type) {
        0 => 1, // Grayscale
        2 => 3, // RGB
        3 => 1, // Indexed
        4 => 2, // Grayscale + Alpha
        6 => 4, // RGBA
        else => return JsPdfError.UnsupportedImageFormat,
    };

    const w: usize = info.width;
    const h: usize = info.height;
    const stride = w * bpp;
    const expected_raw = h * (stride + 1);
    if (raw.len < expected_raw) return JsPdfError.CorruptImageData;

    let unfiltered = try unsafe { alloc.alloc(u8, h * stride) };
    defer { unsafe { alloc.free(unfiltered); } }

    let y: usize = 0;
    while (y < h) {
        const src_row_start = y * (stride + 1);
        const filter_type = raw[src_row_start];
        const dst_row = unfiltered[y * stride .. (y + 1) * stride];
        @memcpy(dst_row, raw[src_row_start + 1 .. src_row_start + 1 + stride]);
        const prev_row: ([]const u8)? = if (y > 0) unfiltered[(y - 1) * stride .. y * stride] else null;
        try unfilterPngScanline(filter_type, dst_row, prev_row, bpp);
        y += 1;
    }

    // Separate color vs alpha planes for PDF XObject + SMask
    if (color_type == 6) {
        // RGBA -> RGB + A
        let rgb = try unsafe { alloc.alloc(u8, w * h * 3) };
        errdefer { unsafe { alloc.free(rgb); } }
        let alpha = try unsafe { alloc.alloc(u8, w * h) };
        errdefer { unsafe { alloc.free(alpha); } }
        let p_idx: usize = 0;
        const total = w * h;
        while (p_idx < total) {
            rgb[p_idx * 3] = unfiltered[p_idx * 4];
            rgb[p_idx * 3 + 1] = unfiltered[p_idx * 4 + 1];
            rgb[p_idx * 3 + 2] = unfiltered[p_idx * 4 + 2];
            alpha[p_idx] = unfiltered[p_idx * 4 + 3];
            p_idx += 1;
        }
        return .{
            .width = info.width,
            .height = info.height,
            .bit_depth = bit_depth,
            .color_type = color_type,
            .interlace_method = interlace,
            .color_space = .DeviceRGB,
            .rgb_or_gray = rgb,
            .alpha = alpha,
            .palette = palette_buf,
        };
    } else if (color_type == 4) {
        // Grayscale + Alpha -> Gray + A
        let gray = try unsafe { alloc.alloc(u8, w * h) };
        errdefer { unsafe { alloc.free(gray); } }
        let alpha = try unsafe { alloc.alloc(u8, w * h) };
        errdefer { unsafe { alloc.free(alpha); } }
        let p_idx: usize = 0;
        const total = w * h;
        while (p_idx < total) {
            gray[p_idx] = unfiltered[p_idx * 2];
            alpha[p_idx] = unfiltered[p_idx * 2 + 1];
            p_idx += 1;
        }
        return .{
            .width = info.width,
            .height = info.height,
            .bit_depth = bit_depth,
            .color_type = color_type,
            .interlace_method = interlace,
            .color_space = .DeviceGray,
            .rgb_or_gray = gray,
            .alpha = alpha,
            .palette = palette_buf,
        };
    } else if (color_type == 3) {
        // Indexed palette: expand to RGB (+ optional alpha if tRNS present)
        const pal = palette_buf orelse return JsPdfError.CorruptImageData;
        let rgb = try unsafe { alloc.alloc(u8, w * h * 3) };
        errdefer { unsafe { alloc.free(rgb); } }
        let alpha_opt: ([]u8)? = null;
        if (trns_buf != null) {
            alpha_opt = try unsafe { alloc.alloc(u8, w * h) };
        }
        errdefer if (a := alpha_opt) unsafe { alloc.free(a); }

        let p_idx: usize = 0;
        const total = w * h;
        while (p_idx < total) {
            const c_idx: usize = unfiltered[p_idx];
            if (c_idx * 3 + 2 < pal.len) {
                rgb[p_idx * 3] = pal[c_idx * 3];
                rgb[p_idx * 3 + 1] = pal[c_idx * 3 + 1];
                rgb[p_idx * 3 + 2] = pal[c_idx * 3 + 2];
            } else {
                rgb[p_idx * 3] = 0;
                rgb[p_idx * 3 + 1] = 0;
                rgb[p_idx * 3 + 2] = 0;
            }
            if (alpha_opt != null) {
                if (trns := trns_buf) {
                    alpha_opt.?[p_idx] = if (c_idx < trns.len) trns[c_idx] else 255;
                }
            }
            p_idx += 1;
        }
        return .{
            .width = info.width,
            .height = info.height,
            .bit_depth = bit_depth,
            .color_type = color_type,
            .interlace_method = interlace,
            .color_space = .DeviceRGB,
            .rgb_or_gray = rgb,
            .alpha = alpha_opt,
            .palette = palette_buf,
        };
    } else {
        // Grayscale (0) or RGB (2)
        const copy = try unsafe { alloc.dupe(u8, unfiltered) };
        return .{
            .width = info.width,
            .height = info.height,
            .bit_depth = bit_depth,
            .color_type = color_type,
            .interlace_method = interlace,
            .color_space = if (color_type == 0) .DeviceGray else .DeviceRGB,
            .rgb_or_gray = copy,
            .alpha = null,
            .palette = palette_buf,
        };
    }
}

// ---------------------------------------------------------------------------
// BMP Header & Pixel Decoder (24-bit & 32-bit RGB/BGRA, ported from jsPDF BmpDecoder)
// ---------------------------------------------------------------------------

/// Parse BMP BITMAPFILEHEADER + BITMAPINFOHEADER.
pub fn parseBmpInfo(data: []const u8): !ImageProperties {
    if (data.len < 54 or data[0] != 'B' or data[1] != 'M') {
        return JsPdfError.InvalidImage;
    }
    const w_signed = try readI32LE(data, 18);
    const h_signed = try readI32LE(data, 22);
    const bpp = try readU16LE(data, 28);
    if (w_signed <= 0 or h_signed == 0) return JsPdfError.CorruptImageData;
    const width: u32 = @intCast(w_signed);
    const height: u32 = @intCast(if (h_signed < 0) -h_signed else h_signed);
    return .{
        .width = width,
        .height = height,
        .format = .Bmp,
        .color_space = .DeviceRGB,
        .bits_per_component = 8,
        .has_alpha = bpp == 32,
    };
}

/// Decode uncompressed 24-bit or 32-bit BMP into top-down RGB bytes.
pub fn decodeBmpRgb(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    if (data.len < 54 or data[0] != 'B' or data[1] != 'M') return JsPdfError.InvalidImage;
    const pixel_offset: usize = try readU32LE(data, 10);
    const w_signed = try readI32LE(data, 18);
    const h_signed = try readI32LE(data, 22);
    const bpp = try readU16LE(data, 28);
    if (w_signed <= 0 or h_signed == 0) return JsPdfError.CorruptImageData;
    if (bpp != 24 and bpp != 32) return JsPdfError.UnsupportedImageFormat;

    const width: usize = @intCast(w_signed);
    const top_down = h_signed < 0;
    const height: usize = @intCast(if (h_signed < 0) -h_signed else h_signed);
    const bytes_per_pixel: usize = bpp / 8;
    const row_size = ((width * bytes_per_pixel + 3) / 4) * 4;
    if (pixel_offset + row_size * height > data.len) return JsPdfError.CorruptImageData;

    let rgb = try unsafe { alloc.alloc(u8, width * height * 3) };
    let y: usize = 0;
    while (y < height) {
        const src_y = if (top_down) y else (height - 1 - y);
        const src_row = pixel_offset + src_y * row_size;
        let x: usize = 0;
        while (x < width) {
            const sp = src_row + x * bytes_per_pixel;
            const dp = (y * width + x) * 3;
            rgb[dp] = data[sp + 2]; // R
            rgb[dp + 1] = data[sp + 1]; // G
            rgb[dp + 2] = data[sp]; // B
            x += 1;
        }
        y += 1;
    }
    return rgb;
}

// ---------------------------------------------------------------------------
// GIF Header & LZW Decoder (ported from jsPDF GifReader)
// ---------------------------------------------------------------------------

/// Parse GIF87a / GIF89a Logical Screen Descriptor.
pub fn parseGifInfo(data: []const u8): !ImageProperties {
    if (data.len < 13) return JsPdfError.InvalidImage;
    if (!std.mem.eql(u8, data[0..6], "GIF87a") and !std.mem.eql(u8, data[0..6], "GIF89a")) {
        return JsPdfError.InvalidImage;
    }
    const width = try readU16LE(data, 6);
    const height = try readU16LE(data, 8);
    return .{
        .width = width,
        .height = height,
        .format = .Gif,
        .color_space = .DeviceRGB,
        .bits_per_component = 8,
        .has_alpha = false,
    };
}

/// GIF LZW index stream decompressor (matching jsPDF `GifReaderLZWOutputIndexStream`).
pub fn decodeGifLzw(
    alloc: std.mem.Allocator,
    code_stream: []const u8,
    min_code_size: u8,
    output_len: usize,
): ![]u8 {
    if (min_code_size < 2 or min_code_size > 11) return JsPdfError.CorruptImageData;
    const clear_code: u16 = @as(u16, 1) << @as(u4, @intCast(min_code_size));
    const eoi_code: u16 = clear_code + 1;

    let output = try unsafe { alloc.alloc(u8, output_len) };
    errdefer { unsafe { alloc.free(output); } }
    let out_pos: usize = 0;

    let prefix: [4096]u16 = [0; 4096];
    let suffix: [4096]u8 = [0; 4096];
    let stack: [4096]u8 = [0; 4096];

    let i: usize = 0;
    while (i < clear_code) {
        suffix[i] = @intCast(i);
        i += 1;
    }

    let code_size: u5 = @intCast(min_code_size + 1);
    let next_code: u16 = eoi_code + 1;
    let prev_code: u16 = 0xFFFF;
    let first_char: u8 = 0;

    let bit_buf: u32 = 0;
    let bit_count: u5 = 0;
    let byte_pos: usize = 0;

    while (out_pos < output_len) {
        while (bit_count < code_size) {
            if (byte_pos >= code_stream.len) break;
            bit_buf |= @as(u32, code_stream[byte_pos]) << bit_count;
            bit_count += 8;
            byte_pos += 1;
        }
        if (bit_count < code_size) break;
        const mask: u32 = (@as(u32, 1) << code_size) - 1;
        const code: u16 = @intCast(bit_buf & mask);
        bit_buf >>= code_size;
        bit_count -= code_size;

        if (code == clear_code) {
            code_size = @intCast(min_code_size + 1);
            next_code = eoi_code + 1;
            prev_code = 0xFFFF;
            continue;
        }
        if (code == eoi_code) break;

        let cur: u16 = code;
        let sp: usize = 0;
        if (cur >= next_code) {
            if (prev_code == 0xFFFF) return JsPdfError.CorruptImageData;
            stack[sp] = first_char;
            sp += 1;
            cur = prev_code;
        }
        while (cur >= clear_code and sp < 4096) {
            stack[sp] = suffix[cur];
            sp += 1;
            cur = prefix[cur];
        }
        first_char = suffix[cur];
        if (sp < 4096) {
            stack[sp] = first_char;
            sp += 1;
        }
        while (sp > 0 and out_pos < output_len) {
            sp -= 1;
            output[out_pos] = stack[sp];
            out_pos += 1;
        }

        if (prev_code != 0xFFFF and next_code < 4096) {
            prefix[next_code] = prev_code;
            suffix[next_code] = first_char;
            next_code += 1;
            if (next_code == (@as(u16, 1) << code_size) and code_size < 12) {
                code_size += 1;
            }
        }
        prev_code = code;
    }
    return output;
}

// ---------------------------------------------------------------------------
// WebP Header Parser (VP8 / VP8L / VP8X, ported from jsPDF WebPDecoder)
// ---------------------------------------------------------------------------

/// Parse WebP RIFF container (VP8 lossy, VP8L lossless, or VP8X extended) dimensions.
pub fn parseWebpInfo(data: []const u8): !ImageProperties {
    if (data.len < 30 or !std.mem.eql(u8, data[0..4], "RIFF") or !std.mem.eql(u8, data[8..12], "WEBP")) {
        return JsPdfError.InvalidImage;
    }
    const chunk_tag = data[12..16];
    if (std.mem.eql(u8, chunk_tag, "VP8 ")) {
        // Lossy VP8 bitstream header at offset 20
        if (data[23] != 0x9D or data[24] != 0x01 or data[25] != 0x2A) return JsPdfError.CorruptImageData;
        const w_raw = try readU16LE(data, 26);
        const h_raw = try readU16LE(data, 28);
        return .{
            .width = w_raw & 0x3FFF,
            .height = h_raw & 0x3FFF,
            .format = .Webp,
            .color_space = .DeviceRGB,
            .bits_per_component = 8,
            .has_alpha = false,
        };
    } else if (std.mem.eql(u8, chunk_tag, "VP8L")) {
        // Lossless VP8L: signature byte 0x2F at offset 20
        if (data[20] != 0x2F) return JsPdfError.CorruptImageData;
        const bits = try readU32LE(data, 21);
        const width = (bits & 0x3FFF) + 1;
        const height = ((bits >> 14) & 0x3FFF) + 1;
        const has_alpha = ((bits >> 28) & 1) != 0;
        return .{
            .width = width,
            .height = height,
            .format = .Webp,
            .color_space = .DeviceRGB,
            .bits_per_component = 8,
            .has_alpha = has_alpha,
        };
    } else if (std.mem.eql(u8, chunk_tag, "VP8X")) {
        const flags = data[20];
        const has_alpha = (flags & 0x10) != 0;
        const w_minus1 = @as(u32, data[24]) | (@as(u32, data[25]) << 8) | (@as(u32, data[26]) << 16);
        const h_minus1 = @as(u32, data[27]) | (@as(u32, data[28]) << 8) | (@as(u32, data[29]) << 16);
        return .{
            .width = w_minus1 + 1,
            .height = h_minus1 + 1,
            .format = .Webp,
            .color_space = .DeviceRGB,
            .bits_per_component = 8,
            .has_alpha = has_alpha,
        };
    }
    return JsPdfError.UnsupportedImageFormat;
}

/// Unified image metadata inspector (jsPDF `getImageProperties`).
pub fn getImageProperties(data: []const u8): !ImageProperties {
    const fmt = detectImageFormat(data);
    return switch (fmt) {
        .Jpeg => parseJpegInfo(data),
        .Png => parsePngInfo(data),
        .Bmp => parseBmpInfo(data),
        .Gif => parseGifInfo(data),
        .Webp => parseWebpInfo(data),
        .Unknown => JsPdfError.UnsupportedImageFormat,
    };
}

/// Prepare an `ImageResource` ready for embedding as a PDF Image XObject.
/// JPEG bytes are embedded directly with `/DCTDecode`; PNG & BMP are Flate-compressed via `cap:zlib` with optional `/SMask`.
pub fn prepareImageResource(
    alloc: std.mem.Allocator,
    raw_bytes: []const u8,
    alias: []const u8,
    index: usize,
): !ImageResource {
    const fmt = detectImageFormat(raw_bytes);
    const alias_copy = try unsafe { alloc.dupe(u8, alias) };
    errdefer { unsafe { alloc.free(alias_copy); } }

    switch (fmt) {
        .Jpeg => {
            const props = try parseJpegInfo(raw_bytes);
            const data_copy = try unsafe { alloc.dupe(u8, raw_bytes) };
            return .{
                .alias = alias_copy,
                .index = index,
                .width = props.width,
                .height = props.height,
                .format = .Jpeg,
                .color_space = props.color_space,
                .bits_per_component = props.bits_per_component,
                .filter = "/DCTDecode",
                .data = data_copy,
                .smask = null,
                .palette = null,
            };
        },
        .Png => {
            let png = try decodePng(alloc, raw_bytes);
            defer png.deinit(alloc);
            const compressed = compressZlib(alloc, png.rgb_or_gray) catch return JsPdfError.CompressionFailed;
            errdefer { unsafe { alloc.free(compressed); } }
            let smask_compressed: ([]u8)? = null;
            if (a := png.alpha) {
                smask_compressed = compressZlib(alloc, a) catch return JsPdfError.CompressionFailed;
            }
            return .{
                .alias = alias_copy,
                .index = index,
                .width = png.width,
                .height = png.height,
                .format = .Png,
                .color_space = png.color_space,
                .bits_per_component = 8,
                .filter = "/FlateDecode",
                .data = compressed,
                .smask = smask_compressed,
                .palette = null,
            };
        },
        .Bmp => {
            const props = try parseBmpInfo(raw_bytes);
            const rgb = try decodeBmpRgb(alloc, raw_bytes);
            defer { unsafe { alloc.free(rgb); } }
            const compressed = compressZlib(alloc, rgb) catch return JsPdfError.CompressionFailed;
            return .{
                .alias = alias_copy,
                .index = index,
                .width = props.width,
                .height = props.height,
                .format = .Bmp,
                .color_space = .DeviceRGB,
                .bits_per_component = 8,
                .filter = "/FlateDecode",
                .data = compressed,
                .smask = null,
                .palette = null,
            };
        },
        else => return JsPdfError.UnsupportedImageFormat,
    }
}
