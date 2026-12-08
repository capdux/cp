// packages/metro/src/lib/imageSize.cp — Binary image dimension detection (port of src/lib/imageSize.js)
// Supports PNG, JPEG (SOF0..SOF15 + EXIF orientation), GIF (87a/89a), BMP, WebP (VP8/VP8L/VP8X),
// SVG (width/height/viewBox), ICO/CUR, TIFF (II/MM), PSD, and HEIF/AVIF ISOBMFF `ispe` box.
const std = @import("std");
import { strEq } from "cap:ascii";
import { MetroError } from "../types.cp";

pub enum ImageFormat {
    Png = 0,
    Jpeg = 1,
    Gif = 2,
    Bmp = 3,
    Webp = 4,
    Svg = 5,
    Ico = 6,
    Cur = 7,
    Tiff = 8,
    Psd = 9,
    Avif = 10,
    Heif = 11,
    Unknown = 12,
}

pub fn imageFormatToString(fmt: ImageFormat): []const u8 {
    return switch (fmt) {
        ImageFormat.Png => "png",
        ImageFormat.Jpeg => "jpg",
        ImageFormat.Gif => "gif",
        ImageFormat.Bmp => "bmp",
        ImageFormat.Webp => "webp",
        ImageFormat.Svg => "svg",
        ImageFormat.Ico => "ico",
        ImageFormat.Cur => "cur",
        ImageFormat.Tiff => "tiff",
        ImageFormat.Psd => "psd",
        ImageFormat.Avif => "avif",
        ImageFormat.Heif => "heif",
        ImageFormat.Unknown => "unknown",
    };
}

pub struct ImageDimensions {
    pub width: u32 = 0,
    pub height: u32 = 0,
    pub orientation: u16 = 1,
    pub format: ImageFormat = ImageFormat.Unknown,
}

fn readU16BE(buf: []const u8, off: usize): u16 {
    return (@as(u16, buf[off]) << 8) | @as(u16, buf[off + 1]);
}

fn readU16LE(buf: []const u8, off: usize): u16 {
    return @as(u16, buf[off]) | (@as(u16, buf[off + 1]) << 8);
}

fn readU24LE(buf: []const u8, off: usize): u32 {
    return @as(u32, buf[off]) |
        (@as(u32, buf[off + 1]) << 8) |
        (@as(u32, buf[off + 2]) << 16);
}

fn readU32BE(buf: []const u8, off: usize): u32 {
    return (@as(u32, buf[off]) << 24) |
        (@as(u32, buf[off + 1]) << 16) |
        (@as(u32, buf[off + 2]) << 8) |
        @as(u32, buf[off + 3]);
}

fn readU32LE(buf: []const u8, off: usize): u32 {
    return @as(u32, buf[off]) |
        (@as(u32, buf[off + 1]) << 8) |
        (@as(u32, buf[off + 2]) << 16) |
        (@as(u32, buf[off + 3]) << 24);
}

fn readI32LE(buf: []const u8, off: usize): i32 {
    return @bitCast(readU32LE(buf, off));
}

// ---------------------------------------------------------------------------
// PNG (standard + Apple CgBI fried PNG)
// ---------------------------------------------------------------------------

pub fn isPng(buf: []const u8): bool {
    return buf.len >= 24 &&
        buf[0] == 0x89 && buf[1] == 0x50 && buf[2] == 0x4E && buf[3] == 0x47 &&
        buf[4] == 0x0D && buf[5] == 0x0A && buf[6] == 0x1A && buf[7] == 0x0A;
}

pub fn parsePngDimensions(buf: []const u8): !ImageDimensions {
    if (!isPng(buf)) {
        return MetroError.InvalidImage;
    }
    // Check for Apple CgBI chunk at offset 12..16; if present, IHDR is at offset 32
    if (buf.len >= 40 &&
        buf[12] == 'C' && buf[13] == 'g' && buf[14] == 'B' && buf[15] == 'I')
    {
        return ImageDimensions{
            width: readU32BE(buf, 32),
            height: readU32BE(buf, 36),
            format: ImageFormat.Png,
        };
    }
    if (!(buf[12] == 'I' && buf[13] == 'H' && buf[14] == 'D' && buf[15] == 'R')) {
        return MetroError.InvalidImage;
    }
    return ImageDimensions{
        width: readU32BE(buf, 16),
        height: readU32BE(buf, 20),
        format: ImageFormat.Png,
    };
}

