// Raster format dimension detectors: BMP, GIF, PNG, JPEG, WebP, PSD, DDS, KTX/KTX2, TGA, J2C, JP2, JXR.
const std = @import("std");
import { View, ImageResult, ImageSizeError, findBox, readExifOrientation } from "./view.cp";

// --- BMP ---
pub fn validateBmp(view: View): bool {
    return view.is(0, "BM");
}

pub fn calcBmp(view: View): ImageSizeError!ImageResult {
    const w = try view.u32le(18);
    const h_raw = try view.i32le(22);
    const h: u32 = if (h_raw < 0) @intCast(-@as(i64, h_raw)) else @intCast(h_raw);
    return ImageResult { width: w, height: h, type_name: "bmp" };
}

// --- GIF ---
pub fn validateGif(view: View): bool {
    if (!view.is(0, "GIF8") || view.len() < 6) return false;
    const b4 = view.u8At(4) catch return false;
    const b5 = view.u8At(5) catch return false;
    return (b4 == 0x37 || b4 == 0x39) && b5 == 0x61;
}

pub fn calcGif(view: View): ImageSizeError!ImageResult {
    return ImageResult {
        width: (try view.u16le(6)) as u32,
        height: (try view.u16le(8)) as u32,
        type_name: "gif",
    };
}

// --- PNG ---
const PNG_SIG: []const u8 = "PNG\r\n\x1a\n";

fn findPngExifChunk(view: View): usize? {
    let offset: usize = 8;
    while (offset + 8 < view.len()) {
        const length = (view.u32be(offset) catch return null) as usize;
        if (view.is(offset + 4, "eXIf")) return offset + 8;
        if (view.is(offset + 4, "IDAT") || view.is(offset + 4, "IEND")) return null;
        offset += 12 + length;
    }
    return null;
}

pub fn validatePng(view: View): bool {
    if (!view.is(1, PNG_SIG)) return false;
    if (view.is(12, "CgBI")) return view.is(28, "IHDR");
    return view.is(12, "IHDR");
}

pub fn calcPng(view: View): ImageSizeError!ImageResult {
    if (view.is(12, "CgBI")) {
        return ImageResult {
            width: try view.u32be(32),
            height: try view.u32be(36),
            type_name: "png",
        };
    }
    let orient: u16? = null;
    if (exif_off := findPngExifChunk(view)) {
        orient = readExifOrientation(view, exif_off);
    }
    return ImageResult {
        width: try view.u32be(16),
        height: try view.u32be(20),
        type_name: "png",
        orientation: orient,
    };
}

// --- JPEG ---
pub fn validateJpg(view: View): bool {
    const sig = view.u16be(0) catch return false;
    return sig == 0xFFD8;
}

fn readJpgExifOrientation(view: View, block_offset: usize, block_len: usize): u16? {
    if (block_len < 10) return null;
    const exif_view = view.subview(block_offset + 2, block_len - 2) catch return null;
    const byte_align = exif_view.u16be(6) catch return null;
    if (byte_align == 0x4D4D || byte_align == 0x4949) {
        return readExifOrientation(exif_view, 6);
    }
    return null;
}

pub fn calcJpg(view: View): ImageSizeError!ImageResult {
    if (view.len() >= 10 && (try view.u8At(2)) == 0xFF) {
        const m = try view.u8At(3);
        if (m == 0xC0 || m == 0xC1 || m == 0xC2) {
            return ImageResult {
                width: (try view.u16be(9)) as u32,
                height: (try view.u16be(7)) as u32,
                type_name: "jpg",
            };
        }
    }
    let offset: usize = 4;
    let orientation: u16? = null;
    while (offset + 2 <= view.len()) {
        const block_len = (try view.u16be(offset)) as usize;
        if (offset + block_len > view.len()) return ImageSizeError.InvalidImage;
        if (offset + block_len + 9 > view.len()) return ImageSizeError.InvalidImage;
        if ((try view.u8At(offset + block_len)) != 0xFF) {
            offset += 1;
            continue;
        }
        if (view.is(offset + 2, "Exif")) {
            orientation = readJpgExifOrientation(view, offset, block_len);
        }
        const next = try view.u8At(offset + block_len + 1);
        if (next == 0xC0 || next == 0xC1 || next == 0xC2) {
            return ImageResult {
                width: (try view.u16be(offset + block_len + 7)) as u32,
                height: (try view.u16be(offset + block_len + 5)) as u32,
                type_name: "jpg",
                orientation: orientation,
            };
        }
        offset += block_len + 2;
    }
    return ImageSizeError.InvalidImage;
}

// --- WebP ---
pub fn validateWebp(view: View): bool {
    return view.is(0, "RIFF") && view.is(8, "WEBP") && view.is(12, "VP8");
}

