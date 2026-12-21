// clipboard_win::dib_codec — Windows BITMAPINFOHEADER / CF_DIB / CF_DIBV5 image header codec
const std = @import("std");
import { ClipboardError } from "./types.cp";
import { BITMAP_FILE_HEADER_SIZE, BITMAP_INFO_HEADER_MIN_SIZE } from "./utils.cp";

/// Win32 DIB compression methods (`BI_*`).
pub const DibCompression = enum(u32) {
    Rgb = 0,
    Rle8 = 1,
    Rle4 = 2,
    Bitfields = 3,
    Jpeg = 4,
    Png = 5,
    AlphaBitfields = 6,

    pub static fn fromRaw(val: u32): DibCompression? {
        return switch (val) {
            0 => .Rgb,
            1 => .Rle8,
            2 => .Rle4,
            3 => .Bitfields,
            4 => .Jpeg,
            5 => .Png,
            6 => .AlphaBitfields,
            else => null,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Rgb => "BI_RGB",
            .Rle8 => "BI_RLE8",
            .Rle4 => "BI_RLE4",
            .Bitfields => "BI_BITFIELDS",
            .Jpeg => "BI_JPEG",
            .Png => "BI_PNG",
            .AlphaBitfields => "BI_ALPHABITFIELDS",
        };
    }
};

/// Parsed Windows `BITMAPINFOHEADER` (40 bytes) describing a `CF_DIB` clipboard bitmap.
pub struct BitmapInfoHeader {
    pub size: u32,
    pub width: i32,
    pub height: i32,
    pub planes: u16,
    pub bit_count: u16,
    pub compression: u32,
    pub size_image: u32,
    pub x_pels_per_meter: i32,
    pub y_pels_per_meter: i32,
    pub clr_used: u32,
    pub clr_important: u32,

    /// Parse a 40-byte `BITMAPINFOHEADER` from the start of a `CF_DIB` payload.
    pub static fn parse(dib: []const u8): !BitmapInfoHeader {
        if (dib.len < BITMAP_INFO_HEADER_MIN_SIZE) return ClipboardError.InvalidBitmapHeader;
        const sz = std.mem.readInt(u32, dib[0..4], .little);
        if (sz < BITMAP_INFO_HEADER_MIN_SIZE or sz > dib.len) return ClipboardError.InvalidBitmapHeader;
        return .{
            .size = sz,
            .width = std.mem.readInt(i32, dib[4..8], .little),
            .height = std.mem.readInt(i32, dib[8..12], .little),
            .planes = std.mem.readInt(u16, dib[12..14], .little),
            .bit_count = std.mem.readInt(u16, dib[14..16], .little),
            .compression = std.mem.readInt(u32, dib[16..20], .little),
            .size_image = std.mem.readInt(u32, dib[20..24], .little),
            .x_pels_per_meter = std.mem.readInt(i32, dib[24..28], .little),
            .y_pels_per_meter = std.mem.readInt(i32, dib[28..32], .little),
            .clr_used = std.mem.readInt(u32, dib[32..36], .little),
            .clr_important = std.mem.readInt(u32, dib[36..40], .little),
        };
    }

    /// Serialize this `BITMAPINFOHEADER` into a 40-byte little-endian buffer.
    pub fn toBytes(): [BITMAP_INFO_HEADER_MIN_SIZE]u8 {
        let out: [BITMAP_INFO_HEADER_MIN_SIZE]u8 = std.mem.zeroes([BITMAP_INFO_HEADER_MIN_SIZE]u8);
        std.mem.writeInt(u32, out[0..4], _.size, .little);
        std.mem.writeInt(i32, out[4..8], _.width, .little);
        std.mem.writeInt(i32, out[8..12], _.height, .little);
        std.mem.writeInt(u16, out[12..14], _.planes, .little);
        std.mem.writeInt(u16, out[14..16], _.bit_count, .little);
        std.mem.writeInt(u32, out[16..20], _.compression, .little);
        std.mem.writeInt(u32, out[20..24], _.size_image, .little);
        std.mem.writeInt(i32, out[24..28], _.x_pels_per_meter, .little);
        std.mem.writeInt(i32, out[28..32], _.y_pels_per_meter, .little);
        std.mem.writeInt(u32, out[32..36], _.clr_used, .little);
        std.mem.writeInt(u32, out[36..40], _.clr_important, .little);
        return out;
    }

    /// Absolute image width in pixels.
    pub fn absWidth(): u32 {
        return if (_.width < 0) @intCast(-_.width) else @intCast(_.width);
    }

    /// Absolute image height in pixels (negative height indicates top-down DIB).
    pub fn absHeight(): u32 {
        return if (_.height < 0) @intCast(-_.height) else @intCast(_.height);
    }

    pub fn isTopDown(): bool {
        return _.height < 0;
    }

