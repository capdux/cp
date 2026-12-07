// Complex format detectors and dimension parsers: HDR, JPEG XL (JXL), PNM, TGA, and TIFF/BigTIFF.
// Ported 1:1 from Rust `imagesize` 0.15.0 (`src/formats/{hdr,jxl,pnm,tga,tiff}.rs`).
import {
    Cursor,
    ImageError,
    ImageSize,
    ImageSizeResult,
} from "./types.cp";
import {
    Endian,
    readU8,
    readU16,
    readU32,
    readU64,
    readBits,
    readTag,
    readLineCapped,
    readUntilCapped,
    readUntilWhitespace,
    isAsciiWhitespace,
    bytesEqual,
    startsWith,
    trimAscii,
    parseUsizeAscii,
} from "./util.cp";

// ============================================================================
// Radiance HDR (`formats/hdr.rs`)
// ============================================================================

/// Read dimensions from a Radiance HDR (`#?RADIANCE` / `#?RGBE`) header.
pub fn hdrSize(reader: *Cursor): ImageSizeResult {
    const s0 = reader.seekStart(0);
    if (s0 != null) {
        return ImageSizeResult { err: s0.? };
    }

    const id_res = readLineCapped(reader, 11);
    switch (id_res) {
        .ok => |*id_buf| {
            const id_slice = id_buf.slice();
            if (!startsWith(id_slice, "#?RADIANCE") and !startsWith(id_slice, "#?RGBE")) {
                return ImageSizeResult { err: ImageError.InvalidData };
            }
        },
        .err => |e| return ImageSizeResult { err: e },
    }

    while (true) {
        const line_res = readLineCapped(reader, 256);
        switch (line_res) {
            .ok => |*line_buf| {
                const line = line_buf.slice();
                if (trimAscii(line).len == 0) {
                    continue;
                }
                if (startsWith(line, "-Y") or startsWith(line, "+Y") or startsWith(line, "-X") or startsWith(line, "+X")) {
                    // Split line into whitespace-separated tokens (expect exactly 4)
                    let tok_starts: [5]usize = [0, 0, 0, 0, 0];
                    let tok_ends: [5]usize = [0, 0, 0, 0, 0];
                    let tok_count: usize = 0;
                    let idx: usize = 0;
                    while (idx < line.len) {
                        while (idx < line.len and isAsciiWhitespace(line[idx])) {
                            idx += 1;
                        }
                        if (idx >= line.len) {
                            break;
                        }
                        const start = idx;
                        while (idx < line.len and !isAsciiWhitespace(line[idx])) {
                            idx += 1;
                        }
                        if (tok_count < 5) {
                            tok_starts[tok_count] = start;
                            tok_ends[tok_count] = idx;
                        }
                        tok_count += 1;
                    }
                    if (tok_count != 4) {
                        return ImageSizeResult { err: ImageError.InvalidData };
                    }
                    const h_opt = parseUsizeAscii(line[tok_starts[1]..tok_ends[1]]);
                    const w_opt = parseUsizeAscii(line[tok_starts[3]..tok_ends[3]]);
                    if (w_opt != null and h_opt != null) {
                        return ImageSizeResult {
                            ok: ImageSize {
                                width: w_opt.?,
                                height: h_opt.?,
                            },
                        };
                    }
                    break;
                }
            },
            .err => |e| return ImageSizeResult { err: e },
        }
    }

    return ImageSizeResult { err: ImageError.InvalidData };
}

/// Check if header starts with `"#?RADIANCE\n"` or `"#?RGBE\n"`.
pub fn hdrMatches(header: []const u8): bool {
    return startsWith(header, "#?RADIANCE\n") or startsWith(header, "#?RGBE\n");
}

// ============================================================================
// JPEG XL (`formats/jxl.rs`)
// ============================================================================

