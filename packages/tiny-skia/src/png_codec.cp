// Ported 1:1 from tiny-skia@0.12.0 `src/pixmap.rs` & `src/mask.rs` (PNG encode/decode)
// Uses cap:zlib for RFC 1950 zlib compression/decompression and IEEE CRC-32.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { ZlibOptions, compressZlib, crc32, decompressZlib } from "cap:zlib";
import { IntSize } from "tiny-skia-path";
import { ALPHA_U8_OPAQUE, PremultipliedColorU8, premultiplyU8 } from "./color.cp";
import { Mask } from "./mask.cp";
import { BYTES_PER_PIXEL, Pixmap, PixmapRef, dataLenForSize } from "./pixmap.cp";

pub const PNG_SIGNATURE: [8]u8 = [0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A];

pub err PngError {
    InvalidSignature,
    TruncatedData,
    InvalidChunk,
    CrcMismatch,
    UnsupportedBitDepth,
    UnsupportedColorType,
    UnsupportedCompression,
    UnsupportedFilter,
    UnsupportedInterlace,
    InvalidDimensions,
    DecompressionFailed,
    CompressionFailed,
    OutOfMemory,
}

fn readBeU32(data: []const u8, off: usize): u32 {
    return (@as(u32, data[off]) << 24)
        | (@as(u32, data[off + 1]) << 16)
        | (@as(u32, data[off + 2]) << 8)
        | @as(u32, data[off + 3]);
}

fn writeBeU32(dst: []u8, off: usize, v: u32) {
    dst[off] = @truncate(v >> 24);
    dst[off + 1] = @truncate(v >> 16);
    dst[off + 2] = @truncate(v >> 8);
    dst[off + 3] = @truncate(v);
}

fn appendChunk(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    chunk_type: *const [4]u8,
    payload: []const u8,
): void ! PngError {
    let len_buf: [4]u8 = [0, 0, 0, 0];
    writeBeU32(len_buf[0..4], 0, @intCast(payload.len));
    out.appendSlice(allocator, len_buf[0..4]) catch return PngError.OutOfMemory;

    const crc_start = out.items.len;
    out.appendSlice(allocator, chunk_type[0..4]) catch return PngError.OutOfMemory;
    out.appendSlice(allocator, payload) catch return PngError.OutOfMemory;

    const checksum = crc32(out.items[crc_start..]);
    let crc_buf: [4]u8 = [0, 0, 0, 0];
    writeBeU32(crc_buf[0..4], 0, checksum);
    out.appendSlice(allocator, crc_buf[0..4]) catch return PngError.OutOfMemory;
}

