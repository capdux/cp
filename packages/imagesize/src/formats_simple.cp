// Format detectors and dimension parsers for Aseprite, ASTC, BMP, EXR, Farbfeld,
// GIF, ICO, ILBM, JPEG, KTX2, PNG, PSD, QOI, VTF, and WebP.
// Ported 1:1 from Rust `imagesize` 0.15.0 (`src/formats/*.rs`).
import {
    Cursor,
    ImageError,
    ImageSize,
    ImageSizeResult,
    SizeOrdering,
} from "./types.cp";
import {
    Endian,
    readU8,
    readU16,
    readU24,
    readU32,
    readI32,
    readNullTerminatedString,
    bytesEqual,
    startsWith,
} from "./util.cp";

// ============================================================================
// Aseprite (`formats/aesprite.rs`)
// ============================================================================

/// Read dimensions from an Aseprite header (offset 0x08, little-endian u16 width & height).
pub fn asepriteSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(0x8);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header matches Aseprite magic (`0xE0 0xA5` at bytes 4..6).
pub fn asepriteMatches(header: []const u8): bool {
    return header.len >= 12 and header[4] == 0xE0 and header[5] == 0xA5;
}

// ============================================================================
// ASTC (`formats/astc.rs`)
// ============================================================================

/// Read dimensions from a 16-byte ASTC header (3-byte LE xsize & ysize at offset 7).
pub fn astcSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(7);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU24(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU24(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header matches ASTC magic (`0x13 0xAB (0xA0|0xA1) 0x5C`).
pub fn astcMatches(header: []const u8): bool {
    return header.len >= 4
        and header[0] == 0x13
        and header[1] == 0xAB
        and (header[2] == 0xA0 or header[2] == 0xA1)
        and header[3] == 0x5C;
}

// ============================================================================
// BMP (`formats/bmp.rs`)
// ============================================================================

/// Read dimensions from a BMP DIB header (offset 0x12, little-endian u32 width & height).
pub fn bmpSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(0x12);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with `"BM"` (`0x42 0x4D`).
pub fn bmpMatches(header: []const u8): bool {
    return header.len >= 2 and header[0] == 0x42 and header[1] == 0x4D;
}

// ============================================================================
// OpenEXR (`formats/exr.rs`)
// ============================================================================

/// Read dimensions from an OpenEXR header `dataWindow` (`box2i`) attribute.
pub fn exrSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(4);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let flags: u32 = 0;
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| flags = v,
        .err => |e| return ImageSizeResult { err: e },
    }
    const long_names = (flags & 0x400) != 0;
    const max_name_size: usize = if (long_names) 255 else 31;

    while (true) {
        const name_res = readNullTerminatedString(reader, max_name_size);
        let attr_name_buf = name_res;
        switch (attr_name_buf) {
            .ok => |*name| {
                if (name.len == 0) {
                    break;
                }
                const type_res = readNullTerminatedString(reader, max_name_size);
                switch (type_res) {
                    .ok => |*attr_type| {
                        let attr_size: u32 = 0;
                        switch (readU32(reader, Endian.Little)) {
                            .ok => |v| attr_size = v,
                            .err => |e| return ImageSizeResult { err: e },
                        }
                        if (bytesEqual(name.slice(), "dataWindow") and bytesEqual(attr_type.slice(), "box2i")) {
                            let x_min: i64 = 0;
                            let y_min: i64 = 0;
                            let x_max: i64 = 0;
                            let y_max: i64 = 0;
                            switch (readI32(reader, Endian.Little)) {
                                .ok => |v| x_min = @as(i64, v),
                                .err => |e| return ImageSizeResult { err: e },
                            }
                            switch (readI32(reader, Endian.Little)) {
                                .ok => |v| y_min = @as(i64, v),
                                .err => |e| return ImageSizeResult { err: e },
                            }
                            switch (readI32(reader, Endian.Little)) {
                                .ok => |v| x_max = @as(i64, v),
                                .err => |e| return ImageSizeResult { err: e },
                            }
                            switch (readI32(reader, Endian.Little)) {
                                .ok => |v| y_max = @as(i64, v),
                                .err => |e| return ImageSizeResult { err: e },
                            }
                            if (x_min > x_max or y_min > y_max) {
                                continue;
                            }
                            const width: usize = @as(usize, @intCast(x_max - x_min + 1));
                            const height: usize = @as(usize, @intCast(y_max - y_min + 1));
                            return ImageSizeResult { ok: ImageSize { width: width, height: height } };
                        } else {
                            const skip_err = reader.seekCurrent(@as(i64, @intCast(attr_size)));
                            if (skip_err != null) {
                                return ImageSizeResult { err: skip_err.? };
                            }
                        }
                    },
                    .err => |e| return ImageSizeResult { err: e },
                }
            },
            .err => |e| return ImageSizeResult { err: e },
        }
    }

    return ImageSizeResult { err: ImageError.InvalidData };
}