/// Read dimensions from a raw JPEG XL codestream or ISO BMFF JXL container (`jxlc` / `jxlp`).
pub fn jxlSize(reader: *Cursor): ImageSizeResult {
    let file_header: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let header_size: usize = 0;

    const s0 = reader.seekStart(0);
    if (s0 != null) {
        return ImageSizeResult { err: s0.? };
    }
    const e0 = reader.readExact(file_header[0..2]);
    if (e0 != null) {
        return ImageSizeResult { err: e0.? };
    }

    if (file_header[0] == 0xFF and file_header[1] == 0x0A) {
        // Raw codestream: read remaining header bytes directly
        header_size = reader.read(file_header[2..]) + 2;
    } else {
        // Container format: read from a single `jxlc` box or multiple `jxlp` boxes
        const s12 = reader.seekStart(12);
        if (s12 != null) {
            return ImageSizeResult { err: s12.? };
        }
        while (true) {
            let box_type: [4]u8 = [0, 0, 0, 0];
            let raw_box_size: usize = 0;
            switch (readTag(reader)) {
                .ok => |info| {
                    box_type = info.tag;
                    raw_box_size = info.size;
                },
                .err => |e| return ImageSizeResult { err: e },
            }
            const box_start: u64 = reader.streamPosition() - 8;

            let box_size: u64 = @as(u64, @intCast(raw_box_size));
            if (raw_box_size == 1) {
                switch (readU64(reader, Endian.Big)) {
                    .ok => |v| box_size = v,
                    .err => |e| return ImageSizeResult { err: e },
                }
            }

            const add_res = @addWithOverflow(box_start, box_size);
            if (add_res[1] != 0) {
                return ImageSizeResult { err: ImageError.CorruptedImage };
            }
            const box_end: u64 = add_res[0];
            const box_header_size: u64 = reader.streamPosition() - box_start;

            if (box_size != 0 and box_size < box_header_size) {
                return ImageSizeResult { err: ImageError.InvalidData };
            }

            const payload_limit: usize = if (box_size == 0)
                file_header.len
            else
                @as(usize, @intCast(if (box_size - box_header_size > 1024) 1024 else (box_size - box_header_size)));

            if (bytesEqual(&box_type, "jxlc")) {
                header_size = reader.readLimited(&file_header, payload_limit);
                break;
            }

            if (bytesEqual(&box_type, "jxlp")) {
                if (payload_limit < 4) {
                    return ImageSizeResult { err: ImageError.UnexpectedEof };
                }
                let jxlp_index: [4]u8 = [0, 0, 0, 0];
                const je = reader.readExact(&jxlp_index);
                if (je != null) {
                    return ImageSizeResult { err: je.? };
                }
                const rem_limit = payload_limit - 4;
                header_size += reader.readLimited(file_header[header_size..], rem_limit);
                if (header_size == file_header.len or (jxlp_index[0] & 0x80) != 0) {
                    break;
                }
            }

            if (box_size == 0) {
                break;
            }
            const se = reader.seekStart(box_end);
            if (se != null) {
                return ImageSizeResult { err: se.? };
            }
        }
    }

    if (header_size < 2) {
        return ImageSizeResult { err: ImageError.CorruptedImage };
    }
    if (file_header[0] != 0xFF or file_header[1] != 0x0A) {
        return ImageSizeResult { err: ImageError.InvalidData };
    }

    // Assemble little-endian u128 from file_header
    let header_bits: u128 = 0;
    let bi: usize = 16;
    while (bi > 0) {
        bi -= 1;
        header_bits = (header_bits << 8) | @as(u128, file_header[bi]);
    }
    const total_bits: usize = 8 * header_size;

    let is_small = false;
    switch (readBits(header_bits, 1, 16, total_bits)) {
        .ok => |v| is_small = v != 0,
        .err => |e| return ImageSizeResult { err: e },
    }

    let height_selector: usize = 0;
    switch (readBits(header_bits, 2, 17, total_bits)) {
        .ok => |v| height_selector = v,
        .err => |e| return ImageSizeResult { err: e },
    }

    let height_bits: usize = 0;
    let height_offset: usize = 0;
    let height_shift: u6 = 0;
    if (is_small) {
        height_bits = 5;
        height_offset = 17;
        height_shift = 3;
    } else if (height_selector == 0) {
        height_bits = 9;
        height_offset = 19;
    } else if (height_selector == 1) {
        height_bits = 13;
        height_offset = 19;
    } else if (height_selector == 2) {
        height_bits = 18;
        height_offset = 19;
    } else if (height_selector == 3) {
        height_bits = 30;
        height_offset = 19;
    }

    let height: usize = 0;
    switch (readBits(header_bits, height_bits, height_offset, total_bits)) {
        .ok => |v| height = (v + 1) << height_shift,
        .err => |e| return ImageSizeResult { err: e },
    }

    let ratio: usize = 0;
    switch (readBits(header_bits, 3, height_bits + height_offset, total_bits)) {
        .ok => |v| ratio = v,
        .err => |e| return ImageSizeResult { err: e },
    }

    let width_selector: usize = 0;
    switch (readBits(header_bits, 2, height_bits + height_offset + 3, 128)) {
        .ok => |v| width_selector = v,
        .err => |e| return ImageSizeResult { err: e },
    }

    let width_bits: usize = 0;
    let width_offset: usize = 0;
    let width_shift: u6 = 0;
    if (is_small) {
        width_bits = 5;
        width_offset = 25;
        width_shift = 3;
    } else if (width_selector == 0) {
        width_bits = 9;
        width_offset = height_bits + height_offset + 5;
    } else if (width_selector == 1) {
        width_bits = 13;
        width_offset = height_bits + height_offset + 5;
    } else if (width_selector == 2) {
        width_bits = 18;
        width_offset = height_bits + height_offset + 5;
    } else if (width_selector == 3) {
        width_bits = 30;
        width_offset = height_bits + height_offset + 5;
    }

    let width: usize = 0;
    if (ratio == 1) {
        width = height;
    } else if (ratio == 2) {
        width = (height / 10) * 12;
    } else if (ratio == 3) {
        width = (height / 3) * 4;
    } else if (ratio == 4) {
        width = (height / 2) * 3;
    } else if (ratio == 5) {
        width = (height / 9) * 16;
    } else if (ratio == 6) {
        width = (height / 4) * 5;
    } else if (ratio == 7) {
        width = height * 2;
    } else {
        switch (readBits(header_bits, width_bits, width_offset, total_bits)) {
            .ok => |v| width = (v + 1) << width_shift,
            .err => |e| return ImageSizeResult { err: e },
        }
    }

    const metadata_offset: usize = if (ratio == 0) (width_bits + width_offset) else (height_bits + height_offset + 3);
    let all_default = false;
    switch (readBits(header_bits, 1, metadata_offset, total_bits)) {
        .ok => |v| all_default = v != 0,
        .err => |e| return ImageSizeResult { err: e },
    }

    let orientation: usize = 0;
    if (!all_default) {
        let extra_fields = false;
        switch (readBits(header_bits, 1, metadata_offset + 1, total_bits)) {
            .ok => |v| extra_fields = v != 0,
            .err => |e| return ImageSizeResult { err: e },
        }
        if (extra_fields) {
            switch (readBits(header_bits, 3, metadata_offset + 2, total_bits)) {
                .ok => |v| orientation = v,
                .err => |e| return ImageSizeResult { err: e },
            }
        }
    }

    if (orientation < 4) {
        return ImageSizeResult { ok: ImageSize { width: width, height: height } };
    }
    return ImageSizeResult { ok: ImageSize { width: height, height: width } };
}

