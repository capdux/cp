// arboard::image_codec — Lossless PNG/BMP/pixel-format helpers for cross-platform clipboard images
const std = @import("std");
import { ArboardError, ImageData } from "./common.cp";

/// Standard 8-byte PNG file signature.
pub const PNG_SIGNATURE: []const u8 = "\x89PNG\r\n\x1a\n";

/// Parsed PNG IHDR header metadata.
pub struct PngHeader {
    pub width: u32,
    pub height: u32,
    pub bit_depth: u8,
    pub color_type: u8,
    pub compression: u8,
    pub filter_method: u8,
    pub interlace: u8,

    pub fn isRgba8(): bool {
        return _.bit_depth == 8 and _.color_type == 6;
    }
}

/// Compute standard IEEE 802.3 CRC-32 checksum used in PNG chunks.
pub fn crc32(data: []const u8): u32 {
    let crc: u32 = 0xFFFFFFFF;
    for (b of data) {
        crc ^= @as(u32, b);
        let bit: usize = 0;
        while (bit < 8) : (bit += 1) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}

/// Compute RFC 1950 Adler-32 checksum used in zlib/IDAT streams.
pub fn adler32(data: []const u8): u32 {
    let a: u32 = 1;
    let b: u32 = 0;
    for (byte of data) {
        a = (a + @as(u32, byte)) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

fn appendPngChunk(allocator: std.mem.Allocator, out: *std.ArrayList(u8), chunk_type: []const u8, payload: []const u8): !void {
    let len_be: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &len_be, @intCast(payload.len), .big);
    try out.appendSlice(allocator, &len_be);

    const crc_start = out.items.len;
    try out.appendSlice(allocator, chunk_type);
    try out.appendSlice(allocator, payload);
    const checksum = crc32(out.items[crc_start..]);

    let crc_be: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &crc_be, checksum, .big);
    try out.appendSlice(allocator, &crc_be);
}

/// Encode an `ImageData` (RGBA8888) into a valid uncompressed (stored-deflate) PNG byte stream.
pub fn encodePngUncompressed(allocator: std.mem.Allocator, img: ImageData): ![]u8 {
    if (img.width == 0 or img.height == 0) return ArboardError.InvalidImageData;

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, PNG_SIGNATURE);

    // IHDR chunk (13 bytes)
    let ihdr: [13]u8 = std.mem.zeroes([13]u8);
    std.mem.writeInt(u32, ihdr[0..4], @intCast(img.width), .big);
    std.mem.writeInt(u32, ihdr[4..8], @intCast(img.height), .big);
    ihdr[8] = 8; // bit depth = 8
    ihdr[9] = 6; // color type = RGBA
    try appendPngChunk(allocator, &out, "IHDR", &ihdr);

    // Raw scanlines with filter byte 0 per row
    const row_bytes = img.width * 4;
    let raw_scan: std.ArrayList(u8) = .empty;
    defer raw_scan.deinit(allocator);
    let y: usize = 0;
    while (y < img.height) : (y += 1) {
        try raw_scan.append(allocator, 0); // filter type None
        const off = y * row_bytes;
        try raw_scan.appendSlice(allocator, img.bytes[off .. off + row_bytes]);
    }

    // Wrap raw_scan in zlib stored blocks (RFC 1950 + RFC 1951)
    let zlib: std.ArrayList(u8) = .empty;
    defer zlib.deinit(allocator);
    try zlib.append(allocator, 0x78); // CMF
    try zlib.append(allocator, 0x01); // FLG

    let pos: usize = 0;
    while (pos < raw_scan.items.len) {
        const rem = raw_scan.items.len - pos;
        const blk_len: u16 = if (rem > 65535) 65535 else @intCast(rem);
        const is_final: u8 = if (pos + @as(usize, blk_len) >= raw_scan.items.len) 1 else 0;
        try zlib.append(allocator, is_final);
        let l_le: [2]u8 = std.mem.zeroes([2]u8);
        let nl_le: [2]u8 = std.mem.zeroes([2]u8);
        std.mem.writeInt(u16, &l_le, blk_len, .little);
        std.mem.writeInt(u16, &nl_le, ~blk_len, .little);
        try zlib.appendSlice(allocator, &l_le);
        try zlib.appendSlice(allocator, &nl_le);
        try zlib.appendSlice(allocator, raw_scan.items[pos .. pos + @as(usize, blk_len)]);
        pos += @as(usize, blk_len);
    }

    let adler_be: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &adler_be, adler32(raw_scan.items), .big);
    try zlib.appendSlice(allocator, &adler_be);

    try appendPngChunk(allocator, &out, "IDAT", zlib.items);
    try appendPngChunk(allocator, &out, "IEND", &.{});
    return try out.toOwnedSlice(allocator);
}

/// Validate PNG signature and parse the IHDR header from a PNG buffer.
pub fn parsePngHeader(png_bytes: []const u8): !PngHeader {
    if (png_bytes.len < 33) return ArboardError.ConversionFailure;
    if (!std.mem.eql(u8, png_bytes[0..8], PNG_SIGNATURE)) return ArboardError.ConversionFailure;
    if (!std.mem.eql(u8, png_bytes[12..16], "IHDR")) return ArboardError.ConversionFailure;
    return .{
        .width = std.mem.readInt(u32, png_bytes[16..20], .big),
        .height = std.mem.readInt(u32, png_bytes[20..24], .big),
        .bit_depth = png_bytes[24],
        .color_type = png_bytes[25],
        .compression = png_bytes[26],
        .filter_method = png_bytes[27],
        .interlace = png_bytes[28],
    };
}

/// Flip an `ImageData` vertically (useful for bottom-up Windows DIB <-> top-down RGBA conversion).
pub fn flipVertical(allocator: std.mem.Allocator, img: ImageData): !ImageData {
    let out = try allocator.alloc(u8, img.bytes.len);
    const row_bytes = img.width * 4;
    let y: usize = 0;
    while (y < img.height) : (y += 1) {
        const src_off = y * row_bytes;
        const dst_off = (img.height - 1 - y) * row_bytes;
        @memcpy(out[dst_off .. dst_off + row_bytes], img.bytes[src_off .. src_off + row_bytes]);
    }
    return .{
        .width = img.width,
        .height = img.height,
        .bytes = out,
    };
}

/// Premultiply RGB channels by alpha in-place (for macOS `NSBitmapImageRep` interoperability).
pub fn premultiplyAlpha(img: *ImageData) {
    let i: usize = 0;
    while (i + 3 < img.bytes.len) : (i += 4) {
        const a = @as(u16, img.bytes[i + 3]);
        img.bytes[i + 0] = @intCast((@as(u16, img.bytes[i + 0]) * a + 127) / 255);
        img.bytes[i + 1] = @intCast((@as(u16, img.bytes[i + 1]) * a + 127) / 255);
        img.bytes[i + 2] = @intCast((@as(u16, img.bytes[i + 2]) * a + 127) / 255);
    }
}