// ---------------------------------------------------------------------------
// GIF (GIF87a / GIF89a)
// ---------------------------------------------------------------------------

pub fn isGif(buf: []const u8): bool {
    if (buf.len < 10) { return false; }
    return (std.mem.startsWith(u8, buf, "GIF87a") || std.mem.startsWith(u8, buf, "GIF89a"));
}

pub fn parseGifDimensions(buf: []const u8): !ImageDimensions {
    if (!isGif(buf)) {
        return MetroError.InvalidImage;
    }
    return ImageDimensions{
        width: readU16LE(buf, 6),
        height: readU16LE(buf, 8),
        format: ImageFormat.Gif,
    };
}

// ---------------------------------------------------------------------------
// BMP (Windows & OS/2 DIB headers)
// ---------------------------------------------------------------------------

pub fn isBmp(buf: []const u8): bool {
    return buf.len >= 26 && buf[0] == 'B' && buf[1] == 'M';
}

pub fn parseBmpDimensions(buf: []const u8): !ImageDimensions {
    if (!isBmp(buf)) {
        return MetroError.InvalidImage;
    }
    const header_size = readU32LE(buf, 14);
    if (header_size == 12) {
        // BITMAPCOREHEADER (16-bit width/height)
        return ImageDimensions{
            width: readU16LE(buf, 18),
            height: readU16LE(buf, 20),
            format: ImageFormat.Bmp,
        };
    }
    const w_raw = readI32LE(buf, 18);
    const h_raw = readI32LE(buf, 22);
    const w: u32 = if (w_raw < 0) @intCast(-w_raw) else @intCast(w_raw);
    const h: u32 = if (h_raw < 0) @intCast(-h_raw) else @intCast(h_raw);
    return ImageDimensions{
        width: w,
        height: h,
        format: ImageFormat.Bmp,
    };
}

// ---------------------------------------------------------------------------
// JPEG (SOF0..SOF15 + EXIF APP1 orientation)
// ---------------------------------------------------------------------------

pub fn isJpeg(buf: []const u8): bool {
    return buf.len >= 4 && buf[0] == 0xFF && buf[1] == 0xD8;
}

fn isSofMarker(marker: u8): bool {
    return (marker >= 0xC0 && marker <= 0xC3) ||
        (marker >= 0xC5 && marker <= 0xC7) ||
        (marker >= 0xC9 && marker <= 0xCB) ||
        (marker >= 0xCD && marker <= 0xCF);
}

fn parseExifOrientation(seg: []const u8): u16 {
    if (seg.len < 14) { return 1; }
    if (!std.mem.startsWith(u8, seg, "Exif\x00\x00")) { return 1; }
    const tiff = seg[6..];
    if (tiff.len < 8) { return 1; }
    const le = tiff[0] == 'I' && tiff[1] == 'I';
    const be = tiff[0] == 'M' && tiff[1] == 'M';
    if (!le && !be) { return 1; }

    const ifd_off: usize = if (le) readU32LE(tiff, 4) else readU32BE(tiff, 4);
    if (ifd_off + 2 > tiff.len) { return 1; }
    const entry_count: usize = if (le) readU16LE(tiff, ifd_off) else readU16BE(tiff, ifd_off);

    let i: usize = 0;
    while (i < entry_count) : (i += 1) {
        const off = ifd_off + 2 + i * 12;
        if (off + 12 > tiff.len) { break; }
        const tag = if (le) readU16LE(tiff, off) else readU16BE(tiff, off);
        if (tag == 0x0112) {
            return if (le) readU16LE(tiff, off + 8) else readU16BE(tiff, off + 8);
        }
    }
    return 1;
}