/// Check if header matches raw JXL (`0xFF 0x0A`) or JXL container box signature.
pub fn jxlMatches(header: []const u8): bool {
    if (header.len >= 2 and header[0] == 0xFF and header[1] == 0x0A) {
        return true;
    }
    const jxl_box: [12]u8 = [0x00, 0x00, 0x00, 0x0C, 'J', 'X', 'L', ' ', 0x0D, 0x0A, 0x87, 0x0A];
    return startsWith(header, &jxl_box);
}

// ============================================================================
// PNM (`formats/pnm.rs`)
// ============================================================================

/// Read dimensions from a Portable Any Map (P1..P6) header, skipping `#` comments.
pub fn pnmSize(reader: *Cursor): ImageSizeResult {
    const s2 = reader.seekStart(2);
    if (s2 != null) {
        return ImageSizeResult { err: s2.? };
    }

    while (true) {
        const tok1_res = readUntilWhitespace(reader, 1024);
        switch (tok1_res) {
            .ok => |*tok1| {
                const trimmed = trimAscii(tok1.slice());
                if (trimmed.len > 0 and trimmed[0] == '#') {
                    switch (readUntilCapped(reader, '\n', 1024)) {
                        .ok => |_| continue,
                        .err => |e| return ImageSizeResult { err: e },
                    }
                }
                if (trimmed.len == 0) {
                    continue;
                }
                const tok2_res = readUntilWhitespace(reader, 1024);
                switch (tok2_res) {
                    .ok => |*tok2| {
                        const w_opt = parseUsizeAscii(trimmed);
                        const h_opt = parseUsizeAscii(trimAscii(tok2.slice()));
                        if (w_opt != null and h_opt != null) {
                            return ImageSizeResult {
                                ok: ImageSize {
                                    width: w_opt.?,
                                    height: h_opt.?,
                                },
                            };
                        }
                        break;
                    },
                    .err => |e| return ImageSizeResult { err: e },
                }
            },
            .err => |e| return ImageSizeResult { err: e },
        }
    }

    return ImageSizeResult { err: ImageError.InvalidData };
}

/// Check if header starts with `P1`..`P6`.
pub fn pnmMatches(header: []const u8): bool {
    if (header.len < 2 or header[0] != 'P') {
        return false;
    }
    return header[1] >= '1' and header[1] <= '6';
}

