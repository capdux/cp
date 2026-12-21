// Pure CP port of jsPDF 4.2.1 PNG encoder, optimal scanline predictor selection, and PNG color/alpha/16-bit helpers (using cap:zlib).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { compressZlib, crc32 } from "cap:deflate";
import { JsPdfError } from "./types.cp";
import { applyPngScanlineFilter } from "./filters.cp";

/// Standard 8-byte PNG signature.
pub const PNG_SIGNATURE: [8]u8 = [ 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A ];

/// PNG color type codes (RFC 2083).
pub enum PngColorType {
    Grayscale,
    TruecolorRgb,
    Indexed,
    GrayscaleAlpha,
    TruecolorRgba,

    pub fn code(): u8 {
        return switch (_) {
            .Grayscale => 0,
            .TruecolorRgb => 2,
            .Indexed => 3,
            .GrayscaleAlpha => 4,
            .TruecolorRgba => 6,
        };
    }

    pub fn bytesPerPixel(): usize {
        return switch (_) {
            .Grayscale => 1,
            .TruecolorRgb => 3,
            .Indexed => 1,
            .GrayscaleAlpha => 2,
            .TruecolorRgba => 4,
        };
    }
}

/// Choose the optimal PNG scanline filter (0..4) minimizing sum of absolute signed residuals (matching jsPDF `getIndexOfSmallestSum`).
pub fn selectBestPngFilter(
    alloc: std.mem.Allocator,
    line: []const u8,
    prev_line: ([]const u8)?,
    bpp: usize,
): ![]u8 {
    let best_buf: ([]u8)? = null;
    errdefer if (b := best_buf) unsafe { alloc.free(b); }
    let best_score: usize = std.math.maxInt(usize);

    let f: u8 = 0;
    while (f <= 4) {
        const candidate = try applyPngScanlineFilter(alloc, line, prev_line, bpp, f);
        let score: usize = 0;
        let i: usize = 1;
        while (i < candidate.len) {
            const v = candidate[i];
            score += if (v < 128) v else (256 - @as(usize, v));
            i += 1;
        }
        if (score < best_score) {
            best_score = score;
            if (old := best_buf) unsafe { alloc.free(old); }
            best_buf = candidate;
        } else {
            unsafe { alloc.free(candidate); }
        }
        f += 1;
    }
    return best_buf.?;
}

fn appendPngChunk(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    chunk_type: *const [4]u8,
    payload: []const u8,
): !void {
    let len_be: [4]u8 = undefined;
    std.mem.writeInt(u32, &len_be, @intCast(payload.len), .big);
    try out.appendSlice(alloc, &len_be);

    const crc_start = out.items.len;
    try out.appendSlice(alloc, chunk_type);
    try out.appendSlice(alloc, payload);

    const checksum = crc32(out.items[crc_start..]);
    let crc_be: [4]u8 = undefined;
    std.mem.writeInt(u32, &crc_be, checksum, .big);
    try out.appendSlice(alloc, &crc_be);
}

/// Encode raw 8-bit pixels (Grayscale, RGB, Grayscale+Alpha, or RGBA) into a valid PNG binary using `cap:zlib`.
pub fn encodePng(
    alloc: std.mem.Allocator,
    pixels: []const u8,
    width: u32,
    height: u32,
    color_type: PngColorType,
    use_optimal_filter: bool,
): ![]u8 {
    const bpp = color_type.bytesPerPixel();
    const stride = @as(usize, width) * bpp;
    if (width == 0 or height == 0 or pixels.len < stride * height) {
        return JsPdfError.InvalidImage;
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, &PNG_SIGNATURE);

    // IHDR chunk (13 bytes)
    let ihdr: [13]u8 = undefined;
    std.mem.writeInt(u32, ihdr[0..4], width, .big);
    std.mem.writeInt(u32, ihdr[4..8], height, .big);
    ihdr[8] = 8; // bit depth
    ihdr[9] = color_type.code();
    ihdr[10] = 0; // compression method (deflate)
    ihdr[11] = 0; // filter method
    ihdr[12] = 0; // interlace method (none)
    try appendPngChunk(alloc, &out, "IHDR", &ihdr);

    // Build filtered scanlines
    let raw_scanlines = OwnedBytes.init(alloc);

    let y: usize = 0;
    while (y < height) {
        const line = pixels[y * stride .. (y + 1) * stride];
        const prev: ([]const u8)? = if (y > 0) pixels[(y - 1) * stride .. y * stride] else null;
        if (use_optimal_filter) {
            const filtered = try selectBestPngFilter(alloc, line, prev, bpp);
            defer { unsafe { alloc.free(filtered); } }
            try raw_scanlines.appendSlice(filtered);
        } else {
            try raw_scanlines.appendByte(0);
            try raw_scanlines.appendSlice(line);
        }
        y += 1;
    }

    const compressed = compressZlib(alloc, raw_scanlines.items) catch return JsPdfError.CompressionFailed;
    defer { unsafe { alloc.free(compressed); } }
    try appendPngChunk(alloc, &out, "IDAT", compressed);

    // IEND chunk
    try appendPngChunk(alloc, &out, "IEND", "");
    return out.toOwnedSlice(alloc);
}

/// Downsample 16-bit big-endian PNG samples to 8-bit samples (matching jsPDF `convertUint16ArrayToUint8Array`).
pub fn convert16BitTo8Bit(alloc: std.mem.Allocator, data_16be: []const u8): ![]u8 {
    const count = data_16be.len / 2;
    let out = try unsafe { alloc.alloc(u8, count) };
    let i: usize = 0;
    while (i < count) {
        out[i] = data_16be[i * 2];
        i += 1;
    }
    return out;
}

/// Verify PNG chunk CRC32 checksums across the entire file using `cap:zlib` `crc32`.
pub fn verifyPngChecksums(png_bytes: []const u8): bool {
    if (png_bytes.len < 8 or !std.mem.eql(u8, png_bytes[0..8], &PNG_SIGNATURE)) return false;
    let pos: usize = 8;
    while (pos + 12 <= png_bytes.len) {
        const chunk_len: usize = (@as(usize, png_bytes[pos]) << 24) |
            (@as(usize, png_bytes[pos + 1]) << 16) |
            (@as(usize, png_bytes[pos + 2]) << 8) |
            @as(usize, png_bytes[pos + 3]);
        const crc_pos = pos + 8 + chunk_len;
        if (crc_pos + 4 > png_bytes.len) return false;
        const expected = (@as(u32, png_bytes[crc_pos]) << 24) |
            (@as(u32, png_bytes[crc_pos + 1]) << 16) |
            (@as(u32, png_bytes[crc_pos + 2]) << 8) |
            @as(u32, png_bytes[crc_pos + 3]);
        const actual = crc32(png_bytes[pos + 4 .. crc_pos]);
        if (actual != expected) return false;
        if (std.mem.eql(u8, png_bytes[pos + 4 .. pos + 8], "IEND")) return true;
        pos = crc_pos + 4;
    }
    return false;
}