fn paethPredictor(a: u8, b: u8, c: u8): u8 {
    const ai: i32 = @as(i32, a);
    const bi: i32 = @as(i32, b);
    const ci: i32 = @as(i32, c);
    const p = ai + bi - ci;
    const pa: i32 = if (p - ai < 0) ai - p else p - ai;
    const pb: i32 = if (p - bi < 0) bi - p else p - bi;
    const pc: i32 = if (p - ci < 0) ci - p else p - ci;
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

fn unfilterScanlines(
    raw: []const u8,
    width: usize,
    height: usize,
    bpp: usize,
    out: []u8,
): void ! PngError {
    const stride = width * bpp;
    const expected_raw = height * (stride + 1);
    if (raw.len < expected_raw) return PngError.TruncatedData;

    let y: usize = 0;
    while (y < height) {
        const src_row_start = y * (stride + 1);
        const filter_type = raw[src_row_start];
        const src = raw[src_row_start + 1 .. src_row_start + 1 + stride];
        const dst_start = y * stride;
        let dst = out[dst_start .. dst_start + stride];

        if (filter_type == 0) {
            @memcpy(dst, src);
        } else if (filter_type == 1) {
            // Sub
            let x: usize = 0;
            while (x < stride) {
                const left: u8 = if (x >= bpp) dst[x - bpp] else 0;
                dst[x] = src[x] +% left;
                x += 1;
            }
        } else if (filter_type == 2) {
            // Up
            let x: usize = 0;
            while (x < stride) {
                const up: u8 = if (y > 0) out[(y - 1) * stride + x] else 0;
                dst[x] = src[x] +% up;
                x += 1;
            }
        } else if (filter_type == 3) {
            // Average
            let x: usize = 0;
            while (x < stride) {
                const left: u16 = if (x >= bpp) @as(u16, dst[x - bpp]) else 0;
                const up: u16 = if (y > 0) @as(u16, out[(y - 1) * stride + x]) else 0;
                const avg: u8 = @intCast((left + up) >> 1);
                dst[x] = src[x] +% avg;
                x += 1;
            }
        } else if (filter_type == 4) {
            // Paeth
            let x: usize = 0;
            while (x < stride) {
                const a: u8 = if (x >= bpp) dst[x - bpp] else 0;
                const b: u8 = if (y > 0) out[(y - 1) * stride + x] else 0;
                const c: u8 = if (x >= bpp && y > 0) out[(y - 1) * stride + x - bpp] else 0;
                dst[x] = src[x] +% paethPredictor(a, b, c);
                x += 1;
            }
        } else {
            return PngError.UnsupportedFilter;
        }
        y += 1;
    }
}

struct DecodedHeader {
    width: u32,
    height: u32,
    bit_depth: u8,
    color_type: u8,
}

fn parsePngChunks(
    allocator: std.mem.Allocator,
    data: []const u8,
    header_out: *DecodedHeader,
    idat_out: *std.ArrayListUnmanaged(u8),
): void ! PngError {
    if (data.len < 8) return PngError.InvalidSignature;
    let s: usize = 0;
    while (s < 8) {
        if (data[s] != PNG_SIGNATURE[s]) return PngError.InvalidSignature;
        s += 1;
    }

    let pos: usize = 8;
    let seen_ihdr = false;
    let seen_iend = false;

    while (pos + 12 <= data.len) {
        const chunk_len: usize = @as(usize, readBeU32(data, pos));
        const type_off = pos + 4;
        const payload_off = pos + 8;
        if (payload_off + chunk_len + 4 > data.len) {
            return PngError.TruncatedData;
        }

        const expected_crc = readBeU32(data, payload_off + chunk_len);
        const actual_crc = crc32(data[type_off .. payload_off + chunk_len]);
        if (expected_crc != actual_crc) {
            return PngError.CrcMismatch;
        }

        const c0 = data[type_off];
        const c1 = data[type_off + 1];
        const c2 = data[type_off + 2];
        const c3 = data[type_off + 3];
        const payload = data[payload_off .. payload_off + chunk_len];

        if (c0 == 'I' && c1 == 'H' && c2 == 'D' && c3 == 'R') {
            if (chunk_len < 13) return PngError.InvalidChunk;
            const w = readBeU32(payload, 0);
            const h = readBeU32(payload, 4);
            const bit_depth = payload[8];
            const color_type = payload[9];
            const compression = payload[10];
            const filter = payload[11];
            const interlace = payload[12];

            if (w == 0 || h == 0) return PngError.InvalidDimensions;
            if (bit_depth != 8) return PngError.UnsupportedBitDepth;
            if (compression != 0) return PngError.UnsupportedCompression;
            if (filter != 0) return PngError.UnsupportedFilter;
            if (interlace != 0) return PngError.UnsupportedInterlace;

            header_out.width = w;
            header_out.height = h;
            header_out.bit_depth = bit_depth;
            header_out.color_type = color_type;
            seen_ihdr = true;
        } else if (c0 == 'I' && c1 == 'D' && c2 == 'A' && c3 == 'T') {
            idat_out.appendSlice(allocator, payload) catch return PngError.OutOfMemory;
        } else if (c0 == 'I' && c1 == 'E' && c2 == 'N' && c3 == 'D') {
            seen_iend = true;
            break;
        }

        pos = payload_off + chunk_len + 4;
    }

    if (!seen_ihdr || !seen_iend) return PngError.InvalidChunk;
}

/// Encodes a `PixmapRef` (premultiplied RGBA) into PNG bytes (demultiplied RGBA8).
pub fn encodePixmapPng(allocator: std.mem.Allocator, pixmap: PixmapRef): ([]u8) ! PngError {
    const w = pixmap.width();
    const h = pixmap.height();
    const stride: usize = @as(usize, w) * BYTES_PER_PIXEL;
    const raw_len: usize = @as(usize, h) * (stride + 1);

    let raw = std.ArrayListUnmanaged(u8).empty;
    defer raw.deinit(allocator);
    raw.resize(allocator, raw_len) catch return PngError.OutOfMemory;

    let y: u32 = 0;
    while (y < h) {
        const row_off = @as(usize, y) * (stride + 1);
        raw.items[row_off] = 0; // Filter type: None
        let x: u32 = 0;
        while (x < w) {
            const pm = pixmap.pixel(x, y) orelse PremultipliedColorU8.TRANSPARENT;
            const c = pm.demultiply();
            const dst_off = row_off + 1 + @as(usize, x) * 4;
            raw.items[dst_off] = c.red();
            raw.items[dst_off + 1] = c.green();
            raw.items[dst_off + 2] = c.blue();
            raw.items[dst_off + 3] = c.alpha();
            x += 1;
        }
        y += 1;
    }

    const compressed = compressZlib(allocator, raw.items, ZlibOptions {}) catch return PngError.CompressionFailed;
    defer { unsafe { allocator.free(compressed); } }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    out.appendSlice(allocator, PNG_SIGNATURE[0..8]) catch return PngError.OutOfMemory;

    let ihdr: [13]u8 = [0; 13];
    writeBeU32(ihdr[0..13], 0, w);
    writeBeU32(ihdr[0..13], 4, h);
    ihdr[8] = 8; // 8-bit depth
    ihdr[9] = 6; // RGBA
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;

    const ihdr_tag: [4]u8 = ['I', 'H', 'D', 'R'];
    const idat_tag: [4]u8 = ['I', 'D', 'A', 'T'];
    const iend_tag: [4]u8 = ['I', 'E', 'N', 'D'];
    const empty_payload: []const u8 = "";

    try appendChunk(allocator, &out, &ihdr_tag, ihdr[0..13]);
    try appendChunk(allocator, &out, &idat_tag, compressed);
    try appendChunk(allocator, &out, &iend_tag, empty_payload);

    return out.toOwnedSlice(allocator) catch return PngError.OutOfMemory;
}

/// Decodes PNG bytes (8-bit RGBA, RGB, Grayscale, or GrayscaleAlpha) into a premultiplied `Pixmap`.
pub fn decodePixmapPng(allocator: std.mem.Allocator, data: []const u8): Pixmap ! PngError {
    let hdr = DecodedHeader { width: 0, height: 0, bit_depth: 0, color_type: 0 };
    let idat = std.ArrayListUnmanaged(u8).empty;
    defer idat.deinit(allocator);

    try parsePngChunks(allocator, data, &hdr, &idat);

    const bpp: usize = switch (hdr.color_type) {
        0 => 1, // Grayscale
        2 => 3, // RGB
        4 => 2, // Grayscale + Alpha
        6 => 4, // RGBA
        else => return PngError.UnsupportedColorType,
    };

    const size = IntSize.fromWh(hdr.width, hdr.height) orelse return PngError.InvalidDimensions;
    const rgba_len = dataLenForSize(size) orelse return PngError.InvalidDimensions;

    const raw = decompressZlib(allocator, idat.items, ZlibOptions {}) catch return PngError.DecompressionFailed;
    defer { unsafe { allocator.free(raw); } }

    const w: usize = @as(usize, hdr.width);
    const h: usize = @as(usize, hdr.height);
    let unfiltered = std.ArrayListUnmanaged(u8).empty;
    defer unfiltered.deinit(allocator);
    unfiltered.resize(allocator, w * h * bpp) catch return PngError.OutOfMemory;

    try unfilterScanlines(raw, w, h, bpp, unfiltered.items);

    let rgba = std.ArrayListUnmanaged(u8).empty;
    defer rgba.deinit(allocator);
    rgba.resize(allocator, rgba_len) catch return PngError.OutOfMemory;

    const pixel_count = w * h;
    let i: usize = 0;
    while (i < pixel_count) {
        let r: u8 = 0;
        let g: u8 = 0;
        let b: u8 = 0;
        let a: u8 = ALPHA_U8_OPAQUE;

        if (hdr.color_type == 6) {
            r = unfiltered.items[i * 4];
            g = unfiltered.items[i * 4 + 1];
            b = unfiltered.items[i * 4 + 2];
            a = unfiltered.items[i * 4 + 3];
        } else if (hdr.color_type == 2) {
            r = unfiltered.items[i * 3];
            g = unfiltered.items[i * 3 + 1];
            b = unfiltered.items[i * 3 + 2];
        } else if (hdr.color_type == 0) {
            const gray = unfiltered.items[i];
            r = gray;
            g = gray;
            b = gray;
        } else {
            const gray = unfiltered.items[i * 2];
            r = gray;
            g = gray;
            b = gray;
            a = unfiltered.items[i * 2 + 1];
        }

        rgba.items[i * 4] = premultiplyU8(r, a);
        rgba.items[i * 4 + 1] = premultiplyU8(g, a);
        rgba.items[i * 4 + 2] = premultiplyU8(b, a);
        rgba.items[i * 4 + 3] = a;
        i += 1;
    }

    return Pixmap.fromSlice(allocator, rgba.items, size) orelse return PngError.OutOfMemory;
}

/// Encodes an 8-bit `Mask` into grayscale PNG bytes.
pub fn encodeMaskPng(allocator: std.mem.Allocator, mask: *const Mask): ([]u8) ! PngError {
    const w = mask.width();
    const h = mask.height();
    const stride: usize = @as(usize, w);
    const raw_len: usize = @as(usize, h) * (stride + 1);
    const mdata = mask.data();

    let raw = std.ArrayListUnmanaged(u8).empty;
    defer raw.deinit(allocator);
    raw.resize(allocator, raw_len) catch return PngError.OutOfMemory;

    let y: u32 = 0;
    while (y < h) {
        const dst_row = @as(usize, y) * (stride + 1);
        const src_row = @as(usize, y) * stride;
        raw.items[dst_row] = 0;
        @memcpy(raw.items[dst_row + 1 .. dst_row + 1 + stride], mdata[src_row .. src_row + stride]);
        y += 1;
    }

    const compressed = compressZlib(allocator, raw.items, ZlibOptions {}) catch return PngError.CompressionFailed;
    defer { unsafe { allocator.free(compressed); } }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    out.appendSlice(allocator, PNG_SIGNATURE[0..8]) catch return PngError.OutOfMemory;

    let ihdr: [13]u8 = [0; 13];
    writeBeU32(ihdr[0..13], 0, w);
    writeBeU32(ihdr[0..13], 4, h);
    ihdr[8] = 8; // 8-bit depth
    ihdr[9] = 0; // Grayscale
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;

    const ihdr_tag: [4]u8 = ['I', 'H', 'D', 'R'];
    const idat_tag: [4]u8 = ['I', 'D', 'A', 'T'];
    const iend_tag: [4]u8 = ['I', 'E', 'N', 'D'];
    const empty_payload: []const u8 = "";

    try appendChunk(allocator, &out, &ihdr_tag, ihdr[0..13]);
    try appendChunk(allocator, &out, &idat_tag, compressed);
    try appendChunk(allocator, &out, &iend_tag, empty_payload);

    return out.toOwnedSlice(allocator) catch return PngError.OutOfMemory;
}

/// Decodes grayscale 8-bit PNG bytes into a `Mask`.
pub fn decodeMaskPng(allocator: std.mem.Allocator, data: []const u8): Mask ! PngError {
    let hdr = DecodedHeader { width: 0, height: 0, bit_depth: 0, color_type: 0 };
    let idat = std.ArrayListUnmanaged(u8).empty;
    defer idat.deinit(allocator);

    try parsePngChunks(allocator, data, &hdr, &idat);
    if (hdr.color_type != 0) return PngError.UnsupportedColorType;

    const size = IntSize.fromWh(hdr.width, hdr.height) orelse return PngError.InvalidDimensions;
    const raw = decompressZlib(allocator, idat.items, ZlibOptions {}) catch return PngError.DecompressionFailed;
    defer { unsafe { allocator.free(raw); } }

    const w: usize = @as(usize, hdr.width);
    const h: usize = @as(usize, hdr.height);
    let unfiltered = std.ArrayListUnmanaged(u8).empty;
    defer unfiltered.deinit(allocator);
    unfiltered.resize(allocator, w * h) catch return PngError.OutOfMemory;

    try unfilterScanlines(raw, w, h, 1, unfiltered.items);

    return Mask.fromSlice(allocator, unfiltered.items, size) orelse return PngError.OutOfMemory;
}
