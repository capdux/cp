// packages/@cap/ai-media/src/inpaint.cp
// Image format sniffing (PNG/JPEG/WebP), Base64/Data-URI helpers (via cap:base64),
// binary & feathered alpha mask builder, ROI crop/composite, and architectural staging/inpaint prompts.
// 100% Pure Safe CP Strict-RAII (0 zig{}, 0 var, 0 anyopaque, 0 raw allocs, 0 unmanaged containers).

const std = @import("std");
import { OwnedBytes, OwnedStr, RaiiColError } from "cap:col";
import {
    Base64Variant,
    encodedLen,
    decodedLenEstimate,
    encodeToSlice,
    decodeToSlice,
} from "cap:base64";

pub err InpaintError {
    OutOfMemory,
    InvalidImage,
    UnsupportedFormat,
    InvalidBase64,
    InvalidDimensions,
    InvalidMask,
    InvalidRoi,
}

/// Supported image binary container formats.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ImageFormat: u8 {
    Unknown = 0,
    Png = 1,
    Jpeg = 2,
    WebP = 3,

    fn asStr(): []const u8 {
        return switch (_) {
            .Unknown => "unknown",
            .Png => "png",
            .Jpeg => "jpeg",
            .WebP => "webp",
        };
    }

    fn mimeType(): []const u8 {
        return switch (_) {
            .Unknown => "application/octet-stream",
            .Png => "image/png",
            .Jpeg => "image/jpeg",
            .WebP => "image/webp",
        };
    }

    fn extension(): []const u8 {
        return switch (_) {
            .Unknown => ".bin",
            .Png => ".png",
            .Jpeg => ".jpg",
            .WebP => ".webp",
        };
    }

    static fn fromMime(mime: []const u8): ImageFormat {
        if (std.mem.indexOf(u8, mime, "png") != null) return .Png;
        if (std.mem.indexOf(u8, mime, "webp") != null) return .WebP;
        if (std.mem.indexOf(u8, mime, "jpeg") != null || std.mem.indexOf(u8, mime, "jpg") != null) return .Jpeg;
        return .Unknown;
    }
}

/// Parsed image metadata extracted from container headers without full pixel decoding.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ImageInfo {
    pub format: ImageFormat = ImageFormat.Unknown,
    pub width: u32 = 0,
    pub height: u32 = 0,
    pub channels: u8 = 0,
    pub byte_len: usize = 0,
}

fn readBeU16(data: []const u8, off: usize): u16 {
    return ((data[off] as u16) << 8) | (data[off + 1] as u16);
}

fn readBeU32(data: []const u8, off: usize): u32 {
    return ((data[off] as u32) << 24) |
        ((data[off + 1] as u32) << 16) |
        ((data[off + 2] as u32) << 8) |
        (data[off + 3] as u32);
}

fn readLeU16(data: []const u8, off: usize): u16 {
    return (data[off] as u16) | ((data[off + 1] as u16) << 8);
}

fn readLeU24(data: []const u8, off: usize): u32 {
    return (data[off] as u32) |
        ((data[off + 1] as u32) << 8) |
        ((data[off + 2] as u32) << 16);
}

/// Sniffs PNG, JPEG, or WebP from leading magic bytes.
pub fn detectImageFormat(data: []const u8): ImageFormat {
    if (data.len >= 8 &&
        data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G' &&
        data[4] == 0x0D && data[5] == 0x0A && data[6] == 0x1A && data[7] == 0x0A)
    {
        return .Png;
    }
    if (data.len >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) {
        return .Jpeg;
    }
    if (data.len >= 12 &&
        data[0] == 'R' && data[1] == 'I' && data[2] == 'F' && data[3] == 'F' &&
        data[8] == 'W' && data[9] == 'E' && data[10] == 'B' && data[11] == 'P')
    {
        return .WebP;
    }
    return .Unknown;
}

fn parsePngInfo(data: []const u8): ImageInfo ! InpaintError {
    // Signature (8) + IHDR length (4) + "IHDR" (4) + width (4) + height (4) + bit_depth (1) + color_type (1)
    if (data.len < 26) return InpaintError.InvalidImage;
    if (!(data[12] == 'I' && data[13] == 'H' && data[14] == 'D' && data[15] == 'R')) {
        return InpaintError.InvalidImage;
    }
    const w = readBeU32(data, 16);
    const h = readBeU32(data, 20);
    if (w == 0 || h == 0) return InpaintError.InvalidDimensions;
    const color_type = data[25];
    const ch: u8 = if (color_type == 0) 1
        else if (color_type == 2) 3
        else if (color_type == 3) 3
        else if (color_type == 4) 2
        else if (color_type == 6) 4
        else 3;
    return ImageInfo{
        format: .Png,
        width: w,
        height: h,
        channels: ch,
        byte_len: data.len,
    };
}

