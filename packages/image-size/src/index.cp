// Source: npm/image-size@2.3.0 (https://codeberg.org/image-size/image-size, MIT) | Upstream LOC: 1358 -> CP LOC: 1371 (101.0%)
// Zero-decode image dimension detector for 21 image formats.

const std = @import("std");
import { bytesEq } from "cap:bin";

export { ImageSizeError, ImageDim, ImageResult, View, BoxInfo, BitReader, fourCC, findBox, readExifOrientation } from "./view.cp";
import { ImageSizeError, ImageDim, ImageResult, View } from "./view.cp";
import {
    validateBmp, calcBmp,
    validateGif, calcGif,
    validatePng, calcPng,
    validateJpg, calcJpg,
    validateWebp, calcWebp,
    validatePsd, calcPsd,
    validateDds, calcDds,
    validateKtx, calcKtx,
    validateTga, calcTga,
    validateJ2c, calcJ2c,
    validateJp2, calcJp2,
    validateJxr, calcJxr,
} from "./formats_raster.cp";
import {
    validateIco, validateCur, calcIco,
    validateIcns, calcIcns,
    validatePnm, calcPnm,
    validateSvg, calcSvg,
    validateJxlStream, calcJxlStream,
    validateJxl, calcJxl,
} from "./formats_vector_multi.cp";
import {
    validateTiff, calcTiff,
    validateHeif, calcHeif,
} from "./formats_tiff_heif.cp";

pub struct ImageSizeOptions {
    disabled_types: []const []const u8 = [],
}

pub const SUPPORTED_TYPES: [21][]const u8 = [
    "bmp", "cur", "dds", "gif", "heif", "icns", "ico",
    "j2c", "jp2", "jpg", "jxl", "jxl-stream", "jxr", "ktx",
    "png", "pnm", "psd", "svg", "tga", "tiff", "webp",
];

fn validateByName(name: []const u8, view: View): bool {
    if (bytesEq(name, "bmp")) return validateBmp(view);
    if (bytesEq(name, "cur")) return validateCur(view);
    if (bytesEq(name, "dds")) return validateDds(view);
    if (bytesEq(name, "gif")) return validateGif(view);
    if (bytesEq(name, "heif")) return validateHeif(view);
    if (bytesEq(name, "icns")) return validateIcns(view);
    if (bytesEq(name, "ico")) return validateIco(view);
    if (bytesEq(name, "j2c")) return validateJ2c(view);
    if (bytesEq(name, "jp2")) return validateJp2(view);
    if (bytesEq(name, "jpg")) return validateJpg(view);
    if (bytesEq(name, "jxl")) return validateJxl(view);
    if (bytesEq(name, "jxl-stream")) return validateJxlStream(view);
    if (bytesEq(name, "jxr")) return validateJxr(view);
    if (bytesEq(name, "ktx")) return validateKtx(view);
    if (bytesEq(name, "png")) return validatePng(view);
    if (bytesEq(name, "pnm")) return validatePnm(view);
    if (bytesEq(name, "psd")) return validatePsd(view);
    if (bytesEq(name, "svg")) return validateSvg(view);
    if (bytesEq(name, "tga")) return validateTga(view);
    if (bytesEq(name, "tiff")) return validateTiff(view);
    if (bytesEq(name, "webp")) return validateWebp(view);
    return false;
}

