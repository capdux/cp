// Source: crates.io/lzma-rs@0.3.0 (https://github.com/gendx/lzma-rs, MIT) | Upstream LOC: 3362 -> CP LOC: 2876 (85.5%)

//! Pure-CP codecs for LZMA, LZMA2, and XZ.
//!
//! 1:1 port of `crates.io/lzma-rs@0.3.0` providing:
//! - LZMA decompression & compression (`lzmaDecompress`, `lzmaDecompressWithOptions`,
//!   `lzmaCompress`, `lzmaCompressWithOptions`)
//! - LZMA2 decompression & compression (`lzma2Decompress`, `lzma2Compress`)
//! - XZ decompression & compression (`xzDecompress`, `xzCompress`, `xzCompressWithCheck`)
//! - Raw decoders (`LzmaDecoder`, `Lzma2Decoder`) and chunked streaming `Stream`

const std = @import("std");

pub import { Error, ErrorKind, errorDescription } from "./error.cp";
pub import {
    DecompressOptions,
    DecompressUnpackedSize,
    CompressOptions,
    CompressUnpackedSize,
} from "./options.cp";
pub import { Vec2D, ByteCursor, ByteSink } from "./util.cp";
pub import {
    XZ_MAGIC,
    XZ_MAGIC_FOOTER,
    CheckMethod,
    StreamFlags,
    StreamHeader,
    crc32Checksum,
    crc64Checksum,
    sha256Checksum,
} from "./xz_format.cp";
pub import { LzAccumBuffer, LzCircularBuffer, LzBuffer } from "./lzbuffer.cp";
pub import { RangeDecoder, BitTree, LenDecoder } from "./decode_rangecoder.cp";
pub import {
    MAX_REQUIRED_INPUT,
    ProcessingMode,
    ProcessingStatus,
    LzmaProperties,
    LzmaParams,
    DecoderState,
    LzmaDecoder,
} from "./decode_lzma.cp";
pub import { Lzma2Decoder } from "./decode_lzma2.cp";
pub import { decodeXzStream, getMultibyte } from "./decode_xz.cp";
pub import { Stream } from "./decode_stream.cp";
pub import { RangeEncoder } from "./encode_rangecoder.cp";
pub import { LzmaEncoder, encodeLzma2Stream } from "./encode_lzma.cp";
pub import { encodeXzStream, encodeXzStreamWithCheck, writeMultibyte } from "./encode_xz.cp";

/// Decompress LZMA data with default `DecompressOptions`.
pub fn lzmaDecompress(allocator: std.mem.Allocator, input: []const u8) -> anyerror![]u8 {
    const opts = DecompressOptions.defaultValue();
    return lzmaDecompressWithOptions(allocator, input, &opts);
}

/// Decompress LZMA data with the provided `DecompressOptions`.
pub fn lzmaDecompressWithOptions(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: *const DecompressOptions,
) -> anyerror![]u8 {
    let cursor = ByteCursor.init(input);
    let sink = ByteSink.init(allocator);
    errdefer sink.deinit();

    const params = try LzmaParams.readHeader(&cursor, options);
    let decoder = try LzmaDecoder.new(allocator, params, options.memlimit);
    defer decoder.deinit();

    try decoder.decompress(&cursor, &sink);
    return sink.toOwnedSlice();
}

/// Compress data with LZMA and default `CompressOptions`.
pub fn lzmaCompress(allocator: std.mem.Allocator, input: []const u8) -> anyerror![]u8 {
    const opts = CompressOptions.defaultValue();
    return lzmaCompressWithOptions(allocator, input, &opts);
}

/// Compress data with LZMA and the provided `CompressOptions`.
pub fn lzmaCompressWithOptions(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: *const CompressOptions,
) -> anyerror![]u8 {
    let cursor = ByteCursor.init(input);
    let sink = ByteSink.init(allocator);
    errdefer sink.deinit();

    let encoder = try LzmaEncoder.fromStream(&sink, options);
    try encoder.process(&cursor);
    return sink.toOwnedSlice();
}

/// Decompress LZMA2 data.
pub fn lzma2Decompress(allocator: std.mem.Allocator, input: []const u8) -> anyerror![]u8 {
    let cursor = ByteCursor.init(input);
    let sink = ByteSink.init(allocator);
    errdefer sink.deinit();

    let decoder = try Lzma2Decoder.new(allocator);
    defer decoder.deinit();

    try decoder.decompress(&cursor, &sink);
    return sink.toOwnedSlice();
}

/// Compress data with LZMA2.
pub fn lzma2Compress(allocator: std.mem.Allocator, input: []const u8) -> anyerror![]u8 {
    let cursor = ByteCursor.init(input);
    let sink = ByteSink.init(allocator);
    errdefer sink.deinit();

    try encodeLzma2Stream(&cursor, &sink);
    return sink.toOwnedSlice();
}

/// Decompress XZ container data.
pub fn xzDecompress(allocator: std.mem.Allocator, input: []const u8) -> anyerror![]u8 {
    let cursor = ByteCursor.init(input);
    let sink = ByteSink.init(allocator);
    errdefer sink.deinit();

    try decodeXzStream(allocator, &cursor, &sink);
    return sink.toOwnedSlice();
}

/// Compress data into an XZ container (using `CheckMethod.None`, matching upstream default).
pub fn xzCompress(allocator: std.mem.Allocator, input: []const u8) -> anyerror![]u8 {
    let cursor = ByteCursor.init(input);
    let sink = ByteSink.init(allocator);
    errdefer sink.deinit();

    try encodeXzStream(&cursor, &sink);
    return sink.toOwnedSlice();
}

/// Compress data into an XZ container with an explicit `CheckMethod` (`None`, `Crc32`, `Crc64`, `Sha256`).
pub fn xzCompressWithCheck(
    allocator: std.mem.Allocator,
    input: []const u8,
    check_method: CheckMethod,
) -> anyerror![]u8 {
    let cursor = ByteCursor.init(input);
    let sink = ByteSink.init(allocator);
    errdefer sink.deinit();

    try encodeXzStreamWithCheck(&cursor, &sink, check_method);
    return sink.toOwnedSlice();
}