pub fn parseJpegDimensions(buf: []const u8): !ImageDimensions {
    if (!isJpeg(buf)) {
        return MetroError.InvalidImage;
    }
    let i: usize = 2;
    let orientation: u16 = 1;
    while (i + 3 < buf.len) {
        if (buf[i] != 0xFF) {
            i += 1;
            continue;
        }
        while (i < buf.len && buf[i] == 0xFF) {
            i += 1;
        }
        if (i >= buf.len) { break; }
        const marker = buf[i];
        i += 1;

        // Standalone markers without length
        if (marker == 0xD8 || marker == 0xD9 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
            if (marker == 0xD9) { break; }
            continue;
        }

        if (i + 2 > buf.len) { break; }
        const seg_len: usize = readU16BE(buf, i);
        if (seg_len < 2 || i + seg_len > buf.len) { break; }

        if (marker == 0xE1 && seg_len > 8) {
            orientation = parseExifOrientation(buf[i + 2 .. i + seg_len]);
        } else if (isSofMarker(marker)) {
            if (i + 7 > buf.len) { return MetroError.InvalidImage; }
            const height = readU16BE(buf, i + 3);
            const width = readU16BE(buf, i + 5);
            // Orientation 5..8 swaps width and height
            if (orientation >= 5 && orientation <= 8) {
                return ImageDimensions{
                    width: height,
                    height: width,
                    orientation: orientation,
                    format: ImageFormat.Jpeg,
                };
            }
            return ImageDimensions{
                width: width,
                height: height,
                orientation: orientation,
                format: ImageFormat.Jpeg,
            };
        }
        i += seg_len;
    }
    return MetroError.InvalidImage;
}

// ---------------------------------------------------------------------------
// WebP (VP8, VP8L, VP8X)
// ---------------------------------------------------------------------------

pub fn isWebp(buf: []const u8): bool {
    return buf.len >= 16 &&
        std.mem.startsWith(u8, buf, "RIFF") &&
        std.mem.startsWith(u8, buf[8..12], "WEBP");
}

pub fn parseWebpDimensions(buf: []const u8): !ImageDimensions {
    if (!isWebp(buf) || buf.len < 30) {
        return MetroError.InvalidImage;
    }
    const chunk = buf[12..16];
    if (strEq(chunk, "VP8X")) {
        const w = 1 + readU24LE(buf, 24);
        const h = 1 + readU24LE(buf, 27);
        return ImageDimensions{ width: w, height: h, format: ImageFormat.Webp };
    }
    if (strEq(chunk, "VP8 ")) {
        if (buf[23] != 0x9D || buf[24] != 0x01 || buf[25] != 0x2A) {
            return MetroError.InvalidImage;
        }
        const w = @as(u32, readU16LE(buf, 26) & 0x3FFF);
        const h = @as(u32, readU16LE(buf, 28) & 0x3FFF);
        return ImageDimensions{ width: w, height: h, format: ImageFormat.Webp };
    }
    if (strEq(chunk, "VP8L")) {
        if (buf[20] != 0x2F) {
            return MetroError.InvalidImage;
        }
        const bits = readU32LE(buf, 21);
        const w = (bits & 0x3FFF) + 1;
        const h = ((bits >> 14) & 0x3FFF) + 1;
        return ImageDimensions{ width: w, height: h, format: ImageFormat.Webp };
    }
    return MetroError.InvalidImage;
}

// ---------------------------------------------------------------------------
// ICO / CUR
// ---------------------------------------------------------------------------

pub fn isIco(buf: []const u8): bool {
    return buf.len >= 22 && buf[0] == 0 && buf[1] == 0 && (buf[2] == 1 || buf[2] == 2) && buf[3] == 0;
}

pub fn parseIcoDimensions(buf: []const u8): !ImageDimensions {
    if (!isIco(buf)) {
        return MetroError.InvalidImage;
    }
    const count = readU16LE(buf, 4);
    if (count == 0) {
        return MetroError.InvalidImage;
    }
    const raw_w = buf[6];
    const raw_h = buf[7];
    const w: u32 = if (raw_w == 0) 256 else raw_w;
    const h: u32 = if (raw_h == 0) 256 else raw_h;
    const fmt = if (buf[2] == 2) ImageFormat.Cur else ImageFormat.Ico;
    return ImageDimensions{ width: w, height: h, format: fmt };
}

// ---------------------------------------------------------------------------
// PSD (Adobe Photoshop)
// ---------------------------------------------------------------------------

pub fn isPsd(buf: []const u8): bool {
    return buf.len >= 22 && std.mem.startsWith(u8, buf, "8BPS");
}