pub fn calcWebp(view: View): ImageSizeError!ImageResult {
    if (view.is(12, "VP8X")) {
        const hdr = try view.u8At(20);
        if ((hdr & 0xC0) == 0 && (hdr & 0x01) == 0) {
            return ImageResult {
                width: 1 + (try view.u24le(24)),
                height: 1 + (try view.u24le(27)),
                type_name: "webp",
            };
        }
        return ImageSizeError.InvalidImage;
    }
    if (view.is(12, "VP8 ") && (try view.u8At(20)) != 0x2F) {
        const w_raw = try view.i16le(26);
        const h_raw = try view.i16le(28);
        return ImageResult {
            width: @intCast(w_raw & 0x3FFF),
            height: @intCast(h_raw & 0x3FFF),
            type_name: "webp",
        };
    }
    if (view.is(12, "VP8L")) {
        const b21 = (try view.u8At(21)) as u32;
        const b22 = (try view.u8At(22)) as u32;
        const b23 = (try view.u8At(23)) as u32;
        const b24 = (try view.u8At(24)) as u32;
        const b25 = (try view.u8At(25)) as u32;
        const not_lossy_sig = b23 != 0x9D || b24 != 0x01 || b25 != 0x2A;
        if (not_lossy_sig) {
            const w = 1 + (((b22 & 0x3F) << 8) | b21);
            const h = 1 + (((b24 & 0x0F) << 10) | (b23 << 2) | ((b22 & 0xC0) >> 6));
            return ImageResult { width: w, height: h, type_name: "webp" };
        }
    }
    return ImageSizeError.InvalidImage;
}

// --- PSD ---
pub fn validatePsd(view: View): bool {
    return view.is(0, "8BPS");
}

pub fn calcPsd(view: View): ImageSizeError!ImageResult {
    return ImageResult {
        width: try view.u32be(18),
        height: try view.u32be(14),
        type_name: "psd",
    };
}

// --- DDS ---
pub fn validateDds(view: View): bool {
    const sig = view.u32le(0) catch return false;
    return sig == 0x20534444;
}

pub fn calcDds(view: View): ImageSizeError!ImageResult {
    return ImageResult {
        width: try view.u32le(16),
        height: try view.u32le(12),
        type_name: "dds",
    };
}

// --- KTX / KTX2 ---
pub fn validateKtx(view: View): bool {
    return view.is(1, "KTX 11") || view.is(1, "KTX 20");
}

pub fn calcKtx(view: View): ImageSizeError!ImageResult {
    const is_ktx1 = (try view.u8At(5)) == 0x31;
    const offset: usize = if (is_ktx1) 36 else 20;
    return ImageResult {
        width: try view.u32le(offset),
        height: try view.u32le(offset + 4),
        type_name: if (is_ktx1) "ktx" else "ktx2",
    };
}

// --- TGA ---
pub fn validateTga(view: View): bool {
    if (view.len() < 18) return false;
    const cm_type = view.u8At(1) catch return false;
    if (cm_type > 1) return false;
    const img_type = view.u8At(2) catch return false;
    const valid_type = img_type == 1 || img_type == 2 || img_type == 3 || img_type == 9 || img_type == 10 || img_type == 11;
    if (!valid_type) return false;
    const color_mapped = img_type == 1 || img_type == 9;
    if (color_mapped != (cm_type == 1)) return false;
    if (!color_mapped) {
        const cm_origin = view.u16le(3) catch return false;
        const cm_len = view.u16le(5) catch return false;
        const cm_depth = view.u8At(7) catch return false;
        if (cm_origin != 0 || cm_len != 0 || cm_depth != 0) return false;
    }
    const depth = view.u8At(16) catch return false;
    return depth == 8 || depth == 15 || depth == 16 || depth == 24 || depth == 32;
}

pub fn calcTga(view: View): ImageSizeError!ImageResult {
    return ImageResult {
        width: (try view.u16le(12)) as u32,
        height: (try view.u16le(14)) as u32,
        type_name: "tga",
    };
}

// --- J2C ---
pub fn validateJ2c(view: View): bool {
    const sig = view.u32be(0) catch return false;
    return sig == 0xFF4FFF51;
}

pub fn calcJ2c(view: View): ImageSizeError!ImageResult {
    return ImageResult {
        width: try view.u32be(8),
        height: try view.u32be(12),
        type_name: "j2c",
    };
}

// --- JP2 ---
pub fn validateJp2(view: View): bool {
    if (!view.is(4, "jP  ")) return false;
    const ftyp = findBox(view, "ftyp", 0) orelse return false;
    return view.is(ftyp.offset + 8, "jp2 ");
}

pub fn calcJp2(view: View): ImageSizeError!ImageResult {
    const jp2h = findBox(view, "jp2h", 0) orelse return ImageSizeError.InvalidImage;
    const ihdr = findBox(view, "ihdr", jp2h.offset + 8) orelse return ImageSizeError.InvalidImage;
    return ImageResult {
        width: try view.u32be(ihdr.offset + 12),
        height: try view.u32be(ihdr.offset + 8),
        type_name: "jp2",
    };
}

// --- JXR ---
pub fn validateJxr(view: View): bool {
    const sig = view.u32be(0) catch return false;
    return sig == 0x4949BC01;
}

pub fn calcJxr(view: View): ImageSizeError!ImageResult {
    const ifd_offset = (try view.u32le(4)) as usize;
    const entry_count = (try view.u16le(ifd_offset)) as usize;
    let width: u32 = 0;
    let height: u32 = 0;
    for (i of 0..entry_count) {
        const entry = ifd_offset + 2 + i * 12;
        const tag = try view.u16le(entry);
        if (tag == 0xBC80) {
            width = try view.u32le(entry + 8);
        } else if (tag == 0xBC81) {
            height = try view.u32le(entry + 8);
        }
    }
    return ImageResult { width: width, height: height, type_name: "jxr" };
}