/// Check if header starts with the OpenEXR magic bytes (`0x76 0x2F 0x31 0x01`).
pub fn exrMatches(header: []const u8): bool {
    return header.len >= 4 and header[0] == 0x76 and header[1] == 0x2F and header[2] == 0x31 and header[3] == 0x01;
}

// ============================================================================
// Farbfeld (`formats/farbfeld.rs`)
// ============================================================================

/// Read dimensions from a Farbfeld header (offset 8, big-endian u32 width & height).
pub fn farbfeldSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(8);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with `"farbfeld"`.
pub fn farbfeldMatches(header: []const u8): bool {
    return startsWith(header, "farbfeld");
}

// ============================================================================
// GIF (`formats/gif.rs`)
// ============================================================================

/// Read dimensions from a GIF Logical Screen Descriptor (offset 6, little-endian u16 width & height).
pub fn gifSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(6);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with `"GIF8"`.
pub fn gifMatches(header: []const u8): bool {
    return startsWith(header, "GIF8");
}

// ============================================================================
// ICO (`formats/ico.rs`)
// ============================================================================

fn icoImageSize(reader: *Cursor): ImageSizeResult {
    let wb: u8 = 0;
    switch (readU8(reader)) {
        .ok => |v| wb = v,
        .err => |e| return ImageSizeResult { err: e },
    }
    let hb: u8 = 0;
    switch (readU8(reader)) {
        .ok => |v| hb = v,
        .err => |e| return ImageSizeResult { err: e },
    }
    const width: usize = @as(usize, wb -% 1) + 1;
    const height: usize = @as(usize, hb -% 1) + 1;
    return ImageSizeResult { ok: ImageSize { width: width, height: height } };
}

/// Read the largest icon image dimensions from an ICO directory.
pub fn icoSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(4);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let img_count: u16 = 0;
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| img_count = v,
        .err => |e| return ImageSizeResult { err: e },
    }

    let best: ImageSize? = null;
    let i: u16 = 0;
    while (i < img_count) {
        switch (icoImageSize(reader)) {
            .ok => |sz| {
                if (best == null or sz.cmp(best.?) == SizeOrdering.Greater) {
                    best = sz;
                }
            },
            .err => |_| break,
        }
        const skip_err = reader.seekCurrent(14);
        if (skip_err != null) {
            return ImageSizeResult { err: skip_err.? };
        }
        i += 1;
    }

    if (best == null) {
        return ImageSizeResult { err: ImageError.CorruptedImage };
    }
    return ImageSizeResult { ok: best.? };
}

/// Check if header starts with ICO magic (`0x00 0x00 0x01 0x00`).
pub fn icoMatches(header: []const u8): bool {
    return header.len >= 4 and header[0] == 0 and header[1] == 0 and header[2] == 1 and header[3] == 0;
}

// ============================================================================
// ILBM (`formats/ilbm.rs`)
// ============================================================================