fn parseJpegInfo(data: []const u8): ImageInfo ! InpaintError {
    if (data.len < 4) return InpaintError.InvalidImage;
    let i: usize = 2;
    while (i + 1 < data.len) {
        // Skip fill 0xFF bytes
        while (i < data.len && data[i] != 0xFF) : (i += 1) {}
        while (i < data.len && data[i] == 0xFF) : (i += 1) {}
        if (i >= data.len) break;
        const marker = data[i];
        i += 1;

        // Standalone markers without length field
        if (marker == 0xD8 || marker == 0xD9 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
            if (marker == 0xD9) break;
            continue;
        }
        if (i + 2 > data.len) return InpaintError.InvalidImage;
        const seg_len = readBeU16(data, i) as usize;
        if (seg_len < 2 || i + seg_len > data.len) return InpaintError.InvalidImage;

        // SOF0..SOF3, SOF5..SOF7, SOF9..SOF11, SOF13..SOF15
        const is_sof = (marker >= 0xC0 && marker <= 0xC3) ||
            (marker >= 0xC5 && marker <= 0xC7) ||
            (marker >= 0xC9 && marker <= 0xCB) ||
            (marker >= 0xCD && marker <= 0xCF);
        if (is_sof) {
            if (seg_len < 8) return InpaintError.InvalidImage;
            const h = readBeU16(data, i + 3) as u32;
            const w = readBeU16(data, i + 5) as u32;
            const ch = data[i + 7];
            if (w == 0 || h == 0) return InpaintError.InvalidDimensions;
            return ImageInfo{
                format: .Jpeg,
                width: w,
                height: h,
                channels: ch,
                byte_len: data.len,
            };
        }
        i += seg_len;
    }
    return InpaintError.InvalidImage;
}

fn parseWebpInfo(data: []const u8): ImageInfo ! InpaintError {
    if (data.len < 20) return InpaintError.InvalidImage;
    const tag = data[12..16];

    // Extended WebP: VP8X (canvas size in bytes 24..29, 24-bit LE minus 1)
    if (std.mem.eql(u8, tag, "VP8X")) {
        if (data.len < 30) return InpaintError.InvalidImage;
        const flags = data[20];
        const has_alpha = (flags & 0x10) != 0;
        const w = readLeU24(data, 24) + 1;
        const h = readLeU24(data, 27) + 1;
        return ImageInfo{
            format: .WebP,
            width: w,
            height: h,
            channels: if (has_alpha) 4 else 3,
            byte_len: data.len,
        };
    }

    // Lossless WebP: VP8L (signature byte 0x2F at offset 20, packed 14-bit w-1 / h-1 in 21..24)
    if (std.mem.eql(u8, tag, "VP8L")) {
        if (data.len < 25 || data[20] != 0x2F) return InpaintError.InvalidImage;
        const b0 = data[21] as u32;
        const b1 = data[22] as u32;
        const b2 = data[23] as u32;
        const b3 = data[24] as u32;
        const bits = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
        const w = (bits & 0x3FFF) + 1;
        const h = ((bits >> 14) & 0x3FFF) + 1;
        const has_alpha = ((bits >> 28) & 1) != 0;
        return ImageInfo{
            format: .WebP,
            width: w,
            height: h,
            channels: if (has_alpha) 4 else 3,
            byte_len: data.len,
        };
    }

    // Lossy WebP: "VP8 " (keyframe start code 9D 01 2A at offset 23..25, 14-bit LE w/h at 26..29)
    if (std.mem.eql(u8, tag, "VP8 ")) {
        if (data.len < 30) return InpaintError.InvalidImage;
        if (!(data[23] == 0x9D && data[24] == 0x01 && data[25] == 0x2A)) {
            return InpaintError.InvalidImage;
        }
        const w = (readLeU16(data, 26) & 0x3FFF) as u32;
        const h = (readLeU16(data, 28) & 0x3FFF) as u32;
        if (w == 0 || h == 0) return InpaintError.InvalidDimensions;
        return ImageInfo{
            format: .WebP,
            width: w,
            height: h,
            channels: 3,
            byte_len: data.len,
        };
    }

    return InpaintError.UnsupportedFormat;
}

/// Parses format, width, height, and channel count from raw PNG, JPEG, or WebP bytes.
pub fn parseImageInfo(data: []const u8): ImageInfo ! InpaintError {
    const fmt = detectImageFormat(data);
    return switch (fmt) {
        .Png => parsePngInfo(data),
        .Jpeg => parseJpegInfo(data),
        .WebP => parseWebpInfo(data),
        .Unknown => InpaintError.UnsupportedFormat,
    };
}

