// Container format detectors and dimension parsers: ATC, DDS, HEIF, PKM, PVRTC.
// Ported 1:1 from Rust `imagesize` 0.15.0 (`src/container/*.rs`).
import {
    Cursor,
    ImageError,
    ImageSize,
    ImageSizeResult,
    U32Result,
    AtcCompression,
    DdsCompression,
    Compression,
    PkmCompression,
    PvrtcCompression,
} from "./types.cp";
import {
    Endian,
    readU8,
    readU16,
    readU32,
    readU64,
    readTag,
    bytesEqual,
    startsWith,
} from "./util.cp";

// ============================================================================
// ATC container (`container/atc.rs`)
// ============================================================================

/// Read image dimensions from an ATC container (DDS, PKM, or raw ATC fallback).
pub fn atcSize(reader: *Cursor): ImageSizeResult {
    let header: [4]u8 = [0, 0, 0, 0];
    const e0 = reader.readExact(&header);
    if (e0 != null) {
        return ImageSizeResult { err: e0.? };
    }

    if (bytesEqual(&header, "DDS ")) {
        const s_err = reader.seekStart(12);
        if (s_err != null) {
            return ImageSizeResult { err: s_err.? };
        }
        const h_res = readU32(reader, Endian.Little);
        let height: usize = 0;
        switch (h_res) {
            .ok => |v| height = @as(usize, @intCast(v)),
            .err => |e| return ImageSizeResult { err: e },
        }
        const w_res = readU32(reader, Endian.Little);
        switch (w_res) {
            .ok => |v| return ImageSizeResult { ok: ImageSize { width: @as(usize, @intCast(v)), height: height } },
            .err => |e| return ImageSizeResult { err: e },
        }
    }

    const s0 = reader.seekStart(0);
    if (s0 != null) {
        return ImageSizeResult { err: s0.? };
    }
    let pkm_header: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const e1 = reader.readExact(&pkm_header);
    if (e1 != null) {
        return ImageSizeResult { err: e1.? };
    }

    if (startsWith(&pkm_header, "PKM ") and (bytesEqual(pkm_header[4..6], "10") or bytesEqual(pkm_header[4..6], "20"))) {
        const data_type: u16 = (@as(u16, pkm_header[6]) << 8) | @as(u16, pkm_header[7]);
        if (data_type == 0x8C92 or data_type == 0x8C93 or data_type == 0x87EE) {
            const s8 = reader.seekStart(8);
            if (s8 != null) {
                return ImageSizeResult { err: s8.? };
            }
            switch (readU16(reader, Endian.Big)) {
                .ok => |_| {},
                .err => |e| return ImageSizeResult { err: e },
            }
            switch (readU16(reader, Endian.Big)) {
                .ok => |_| {},
                .err => |e| return ImageSizeResult { err: e },
            }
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
    }

    const s4 = reader.seekStart(4);
    if (s4 != null) {
        return ImageSizeResult { err: s4.? };
    }
    let height_fb: usize = 0;
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| height_fb = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: @as(usize, @intCast(v)), height: height_fb } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header matches a PKM-wrapped ATC texture.
pub fn atcMatches(header: []const u8): bool {
    if (header.len >= 8 and startsWith(header, "PKM ") and (bytesEqual(header[4..6], "10") or bytesEqual(header[4..6], "20"))) {
        const data_type: u16 = (@as(u16, header[6]) << 8) | @as(u16, header[7]);
        return data_type == 0x8C92 or data_type == 0x8C93 or data_type == 0x87EE;
    }
    return false;
}

/// Detect the ATC compression variant from `reader`.
pub fn atcDetectCompression(reader: *Cursor): AtcCompression {
    if (reader.seekStart(0) != null) {
        return AtcCompression.Unknown;
    }
    let header: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    if (reader.readExact(&header) != null) {
        return AtcCompression.Unknown;
    }
    if (startsWith(&header, "PKM ") and (bytesEqual(header[4..6], "10") or bytesEqual(header[4..6], "20"))) {
        const data_type: u16 = (@as(u16, header[6]) << 8) | @as(u16, header[7]);
        if (data_type == 0x8C92) {
            return AtcCompression.Rgb;
        }
        if (data_type == 0x8C93) {
            return AtcCompression.RgbaExplicit;
        }
        if (data_type == 0x87EE) {
            return AtcCompression.RgbaInterpolated;
        }
        return AtcCompression.Unknown;
    }
    return AtcCompression.Unknown;
}

// ============================================================================
// DDS container (`container/dds.rs`)
// ============================================================================

/// Read image dimensions from a DDS header.
pub fn ddsSize(reader: *Cursor): ImageSizeResult {
    const s12 = reader.seekStart(12);
    if (s12 != null) {
        return ImageSizeResult { err: s12.? };
    }
    let height: usize = 0;
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| height = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: @as(usize, @intCast(v)), height: height } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header starts with the `"DDS "` signature.
pub fn ddsMatches(header: []const u8): bool {
    return startsWith(header, "DDS ");
}

/// Detect the DDS compression format from the pixel format FourCC and optional DX10 header.
pub fn ddsDetectCompression(reader: *Cursor): DdsCompression {
    if (reader.seekStart(84) != null) {
        return DdsCompression.Unknown;
    }
    let fourcc: [4]u8 = [0, 0, 0, 0];
    if (reader.readExact(&fourcc) != null) {
        return DdsCompression.Unknown;
    }
    if (bytesEqual(&fourcc, "DXT1")) {
        return DdsCompression.Bc1;
    }
    if (bytesEqual(&fourcc, "DXT3")) {
        return DdsCompression.Bc2;
    }
    if (bytesEqual(&fourcc, "DXT5")) {
        return DdsCompression.Bc3;
    }
    if (bytesEqual(&fourcc, "ATI1") or bytesEqual(&fourcc, "BC4U") or bytesEqual(&fourcc, "BC4S")) {
        return DdsCompression.Bc4;
    }
    if (bytesEqual(&fourcc, "ATI2") or bytesEqual(&fourcc, "BC5U") or bytesEqual(&fourcc, "BC5S")) {
        return DdsCompression.Bc5;
    }
    if (bytesEqual(&fourcc, "BC6H")) {
        return DdsCompression.Bc6h;
    }
    if (bytesEqual(&fourcc, "BC7U") or bytesEqual(&fourcc, "BC7L")) {
        return DdsCompression.Bc7;
    }
    if (bytesEqual(&fourcc, "DX10")) {
        if (reader.seekStart(128) != null) {
            return DdsCompression.Unknown;
        }
        switch (readU32(reader, Endian.Little)) {
            .ok => |dxgi_format| {
                if (dxgi_format == 95 or dxgi_format == 96) {
                    return DdsCompression.Bc6h;
                }
                if (dxgi_format == 98 or dxgi_format == 99) {
                    return DdsCompression.Bc7;
                }
                return DdsCompression.Unknown;
            },
            .err => |_| return DdsCompression.Unknown,
        }
    }
    if (fourcc[0] == 0 and fourcc[1] == 0 and fourcc[2] == 0 and fourcc[3] == 0) {
        switch (readU32(reader, Endian.Little)) {
            .ok => |rgb_bit_count| {
                if (rgb_bit_count == 32) {
                    return DdsCompression.Rgba32;
                }
                if (rgb_bit_count == 24) {
                    return DdsCompression.Rgb24;
                }
                return DdsCompression.Unknown;
            },
            .err => |_| return DdsCompression.Unknown,
        }
    }
    return DdsCompression.Unknown;
}

// ============================================================================
// HEIF container (`container/heif.rs`)
// ============================================================================

fn heifInnerMatches(brand: []const u8): Compression? {
    if (bytesEqual(brand, "heic") or bytesEqual(brand, "heix") or bytesEqual(brand, "heis")
        or bytesEqual(brand, "hevs") or bytesEqual(brand, "heim") or bytesEqual(brand, "hevm")
        or bytesEqual(brand, "hevc") or bytesEqual(brand, "hevx"))
    {
        return Compression.Hevc;
    }
    if (bytesEqual(brand, "avif") or bytesEqual(brand, "avio") or bytesEqual(brand, "avis")
        or bytesEqual(brand, "MA1A") or bytesEqual(brand, "MA1B"))
    {
        return Compression.Av1;
    }
    if (bytesEqual(brand, "jpeg") or bytesEqual(brand, "jpgs")) {
        return Compression.Jpeg;
    }
    return null;
}

fn isHeifContainerBrand(brand: []const u8): bool {
    return bytesEqual(brand, "mif1") or bytesEqual(brand, "msf1")
        or bytesEqual(brand, "mif2") or bytesEqual(brand, "miaf");
}

fn heifSkipToTag(reader: *Cursor, target: []const u8): U32Result {
    let tag_buf: [4]u8 = [0, 0, 0, 0];
    while (true) {
        let box_size: u32 = 0;
        switch (readU32(reader, Endian.Big)) {
            .ok => |v| box_size = v,
            .err => |e| return U32Result { err: e },
        }
        const r_err = reader.readExact(&tag_buf);
        if (r_err != null) {
            return U32Result { err: r_err.? };
        }
        if (bytesEqual(&tag_buf, target)) {
            return U32Result { ok: box_size };
        }
        if (box_size >= 8) {
            const sk_err = reader.seekCurrent(@as(i64, @intCast(box_size)) - 8);
            if (sk_err != null) {
                return U32Result { err: sk_err.? };
            }
        } else {
            return U32Result { err: ImageError.InvalidData };
        }
    }
}

/// Match a HEIF/AVIF header and detect its inner compression codec.
pub fn heifMatches(header: []const u8, reader: *Cursor): Compression? {
    if (header.len < 12 or !bytesEqual(header[4..8], "ftyp")) {
        return null;
    }
    const brand = header[8..12];
    const c1 = heifInnerMatches(brand);
    if (c1 != null) {
        return c1;
    }
    if (isHeifContainerBrand(brand)) {
        let buf: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        if (reader.readExact(&buf) != null) {
            return Compression.Unknown;
        }
        const brand2 = buf[4..8];
        const c2 = heifInnerMatches(brand2);
        if (c2 != null) {
            return c2;
        }
        if (isHeifContainerBrand(brand2)) {
            const brand3 = buf[8..12];
            const c3 = heifInnerMatches(brand3);
            if (c3 != null) {
                return c3;
            }
        }
    }
    return Compression.Unknown;
}

/// Read image dimensions from a HEIF/AVIF container (`ispe` + `irot` boxes).
pub fn heifSize(reader: *Cursor): ImageSizeResult {
    const s0 = reader.seekStart(0);
    if (s0 != null) {
        return ImageSizeResult { err: s0.? };
    }
    let ftyp_size: u32 = 0;
    switch (readU32(reader, Endian.Big)) {
        .ok => |v| ftyp_size = v,
        .err => |e| return ImageSizeResult { err: e },
    }
    const sf = reader.seekStart(@as(u64, ftyp_size));
    if (sf != null) {
        return ImageSizeResult { err: sf.? };
    }

    switch (heifSkipToTag(reader, "meta")) {
        .ok => |_| {},
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Big)) {
        .ok => |_| {},
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (heifSkipToTag(reader, "iprp")) {
        .ok => |_| {},
        .err => |e| return ImageSizeResult { err: e },
    }

    let ipco_size: usize = 0;
    switch (heifSkipToTag(reader, "ipco")) {
        .ok => |v| ipco_size = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }

    let max_width: usize = 0;
    let max_height: usize = 0;
    let found_ispe = false;
    let rotation: u8 = 0;

    while (true) {
        const tag_res = readTag(reader);
        let box_tag: [4]u8 = [0, 0, 0, 0];
        let box_size: usize = 0;
        switch (tag_res) {
            .ok => |info| {
                box_tag = info.tag;
                box_size = info.size;
            },
            .err => |_| break,
        }

        if (box_size < 8) {
            if (bytesEqual(&box_tag, "mdat")) {
                break;
            }
            return ImageSizeResult { err: ImageError.CorruptedImage };
        }

        if (bytesEqual(&box_tag, "ispe")) {
            found_ispe = true;
            switch (readU32(reader, Endian.Big)) {
                .ok => |_| {},
                .err => |e| return ImageSizeResult { err: e },
            }
            let width: usize = 0;
            switch (readU32(reader, Endian.Big)) {
                .ok => |v| width = @as(usize, @intCast(v)),
                .err => |e| return ImageSizeResult { err: e },
            }
            let height: usize = 0;
            switch (readU32(reader, Endian.Big)) {
                .ok => |v| height = @as(usize, @intCast(v)),
                .err => |e| return ImageSizeResult { err: e },
            }
            if (width * height > max_width * max_height) {
                max_width = width;
                max_height = height;
            }
        } else if (bytesEqual(&box_tag, "irot")) {
            switch (readU8(reader)) {
                .ok => |v| rotation = v,
                .err => |e| return ImageSizeResult { err: e },
            }
        } else if (box_size >= ipco_size) {
            break;
        } else {
            ipco_size -= box_size;
            const sk = reader.seekCurrent(@as(i64, @intCast(box_size)) - 8);
            if (sk != null) {
                return ImageSizeResult { err: sk.? };
            }
        }
    }

    if (!found_ispe) {
        return ImageSizeResult { err: ImageError.UnexpectedEof };
    }

    if (rotation == 1 or rotation == 3) {
        const tmp = max_width;
        max_width = max_height;
        max_height = tmp;
    }

    return ImageSizeResult {
        ok: ImageSize {
            width: max_width,
            height: max_height,
        },
    };
}

// ============================================================================
// PKM container (`container/pkm.rs`)
// ============================================================================

/// Read image dimensions from a PKM header (ETC1/ETC2/EAC).
pub fn pkmSize(reader: *Cursor): ImageSizeResult {
    const s8 = reader.seekStart(8);
    if (s8 != null) {
        return ImageSizeResult { err: s8.? };
    }
    switch (readU16(reader, Endian.Big)) {
        .ok => |_| {},
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU16(reader, Endian.Big)) {
        .ok => |_| {},
        .err => |e| return ImageSizeResult { err: e },
    }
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

/// Check if header matches PKM v10 or v20.
pub fn pkmMatches(header: []const u8): bool {
    if (header.len >= 6) {
        return startsWith(header, "PKM ") and (bytesEqual(header[4..6], "10") or bytesEqual(header[4..6], "20"));
    }
    return false;
}

/// Check if header matches a PKM container with EAC data types (`0x1608..=0x160B`).
pub fn pkmMatchesEac(header: []const u8): bool {
    if (header.len >= 8 and startsWith(header, "PKM ") and (bytesEqual(header[4..6], "10") or bytesEqual(header[4..6], "20"))) {
        const data_type: u16 = (@as(u16, header[6]) << 8) | @as(u16, header[7]);
        return data_type >= 0x1608 and data_type <= 0x160B;
    }
    return false;
}

/// Detect the PKM compression variant from the header data type field.
pub fn pkmDetectCompression(reader: *Cursor): PkmCompression {
    if (reader.seekStart(6) != null) {
        return PkmCompression.Unknown;
    }
    switch (readU16(reader, Endian.Big)) {
        .ok => |data_type| {
            switch (data_type) {
                0x0000 => return PkmCompression.Etc1,
                0x0001 => return PkmCompression.Etc2,
                0x0002, 0x0004 => return PkmCompression.Etc2A1,
                0x0003, 0x0005 => return PkmCompression.Etc2A8,
                0x1608 => return PkmCompression.EacRgSigned,
                0x1609 => return PkmCompression.EacRSigned,
                0x160A => return PkmCompression.EacR,
                0x160B => return PkmCompression.EacRg,
                else => return PkmCompression.Unknown,
            }
        },
        .err => |_| return PkmCompression.Unknown,
    }
}

// ============================================================================
// PVRTC container (`container/pvrtc.rs`)
// ============================================================================

/// Read image dimensions from a PVR v3 or legacy PVR header.
pub fn pvrtcSize(reader: *Cursor): ImageSizeResult {
    const s0 = reader.seekStart(0);
    if (s0 != null) {
        return ImageSizeResult { err: s0.? };
    }
    let magic: [4]u8 = [0, 0, 0, 0];
    const e0 = reader.readExact(&magic);
    if (e0 != null) {
        return ImageSizeResult { err: e0.? };
    }

    const is_v3 = magic[0] == 'P' and magic[1] == 'V' and magic[2] == 'R' and magic[3] == 0x03;
    const seek_off: u64 = if (is_v3) 24 else 4;
    const sk = reader.seekStart(seek_off);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }
    let height: usize = 0;
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| height = @as(usize, @intCast(v)),
        .err => |e| return ImageSizeResult { err: e },
    }
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| return ImageSizeResult { ok: ImageSize { width: @as(usize, @intCast(v)), height: height } },
        .err => |e| return ImageSizeResult { err: e },
    }
}

