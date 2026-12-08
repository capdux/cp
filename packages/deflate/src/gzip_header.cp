// RFC 1952 Gzip header builder, parser, and custom-header Gzip encoder.

import { Crc32Checksum, CompressionLevel } from "./checksum.cp";
import { CompressionOptions } from "./compression_options.cp";
import { DeflateEncoder } from "./writer.cp";

const std = @import("std");

pub const GZIP_FLAG_FTEXT: u8 = 0x01;
pub const GZIP_FLAG_FHCRC: u8 = 0x02;
pub const GZIP_FLAG_FEXTRA: u8 = 0x04;
pub const GZIP_FLAG_FNAME: u8 = 0x08;
pub const GZIP_FLAG_FCOMMENT: u8 = 0x10;

/// Parsed or user-configured RFC 1952 Gzip member header.
pub struct GzipHeader {
    pub mtime: u32,
    pub xfl: u8,
    pub os: u8,
    pub is_text: bool,
    pub include_hcrc: bool,
    pub extra: ([]const u8)?,
    pub filename: ([]const u8)?,
    pub comment: ([]const u8)?,

    pub static fn default(): GzipHeader {
        return GzipHeader {
            mtime: 0,
            xfl: 0,
            os: 255,
            is_text: false,
            include_hcrc: false,
            extra: null,
            filename: null,
            comment: null,
        };
    }

    pub fn flags(): u8 {
        let f: u8 = 0;
        if (_.is_text) f |= GZIP_FLAG_FTEXT;
        if (_.include_hcrc) f |= GZIP_FLAG_FHCRC;
        if (_.extra != null) f |= GZIP_FLAG_FEXTRA;
        if (_.filename != null) f |= GZIP_FLAG_FNAME;
        if (_.comment != null) f |= GZIP_FLAG_FCOMMENT;
        return f;
    }

    /// Serialize this Gzip header into an owned byte slice.
    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        const base: [10]u8 = [
            0x1f,
            0x8b,
            8,
            _.flags(),
            @truncate(_.mtime & 0xff),
            @truncate((_.mtime >> 8) & 0xff),
            @truncate((_.mtime >> 16) & 0xff),
            @truncate((_.mtime >> 24) & 0xff),
            _.xfl,
            _.os,
        ];
        try out.appendSlice(allocator, base[0..]);