/// Read dimensions from an IFF ILBM/PBM `BMHD` chunk.
pub fn ilbmSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(12);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let chunk_id: [4]u8 = [0, 0, 0, 0];
    while (true) {
        const r_err = reader.readExact(&chunk_id);
        if (r_err != null) {
            return ImageSizeResult { err: r_err.? };
        }
        let chunk_length: i64 = 0;
        switch (readU32(reader, Endian.Big)) {
            .ok => |v| chunk_length = @as(i64, @intCast(v)),
            .err => |e| return ImageSizeResult { err: e },
        }
        if (bytesEqual(&chunk_id, "BMHD")) {
            let width: usize = 0;
            switch (readU16(reader, Endian.Big)) {
                .ok => |v| width = @as(usize, @intCast(v)),
                .err => |e| return ImageSizeResult { err: e },
            }
            switch (readU16(reader, Endian.Big)) {
                .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
                .err => |e| return ImageSizeResult { err: e },
            }
        }
        if (bytesEqual(&chunk_id, "BODY")) {
            return ImageSizeResult { err: ImageError.CorruptedImage };
        }
        const pad: i64 = if ((chunk_length & 1) != 0) 1 else 0;
        const sk_err = reader.seekCurrent(chunk_length + pad);
        if (sk_err != null) {
            return ImageSizeResult { err: sk_err.? };
        }
    }
}

/// Check if header starts with `"FORM"` and has `"ILBM"` or `"PBM "` at bytes 8..12.
pub fn ilbmMatches(header: []const u8): bool {
    return header.len >= 12
        and bytesEqual(header[0..4], "FORM")
        and (bytesEqual(header[8..12], "ILBM") or bytesEqual(header[8..12], "PBM "));
}

// ============================================================================
// JPEG (`formats/jpeg.rs`)
// ============================================================================

/// Read dimensions from a JPEG SOFn marker.
pub fn jpegSize(reader: *Cursor): ImageSizeResult {
    let marker: [2]u8 = [0, 0];
    let depth: i32 = 0;

    const sk = reader.seekStart(2);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }

    while (true) {
        const r_err = reader.readExact(&marker);
        if (r_err != null) {
            return ImageSizeResult { err: r_err.? };
        }
        if (marker[0] != 0xFF) {
            return ImageSizeResult { err: ImageError.CorruptedImage };
        }
        const page = marker[1];
        const is_sofn = (page >= 0xC0 and page <= 0xC3)
            or (page >= 0xC5 and page <= 0xC7)
            or (page >= 0xC9 and page <= 0xCB)
            or (page >= 0xCD and page <= 0xCF);
        if (is_sofn) {
            if (depth == 0) {
                const s3 = reader.seekCurrent(3);
                if (s3 != null) {
                    return ImageSizeResult { err: s3.? };
                }
                break;
            }
        } else if (page == 0xD8) {
            depth += 1;
        } else if (page == 0xD9) {
            depth -= 1;
            if (depth < 0) {
                return ImageSizeResult { err: ImageError.CorruptedImage };
            }
        }

        let page_size: i64 = 0;
        switch (readU16(reader, Endian.Big)) {
            .ok => |v| page_size = @as(i64, @intCast(v)),
            .err => |e| return ImageSizeResult { err: e },
        }
        const sp = reader.seekCurrent(page_size - 2);
        if (sp != null) {
            return ImageSizeResult { err: sp.? };
        }
    }

    let height: usize = 0;
    switch (readU16(reader, Endian.Big)) {
        .ok => |v| height = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU16(reader, Endian.Big)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: @as(usize, @intCast(v)), height: height } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with JPEG SOI + marker prefix (`0xFF 0xD8 0xFF`).
pub fn jpegMatches(header: []const u8): bool {
    return header.len >= 3 and header[0] == 0xFF and header[1] == 0xD8 and header[2] == 0xFF;
}

// ============================================================================
// KTX2 (`formats/ktx2.rs`)
// ============================================================================

