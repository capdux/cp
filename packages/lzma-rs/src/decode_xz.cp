//! Decoder for the `.xz` container format.
//!
//! Format specification: https://tukaani.org/xz/xz-file-format.txt

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Crc32Hasher } from "crc32fast";
import { Error } from "./error.cp";
import { ByteCursor, ByteSink, crc32Range } from "./util.cp";
import {
    XZ_MAGIC_FOOTER,
    CheckMethod,
    StreamFlags,
    StreamHeader,
    crc32Checksum,
    crc64Checksum,
    sha256Checksum,
} from "./xz_format.cp";
import { Lzma2Decoder } from "./decode_lzma2.cp";

struct Record {
    unpadded_size: u64,
    unpacked_size: u64,
}

enum FilterId {
    Lzma2,
}

fn getFilterId(id: u64) -> anyerror!FilterId {
    if (id == 0x21) {
        return FilterId.Lzma2;
    }
    return error.XzError;
}

struct Filter {
    filter_id: FilterId,
    props: []u8,
}

struct BlockHeader {
    allocator: std.mem.Allocator,
    filters: std.ArrayListUnmanaged(Filter),
    packed_size: u64?,
    unpacked_size: u64?,

    pub fn deinit(*_) {
        for (f of _.filters.items) {
            unsafe { _.allocator.free(f.props); }
        }
        _.filters.deinit(_.allocator);
    }
}

/// Decodes a complete `.xz` stream from `input` into `output`.
pub fn decodeXzStream(allocator: std.mem.Allocator, input: *ByteCursor, output: *ByteSink) -> anyerror!void {
    const header = try StreamHeader.parse(input);

    let records = std.ArrayListUnmanaged(Record).empty;
    defer records.deinit(allocator);

    let index_size: usize = 0;
    while (true) {
        const block_start = input.pos;
        const header_size = try input.readU8();

        if (header_size == 0) {
            try checkIndex(input, block_start, records.items);
            index_size = input.pos - block_start;
            break;
        }

        try readBlock(allocator, input, block_start, output, header.stream_flags.check_method, &records, header_size);
    }

    // Stream Footer: CRC32 (4 bytes) + Backward Size (4 bytes) + Stream Flags (2 bytes) + Footer Magic (2 bytes)
    const crc32 = try input.readU32Le();
    const footer_fields_start = input.pos;

    const backward_size = try input.readU32Le();
    const expected_index_size: u64 = (@as(u64, backward_size) + 1) << 2;
    if (@as(u64, @intCast(index_size)) != expected_index_size) {
        return error.XzError;
    }

    const flags_raw = try input.readU16Be();
    const stream_flags = try StreamFlags.parse(flags_raw);
    if (!header.stream_flags.eql(stream_flags)) {
        return error.XzError;
    }

    const digest_crc32 = crc32Range(input, footer_fields_start);
    if (crc32 != digest_crc32) {
        return error.XzError;
    }

    const ok_footer = try input.readTag(&XZ_MAGIC_FOOTER);
    if (!ok_footer) {
        return error.XzError;
    }

    if (!input.isEof()) {
        return error.XzError;
    }
}

fn checkIndex(input: *ByteCursor, index_start: usize, records: []const Record) -> anyerror!void {
    const num_records = try getMultibyte(input);
    if (num_records != @as(u64, @intCast(records.len))) {
        return error.XzError;
    }

    for (rec of records) {
        const unpadded_size = try getMultibyte(input);
        if (unpadded_size != rec.unpadded_size) {
            return error.XzError;
        }
        const unpacked_size = try getMultibyte(input);
        if (unpacked_size != rec.unpacked_size) {
            return error.XzError;
        }
    }

    const count = input.pos - index_start;
    const padding_size = ((count ^ 0x03) + 1) & 0x03;
    let p: usize = 0;
    while (p < padding_size) {
        const b = try input.readU8();
        if (b != 0) {
            return error.XzError;
        }
        p += 1;
    }

    const digest_crc32 = crc32Range(input, index_start);
    const crc32 = try input.readU32Le();
    if (crc32 != digest_crc32) {
        return error.XzError;
    }
}

