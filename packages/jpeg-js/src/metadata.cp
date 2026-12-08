// JFIF/EXIF/Adobe metadata inspection and image quality metrics (MSE/PSNR) for jpeg-js.
const std = @import("std");
import {
    JpegError,
    MARKER_SOI,
    MARKER_EOI,
    MARKER_SOF0,
    MARKER_SOF1,
    MARKER_SOF2,
    MARKER_APP0,
    MARKER_APP1,
    MARKER_APP14,
    MARKER_COM,
    MARKER_SOS,
    MARKER_RST0,
    MARKER_RST7,
} from "./tables.cp";

pub struct JfifInfo {
    version_major: u8 = 0,
    version_minor: u8 = 0,
    density_units: u8 = 0,
    x_density: u16 = 0,
    y_density: u16 = 0,
    thumb_width: u8 = 0,
    thumb_height: u8 = 0,
}

pub struct AdobeInfo {
    version: u16 = 0,
    flags0: u16 = 0,
    flags1: u16 = 0,
    color_transform: u8 = 0,
}

pub struct JpegMetadata {
    width: u32 = 0,
    height: u32 = 0,
    precision: u8 = 8,
    num_components: u8 = 0,
    is_progressive: bool = false,
    has_jfif: bool = false,
    jfif: JfifInfo = JfifInfo{},
    has_adobe: bool = false,
    adobe: AdobeInfo = AdobeInfo{},
    exif_orientation: u16? = null,
    comment_count: usize = 0,
}

fn readBE16(data: []const u8, pos: usize): !u16 {
    if (pos + 2 > data.len) return JpegError.UnexpectedEof;
    return (@as(u16, data[pos]) << 8) | @as(u16, data[pos + 1]);
}

fn readU16Order(data: []const u8, pos: usize, little_endian: bool): u16? {
    if (pos + 2 > data.len) return null;
    if (little_endian) {
        return @as(u16, data[pos]) | (@as(u16, data[pos + 1]) << 8);
    }
    return (@as(u16, data[pos]) << 8) | @as(u16, data[pos + 1]);
}

fn readU32Order(data: []const u8, pos: usize, little_endian: bool): u32? {
    if (pos + 4 > data.len) return null;
    if (little_endian) {
        return @as(u32, data[pos]) |
            (@as(u32, data[pos + 1]) << 8) |
            (@as(u32, data[pos + 2]) << 16) |
            (@as(u32, data[pos + 3]) << 24);
    }
    return (@as(u32, data[pos]) << 24) |
        (@as(u32, data[pos + 1]) << 16) |
        (@as(u32, data[pos + 2]) << 8) |
        @as(u32, data[pos + 3]);
}

/// Extract TIFF Orientation tag (0x0112) from an EXIF APP1 payload (`Exif\0\0...`).
pub fn parseExifOrientation(exif_seg: []const u8): u16? {
    if (exif_seg.len < 14 or !std.mem.startsWith(u8, exif_seg, "Exif\x00\x00")) return null;
    const tiff = exif_seg[6..];
    const little_endian = if (tiff[0] == 'I' and tiff[1] == 'I')
        true
    else if (tiff[0] == 'M' and tiff[1] == 'M')
        false
    else
        return null;

    const magic = readU16Order(tiff, 2, little_endian) orelse return null;
    if (magic != 42) return null;
    const ifd0_off: usize = @intCast(readU32Order(tiff, 4, little_endian) orelse return null);
    if (ifd0_off + 2 > tiff.len) return null;

    const entry_count = readU16Order(tiff, ifd0_off, little_endian) orelse return null;
    let p = ifd0_off + 2;
    for (i of 0..entry_count) {
        * = i;
        if (p + 12 > tiff.len) break;
        const tag = readU16Order(tiff, p, little_endian) orelse break;
        if (tag == 0x0112) {
            return readU16Order(tiff, p + 8, little_endian);
        }
        p += 12;
    }
    return null;
}

