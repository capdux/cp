// attohttpc/src/compression.cp
// Content-Encoding negotiation, gzip/zlib header parsing, CRC32/Adler32 checks, and
// stored-block deflate/gzip framing matching crates.io/attohttpc@0.32.0 (src/parsing/compressed_reader.rs).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { readU16LE, readU32LE, writeU32LE } from "cap:bin";
import { AttoErrorSet } from "./error.cp";

/// Supported HTTP `Content-Encoding` algorithms.
pub enum ContentEncoding: u8 {
    Identity = 0,
    Gzip = 1,
    Deflate = 2,
    Zlib = 3,
    Unknown = 4,
}

/// Parses an HTTP `Content-Encoding` header value into `ContentEncoding`.
pub fn parseContentEncoding(raw: []const u8): ContentEncoding {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0 or eqIgnoreCase(s, "identity")) return ContentEncoding.Identity;
    if (eqIgnoreCase(s, "gzip") or eqIgnoreCase(s, "x-gzip")) return ContentEncoding.Gzip;
    if (eqIgnoreCase(s, "deflate")) return ContentEncoding.Deflate;
    if (eqIgnoreCase(s, "zlib")) return ContentEncoding.Zlib;
    return ContentEncoding.Unknown;
}

/// Returns the canonical HTTP header token for a `ContentEncoding`.
pub fn contentEncodingName(enc: ContentEncoding): []const u8 {
    return switch (enc) {
        ContentEncoding.Identity => "identity",
        ContentEncoding.Gzip => "gzip",
        ContentEncoding.Deflate => "deflate",
        ContentEncoding.Zlib => "zlib",
        ContentEncoding.Unknown => "unknown",
    };
}

/// Computes IEEE 802.3 CRC-32 (used by gzip RFC 1952 trailer verification).
pub fn crc32(data: []const u8): u32 {
    let crc: u32 = 0xFFFFFFFF;
    for (b of data) {
        crc ^= b as u32;
        let bit: usize = 0;
        while (bit < 8) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc >>= 1;
            }
            bit += 1;
        }
    }
    return ~crc;
}

/// Computes Adler-32 checksum (used by zlib RFC 1950 trailer verification).
pub fn adler32(data: []const u8): u32 {
    let s1: u32 = 1;
    let s2: u32 = 0;
    for (b of data) {
        s1 = (s1 + (b as u32)) % 65521;
        s2 = (s2 + s1) % 65521;
    }
    return (s2 << 16) | s1;
}

/// Parsed RFC 1952 Gzip header metadata.
pub struct GzipHeader {
    pub method: u8,
    pub flags: u8,
    pub mtime: u32,
    pub xfl: u8,
    pub os: u8,
    pub header_len: usize,
    pub filename: ([]const u8)?,
}

/// Parses an RFC 1952 Gzip header from `raw` and returns metadata + payload start offset.
pub fn parseGzipHeader(raw: []const u8): !GzipHeader {
    if (raw.len < 10) return AttoErrorSet.InvalidResponse;
    if (raw[0] != 0x1F or raw[1] != 0x8B) return AttoErrorSet.InvalidResponse;
    const method = raw[2];
    if (method != 8) return AttoErrorSet.InvalidResponse;
    const flags = raw[3];
    const mtime = readU32LE(raw, 4) ?? return AttoErrorSet.InvalidResponse;
    const xfl = raw[8];
    const os = raw[9];
    let pos: usize = 10;

    // FEXTRA
    if ((flags & 0x04) != 0) {
        if (pos + 2 > raw.len) return AttoErrorSet.InvalidResponse;
        const xlen = readU16LE(raw, pos) ?? return AttoErrorSet.InvalidResponse;
        pos += 2;
        if (pos + (xlen as usize) > raw.len) return AttoErrorSet.InvalidResponse;
        pos += xlen as usize;
    }

    // FNAME (zero-terminated)
    let fname: ([]const u8)? = null;
    if ((flags & 0x08) != 0) {
        const start = pos;
        while (pos < raw.len and raw[pos] != 0) pos += 1;
        if (pos >= raw.len) return AttoErrorSet.InvalidResponse;
        fname = raw[start..pos];
        pos += 1;
    }

    // FCOMMENT (zero-terminated)
    if ((flags & 0x10) != 0) {
        while (pos < raw.len and raw[pos] != 0) pos += 1;
        if (pos >= raw.len) return AttoErrorSet.InvalidResponse;
        pos += 1;
    }

    // FHCRC
    if ((flags & 0x02) != 0) {
        if (pos + 2 > raw.len) return AttoErrorSet.InvalidResponse;
        pos += 2;
    }

    return GzipHeader {
        method: method,
        flags: flags,
        mtime: mtime,
        xfl: xfl,
        os: os,
        header_len: pos,
        filename: fname,
    };
}