/// Check if header matches legacy PVR (header size 52), `"PVR!"` at offset 44, or `"PVR\x03"`.
pub fn pvrtcMatches(header: []const u8): bool {
    if (header.len >= 4) {
        const header_size: u32 = @as(u32, header[0])
            | (@as(u32, header[1]) << 8)
            | (@as(u32, header[2]) << 16)
            | (@as(u32, header[3]) << 24);
        if (header_size == 52) {
            return true;
        }
    }
    if (header.len >= 48 and bytesEqual(header[44..48], "PVR!")) {
        return true;
    }
    if (header.len >= 4 and header[0] == 'P' and header[1] == 'V' and header[2] == 'R' and header[3] == 0x03) {
        return true;
    }
    return false;
}

/// Detect the PowerVR compression variant from a PVR v3 pixel format field.
pub fn pvrtcDetectCompression(reader: *Cursor): PvrtcCompression {
    if (reader.seekStart(0) != null) {
        return PvrtcCompression.Unknown;
    }
    let magic: [4]u8 = [0, 0, 0, 0];
    if (reader.readExact(&magic) != null) {
        return PvrtcCompression.Unknown;
    }
    if (magic[0] == 'P' and magic[1] == 'V' and magic[2] == 'R' and magic[3] == 0x03) {
        if (reader.seekStart(8) != null) {
            return PvrtcCompression.Unknown;
        }
        switch (readU64(reader, Endian.Little)) {
            .ok => |pixel_format| {
                switch (pixel_format) {
                    0 => return PvrtcCompression.Pvrtc2BppRgb,
                    1 => return PvrtcCompression.Pvrtc2BppRgba,
                    2 => return PvrtcCompression.Pvrtc4BppRgb,
                    3 => return PvrtcCompression.Pvrtc4BppRgba,
                    22 => return PvrtcCompression.Etc2Rgb,
                    23 => return PvrtcCompression.Etc2Rgba,
                    24 => return PvrtcCompression.Etc2RgbA1,
                    25 => return PvrtcCompression.EacR11,
                    26 => return PvrtcCompression.EacRg11,
                    else => return PvrtcCompression.Unknown,
                }
            },
            .err => |_| return PvrtcCompression.Unknown,
        }
    }
    return PvrtcCompression.Unknown;
}