// ============================================================================
// Base64 & Data URI Utilities (Zero-Raw-Alloc Strict-RAII reusing cap:base64)
// ============================================================================

/// Encodes binary bytes into standard RFC 4648 Base64 inside an `OwnedStr`.
pub fn encodeBase64(alloc: std.mem.Allocator, data: []const u8): OwnedStr ! InpaintError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    if (data.len == 0) return out;

    const needed = encodedLen(data.len, Base64Variant.Standard);
    out.reserve(needed) catch return InpaintError.OutOfMemory;
    // Grow logical length to exact capacity for zero-copy slice encode
    let k: usize = 0;
    while (k < needed) : (k += 1) {
        out.appendByte(0) catch return InpaintError.OutOfMemory;
    }
    const encoded = encodeToSlice(out.asMutSlice(), data, Base64Variant.Standard) catch return InpaintError.InvalidBase64;
    out.truncate(encoded.len);
    return out;
}

/// Decodes standard Base64 (ignoring ASCII whitespace) into an `OwnedBytes`.
pub fn decodeBase64(alloc: std.mem.Allocator, b64: []const u8): OwnedBytes ! InpaintError {
    let clean = OwnedStr.init(alloc);
    defer clean.deinit();
    clean.reserve(b64.len) catch return InpaintError.OutOfMemory;

    let i: usize = 0;
    while (i < b64.len) : (i += 1) {
        const c = b64[i];
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
        clean.appendByte(c) catch return InpaintError.OutOfMemory;
    }

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (clean.isEmpty()) return out;

    const est = decodedLenEstimate(clean.length());
    out.reserve(est) catch return InpaintError.OutOfMemory;
    let k: usize = 0;
    while (k < est) : (k += 1) {
        out.appendByte(0) catch return InpaintError.OutOfMemory;
    }
    const decoded = decodeToSlice(out.asMutSlice(), clean.asSlice(), Base64Variant.Standard) catch return InpaintError.InvalidBase64;
    out.truncate(decoded.len);
    return out;
}

/// Zero-copy view of a stripped Data URI (`data:<mime>;base64,<b64>`).
@[Copy, Clone, Debug]
pub struct DataUriParts {
    pub mime: []const u8 = "image/jpeg",
    pub b64: []const u8 = "",
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\n' || s[start] == '\r' || s[start] == '\t')) : (start += 1) {}
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\n' || s[end - 1] == '\r' || s[end - 1] == '\t')) : (end -= 1) {}
    return s[start..end];
}

/// Strips optional `data:<mime>;base64,` prefix, returning MIME type and raw Base64 payload slices.
pub fn stripDataUri(input: []const u8): DataUriParts {
    const trimmed = trimAscii(input);
    if (trimmed.len == 0) {
        return DataUriParts{ mime: "image/jpeg", b64: "" };
    }
    if (std.mem.startsWith(u8, trimmed, "data:")) {
        if (marker := std.mem.indexOf(u8, trimmed, ";base64,")) {
            const mime_part = trimAscii(trimmed[5..marker]);
            const payload = trimAscii(trimmed[marker + 8 ..]);
            return DataUriParts{
                mime: if (mime_part.len > 0) mime_part else "image/jpeg",
                b64: payload,
            };
        }
    }
    return DataUriParts{ mime: "image/jpeg", b64: trimmed };
}

/// Builds a `data:<mime>;base64,<payload>` URI from raw image bytes.
pub fn buildDataUri(alloc: std.mem.Allocator, mime: []const u8, data: []const u8): OwnedStr ! InpaintError {
    let b64 = encodeBase64(alloc, data)?;
    defer b64.deinit();
    const effective_mime = if (mime.len > 0) mime else "image/png";
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    out.appendFmt("data:{s};base64,{s}", .{ effective_mime, b64.asSlice() }) catch return InpaintError.OutOfMemory;
    return out;
}

// ============================================================================
// Binary / Feathered Alpha Mask Builder & ROI Crop / Composite Helpers
// ============================================================================