/// Read dimensions from a KTX2 header (offset 20, little-endian u32 width & height).
pub fn ktx2Size(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(20);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header matches the 12-byte KTX2 identifier.
pub fn ktx2Matches(header: []const u8): bool {
    const ktx2_id: [12]u8 = [0xAB, 0x4B, 0x54, 0x58, 0x20, 0x32, 0x30, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A];
    return startsWith(header, &ktx2_id);
}

// ============================================================================
// PNG (`formats/png.rs`)
// ============================================================================

/// Read dimensions from a PNG IHDR chunk (offset 0x10, big-endian u32 width & height).
pub fn pngSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(0x10);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with `0x89 'P' 'N' 'G'`.
pub fn pngMatches(header: []const u8): bool {
    return header.len >= 4 and header[0] == 0x89 and header[1] == 'P' and header[2] == 'N' and header[3] == 'G';
}

// ============================================================================
// PSD (`formats/psd.rs`)
// ============================================================================

/// Read dimensions from a Photoshop PSD header (offset 0x0E, big-endian u32 height then width).
pub fn psdSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(0x0E);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let height: usize = 0;
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| height = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: @as(usize, @intCast(v)), height: height } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with `"8BPS"`.
pub fn psdMatches(header: []const u8): bool {
    return startsWith(header, "8BPS");
}

// ============================================================================
// QOI (`formats/qoi.rs`)
// ============================================================================

/// Read dimensions from a QOI header (offset 4, big-endian u32 width & height).
pub fn qoiSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(4);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with `"qoif"`.
pub fn qoiMatches(header: []const u8): bool {
    return startsWith(header, "qoif");
}

// ============================================================================
// VTF (`formats/vtf.rs`)
// ============================================================================

/// Read dimensions from a Valve Texture Format header (offset 16, little-endian u16 width & height).
pub fn vtfSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(16);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with `"VTF\0"`.
pub fn vtfMatches(header: []const u8): bool {
    return header.len >= 4 and header[0] == 'V' and header[1] == 'T' and header[2] == 'F' and header[3] == 0;
}

// ============================================================================
// WebP (`formats/webp.rs`)
// ============================================================================

fn webpVp8xSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(0x18);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU24(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)) + 1,
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU24(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) + 1 } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

fn webpVp8lSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(0x15);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    switch (readU32(reader, Endian.Little)) {
        .ok => |dims| {
            const width: usize = @as(usize, @intCast(dims & 0x3FFF)) + 1;
            const height: usize = @as(usize, @intCast((dims >> 14) & 0x3FFF)) + 1;
            return ImageSizeResult { ok: ImageSize { width: width, height: height } };
        },
        .err => |e| return ImageSizeResult { err: e },
    }
}

fn webpVp8Size(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(0x1A);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let width: usize = 0;
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| width = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU16(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: width, height: @as(usize, @intCast(v)) } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Read dimensions from a WebP RIFF container (VP8, VP8L, or VP8X).
pub fn webpSize(reader: *Cursor): ImageSizeResult {
    const s12 = reader.seekStart(12);
    if (s12 != null) {
        return ImageSizeResult { err: s12.? };
    }
    let buffer: [4]u8 = [0, 0, 0, 0];
    const r_err = reader.readExact(&buffer);
    if (r_err != null) {
        return ImageSizeResult { err: r_err.? };
    }
    if (buffer[3] == ' ') {
        return webpVp8Size(reader);
    } else if (buffer[3] == 'L') {
        return webpVp8lSize(reader);
    } else if (buffer[3] == 'X') {
        return webpVp8xSize(reader);
    }
    return ImageSizeResult { err: ImageError.InvalidData };
}

/// Check if header starts with `"RIFF"` and has `"WEBP"` at bytes 8..12.
pub fn webpMatches(header: []const u8): bool {
    return header.len >= 12 and bytesEqual(header[0..4], "RIFF") and bytesEqual(header[8..12], "WEBP");
}