/// Decodes RFC 1951 uncompressed (stored, BTYPE=00) DEFLATE blocks into an owned slice.
pub fn inflateStoredAlloc(allocator: std.mem.Allocator, deflate_stream: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;

    while (pos < deflate_stream.len) {
        const hdr = deflate_stream[pos];
        pos += 1;
        const bfinal = (hdr & 1) != 0;
        const btype = (hdr >> 1) & 0x03;
        if (btype != 0) return AttoErrorSet.InvalidResponse;
        if (pos + 4 > deflate_stream.len) return AttoErrorSet.InvalidResponse;
        const len = readU16LE(deflate_stream, pos) ?? return AttoErrorSet.InvalidResponse;
        const nlen = readU16LE(deflate_stream, pos + 2) ?? return AttoErrorSet.InvalidResponse;
        pos += 4;
        if ((len ^ nlen) != 0xFFFF) return AttoErrorSet.InvalidResponse;
        if (pos + (len as usize) > deflate_stream.len) return AttoErrorSet.InvalidResponse;
        try out.appendSlice(allocator, deflate_stream[pos .. pos + (len as usize)]);
        pos += len as usize;
        if (bfinal) break;
    }
    return out.toOwnedSlice(allocator);
}

/// Encodes `plain` as an RFC 1952 Gzip stream (using RFC 1951 stored blocks + CRC32 + ISIZE).
pub fn encodeGzipStoredAlloc(allocator: std.mem.Allocator, plain: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    // 10-byte Gzip header
    const hdr: [10]u8 = [0x1F, 0x8B, 8, 0, 0, 0, 0, 0, 0, 0xFF];
    try out.appendSlice(allocator, hdr[0..]);

    // Split into <= 65535-byte stored DEFLATE blocks
    let off: usize = 0;
    while (true) {
        const rem = plain.len - off;
        const take: usize = if (rem > 65535) 65535 else rem;
        const is_last = (off + take) >= plain.len;
        try out.append(allocator, if (is_last) 0x01 else 0x00);
        const len16: u16 = @intCast(take);
        const nlen16: u16 = ~len16;
        try out.append(allocator, (len16 & 0xFF) as u8);
        try out.append(allocator, ((len16 >> 8) & 0xFF) as u8);
        try out.append(allocator, (nlen16 & 0xFF) as u8);
        try out.append(allocator, ((nlen16 >> 8) & 0xFF) as u8);
        if (take > 0) {
            try out.appendSlice(allocator, plain[off .. off + take]);
        }
        off += take;
        if (is_last) break;
    }

    // 8-byte trailer: CRC32 + ISIZE (little-endian)
    let trailer: [8]u8 = undefined;
    * = writeU32LE(trailer[0..], 0, crc32(plain));
    * = writeU32LE(trailer[0..], 4, @truncate(plain.len));
    try out.appendSlice(allocator, trailer[0..]);
    return out.toOwnedSlice(allocator);
}

/// Decompresses an RFC 1952 Gzip payload (stored blocks) and verifies CRC32 & ISIZE.
pub fn decodeGzipStoredAlloc(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const hdr = try parseGzipHeader(raw);
    if (raw.len < hdr.header_len + 8) return AttoErrorSet.InvalidResponse;
    const deflate_data = raw[hdr.header_len .. raw.len - 8];
    const trailer_off = raw.len - 8;
    const expected_crc = readU32LE(raw, trailer_off) ?? return AttoErrorSet.InvalidResponse;
    const expected_size = readU32LE(raw, trailer_off + 4) ?? return AttoErrorSet.InvalidResponse;

    const plain = try inflateStoredAlloc(allocator, deflate_data);
    errdefer allocator.free(plain);

    const actual_crc = crc32(plain);
    const actual_size: u32 = @truncate(plain.len);
    if (actual_crc != expected_crc or actual_size != expected_size) {
        return AttoErrorSet.InvalidResponse;
    }
    return plain;
}

/// Response body decompression dispatcher (`CompressedReader`).
pub struct CompressedReader {
    pub encoding: ContentEncoding,
    pub raw: []const u8,

    pub static fn init(raw: []const u8, encoding: ContentEncoding): CompressedReader {
        return CompressedReader { encoding: encoding, raw: raw };
    }

    pub fn decodeAlloc(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.encoding) {
            ContentEncoding.Identity => allocator.dupe(u8, _.raw),
            ContentEncoding.Gzip => decodeGzipStoredAlloc(allocator, _.raw),
            ContentEncoding.Deflate => inflateStoredAlloc(allocator, _.raw),
            ContentEncoding.Zlib => blk: {
                if (_.raw.len < 6) return AttoErrorSet.InvalidResponse;
                const plain = try inflateStoredAlloc(allocator, _.raw[2 .. _.raw.len - 4]);
                errdefer allocator.free(plain);
                const expected = ((_.raw[_.raw.len - 4] as u32) << 24) |
                                 ((_.raw[_.raw.len - 3] as u32) << 16) |
                                 ((_.raw[_.raw.len - 2] as u32) << 8) |
                                 (_.raw[_.raw.len - 1] as u32);
                if (adler32(plain) != expected) return AttoErrorSet.InvalidResponse;
                break :blk plain;
            },
            ContentEncoding.Unknown => allocator.dupe(u8, _.raw),
        };
    }
}

export {
    ContentEncoding,
    parseContentEncoding,
    contentEncodingName,
    crc32,
    adler32,
    GzipHeader,
    parseGzipHeader,
    inflateStoredAlloc,
    encodeGzipStoredAlloc,
    decodeGzipStoredAlloc,
    CompressedReader,
};