/// Axis-aligned Region-Of-Interest rectangle in pixel coordinates.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RoiBox {
    pub x: u32 = 0,
    pub y: u32 = 0,
    pub w: u32 = 0,
    pub h: u32 = 0,

    pub fn isEmpty(): bool {
        return _.w == 0 || _.h == 0;
    }

    pub fn area(): u64 {
        return (_.w as u64) * (_.h as u64);
    }

    pub fn clamped(img_w: u32, img_h: u32): RoiBox {
        if (_.x >= img_w || _.y >= img_h || _.w == 0 || _.h == 0) {
            return RoiBox{ x: 0, y: 0, w: 0, h: 0 };
        }
        const max_w = img_w - _.x;
        const max_h = img_h - _.y;
        return RoiBox{
            x: _.x,
            y: _.y,
            w: if (_.w > max_w) max_w else _.w,
            h: if (_.h > max_h) max_h else _.h,
        };
    }

    pub fn expanded(pad: u32, img_w: u32, img_h: u32): RoiBox {
        if (_.isEmpty() || img_w == 0 || img_h == 0) {
            return RoiBox{ x: 0, y: 0, w: 0, h: 0 };
        }
        const x0: u32 = if (_.x > pad) (_.x - pad) else 0;
        const y0: u32 = if (_.y > pad) (_.y - pad) else 0;
        const x1_raw: u64 = (_.x as u64) + (_.w as u64) + (pad as u64);
        const y1_raw: u64 = (_.y as u64) + (_.h as u64) + (pad as u64);
        const x1: u32 = if (x1_raw > (img_w as u64)) img_w else (x1_raw as u32);
        const y1: u32 = if (y1_raw > (img_h as u64)) img_h else (y1_raw as u32);
        if (x1 <= x0 || y1 <= y0) return RoiBox{ x: 0, y: 0, w: 0, h: 0 };
        return RoiBox{ x: x0, y: y0, w: x1 - x0, h: y1 - y0 };
    }
}

/// 8-bit single-channel edit alpha mask (`0` = preserve original, `255` = full inpaint edit).
pub struct AlphaMask {
    pub alloc: std.mem.Allocator,
    pub width: u32,
    pub height: u32,
    pub alpha: OwnedBytes,

    pub static fn initEmpty(alloc: std.mem.Allocator, width: u32, height: u32): AlphaMask ! InpaintError {
        if (width == 0 || height == 0) return InpaintError.InvalidDimensions;
        const total = std.math.mul(usize, width as usize, height as usize) catch return InpaintError.InvalidDimensions;
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.reserve(total) catch return InpaintError.OutOfMemory;
        let i: usize = 0;
        while (i < total) : (i += 1) {
            buf.appendByte(0) catch return InpaintError.OutOfMemory;
        }
        return AlphaMask{
            alloc: alloc,
            width: width,
            height: height,
            alpha: buf,
        };
    }

    /// Creates a rectangular edit mask with optional smooth linear feathering (`feather_px` pixels).
    pub static fn fromRect(
        alloc: std.mem.Allocator,
        width: u32,
        height: u32,
        roi: RoiBox,
        feather_px: u32,
    ): AlphaMask ! InpaintError {
        let mask = AlphaMask.initEmpty(alloc, width, height)?;
        errdefer mask.deinit();
        const clamped = roi.clamped(width, height);
        if (clamped.isEmpty()) return mask;

        const rx0: i64 = clamped.x as i64;
        const ry0: i64 = clamped.y as i64;
        const rx1: i64 = (clamped.x + clamped.w) as i64;
        const ry1: i64 = (clamped.y + clamped.h) as i64;
        const f_i64: i64 = feather_px as i64;

        let y: u32 = 0;
        while (y < height) : (y += 1) {
            const yi: i64 = y as i64;
            let x: u32 = 0;
            while (x < width) : (x += 1) {
                const xi: i64 = x as i64;
                if (xi >= rx0 && xi < rx1 && yi >= ry0 && yi < ry1) {
                    mask.setPixel(x, y, 255);
                } else if (feather_px > 0) {
                    const dx: i64 = if (xi < rx0) (rx0 - xi) else if (xi >= rx1) (xi - rx1 + 1) else 0;
                    const dy: i64 = if (yi < ry0) (ry0 - yi) else if (yi >= ry1) (yi - ry1 + 1) else 0;
                    const dist = if (dx > dy) dx else dy;
                    if (dist <= f_i64) {
                        const t = 1.0 - ((dist as f64) / ((f_i64 + 1) as f64));
                        const v = (t * 255.0 + 0.5) as u32;
                        mask.setPixel(x, y, if (v > 255) 255 else (v as u8));
                    }
                }
            }
        }
        return mask;
    }