fn readBlock(
    allocator: std.mem.Allocator,
    input: *ByteCursor,
    block_start: usize,
    output: *ByteSink,
    check_method: CheckMethod,
    records: *std.ArrayListUnmanaged(Record),
    header_size_byte: u8,
) -> anyerror!void {
    const header_body_size: usize = (@as(usize, header_size_byte) << 2) - 1;
    if (input.remaining() < header_body_size + 4) {
        return error.IoError;
    }

    let hdr_cursor = input.takeSlice(header_body_size);
    let block_header = try readBlockHeader(allocator, &hdr_cursor, header_body_size);
    defer block_header.deinit();

    // CRC32 covers header_size_byte + header_body_size bytes
    const digest_crc32 = crc32Range(input, block_start);
    const crc32 = try input.readU32Le();
    if (crc32 != digest_crc32) {
        return error.XzError;
    }

    let tmpbuf = ByteSink.init(allocator);
    defer tmpbuf.deinit();

    let fi: usize = 0;
    while (fi < block_header.filters.items.len) {
        const filter = &block_header.filters.items[fi];
        if (fi == 0) {
            const packed_size = try decodeFilter(allocator, input, &tmpbuf, filter);
            if (expected_packed := block_header.packed_size) {
                if (@as(u64, @intCast(packed_size)) != expected_packed) {
                    return error.XzError;
                }
            }
        } else {
            let newbuf = ByteSink.init(allocator);
            errdefer newbuf.deinit();
            let prev_cursor = ByteCursor.init(tmpbuf.items());
            * = try decodeFilter(allocator, &prev_cursor, &newbuf, filter);
            tmpbuf.deinit();
            tmpbuf = newbuf;
        }
        fi += 1;
    }

    const unpacked_size = tmpbuf.len();
    if (expected_unpacked := block_header.unpacked_size) {
        if (@as(u64, @intCast(unpacked_size)) != expected_unpacked) {
            return error.XzError;
        }
    }

    const count = input.pos - block_start;
    const padding_size = ((count ^ 0x03) + 1) & 0x03;
    let p: usize = 0;
    while (p < padding_size) {
        const b = try input.readU8();
        if (b != 0) {
            return error.XzError;
        }
        p += 1;
    }

    try validateBlockCheck(input, tmpbuf.items(), check_method);

    try output.writeAll(tmpbuf.items());
    const unpadded = (input.pos - block_start) - padding_size;
    records.append(allocator, Record {
        unpadded_size: @as(u64, @intCast(unpadded)),
        unpacked_size: @as(u64, @intCast(unpacked_size)),
    }) catch return error.OutOfMemory;
}

/// Verify block checksum against the "Block Check" field (spec sect. 3.4).
fn validateBlockCheck(input: *ByteCursor, buf: []const u8, check_method: CheckMethod) -> anyerror!void {
    switch (check_method) {
        .None => {},
        .Crc32 => {
            const expected = try input.readU32Le();
            const actual = crc32Checksum(buf);
            if (expected != actual) {
                return error.XzError;
            }
        },
        .Crc64 => {
            const expected = try input.readU64Le();
            const actual = crc64Checksum(buf);
            if (expected != actual) {
                return error.XzError;
            }
        },
        .Sha256 => {
            const expected_slice = try input.readSlice(32);
            const actual = sha256Checksum(buf);
            if (!std.mem.eql(u8, expected_slice, &actual)) {
                return error.XzError;
            }
        },
    }
}

fn decodeFilter(
    allocator: std.mem.Allocator,
    input: *ByteCursor,
    output: *ByteSink,
    filter: *const Filter,
) -> anyerror!usize {
    const start_pos = input.pos;
    switch (filter.filter_id) {
        .Lzma2 => {
            if (filter.props.len != 1) {
                return error.XzError;
            }
            let lzma2_dec = try Lzma2Decoder.new(allocator);
            defer lzma2_dec.deinit();
            try lzma2_dec.decompress(input, output);
            return input.pos - start_pos;
        },
    }
}

fn readBlockHeader(
    allocator: std.mem.Allocator,
    input: *ByteCursor,
    header_size: usize,
) -> anyerror!BlockHeader {
    const flags = try input.readU8();
    const num_filters: usize = @as(usize, flags & 0x03) + 1;
    const reserved = flags & 0x3C;
    const has_packed_size = (flags & 0x40) != 0;
    const has_unpacked_size = (flags & 0x80) != 0;

    if (reserved != 0) {
        return error.XzError;
    }

    let packed_size: u64? = null;
    if (has_packed_size) {
        packed_size = try getMultibyte(input);
    }

    let unpacked_size: u64? = null;
    if (has_unpacked_size) {
        unpacked_size = try getMultibyte(input);
    }

    let filters = ManagedVec<Filter>.init(allocator);
    errdefer {
        for (f of filters.items) {
            unsafe { allocator.free(f.props); }
        }
        filters.deinit();
    }

    let fi: usize = 0;
    while (fi < num_filters) {
        const fid_raw = try getMultibyte(input);
        const filter_id = try getFilterId(fid_raw);
        const props_size = try getMultibyte(input);

        if (props_size > @as(u64, @intCast(header_size))) {
            return error.XzError;
        }

        const props_len: usize = @intCast(props_size);
        const props_buf = unsafe { allocator.alloc(u8, props_len) } catch return error.OutOfMemory;
        errdefer { unsafe { allocator.free(props_buf); } }

        input.readExact(props_buf) catch return error.XzError;
        filters.push(Filter {
            filter_id: filter_id,
            props: props_buf,
        }) catch return error.OutOfMemory;
        fi += 1;
    }

    if (!input.flushZeroPadding()) {
        return error.XzError;
    }

    return BlockHeader {
        allocator: allocator,
        filters: filters,
        packed_size: packed_size,
        unpacked_size: unpacked_size,
    };
}

/// Decodes an XZ variable-length multi-byte integer (up to 9 bytes / 63 bits).
pub fn getMultibyte(input: *ByteCursor) -> anyerror!u64 {
    let result: u64 = 0;
    let i: usize = 0;
    while (i < 9) {
        const byte = try input.readU8();
        const shift: u6 = @intCast(i * 7);
        result ^= @as(u64, byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) {
            return result;
        }
        i += 1;
    }
    return error.XzError;
}