pub fn parsePsdDimensions(buf: []const u8): !ImageDimensions {
    if (!isPsd(buf)) {
        return MetroError.InvalidImage;
    }
    return ImageDimensions{
        height: readU32BE(buf, 14),
        width: readU32BE(buf, 18),
        format: ImageFormat.Psd,
    };
}

// ---------------------------------------------------------------------------
// TIFF (II / MM)
// ---------------------------------------------------------------------------

pub fn isTiff(buf: []const u8): bool {
    if (buf.len < 8) { return false; }
    const le = buf[0] == 'I' && buf[1] == 'I' && buf[2] == 42 && buf[3] == 0;
    const be = buf[0] == 'M' && buf[1] == 'M' && buf[2] == 0 && buf[3] == 42;
    return le || be;
}

pub fn parseTiffDimensions(buf: []const u8): !ImageDimensions {
    if (!isTiff(buf)) {
        return MetroError.InvalidImage;
    }
    const le = buf[0] == 'I';
    const ifd_off: usize = if (le) readU32LE(buf, 4) else readU32BE(buf, 4);
    if (ifd_off + 2 > buf.len) {
        return MetroError.InvalidImage;
    }
    const entry_count: usize = if (le) readU16LE(buf, ifd_off) else readU16BE(buf, ifd_off);
    let width: u32 = 0;
    let height: u32 = 0;
    let i: usize = 0;
    while (i < entry_count) : (i += 1) {
        const off = ifd_off + 2 + i * 12;
        if (off + 12 > buf.len) { break; }
        const tag = if (le) readU16LE(buf, off) else readU16BE(buf, off);
        const field_type = if (le) readU16LE(buf, off + 2) else readU16BE(buf, off + 2);
        const val: u32 = if (field_type == 3)
            @as(u32, if (le) readU16LE(buf, off + 8) else readU16BE(buf, off + 8))
        else
            if (le) readU32LE(buf, off + 8) else readU32BE(buf, off + 8);
        if (tag == 256) { width = val; }
        if (tag == 257) { height = val; }
    }
    if (width == 0 || height == 0) {
        return MetroError.InvalidImage;
    }
    return ImageDimensions{ width: width, height: height, format: ImageFormat.Tiff };
}

// ---------------------------------------------------------------------------
// SVG (width / height attributes or viewBox)
// ---------------------------------------------------------------------------

pub fn isSvg(buf: []const u8): bool {
    const trimmed = std.mem.trimStart(u8, buf, " \t\r\n");
    if (trimmed.len < 4) { return false; }
    return std.mem.indexOf(u8, trimmed[0..@min(trimmed.len, 512)], "<svg") != null;
}

fn parseCssLengthU32(raw: []const u8): u32? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) { return null; }
    let end: usize = 0;
    while (end < s.len && ((s[end] >= '0' && s[end] <= '9') || s[end] == '.')) {
        end += 1;
    }
    if (end == 0) { return null; }
    const val = std.fmt.parseFloat(f64, s[0..end]) catch return null;
    if (val <= 0.0) { return null; }
    return @intFromFloat(@round(val));
}

fn extractSvgAttr(tag: []const u8, attr_name: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos < tag.len) {
        const idx = std.mem.indexOfPos(u8, tag, pos, attr_name) ?? return null;
        if (idx > 0 && std.ascii.isAlphanumeric(tag[idx - 1])) {
            pos = idx + attr_name.len;
            continue;
        }
        let eq = idx + attr_name.len;
        while (eq < tag.len && (tag[eq] == ' ' || tag[eq] == '\t')) { eq += 1; }
        if (eq >= tag.len || tag[eq] != '=') {
            pos = idx + attr_name.len;
            continue;
        }
        eq += 1;
        while (eq < tag.len && (tag[eq] == ' ' || tag[eq] == '\t')) { eq += 1; }
        if (eq >= tag.len) { return null; }
        const quote = tag[eq];
        if (quote != '"' && quote != '\'') { return null; }
        const start = eq + 1;
        const end = std.mem.indexOfScalarPos(u8, tag, start, quote) ?? return null;
        return tag[start..end];
    }
    return null;
}