    /// Creates a circular edit mask centered at `(cx, cy)` with optional radial feather ramp.
    pub static fn fromCircle(
        alloc: std.mem.Allocator,
        width: u32,
        height: u32,
        cx: u32,
        cy: u32,
        radius: u32,
        feather_px: u32,
    ): AlphaMask ! InpaintError {
        let mask = AlphaMask.initEmpty(alloc, width, height)?;
        errdefer mask.deinit();
        const r_f: f64 = radius as f64;
        const outer_f: f64 = (radius + feather_px) as f64;

        let y: u32 = 0;
        while (y < height) : (y += 1) {
            const dy: f64 = (y as f64) - (cy as f64);
            let x: u32 = 0;
            while (x < width) : (x += 1) {
                const dx: f64 = (x as f64) - (cx as f64);
                const dist = std.math.sqrt(dx * dx + dy * dy);
                if (dist <= r_f) {
                    mask.setPixel(x, y, 255);
                } else if (feather_px > 0 && dist < outer_f) {
                    const t = 1.0 - ((dist - r_f) / (feather_px as f64));
                    const v = (t * 255.0 + 0.5) as u32;
                    mask.setPixel(x, y, if (v > 255) 255 else (v as u8));
                }
            }
        }
        return mask;
    }

    pub fn getPixel(x: u32, y: u32): u8 {
        if (x >= _.width || y >= _.height) return 0;
        const idx = (y as usize) * (_.width as usize) + (x as usize);
        return _.alpha.asSlice()[idx];
    }

    pub fn setPixel(*_, x: u32, y: u32, val: u8) {
        if (x >= _.width || y >= _.height) return;
        const idx = (y as usize) * (_.width as usize) + (x as usize);
        _.alpha.asMutSlice()[idx] = val;
    }

    pub fn paintRect(*_, roi: RoiBox, value: u8) {
        const c = roi.clamped(_.width, _.height);
        if (c.isEmpty()) return;
        let y = c.y;
        while (y < c.y + c.h) : (y += 1) {
            let x = c.x;
            while (x < c.x + c.w) : (x += 1) {
                _.setPixel(x, y, value);
            }
        }
    }

    /// Applies a separable horizontal + vertical box blur feathering pass of `radius` pixels.
    pub fn applyBoxFeather(*_, radius: u32): void ! InpaintError {
        if (radius == 0) return;
        const w = _.width as usize;
        const h = _.height as usize;
        const total = w * h;
        let tmp = OwnedBytes.init(_.alloc);
        defer tmp.deinit();
        tmp.reserve(total) catch return InpaintError.OutOfMemory;
        let z: usize = 0;
        while (z < total) : (z += 1) {
            tmp.appendByte(0) catch return InpaintError.OutOfMemory;
        }

        const r = radius as usize;
        const src = _.alpha.asSlice();
        let tmp_mut = tmp.asMutSlice();

        // Horizontal pass
        let y: usize = 0;
        while (y < h) : (y += 1) {
            const row = y * w;
            let x: usize = 0;
            while (x < w) : (x += 1) {
                const x0 = if (x > r) (x - r) else 0;
                const x1 = if (x + r < w) (x + r) else (w - 1);
                let sum: u32 = 0;
                let k = x0;
                while (k <= x1) : (k += 1) {
                    sum += src[row + k] as u32;
                }
                const cnt = (x1 - x0 + 1) as u32;
                tmp_mut[row + x] = (sum / cnt) as u8;
            }
        }

        // Vertical pass
        let dst = _.alpha.asMutSlice();
        const tmp_ro = tmp.asSlice();
        let x2: usize = 0;
        while (x2 < w) : (x2 += 1) {
            let y2: usize = 0;
            while (y2 < h) : (y2 += 1) {
                const y0 = if (y2 > r) (y2 - r) else 0;
                const y1 = if (y2 + r < h) (y2 + r) else (h - 1);
                let sum: u32 = 0;
                let k = y0;
                while (k <= y1) : (k += 1) {
                    sum += tmp_ro[k * w + x2] as u32;
                }
                const cnt = (y1 - y0 + 1) as u32;
                dst[y2 * w + x2] = (sum / cnt) as u8;
            }
        }
    }

    /// Computes tight bounding box enclosing all mask pixels with alpha >= `threshold`.
    pub fn boundingBox(threshold: u8): RoiBox {
        let min_x: u32 = _.width;
        let min_y: u32 = _.height;
        let max_x: u32 = 0;
        let max_y: u32 = 0;
        let found = false;

        let y: u32 = 0;
        while (y < _.height) : (y += 1) {
            let x: u32 = 0;
            while (x < _.width) : (x += 1) {
                if (_.getPixel(x, y) >= threshold) {
                    if (!found || x < min_x) min_x = x;
                    if (!found || y < min_y) min_y = y;
                    if (!found || x > max_x) max_x = x;
                    if (!found || y > max_y) max_y = y;
                    found = true;
                }
            }
        }
        if (!found) return RoiBox{ x: 0, y: 0, w: 0, h: 0 };
        return RoiBox{
            x: min_x,
            y: min_y,
            w: (max_x - min_x) + 1,
            h: (max_y - min_y) + 1,
        };
    }