        if (ex := _.extra) {
            if (ex.len > 65535) return error.ExtraFieldTooLarge;
            const xlen: u16 = @intCast(ex.len);
            try out.append(allocator, @truncate(xlen & 0xff));
            try out.append(allocator, @truncate((xlen >> 8) & 0xff));
            try out.appendSlice(allocator, ex);
        }
        if (fn_s := _.filename) {
            try out.appendSlice(allocator, fn_s);
            try out.append(allocator, 0);
        }
        if (cm_s := _.comment) {
            try out.appendSlice(allocator, cm_s);
            try out.append(allocator, 0);
        }
        if (_.include_hcrc) {
            let crc = Crc32Checksum.init();
            crc.update(out.items);
            const hcrc16: u16 = @truncate(crc.currentHash() & 0xffff);
            try out.append(allocator, @truncate(hcrc16 & 0xff));
            try out.append(allocator, @truncate((hcrc16 >> 8) & 0xff));
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Result of parsing a Gzip header from a byte slice.
pub struct ParsedGzipHeader {
    pub header: GzipHeader,
    pub header_len: usize,
}

/// Parse an RFC 1952 Gzip header from `data`, validating magic, CM, optional fields, and FHCRC.
pub fn parseGzipHeader(data: []const u8): !ParsedGzipHeader {
    if (data.len < 10) return error.TruncatedGzipHeader;
    if (data[0] != 0x1f or data[1] != 0x8b) return error.InvalidGzipMagic;
    if (data[2] != 8) return error.UnsupportedCompressionMethod;

    const flg = data[3];
    const mtime: u32 = @as(u32, data[4]) |
        (@as(u32, data[5]) << 8) |
        (@as(u32, data[6]) << 16) |
        (@as(u32, data[7]) << 24);
    let hdr = GzipHeader {
        mtime: mtime,
        xfl: data[8],
        os: data[9],
        is_text: (flg & GZIP_FLAG_FTEXT) != 0,
        include_hcrc: (flg & GZIP_FLAG_FHCRC) != 0,
        extra: null,
        filename: null,
        comment: null,
    };

    let pos: usize = 10;
    if ((flg & GZIP_FLAG_FEXTRA) != 0) {
        if (pos + 2 > data.len) return error.TruncatedGzipHeader;
        const xlen: usize = @as(usize, data[pos]) | (@as(usize, data[pos + 1]) << 8);
        pos += 2;
        if (pos + xlen > data.len) return error.TruncatedGzipHeader;
        hdr.extra = data[pos .. pos + xlen];
        pos += xlen;
    }
    if ((flg & GZIP_FLAG_FNAME) != 0) {
        const start = pos;
        while (pos < data.len and data[pos] != 0) { pos += 1; }
        if (pos >= data.len) return error.TruncatedGzipHeader;
        hdr.filename = data[start..pos];
        pos += 1;
    }
    if ((flg & GZIP_FLAG_FCOMMENT) != 0) {
        const start = pos;
        while (pos < data.len and data[pos] != 0) { pos += 1; }
        if (pos >= data.len) return error.TruncatedGzipHeader;
        hdr.comment = data[start..pos];
        pos += 1;
    }
    if ((flg & GZIP_FLAG_FHCRC) != 0) {
        if (pos + 2 > data.len) return error.TruncatedGzipHeader;
        const stored: u16 = @as(u16, data[pos]) | (@as(u16, data[pos + 1]) << 8);
        let crc = Crc32Checksum.init();
        crc.update(data[0..pos]);
        const computed: u16 = @truncate(crc.currentHash() & 0xffff);
        if (stored != computed) return error.InvalidGzipHeaderCrc;
        pos += 2;
    }
    return ParsedGzipHeader { header: hdr, header_len: pos };
}

/// Compress `input` into a complete RFC 1952 Gzip member with a custom `GzipHeader`.
pub fn deflateBytesGzipWithHeader(
    allocator: std.mem.Allocator,
    input: []const u8,
    header: GzipHeader,
    options: CompressionOptions,
): ![]u8 {
    const hdr_bytes = try header.encode(allocator);
    defer allocator.free(hdr_bytes);

    let enc = try DeflateEncoder.initWithOptions(allocator, options);
    defer enc.deinit();
    try enc.writeAll(input);
    const body = try enc.finish();
    defer allocator.free(body);

    let crc = Crc32Checksum.init();
    crc.update(input);
    const crc_val = crc.currentHash();
    const isize_val = crc.isizeMod32();

    let out = try allocator.alloc(u8, hdr_bytes.len + body.len + 8);
    std.mem.copyForwards(u8, out[0..hdr_bytes.len], hdr_bytes);
    std.mem.copyForwards(u8, out[hdr_bytes.len .. hdr_bytes.len + body.len], body);
    const t = hdr_bytes.len + body.len;
    out[t + 0] = @truncate(crc_val & 0xff);
    out[t + 1] = @truncate((crc_val >> 8) & 0xff);
    out[t + 2] = @truncate((crc_val >> 16) & 0xff);
    out[t + 3] = @truncate((crc_val >> 24) & 0xff);
    out[t + 4] = @truncate(isize_val & 0xff);
    out[t + 5] = @truncate((isize_val >> 8) & 0xff);
    out[t + 6] = @truncate((isize_val >> 16) & 0xff);
    out[t + 7] = @truncate((isize_val >> 24) & 0xff);
    return out;
}
