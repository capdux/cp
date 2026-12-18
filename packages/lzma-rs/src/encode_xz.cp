//! Encoder for the `.xz` container format.
//!
//! Format specification: https://tukaani.org/xz/xz-file-format.txt

const std = @import("std");
import { Error } from "./error.cp";
import { ByteCursor, ByteSink, crc32SinkRange } from "./util.cp";
import {
    XZ_MAGIC,
    XZ_MAGIC_FOOTER,
    CheckMethod,
    StreamFlags,
    crc32Checksum,
    crc64Checksum,
    sha256Checksum,
} from "./xz_format.cp";
import { encodeLzma2Stream } from "./encode_lzma.cp";

struct BlockSizes {
    unpadded_size: usize,
    unpacked_size: usize,
}

/// Encodes `input` into a valid `.xz` stream with `CheckMethod.None` (matching upstream default).
pub fn encodeXzStream(input: *ByteCursor, output: *ByteSink) -> anyerror!void {
    try encodeXzStreamWithCheck(input, output, CheckMethod.None);
}

/// Encodes `input` into a valid `.xz` stream with an explicit `CheckMethod`
/// (`None`, `Crc32`, `Crc64`, or `Sha256`).
pub fn encodeXzStreamWithCheck(
    input: *ByteCursor,
    output: *ByteSink,
    check_method: CheckMethod,
) -> anyerror!void {
    const stream_flags = StreamFlags { check_method: check_method };

    // Stream Header
    try writeHeader(output, stream_flags);

    // Data Block
    const sizes = try writeBlock(input, output, check_method);

    // Index
    const index_size = try writeIndex(output, sizes.unpadded_size, sizes.unpacked_size);

    // Stream Footer
    try writeFooter(output, stream_flags, index_size);
}

fn writeHeader(output: *ByteSink, stream_flags: StreamFlags) -> anyerror!void {
    try output.writeAll(&XZ_MAGIC);
    const flags_start = output.len();
    try stream_flags.serialize(output);
    const crc32 = crc32SinkRange(output, flags_start);
    try output.writeU32Le(crc32);
}

fn writeFooter(output: *ByteSink, stream_flags: StreamFlags, index_size: usize) -> anyerror!void {
    let footer_buf = ByteSink.init(output.allocator);
    defer footer_buf.deinit();

    const backward_size: u32 = @intCast((index_size >> 2) - 1);
    try footer_buf.writeU32Le(backward_size);
    try stream_flags.serialize(&footer_buf);

    const crc32 = crc32Checksum(footer_buf.items());
    try output.writeU32Le(crc32);
    try output.writeAll(footer_buf.items());
    try output.writeAll(&XZ_MAGIC_FOOTER);
}

fn writeBlock(input: *ByteCursor, output: *ByteSink, check_method: CheckMethod) -> anyerror!BlockSizes {
    const block_start = output.len();
    const raw_input = input.fillBuf();

    // Block Header (12 bytes total: 8 bytes body + 4 bytes CRC32)
    const header_size_encoded: u8 = 2; // (2 + 1) * 4 = 12 bytes
    try output.writeU8(header_size_encoded);
    try output.writeU8(0x00); // flags: 1 filter, no packed/unpacked size stored
    try output.writeU8(0x21); // filter_id: LZMA2
    try output.writeU8(0x01); // size_of_properties: 1
    try output.writeU8(22); // properties: dict size code
    try output.writeZeros(3); // 3 bytes null padding

    const header_crc = crc32SinkRange(output, block_start);
    try output.writeU32Le(header_crc);

    // Compressed Data (LZMA2)
    const in_start = input.pos;
    try encodeLzma2Stream(input, output);
    const unpacked_size = input.pos - in_start;

    // Block Padding (0..3 null bytes to align to 4-byte boundary)
    const after_data = output.len() - block_start;
    const padding_size = ((after_data ^ 0x03) + 1) & 0x03;
    try output.writeZeros(padding_size);

    // Block Check
    try writeBlockCheck(output, raw_input[0..unpacked_size], check_method);

    const unpadded_size = (output.len() - block_start) - padding_size;
    return BlockSizes {
        unpadded_size: unpadded_size,
        unpacked_size: unpacked_size,
    };
}

fn writeBlockCheck(output: *ByteSink, raw_data: []const u8, check_method: CheckMethod) -> anyerror!void {
    switch (check_method) {
        .None => {},
        .Crc32 => {
            try output.writeU32Le(crc32Checksum(raw_data));
        },
        .Crc64 => {
            try output.writeU64Le(crc64Checksum(raw_data));
        },
        .Sha256 => {
            const digest = sha256Checksum(raw_data);
            try output.writeAll(&digest);
        },
    }
}

fn writeIndex(output: *ByteSink, unpadded_size: usize, unpacked_size: usize) -> anyerror!usize {
    const index_start = output.len();

    // Index indicator (0x00)
    try output.writeU8(0);
    // Number of records = 1
    try writeMultibyte(output, 1);
    // Record 0: (unpadded_size, unpacked_size)
    try writeMultibyte(output, @as(u64, @intCast(unpadded_size)));
    try writeMultibyte(output, @as(u64, @intCast(unpacked_size)));

    // Index padding (0..3 null bytes)
    const count = output.len() - index_start;
    const padding_size = ((count ^ 0x03) + 1) & 0x03;
    try output.writeZeros(padding_size);

    // Index CRC32
    const crc32 = crc32SinkRange(output, index_start);
    try output.writeU32Le(crc32);

    return output.len() - index_start;
}

/// Encodes a variable-length multi-byte integer (LEB128-style) into `output`.
pub fn writeMultibyte(output: *ByteSink, value_in: u64) -> anyerror!void {
    let value = value_in;
    while (true) {
        const byte: u8 = @truncate(value & 0x7F);
        value >>= 7;
        if (value == 0) {
            try output.writeU8(byte);
            break;
        } else {
            try output.writeU8(0x80 | byte);
        }
    }
}