pub fn parseSvgDimensions(buf: []const u8): !ImageDimensions {
    const start = std.mem.indexOf(u8, buf, "<svg") ?? return MetroError.InvalidImage;
    const end = std.mem.indexOfScalarPos(u8, buf, start, '>') ?? return MetroError.InvalidImage;
    const tag = buf[start .. end + 1];

    let w_opt: u32? = null;
    let h_opt: u32? = null;
    if (w_attr := extractSvgAttr(tag, "width")) {
        if (!std.mem.endsWith(u8, w_attr, "%")) {
            w_opt = parseCssLengthU32(w_attr);
        }
    }
    if (h_attr := extractSvgAttr(tag, "height")) {
        if (!std.mem.endsWith(u8, h_attr, "%")) {
            h_opt = parseCssLengthU32(h_attr);
        }
    }

    if (w_opt == null || h_opt == null) {
        if (vb := extractSvgAttr(tag, "viewBox")) {
            let nums: [4]f64 = .{ 0, 0, 0, 0 };
            let n_idx: usize = 0;
            let it = std.mem.tokenizeAny(u8, vb, " ,\t\r\n");
            while (tok := it.next()) {
                if (n_idx < 4) {
                    nums[n_idx] = std.fmt.parseFloat(f64, tok) catch 0.0;
                    n_idx += 1;
                }
            }
            if (n_idx == 4 && nums[2] > 0 && nums[3] > 0) {
                if (w_opt == null) { w_opt = @intFromFloat(@round(nums[2])); }
                if (h_opt == null) { h_opt = @intFromFloat(@round(nums[3])); }
            }
        }
    }

    if (w_opt != null && h_opt != null) {
        return ImageDimensions{
            width: w_opt.?,
            height: h_opt.?,
            format: ImageFormat.Svg,
        };
    }
    return MetroError.InvalidImage;
}

// ---------------------------------------------------------------------------
// HEIF / AVIF (ISOBMFF `ftyp` + `ispe` box)
// ---------------------------------------------------------------------------

pub fn isIsoBmffImage(buf: []const u8): bool {
    if (buf.len < 12) { return false; }
    if (!strEq(buf[4..8], "ftyp")) { return false; }
    const brand = buf[8..12];
    return strEq(brand, "avif") || strEq(brand, "avis") ||
        strEq(brand, "heic") || strEq(brand, "heix") || strEq(brand, "mif1");
}

pub fn parseIsoBmffDimensions(buf: []const u8): !ImageDimensions {
    if (!isIsoBmffImage(buf)) {
        return MetroError.InvalidImage;
    }
    const is_avif = strEq(buf[8..12], "avif") || strEq(buf[8..12], "avis");
    if (ispe_idx := std.mem.indexOf(u8, buf, "ispe")) {
        if (ispe_idx + 16 <= buf.len) {
            const w = readU32BE(buf, ispe_idx + 8);
            const h = readU32BE(buf, ispe_idx + 12);
            if (w > 0 && h > 0) {
                return ImageDimensions{
                    width: w,
                    height: h,
                    format: if (is_avif) ImageFormat.Avif else ImageFormat.Heif,
                };
            }
        }
    }
    return MetroError.InvalidImage;
}

// ---------------------------------------------------------------------------
// Unified entry point: imageSize(buffer)
// ---------------------------------------------------------------------------

pub fn imageSize(buf: []const u8): !ImageDimensions {
    if (isPng(buf)) { return try parsePngDimensions(buf); }
    if (isJpeg(buf)) { return try parseJpegDimensions(buf); }
    if (isGif(buf)) { return try parseGifDimensions(buf); }
    if (isWebp(buf)) { return try parseWebpDimensions(buf); }
    if (isBmp(buf)) { return try parseBmpDimensions(buf); }
    if (isIco(buf)) { return try parseIcoDimensions(buf); }
    if (isPsd(buf)) { return try parsePsdDimensions(buf); }
    if (isTiff(buf)) { return try parseTiffDimensions(buf); }
    if (isIsoBmffImage(buf)) { return try parseIsoBmffDimensions(buf); }
    if (isSvg(buf)) { return try parseSvgDimensions(buf); }
    return MetroError.UnsupportedImageFormat;
}