    /// Fraction of pixels (`0.0..=1.0`) whose alpha is >= `threshold`.
    pub fn coverageRatio(threshold: u8): f64 {
        const raw = _.alpha.asSlice();
        if (raw.len == 0) return 0.0;
        let active: usize = 0;
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] >= threshold) active += 1;
        }
        return (active as f64) / (raw.len as f64);
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.alpha.~init();
    }
}

/// 8-bit RGBA pixel buffer supporting ROI cropping and feathered alpha-mask compositing.
pub struct RgbaImage {
    pub alloc: std.mem.Allocator,
    pub width: u32,
    pub height: u32,
    pub pixels: OwnedBytes,

    pub static fn initSolid(
        alloc: std.mem.Allocator,
        width: u32,
        height: u32,
        r: u8,
        g: u8,
        b: u8,
        a: u8,
    ): RgbaImage ! InpaintError {
        if (width == 0 || height == 0) return InpaintError.InvalidDimensions;
        const px_count = std.math.mul(usize, width as usize, height as usize) catch return InpaintError.InvalidDimensions;
        const byte_count = std.math.mul(usize, px_count, 4) catch return InpaintError.InvalidDimensions;
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.reserve(byte_count) catch return InpaintError.OutOfMemory;
        let i: usize = 0;
        while (i < px_count) : (i += 1) {
            buf.appendByte(r) catch return InpaintError.OutOfMemory;
            buf.appendByte(g) catch return InpaintError.OutOfMemory;
            buf.appendByte(b) catch return InpaintError.OutOfMemory;
            buf.appendByte(a) catch return InpaintError.OutOfMemory;
        }
        return RgbaImage{
            alloc: alloc,
            width: width,
            height: height,
            pixels: buf,
        };
    }

    pub fn pixelOffset(x: u32, y: u32): usize {
        return ((y as usize) * (_.width as usize) + (x as usize)) * 4;
    }

    pub fn setPixel(*_, x: u32, y: u32, r: u8, g: u8, b: u8, a: u8) {
        if (x >= _.width || y >= _.height) return;
        const off = _.pixelOffset(x, y);
        let p = _.pixels.asMutSlice();
        p[off] = r;
        p[off + 1] = g;
        p[off + 2] = b;
        p[off + 3] = a;
    }

    /// Crops the image to `roi` (clamped to bounds), returning a new owned `RgbaImage`.
    pub fn cropRoi(alloc: std.mem.Allocator, roi: RoiBox): RgbaImage ! InpaintError {
        const c = roi.clamped(_.width, _.height);
        if (c.isEmpty()) return InpaintError.InvalidRoi;
        let out = RgbaImage.initSolid(alloc, c.w, c.h, 0, 0, 0, 255)?;
        errdefer out.deinit();
        const src = _.pixels.asSlice();
        let dst = out.pixels.asMutSlice();
        let row: u32 = 0;
        while (row < c.h) : (row += 1) {
            const src_off = (((c.y + row) as usize) * (_.width as usize) + (c.x as usize)) * 4;
            const dst_off = ((row as usize) * (c.w as usize)) * 4;
            const row_bytes = (c.w as usize) * 4;
            @memcpy(dst[dst_off .. dst_off + row_bytes], src[src_off .. src_off + row_bytes]);
        }
        return out;
    }

    /// Alpha-blends `patch` onto `self` at `(dst_x, dst_y)` modulated by `mask` (`0` = keep, `255` = patch).
    pub fn compositeWithMask(
        *_,
        patch: RgbaImage,
        mask: AlphaMask,
        dst_x: u32,
        dst_y: u32,
    ): void ! InpaintError {
        if (patch.width != mask.width || patch.height != mask.height) {
            return InpaintError.InvalidMask;
        }
        const src = patch.pixels.asSlice();
        let dst = _.pixels.asMutSlice();

        let py: u32 = 0;
        while (py < patch.height) : (py += 1) {
            const ty = dst_y + py;
            if (ty >= _.height) break;
            let px: u32 = 0;
            while (px < patch.width) : (px += 1) {
                const tx = dst_x + px;
                if (tx >= _.width) break;
                const a = mask.getPixel(px, py) as u32;
                if (a == 0) continue;
                const s_off = patch.pixelOffset(px, py);
                const d_off = _.pixelOffset(tx, ty);
                if (a == 255) {
                    dst[d_off] = src[s_off];
                    dst[d_off + 1] = src[s_off + 1];
                    dst[d_off + 2] = src[s_off + 2];
                    dst[d_off + 3] = src[s_off + 3];
                } else {
                    const inv = 255 - a;
                    dst[d_off] = (((src[s_off] as u32) * a + (dst[d_off] as u32) * inv + 127) / 255) as u8;
                    dst[d_off + 1] = (((src[s_off + 1] as u32) * a + (dst[d_off + 1] as u32) * inv + 127) / 255) as u8;
                    dst[d_off + 2] = (((src[s_off + 2] as u32) * a + (dst[d_off + 2] as u32) * inv + 127) / 255) as u8;
                    dst[d_off + 3] = (((src[s_off + 3] as u32) * a + (dst[d_off + 3] as u32) * inv + 127) / 255) as u8;
                }
            }
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.pixels.~init();
    }
}

// ============================================================================
// Architectural / Interior Staging & Masked Inpainting Prompt Builders
// ============================================================================

/// Curated architectural / interior design style presets (origin: CapBIM Showroom pipeline).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DesignStyle: u8 {
    ItalianMinimalist = 0,
    CreamWabi = 1,
    SydneyCoastal = 2,
    ModernOriental = 3,
    Custom = 4,