/// Quickly inspect JPEG dimensions, JFIF/Adobe/EXIF headers, and comment count without decoding pixels.
pub fn inspectJpeg(data: []const u8): !JpegMetadata {
    if (data.len < 2 or data[0] != 0xFF or data[1] != MARKER_SOI) {
        return JpegError.InvalidSoi;
    }
    let meta = JpegMetadata{};
    let pos: usize = 2;

    while (pos < data.len) {
        while (pos < data.len and data[pos] != 0xFF) pos += 1;
        while (pos < data.len and data[pos] == 0xFF) pos += 1;
        if (pos >= data.len) break;
        const marker = data[pos];
        pos += 1;

        if (marker == MARKER_EOI or marker == MARKER_SOS) break;
        if (marker == 0x00 or (marker >= MARKER_RST0 and marker <= MARKER_RST7)) continue;

        const seg_len = try readBE16(data, pos);
        if (seg_len < 2 or pos + seg_len > data.len) return JpegError.UnexpectedEof;
        const seg = data[pos + 2 .. pos + seg_len];
        pos += seg_len;

        if (marker == MARKER_APP0 and seg.len >= 14 and std.mem.startsWith(u8, seg, "JFIF\x00")) {
            meta.has_jfif = true;
            meta.jfif = JfifInfo{
                .version_major = seg[5],
                .version_minor = seg[6],
                .density_units = seg[7],
                .x_density = (@as(u16, seg[8]) << 8) | seg[9],
                .y_density = (@as(u16, seg[10]) << 8) | seg[11],
                .thumb_width = seg[12],
                .thumb_height = seg[13],
            };
        } else if (marker == MARKER_APP14 and seg.len >= 12 and std.mem.startsWith(u8, seg, "Adobe")) {
            meta.has_adobe = true;
            meta.adobe = AdobeInfo{
                .version = (@as(u16, seg[5]) << 8) | seg[6],
                .flags0 = (@as(u16, seg[7]) << 8) | seg[8],
                .flags1 = (@as(u16, seg[9]) << 8) | seg[10],
                .color_transform = seg[11],
            };
        } else if (marker == MARKER_APP1) {
            if (ori := parseExifOrientation(seg)) {
                meta.exif_orientation = ori;
            }
        } else if (marker == MARKER_COM) {
            meta.comment_count += 1;
        } else if (marker == MARKER_SOF0 or marker == MARKER_SOF1 or marker == MARKER_SOF2) {
            if (seg.len >= 6) {
                meta.precision = seg[0];
                meta.height = try readBE16(seg, 1);
                meta.width = try readBE16(seg, 3);
                meta.num_components = seg[5];
                meta.is_progressive = (marker == MARKER_SOF2);
            }
        }
    }
    return meta;
}

/// Compute Mean Squared Error (MSE) over RGB channels of two equal-sized RGBA buffers.
pub fn computeRgbaMse(a: []const u8, b: []const u8): f64 {
    const n = @min(a.len, b.len) / 4;
    if (n == 0) return 0.0;
    let sum_sq: f64 = 0.0;
    for (i of 0..n) {
        const off = @as(usize, @intCast(i)) * 4;
        for (c of 0..3) {
            const diff: f64 = @as(f64, @floatFromInt(a[off + @as(usize, @intCast(c))])) -
                @as(f64, @floatFromInt(b[off + @as(usize, @intCast(c))]));
            sum_sq += diff * diff;
        }
    }
    return sum_sq / (@as(f64, @floatFromInt(n)) * 3.0);
}

/// Compute Peak Signal-to-Noise Ratio (PSNR in dB) between two RGBA buffers.
pub fn computeRgbaPsnr(a: []const u8, b: []const u8): f64 {
    const mse = computeRgbaMse(a, b);
    if (mse <= 0.0) return 100.0;
    return 10.0 * std.math.log10((255.0 * 255.0) / mse);
}
