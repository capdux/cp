// Top-level image type detection and size dispatch functions.
// Ported 1:1 from Rust `imagesize` 0.15.0 (`src/lib.rs` and `src/formats/mod.rs`).
const std = @import("std");
import {
    Cursor,
    ImageError,
    ImageSize,
    ImageType,
    ImageSizeResult,
    ImageTypeResult,
} from "./types.cp";
import {
    atcSize,
    atcMatches,
    atcDetectCompression,
    ddsSize,
    ddsMatches,
    ddsDetectCompression,
    heifSize,
    heifMatches,
    pkmSize,
    pkmMatches,
    pkmMatchesEac,
    pkmDetectCompression,
    pvrtcSize,
    pvrtcMatches,
    pvrtcDetectCompression,
} from "./containers.cp";
import {
    asepriteSize,
    asepriteMatches,
    astcSize,
    astcMatches,
    bmpSize,
    bmpMatches,
    exrSize,
    exrMatches,
    farbfeldSize,
    farbfeldMatches,
    gifSize,
    gifMatches,
    icoSize,
    icoMatches,
    ilbmSize,
    ilbmMatches,
    jpegSize,
    jpegMatches,
    ktx2Size,
    ktx2Matches,
    pngSize,
    pngMatches,
    psdSize,
    psdMatches,
    qoiSize,
    qoiMatches,
    vtfSize,
    vtfMatches,
    webpSize,
    webpMatches,
} from "./formats_simple.cp";
import {
    hdrSize,
    hdrMatches,
    jxlSize,
    jxlMatches,
    pnmSize,
    pnmMatches,
    tgaSize,
    tgaMatches,
    tiffSize,
    tiffMatches,
} from "./formats_complex.cp";

/// Identify the image format from a seekable `Cursor`.
pub fn readerType(reader: *Cursor): ImageTypeResult {
    let header: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const r_err = reader.readExact(&header);
    if (r_err != null) {
        return ImageTypeResult { err: r_err.? };
    }

    if (jpegMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Jpeg: {} } };
    }
    if (pngMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Png: {} } };
    }
    if (gifMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Gif: {} } };
    }
    if (tiffMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Tiff: {} } };
    }
    if (webpMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Webp: {} } };
    }
    const heif_opt = heifMatches(&header, reader);
    if (heif_opt != null) {
        return ImageTypeResult { ok: ImageType { Heif: heif_opt.? } };
    }
    if (jxlMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Jxl: {} } };
    }
    if (bmpMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Bmp: {} } };
    }
    if (psdMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Psd: {} } };
    }
    if (icoMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Ico: {} } };
    }
    if (asepriteMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Aseprite: {} } };
    }
    if (astcMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Astc: {} } };
    }
    if (atcMatches(&header)) {
        const comp = atcDetectCompression(reader);
        return ImageTypeResult { ok: ImageType { Atc: comp } };
    }
    if (pvrtcMatches(&header)) {
        const comp = pvrtcDetectCompression(reader);
        return ImageTypeResult { ok: ImageType { Pvrtc: comp } };
    }
    // Check EAC before ETC2 since EAC is more specific
    if (pkmMatchesEac(&header)) {
        const comp = pkmDetectCompression(reader);
        return ImageTypeResult { ok: ImageType { Eac: comp } };
    }
    if (pkmMatches(&header)) {
        const comp = pkmDetectCompression(reader);
        return ImageTypeResult { ok: ImageType { Etc2: comp } };
    }
    if (exrMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Exr: {} } };
    }
    if (hdrMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Hdr: {} } };
    }
    if (ddsMatches(&header)) {
        const comp = ddsDetectCompression(reader);
        return ImageTypeResult { ok: ImageType { Dds: comp } };
    }
    if (ktx2Matches(&header)) {
        return ImageTypeResult { ok: ImageType { Ktx2: {} } };
    }
    if (qoiMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Qoi: {} } };
    }
    if (farbfeldMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Farbfeld: {} } };
    }
    if (pnmMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Pnm: {} } };
    }
    if (vtfMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Vtf: {} } };
    }
    if (ilbmMatches(&header)) {
        return ImageTypeResult { ok: ImageType { Ilbm: {} } };
    }
    // Keep TGA last because it has the highest probability of false positives
    if (tgaMatches(&header, reader)) {
        return ImageTypeResult { ok: ImageType { Tga: {} } };
    }

    return ImageTypeResult { err: ImageError.NotSupported };
}

/// Dispatch to the format-specific size parser for a known `ImageType`.
pub fn readerSizeForType(img_type: ImageType, reader: *Cursor): ImageSizeResult {
    switch (img_type) {
        .Aseprite => return asepriteSize(reader),
        .Astc => return astcSize(reader),
        .Atc => |_| return atcSize(reader),
        .Bmp => return bmpSize(reader),
        .Dds => |_| return ddsSize(reader),
        .Eac => |_| return pkmSize(reader),
        .Etc2 => |_| return pkmSize(reader),
        .Exr => return exrSize(reader),
        .Farbfeld => return farbfeldSize(reader),
        .Gif => return gifSize(reader),
        .Hdr => return hdrSize(reader),
        .Heif => |_| return heifSize(reader),
        .Ico => return icoSize(reader),
        .Ilbm => return ilbmSize(reader),
        .Jpeg => return jpegSize(reader),
        .Jxl => return jxlSize(reader),
        .Ktx2 => return ktx2Size(reader),
        .Png => return pngSize(reader),
        .Pnm => return pnmSize(reader),
        .Pvrtc => |_| return pvrtcSize(reader),
        .Psd => return psdSize(reader),
        .Qoi => return qoiSize(reader),
        .Tga => return tgaSize(reader),
        .Tiff => return tiffSize(reader),
        .Vtf => return vtfSize(reader),
        .Webp => return webpSize(reader),
    }
}

/// Get the image type from a raw byte header slice.
pub fn imageType(header: []const u8): ImageTypeResult {
    let cursor = Cursor.new(header);
    return readerType(&cursor);
}

/// Get the image size from a seekable `Cursor`.
pub fn readerSize(reader: *Cursor): ImageSizeResult {
    const type_res = readerType(reader);
    switch (type_res) {
        .ok => |img_type| return readerSizeForType(img_type, reader),
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Get the image size from a block of raw image bytes.
pub fn blobSize(data: []const u8): ImageSizeResult {
    let cursor = Cursor.new(data);
    return readerSize(&cursor);
}

/// Get the image size from a local file path (reads header/file into memory using `alloc`).
pub fn size(alloc: std.mem.Allocator, path: []const u8): ImageSizeResult {
    const data = std.fs.cwd().readFileAlloc(alloc, path, 64 * 1024 * 1024) catch {
        return ImageSizeResult { err: ImageError.IoError };
    };
    defer { unsafe { alloc.free(data); } }
    return blobSize(data);
}