    /// Compute 4-byte aligned scanline stride in bytes.
    pub fn rowStrideBytes(): usize {
        const bits_per_row = @as(usize, _.absWidth()) * @as(usize, _.bit_count);
        return ((bits_per_row + 31) / 32) * 4;
    }

    /// Compute number of palette color table entries (RGBQUAD = 4 bytes each).
    pub fn paletteEntryCount(): usize {
        if (_.clr_used > 0) return @as(usize, _.clr_used);
        if (_.bit_count <= 8) return @as(usize, 1) << @intCast(_.bit_count);
        return 0;
    }

    /// Compute byte offset of pixel data within the `CF_DIB` payload.
    pub fn pixelDataOffset(): usize {
        let extra_masks: usize = 0;
        if (_.size == BITMAP_INFO_HEADER_MIN_SIZE and (_.compression == 3 or _.compression == 6)) {
            extra_masks = if (_.compression == 6) 16 else 12;
        }
        return @as(usize, _.size) + extra_masks + _.paletteEntryCount() * 4;
    }

    /// Expected uncompressed pixel buffer size in bytes.
    pub fn expectedPixelBytes(): usize {
        return _.rowStrideBytes() * @as(usize, _.absHeight());
    }

    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        const comp_name = if (c := DibCompression.fromRaw(_.compression)) c.name() else "UNKNOWN";
        return try std.fmt.allocPrint(
            allocator,
            "{d}x{d}@{d}bpp ({s}, stride={d}, top_down={})",
            .{ _.absWidth(), _.absHeight(), _.bit_count, comp_name, _.rowStrideBytes(), _.isTopDown() },
        );
    }
}

/// Build a valid uncompressed 32-bit BGRA `CF_DIB` payload from raw RGBA8888 pixels.
pub fn buildBgra32DibFromRgba(allocator: std.mem.Allocator, width: u32, height: u32, rgba: []const u8): ![]u8 {
    const pixel_count = @as(usize, width) * @as(usize, height);
    if (rgba.len != pixel_count * 4) return ClipboardError.InvalidBitmapHeader;

    const hdr = BitmapInfoHeader{
        .size = BITMAP_INFO_HEADER_MIN_SIZE,
        .width = @intCast(width),
        .height = -@as(i32, @intCast(height)), // top-down DIB
        .planes = 1,
        .bit_count = 32,
        .compression = 0, // BI_RGB
        .size_image = @intCast(pixel_count * 4),
        .x_pels_per_meter = 2835,
        .y_pels_per_meter = 2835,
        .clr_used = 0,
        .clr_important = 0,
    };

    const hdr_bytes = hdr.toBytes();
    let out = try unsafe { allocator.alloc(u8, BITMAP_INFO_HEADER_MIN_SIZE + pixel_count * 4) };
    @memcpy(out[0..BITMAP_INFO_HEADER_MIN_SIZE], &hdr_bytes);

    let i: usize = 0;
    while (i < pixel_count) : (i += 1) {
        const src_off = i * 4;
        const dst_off = BITMAP_INFO_HEADER_MIN_SIZE + i * 4;
        out[dst_off + 0] = rgba[src_off + 2]; // B
        out[dst_off + 1] = rgba[src_off + 1]; // G
        out[dst_off + 2] = rgba[src_off + 0]; // R
        out[dst_off + 3] = rgba[src_off + 3]; // A
    }
    return out;
}

/// Build a full `.bmp` file buffer (14-byte `BITMAPFILEHEADER` + `CF_DIB`) from RGBA8888 pixels.
pub fn buildBmpFromRgba(allocator: std.mem.Allocator, width: u32, height: u32, rgba: []const u8): ![]u8 {
    const dib = try buildBgra32DibFromRgba(allocator, width, height, rgba);
    defer { unsafe { allocator.free(dib); } }

    const total = BITMAP_FILE_HEADER_SIZE + dib.len;
    let out = try unsafe { allocator.alloc(u8, total) };
    out[0] = 'B';
    out[1] = 'M';
    std.mem.writeInt(u32, out[2..6], @intCast(total), .little);
    std.mem.writeInt(u32, out[6..10], 0, .little);
    std.mem.writeInt(u32, out[10..14], @intCast(BITMAP_FILE_HEADER_SIZE + BITMAP_INFO_HEADER_MIN_SIZE), .little);
    @memcpy(out[BITMAP_FILE_HEADER_SIZE..], dib);
    return out;
}

/// Validate that a `CF_DIB` payload has a consistent header and enough bytes for its pixel data.
pub fn validateDibPayload(dib: []const u8): !BitmapInfoHeader {
    const hdr = try BitmapInfoHeader.parse(dib);
    if (hdr.planes != 1) return ClipboardError.InvalidBitmapHeader;
    const pix_off = hdr.pixelDataOffset();
    if (pix_off > dib.len) return ClipboardError.InvalidBitmapHeader;
    if (hdr.compression == 0 and pix_off + hdr.expectedPixelBytes() > dib.len) {
        return ClipboardError.InvalidBitmapHeader;
    }
    return hdr;
}