fn calculateByName(alloc: std.mem.Allocator, name: []const u8, view: View): ImageSizeError!ImageResult {
    if (bytesEq(name, "bmp")) return try calcBmp(view);
    if (bytesEq(name, "cur")) return try calcIco(alloc, view, "cur");
    if (bytesEq(name, "dds")) return try calcDds(view);
    if (bytesEq(name, "gif")) return try calcGif(view);
    if (bytesEq(name, "heif")) return try calcHeif(alloc, view);
    if (bytesEq(name, "icns")) return try calcIcns(alloc, view);
    if (bytesEq(name, "ico")) return try calcIco(alloc, view, "ico");
    if (bytesEq(name, "j2c")) return try calcJ2c(view);
    if (bytesEq(name, "jp2")) return try calcJp2(view);
    if (bytesEq(name, "jpg")) return try calcJpg(view);
    if (bytesEq(name, "jxl")) return try calcJxl(view);
    if (bytesEq(name, "jxl-stream")) return try calcJxlStream(view);
    if (bytesEq(name, "jxr")) return try calcJxr(view);
    if (bytesEq(name, "ktx")) return try calcKtx(view);
    if (bytesEq(name, "png")) return try calcPng(view);
    if (bytesEq(name, "pnm")) return try calcPnm(view);
    if (bytesEq(name, "psd")) return try calcPsd(view);
    if (bytesEq(name, "svg")) return try calcSvg(view);
    if (bytesEq(name, "tga")) return try calcTga(view);
    if (bytesEq(name, "tiff")) return try calcTiff(view);
    if (bytesEq(name, "webp")) return try calcWebp(view);
    return ImageSizeError.UnsupportedType;
}

/// Detect the image format name from raw bytes using first-byte fast-path dispatch.
pub fn detector(input: []const u8): ([]const u8)? {
    if (input.len == 0) return null;
    const view = View.from(input);
    const b0 = input[0];
    if (b0 == 0x89 && validatePng(view)) return "png";
    if (b0 == 0xFF) {
        if (validateJ2c(view)) return "j2c";
        if (validateJpg(view)) return "jpg";
        if (validateJxlStream(view)) return "jxl-stream";
    }
    if (b0 == 0x47 && validateGif(view)) return "gif";
    if (b0 == 0x52 && validateWebp(view)) return "webp";
    if (b0 == 0x42 && validateBmp(view)) return "bmp";
    if (b0 == 0x3C && validateSvg(view)) return "svg";
    if (b0 == 0x49) {
        if (validateTiff(view)) return "tiff";
        if (validateJxr(view)) return "jxr";
    }
    if (b0 == 0x4D && validateTiff(view)) return "tiff";
    if (b0 == 0x00) {
        if (validateCur(view)) return "cur";
        if (validateHeif(view)) return "heif";
        if (validateIco(view)) return "ico";
        if (validateJp2(view)) return "jp2";
        if (validateJxl(view)) return "jxl";
        if (validateTga(view)) return "tga";
    }
    if (b0 == 0x38 && validatePsd(view)) return "psd";
    if (b0 == 0x44 && validateDds(view)) return "dds";
    if (b0 == 0x50 && validatePnm(view)) return "pnm";
    if (b0 == 0x69 && validateIcns(view)) return "icns";
    if (b0 == 0xAB && validateKtx(view)) return "ktx";

    for (i of 0..SUPPORTED_TYPES.len) {
        if (validateByName(SUPPORTED_TYPES[i], view)) return SUPPORTED_TYPES[i];
    }
    return null;
}

fn isDisabled(disabled: []const []const u8, name: []const u8): bool {
    for (i of 0..disabled.len) {
        if (bytesEq(disabled[i], name)) return true;
    }
    return false;
}

/// Detect image dimensions with optional disabled-type filtering.
pub fn imageSizeWithOptions(alloc: std.mem.Allocator, input: []const u8, opts: ImageSizeOptions): ImageSizeError!ImageResult {
    const kind = detector(input) orelse return ImageSizeError.UnsupportedType;
    if (isDisabled(opts.disabled_types, kind)) return ImageSizeError.DisabledType;
    let res = try calculateByName(alloc, kind, View.from(input));
    if (res.images.len > 1) {
        let best = res.images[0];
        for (i of 1..res.images.len) {
            const cur = res.images[i];
            if ((cur.width as u64) * (cur.height as u64) > (best.width as u64) * (best.height as u64)) {
                best = cur;
            }
        }
        res.width = best.width;
        res.height = best.height;
    }
    return res;
}

/// Detect image dimensions from an in-memory byte slice.
pub fn imageSize(alloc: std.mem.Allocator, input: []const u8): ImageSizeError!ImageResult {
    return try imageSizeWithOptions(alloc, input, .{});
}