// ============================================================================
// TGA (`formats/tga.rs`)
// ============================================================================

/// Read dimensions from a TGA header (offset 12, little-endian u16 width & height).
pub fn tgaSize(reader: *Cursor): ImageSizeResult {
    const sk = reader.seekStart(12);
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

fn isTga(reader: *Cursor, image_type_code: u8, colormap_type: u8): bool {
    if (reader.seekEnd(-18) != null) {
        return false;
    }
    let signature: [18]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    if (reader.readExact(&signature) != null) {
        return false;
    }
    if (bytesEqual(signature[0..17], "TRUEVISION-XFILE.") and signature[17] == 0) {
        return true;
    }

    if ((image_type_code == 1 or image_type_code == 9) and colormap_type != 1) {
        return false;
    }
    if (reader.seekStart(3) != null) {
        return false;
    }
    let colormap_offset: u32 = 0;
    switch (readU32(reader, Endian.Little)) {
        .ok => |v| colormap_offset = v,
        .err => |_| return false,
    }
    let colormap_size: u8 = 0;
    switch (readU8(reader)) {
        .ok => |v| colormap_size = v,
        .err => |_| return false,
    }

    if (colormap_type == 0) {
        if (colormap_offset != 0 or colormap_size != 0) {
            return false;
        }
    }
    if (colormap_type == 1 and colormap_size != 0 and colormap_size != 8
        and colormap_size != 16 and colormap_size != 24 and colormap_size != 32)
    {
        return false;
    }

    if (reader.seekStart(16) != null) {
        return false;
    }
    let pixel_size: u8 = 0;
    switch (readU8(reader)) {
        .ok => |v| pixel_size = v,
        .err => |_| return false,
    }
    let descriptor: u8 = 0;
    switch (readU8(reader)) {
        .ok => |v| descriptor = v,
        .err => |_| return false,
    }
    const alpha_bits = descriptor & 0x0F;
    if ((descriptor & 0x10) != 0) {
        return false;
    }
    if (pixel_size != 8 and pixel_size != 16 and pixel_size != 24 and pixel_size != 32) {
        return false;
    }
    if ((pixel_size == 8 or pixel_size == 24) and alpha_bits != 0) {
        return false;
    }
    if (pixel_size == 16 and alpha_bits >= 2) {
        return false;
    }
    if (pixel_size == 32 and alpha_bits != 8 and alpha_bits != 0) {
        return false;
    }
    return true;
}

/// Check if header & stream match a TGA image (Version 2 footer or Version 1 heuristics).
pub fn tgaMatches(header: []const u8, reader: *Cursor): bool {
    if (header.len < 3) {
        return false;
    }
    const colormap_type = header[1];
    const image_type_code = header[2];
    if (image_type_code != 1 and image_type_code != 2 and image_type_code != 3
        and image_type_code != 9 and image_type_code != 10 and image_type_code != 11)
    {
        return false;
    }
    if (colormap_type >= 2) {
        return false;
    }
    return isTga(reader, image_type_code, colormap_type);
}

// ============================================================================
// TIFF / BigTIFF (`formats/tiff.rs`)
// ============================================================================

/// Read dimensions from a TIFF or BigTIFF IFD (tags `0x100` width and `0x101` height).
pub fn tiffSize(reader: *Cursor): ImageSizeResult {
    const s0 = reader.seekStart(0);
    if (s0 != null) {
        return ImageSizeResult { err: s0.? };
    }
    let endian_marker: [2]u8 = [0, 0];
    const e0 = reader.readExact(&endian_marker);
    if (e0 != null) {
        return ImageSizeResult { err: e0.? };
    }

    let endianness = Endian.Little;
    if (endian_marker[0] == 'I' and endian_marker[1] == 'I') {
        endianness = Endian.Little;
    } else if (endian_marker[0] == 'M' and endian_marker[1] == 'M') {
        endianness = Endian.Big;
    } else {
        return ImageSizeResult { err: ImageError.InvalidData };
    }

    let type_marker: u16 = 0;
    switch (readU16(reader, endianness)) {
        .ok => |v| type_marker = v,
        .err => |e| return ImageSizeResult { err: e },
    }
    let is_big_tiff = false;
    if (type_marker == 42) {
        is_big_tiff = false;
    } else if (type_marker == 43) {
        is_big_tiff = true;
    } else {
        return ImageSizeResult { err: ImageError.InvalidData };
    }

    if (is_big_tiff) {
        switch (readU16(reader, endianness)) {
            .ok => |offset_bytesize| {
                if (offset_bytesize != 8) {
                    return ImageSizeResult { err: ImageError.InvalidData };
                }
            },
            .err => |e| return ImageSizeResult { err: e },
        }
        switch (readU16(reader, endianness)) {
            .ok => |extra_field| {
                if (extra_field != 0) {
                    return ImageSizeResult { err: ImageError.InvalidData };
                }
            },
            .err => |e| return ImageSizeResult { err: e },
        }
    }

    let ifd_offset: u64 = 0;
    if (!is_big_tiff) {
        switch (readU32(reader, endianness)) {
            .ok => |v| ifd_offset = @as(u64, v),
            .err => |e| return ImageSizeResult { err: e },
        }
    } else {
        switch (readU64(reader, endianness)) {
            .ok => |v| ifd_offset = v,
            .err => |e| return ImageSizeResult { err: e },
        }
    }
    if (ifd_offset == 0) {
        return ImageSizeResult { err: ImageError.InvalidData };
    }

    const sk = reader.seekStart(ifd_offset);
    if (sk != null) {
        return ImageSizeResult { err: sk.? };
    }

    let ifd_count: u64 = 0;
    if (!is_big_tiff) {
        switch (readU16(reader, endianness)) {
            .ok => |v| ifd_count = @as(u64, v),
            .err => |e| return ImageSizeResult { err: e },
        }
    } else {
        switch (readU64(reader, endianness)) {
            .ok => |v| ifd_count = v,
            .err => |e| return ImageSizeResult { err: e },
        }
    }

    let width: u32? = null;
    let height: u32? = null;
    let ifd_idx: u64 = 0;
    while (ifd_idx < ifd_count) {
        let tag: u16 = 0;
        switch (readU16(reader, endianness)) {
            .ok => |v| tag = v,
            .err => |e| return ImageSizeResult { err: e },
        }
        let kind: u16 = 0;
        switch (readU16(reader, endianness)) {
            .ok => |v| kind = v,
            .err => |e| return ImageSizeResult { err: e },
        }
        if (!is_big_tiff) {
            switch (readU32(reader, endianness)) {
                .ok => |_| {},
                .err => |e| return ImageSizeResult { err: e },
            }
        } else {
            switch (readU64(reader, endianness)) {
                .ok => |_| {},
                .err => |e| return ImageSizeResult { err: e },
            }
        }

        let value_bytes: usize = 0;
        switch (kind) {
            1, 2, 6, 7 => value_bytes = 1,
            3, 8 => value_bytes = 2,
            4, 9, 11, 13 => value_bytes = 4,
            5, 10, 12 => value_bytes = 8,
            16, 17, 18 => {
                if (!is_big_tiff) {
                    return ImageSizeResult { err: ImageError.InvalidData };
                }
                value_bytes = 8;
            },
            else => return ImageSizeResult { err: ImageError.InvalidData },
        }

        let value_buffer: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        const ifd_value_length: usize = if (!is_big_tiff) 4 else 8;
        const val_err = reader.readExact(value_buffer[0..ifd_value_length]);
        if (val_err != null) {
            return ImageSizeResult { err: ImageError.InvalidData };
        }

        let val_cursor = Cursor.new(value_buffer[0..ifd_value_length]);
        let value: u32? = null;
        if (value_bytes == 2) {
            switch (readU16(&val_cursor, endianness)) {
                .ok => |v| value = @as(u32, v),
                .err => |e| return ImageSizeResult { err: e },
            }
        } else if (value_bytes == 4) {
            switch (readU32(&val_cursor, endianness)) {
                .ok => |v| value = v,
                .err => |e| return ImageSizeResult { err: e },
            }
        }

        if (tag == 0x100) {
            width = value;
        } else if (tag == 0x101) {
            height = value;
        }

        if (width != null and height != null) {
            return ImageSizeResult {
                ok: ImageSize {
                    width: @as(usize, @intCast(width.?)),
                    height: @as(usize, @intCast(height.?)),
                },
            };
        }
        ifd_idx += 1;
    }

    return ImageSizeResult { err: ImageError.InvalidData };
}

/// Check if header matches little-endian or big-endian TIFF/BigTIFF magic.
pub fn tiffMatches(header: []const u8): bool {
    if (header.len < 4) {
        return false;
    }
    const is_le = header[0] == 'I' and header[1] == 'I' and (header[2] == 0x2A or header[2] == 0x2B) and header[3] == 0;
    const is_be = header[0] == 'M' and header[1] == 'M' and header[2] == 0 and (header[3] == 0x2A or header[3] == 0x2B);
    return is_le or is_be;
}