    fn asStr(): []const u8 {
        return switch (_) {
            .ItalianMinimalist => "italian_minimalist",
            .CreamWabi => "cream_wabi",
            .SydneyCoastal => "sydney_coastal",
            .ModernOriental => "modern_oriental",
            .Custom => "custom",
        };
    }

    fn styleDirective(): []const u8 {
        return switch (_) {
            .ItalianMinimalist => "Italian minimalist luxury interior (Poliform / Minotti aesthetic). Warm matte micro-cement and travertine stone walls, wide-plank natural European light oak flooring, recessed architectural linear LED cove lighting, warm ivory boucle and camel saddle-leather seating, honed travertine coffee table, sheer floor-to-ceiling linen drapery, ultra-clean architectural digest photography.",
            .CreamWabi => "Warm cream Wabi-Sabi organic minimalist interior. Soft limewash textured plaster walls in warm alabaster and oat, pale bleached oak timber floors, sculptural curved cream linen modular sofa, travertine and raw wood tables, ceramic vessel with dried olive branch, diffused serene daylight.",
            .SydneyCoastal => "Contemporary luxury coastal modern residence. Crisp gallery white walls with vertical natural timber battens, pale limestone and engineered oak flooring, relaxed sand-linen deep lounge sofa, light travertine stone accents, lush indoor olive tree, abundant bright natural sunlight.",
            .ModernOriental => "Contemporary Modern Oriental / Quiet Zen luxury residence. Warm walnut vertical timber screens, honed warm grey limestone and micro-cement surfaces, refined low-slung charcoal and warm taupe linen seating, minimalist brass linear pendant, subtle sculptural wall art, tranquil gallery daylight.",
            .Custom => "Photorealistic contemporary architectural interior photography with balanced natural daylight and accurate human scale.",
        };
    }

    static fn parse(s: []const u8): DesignStyle {
        if (std.mem.eql(u8, s, "italian_minimalist")) return .ItalianMinimalist;
        if (std.mem.eql(u8, s, "cream_wabi")) return .CreamWabi;
        if (std.mem.eql(u8, s, "sydney_coastal")) return .SydneyCoastal;
        if (std.mem.eql(u8, s, "modern_oriental")) return .ModernOriental;
        return .Custom;
    }
}

/// Configuration for building architectural interior staging or 360-degree panorama prompts.
pub struct StagingPromptOptions {
    pub room_label: []const u8 = "Living Room",
    pub room_dims: []const u8 = "",
    pub style: DesignStyle = DesignStyle.ItalianMinimalist,
    pub custom_prompt: []const u8 = "",
    pub is_equirectangular_360: bool = false,
    pub has_struct_ref: bool = false,
    pub has_depth_ref: bool = false,
}

