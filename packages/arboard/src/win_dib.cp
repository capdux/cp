// arboard::win_dib — Windows CF_DIBV5 (BITMAPV5HEADER 124-byte) RGBA image codec (src/platform/windows.rs)
const std = @import("std");
import { ArboardError, ImageData } from "./common.cp";

/// Size of Windows `BITMAPV5HEADER` (124 bytes).
pub const BITMAPV5HEADER_SIZE: usize = 124;

/// Win32 `BI_BITFIELDS` compression constant and `LCS_sRGB` color space signature (`"sRGB"`).
pub const BI_RGB: u32 = 0;
pub const BI_BITFIELDS: u32 = 3;
pub const LCS_SRGB: u32 = 0x73524742;
pub const LCS_GM_IMAGES: u32 = 4;

/// Parsed Windows `BITMAPV5HEADER` metadata for lossless 32-bit RGBA `CF_DIBV5` transfer.
pub struct BitmapV5Header {
    pub size: u32 = BITMAPV5HEADER_SIZE,
    pub width: i32,
    pub height: i32,
    pub planes: u16 = 1,
    pub bit_count: u16 = 32,
    pub compression: u32 = BI_BITFIELDS,
    pub size_image: u32,
    pub red_mask: u32 = 0x00FF0000,
    pub green_mask: u32 = 0x0000FF00,
    pub blue_mask: u32 = 0x000000FF,
    pub alpha_mask: u32 = 0xFF000000,
    pub cs_type: u32 = LCS_SRGB,
    pub intent: u32 = LCS_GM_IMAGES,

    pub static fn forImage(width: usize, height: usize): BitmapV5Header {
        return .{
            .width = @intCast(width),
            .height = -@as(i32, @intCast(height)), // top-down DIBV5
            .size_image = @intCast(width * height * 4),
        };
    }

    pub fn toBytes(): [BITMAPV5HEADER_SIZE]u8 {
        let buf: [BITMAPV5HEADER_SIZE]u8 = std.mem.zeroes([BITMAPV5HEADER_SIZE]u8);
        std.mem.writeInt(u32, buf[0..4], _.size, .little);
        std.mem.writeInt(i32, buf[4..8], _.width, .little);
        std.mem.writeInt(i32, buf[8..12], _.height, .little);
        std.mem.writeInt(u16, buf[12..14], _.planes, .little);
        std.mem.writeInt(u16, buf[14..16], _.bit_count, .little);
        std.mem.writeInt(u32, buf[16..20], _.compression, .little);
        std.mem.writeInt(u32, buf[20..24], _.size_image, .little);
        std.mem.writeInt(u32, buf[40..44], _.red_mask, .little);
        std.mem.writeInt(u32, buf[44..48], _.green_mask, .little);
        std.mem.writeInt(u32, buf[48..52], _.blue_mask, .little);
        std.mem.writeInt(u32, buf[52..56], _.alpha_mask, .little);
        std.mem.writeInt(u32, buf[56..60], _.cs_type, .little);
        std.mem.writeInt(u32, buf[108..112], _.intent, .little);
        return buf;
    }

    pub static fn parse(data: []const u8): !BitmapV5Header {
        if (data.len < BITMAPV5HEADER_SIZE) return ArboardError.ConversionFailure;
        const sz = std.mem.readInt(u32, data[0..4], .little);
        if (sz < BITMAPV5HEADER_SIZE) return ArboardError.ConversionFailure;
        return .{
            .size = sz,
            .width = std.mem.readInt(i32, data[4..8], .little),
            .height = std.mem.readInt(i32, data[8..12], .little),
            .planes = std.mem.readInt(u16, data[12..14], .little),
            .bit_count = std.mem.readInt(u16, data[14..16], .little),
            .compression = std.mem.readInt(u32, data[16..20], .little),
            .size_image = std.mem.readInt(u32, data[20..24], .little),
            .red_mask = std.mem.readInt(u32, data[40..44], .little),
            .green_mask = std.mem.readInt(u32, data[44..48], .little),
            .blue_mask = std.mem.readInt(u32, data[48..52], .little),
            .alpha_mask = std.mem.readInt(u32, data[52..56], .little),
            .cs_type = std.mem.readInt(u32, data[56..60], .little),
            .intent = std.mem.readInt(u32, data[108..112], .little),
        };
    }

    pub fn absWidth(): usize {
        return if (_.width < 0) @intCast(-_.width) else @intCast(_.width);
    }

    pub fn absHeight(): usize {
        return if (_.height < 0) @intCast(-_.height) else @intCast(_.height);
    }

    pub fn isTopDown(): bool {
        return _.height < 0;
    }
}

/// Encode an `ImageData` (RGBA8888) into a Windows `CF_DIBV5` payload (top-down BGRA32).
pub fn encodeImageToDibV5(allocator: std.mem.Allocator, img: ImageData): ![]u8 {
    if (img.width == 0 or img.height == 0) return ArboardError.InvalidImageData;
    const hdr = BitmapV5Header.forImage(img.width, img.height);
    const hdr_bytes = hdr.toBytes();
    const bgra = try img.toBgra(allocator);
    defer { unsafe { allocator.free(bgra); } }

    let out = try unsafe { allocator.alloc(u8, BITMAPV5HEADER_SIZE + bgra.len) };
    @memcpy(out[0..BITMAPV5HEADER_SIZE], &hdr_bytes);
    @memcpy(out[BITMAPV5HEADER_SIZE..], bgra);
    return out;
}

/// Decode a Windows `CF_DIBV5` 32-bit payload back into an RGBA8888 `ImageData`.
pub fn decodeImageFromDibV5(allocator: std.mem.Allocator, dibv5: []const u8): !ImageData {
    const hdr = try BitmapV5Header.parse(dibv5);
    if (hdr.bit_count != 32) return ArboardError.ConversionFailure;
    const w = hdr.absWidth();
    const h = hdr.absHeight();
    const pix_bytes = w * h * 4;
    const start = @as(usize, hdr.size);
    if (start + pix_bytes > dibv5.len) return ArboardError.ConversionFailure;

    let rgba = try unsafe { allocator.alloc(u8, pix_bytes) };
    const row_len = w * 4;
    let y: usize = 0;
    while (y < h) : (y += 1) {
        const src_y = if (hdr.isTopDown()) y else (h - 1 - y);
        const src_row = dibv5[start + src_y * row_len .. start + (src_y + 1) * row_len];
        let dst_row = rgba[y * row_len .. (y + 1) * row_len];
        let x: usize = 0;
        while (x < row_len) : (x += 4) {
            dst_row[x + 0] = src_row[x + 2]; // R
            dst_row[x + 1] = src_row[x + 1]; // G
            dst_row[x + 2] = src_row[x + 0]; // B
            dst_row[x + 3] = src_row[x + 3]; // A
        }
    }
    return .{ .width = w, .height = h, .bytes = rgba };
}

/// Check if a `CF_DIBV5` buffer carries valid 32-bit BGRA bitfield masks.
pub fn isStandardBgraV5(hdr: BitmapV5Header): bool {
    return hdr.bit_count == 32 and
        hdr.red_mask == 0x00FF0000 and
        hdr.green_mask == 0x0000FF00 and
        hdr.blue_mask == 0x000000FF and
        hdr.alpha_mask == 0xFF000000;
}