/// Builds a structured prompt for architectural/interior staging or 360-degree equirectangular rendering.
pub fn buildStagingPrompt(alloc: std.mem.Allocator, opts: StagingPromptOptions): OwnedStr ! InpaintError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    if (opts.is_equirectangular_360) {
        out.appendFmt("Generate a strictly 2:1 seamless 360-degree equirectangular VR interior panorama photograph for the space '{s}'", .{
            opts.room_label,
        }) catch return InpaintError.OutOfMemory;
    } else {
        out.appendFmt("Generate a photorealistic architectural interior staging photograph for the space '{s}'", .{
            opts.room_label,
        }) catch return InpaintError.OutOfMemory;
    }
    if (opts.room_dims.len > 0) {
        out.appendFmt(" ({s})", .{ opts.room_dims }) catch return InpaintError.OutOfMemory;
    }
    out.appendSlice(".\nDesign Direction: ") catch return InpaintError.OutOfMemory;
    out.appendSlice(opts.style.styleDirective()) catch return InpaintError.OutOfMemory;
    out.appendSlice("\nCRITICAL GEOMETRY & REALISM RULES:\n") catch return InpaintError.OutOfMemory;

    if (opts.is_equirectangular_360) {
        out.appendSlice("1. Output MUST be a true 2:1 equirectangular 360-degree spherical panorama (360 horizontal x 180 vertical, seamless left/right wrap, level horizon).\n") catch return InpaintError.OutOfMemory;
    } else {
        out.appendSlice("1. Maintain natural architectural two-point perspective with straight vertical lines and accurate camera framing.\n") catch return InpaintError.OutOfMemory;
    }
    if (opts.has_struct_ref && opts.has_depth_ref) {
        out.appendSlice("2. Strictly preserve room geometry, wall positions, window/door openings, and ceiling height shown in the attached structural reference and depth map.\n") catch return InpaintError.OutOfMemory;
    } else if (opts.has_struct_ref) {
        out.appendSlice("2. Strictly preserve room geometry and openings shown in the attached structural reference image.\n") catch return InpaintError.OutOfMemory;
    } else {
        out.appendSlice("2. Furnish the room at realistic architectural scale with coherent global illumination and soft contact shadows.\n") catch return InpaintError.OutOfMemory;
    }
    out.appendSlice("3. NO text, NO watermarks, NO split frames, NO borders.") catch return InpaintError.OutOfMemory;

    if (opts.custom_prompt.len > 0) {
        out.appendFmt("\nAdditional preference: {s}", .{ opts.custom_prompt }) catch return InpaintError.OutOfMemory;
    }
    return out;
}

/// Configuration for building local masked inpainting or 2D product-replacement prompts.
pub struct InpaintPromptOptions {
    pub user_prompt: []const u8 = "",
    pub product_name: []const u8 = "",
    pub has_overlay_highlight: bool = false,
    pub has_reference_product: bool = false,
    pub preserve_outside: bool = true,
}

/// Builds a spatially constrained prompt for masked inpainting or reference product replacement.
pub fn buildInpaintPrompt(alloc: std.mem.Allocator, opts: InpaintPromptOptions): OwnedStr ! InpaintError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    const guide_desc = if (opts.has_overlay_highlight)
        "Image 2 is the SAME scene with the EXACT target region highlighted in translucent MAGENTA/PINK."
    else
        "Image 2 is the binary edit mask where WHITE marks the exact target region.";
    const region_ref = if (opts.has_overlay_highlight)
        "the MAGENTA/PINK highlighted region in Image 2"
    else
        "the WHITE region in Image 2";

    if (opts.has_reference_product) {
        const desc = if (opts.product_name.len > 0)
            opts.product_name
        else if (opts.user_prompt.len > 0)
            opts.user_prompt
        else
            "the target product shown in Image 3";

        out.appendSlice("Photorealistic local furniture/object replacement.\nImage 1 is the clean original photograph.\n") catch return InpaintError.OutOfMemory;
        out.appendFmt("{s}\nImage 3 is the reference 2D product to place into the target region.\n", .{ guide_desc }) catch return InpaintError.OutOfMemory;
        out.appendFmt("TASK: In Image 1, replace ONLY the object/area inside {s} with {s} from Image 3.\n", .{ region_ref, desc }) catch return InpaintError.OutOfMemory;
        if (opts.user_prompt.len > 0 && opts.product_name.len > 0) {
            out.appendFmt("Styling instruction: {s}\n", .{ opts.user_prompt }) catch return InpaintError.OutOfMemory;
        }
    } else {
        out.appendSlice("Photorealistic local masked inpainting.\nImage 1 is the clean original photograph.\n") catch return InpaintError.OutOfMemory;
        out.appendFmt("{s}\n", .{ guide_desc }) catch return InpaintError.OutOfMemory;
        out.appendFmt("TASK: In Image 1, replace ONLY the area inside {s} with: {s}.\n", .{ region_ref, opts.user_prompt }) catch return InpaintError.OutOfMemory;
    }

    out.appendSlice("CRITICAL SPATIAL RULES:\n") catch return InpaintError.OutOfMemory;
    if (opts.preserve_outside) {
        out.appendFmt("1. ONLY edit {s} - keep ALL surrounding structures, lighting, and background pixel-identical to Image 1.\n", .{ region_ref }) catch return InpaintError.OutOfMemory;
    }
    out.appendSlice("2. Match exact 3D perspective, realistic scale, ambient illumination, and soft contact shadows.\n") catch return InpaintError.OutOfMemory;
    out.appendSlice("3. Remove any mask/highlight tint completely and output a seamless clean photograph.") catch return InpaintError.OutOfMemory;
    return out;
}
