// Source: crates.io/deflate@1.0.0 (https://github.com/image-rs/deflate-rs, MIT/Apache-2.0) | Upstream LOC: 4533 -> CP LOC: 3725 (82.2%)
//
// Pure-CP RFC 1951 DEFLATE, RFC 1950 Zlib, and RFC 1952 Gzip encoder (`deflate` v1.0.0).
// Implements chained-hash LZ77 (greedy & lazy), PNG-oriented RLE, Huffman-only mode,
// length-limited canonical Huffman coding, Stored/Fixed/Dynamic optimal block selection,
// and streaming `DeflateEncoder`, `ZlibEncoder`, and `GzipEncoder`.

import { reverseBits, reverseBitsFast, LsbWriter } from "./bitstream.cp";
import {
    NoChecksum,
    Adler32Checksum,
    Crc32Checksum,
    CompressionLevel,
    getZlibHeader,
    isValidZlibHeader,
    getGzipHeader,
} from "./checksum.cp";
import {
    HIGH_MAX_HASH_CHECKS,
    HIGH_LAZY_IF_LESS_THAN,
    MAX_HASH_CHECKS,
    DEFAULT_MAX_HASH_CHECKS,
    DEFAULT_LAZY_IF_LESS_THAN,
    FAST_MAX_HASH_CHECKS,
    FAST_LAZY_IF_LESS_THAN,
    Compression,
    MatchingType,
    SpecialOptions,
    CompressionOptions,
    DEFAULT_OPTIONS,
} from "./compression_options.cp";
import {
    NUM_LENGTH_CODES,
    NUM_DISTANCE_CODES,
    NUM_LITERALS_AND_LENGTHS,
    MAX_CODE_LENGTH,
    MIN_MATCH,
    MAX_MATCH,
    MIN_DISTANCE,
    MAX_DISTANCE,
    END_OF_BLOCK_POSITION,
    LENGTH_BITS_START,
    LENGTH_EXTRA_BITS,
    LENGTH_BASE,
    DISTANCE_EXTRA_BITS,
    DISTANCE_BASE,
    fixedLitLenLengths,
    FIXED_CODE_LENGTHS_DISTANCE,
    numExtraBitsForLengthCode,
    numExtraBitsForDistanceCode,
    getLengthCode,
    getDistanceCode,
    HuffmanCode,
    LengthAndDistanceBits,
    createCodesInPlace,
    HuffmanTable,
} from "./huffman_table.cp";
import {
    MIN_NUM_LITERALS_AND_LENGTHS,
    MIN_NUM_DISTANCES,
    NUM_CODE_LENGTH_CODES,
    MAX_CODE_LENGTH_BITS,
    CODE_LENGTH_ORDER,
    BlockType,
    EncodedLength,
    removeTrailingZeroes,
    genHuffmanLengths,
    encodeLengths,
    DynamicBlockHeader,
    buildDynamicBlockHeader,
    calculatePayloadBits,
    selectBestBlockType,
} from "./huffman_lengths.cp";
import {
    StoredLength,
    LZType,
    LZValue,
    lit,
    ld,
    FrequencyType,
    MAX_BUFFER_LENGTH,
    BufferStatus,
    DynamicWriter,
} from "./lzvalue.cp";
import {
    WINDOW_SIZE,
    WINDOW_MASK,
    HASH_BYTES,
    BUFFER_SIZE,
    updateHash,
    hash3Bytes,
    ChainedHashTable,
    filledHashTable,
    InputBuffer,
} from "./chained_hash_table.cp";
import {
    MatchResult,
    getMatchLength,
    longestMatch,
    longestMatchFast,
    ProcessStatus,
    LZ77Result,
    processChunkGreedyRle,
    lz77CompressBlock,
} from "./lz77.cp";
import {
    STORED_FIRST_BYTE_FINAL,
    MAX_STORED_BLOCK_LENGTH,
    BType,
    Flush,
    EncoderState,
    writeStoredHeader,
    writeStoredBlock,
    compressDataStored,
    flushToBitstream,
    compressDataFixed,
    flushDynamicBlock,
    DeflateState,
} from "./compress.cp";
import {
    DeflateEncoder,
    ZlibEncoder,
    GzipEncoder,
} from "./writer.cp";
import {
    LsbReader,
    HuffmanDecoder,
    inflateBytes,
    inflateBytesZlib,
    inflateBytesGzip,
} from "./inflate.cp";
import {
    GZIP_FLAG_FTEXT,
    GZIP_FLAG_FHCRC,
    GZIP_FLAG_FEXTRA,
    GZIP_FLAG_FNAME,
    GZIP_FLAG_FCOMMENT,
    GzipHeader,
    ParsedGzipHeader,
    parseGzipHeader,
    deflateBytesGzipWithHeader,
} from "./gzip_header.cp";
import {
    DeflateStreamStats,
    validateKraftInequality,
    countActiveSymbols,
    maxBitLength,
    inspectDeflateStream,
    inspectZlibStream,
    inspectGzipStream,
} from "./stats.cp";
import {
    DeflateDecoder,
    ZlibDecoder,
    GzipDecoder,
    isGzipStream,
    isZlibStream,
    inflateBytesBounded,
    inflateBytesZlibBounded,
    inflateBytesGzipBounded,
} from "./decoder.cp";

const std = @import("std");

export {
    reverseBits,
    reverseBitsFast,
    LsbWriter,
    NoChecksum,
    Adler32Checksum,
    Crc32Checksum,
    CompressionLevel,
    getZlibHeader,
    isValidZlibHeader,
    getGzipHeader,
    HIGH_MAX_HASH_CHECKS,
    HIGH_LAZY_IF_LESS_THAN,
    MAX_HASH_CHECKS,
    DEFAULT_MAX_HASH_CHECKS,
    DEFAULT_LAZY_IF_LESS_THAN,
    FAST_MAX_HASH_CHECKS,
    FAST_LAZY_IF_LESS_THAN,
    Compression,
    MatchingType,
    SpecialOptions,
    CompressionOptions,
    DEFAULT_OPTIONS,
    NUM_LENGTH_CODES,
    NUM_DISTANCE_CODES,
    NUM_LITERALS_AND_LENGTHS,
    MAX_CODE_LENGTH,
    MIN_MATCH,
    MAX_MATCH,
    MIN_DISTANCE,
    MAX_DISTANCE,
    END_OF_BLOCK_POSITION,
    LENGTH_BITS_START,
    LENGTH_EXTRA_BITS,
    LENGTH_BASE,
    DISTANCE_EXTRA_BITS,
    DISTANCE_BASE,
    fixedLitLenLengths,
    FIXED_CODE_LENGTHS_DISTANCE,
    numExtraBitsForLengthCode,
    numExtraBitsForDistanceCode,
    getLengthCode,
    getDistanceCode,
    HuffmanCode,
    LengthAndDistanceBits,
    createCodesInPlace,
    HuffmanTable,
    MIN_NUM_LITERALS_AND_LENGTHS,
    MIN_NUM_DISTANCES,
    NUM_CODE_LENGTH_CODES,
    MAX_CODE_LENGTH_BITS,
    CODE_LENGTH_ORDER,
    BlockType,
    EncodedLength,
    removeTrailingZeroes,
    genHuffmanLengths,
    encodeLengths,
    DynamicBlockHeader,
    buildDynamicBlockHeader,
    calculatePayloadBits,
    selectBestBlockType,
    StoredLength,
    LZType,
    LZValue,
    lit,
    ld,
    FrequencyType,
    MAX_BUFFER_LENGTH,
    BufferStatus,
    DynamicWriter,
    WINDOW_SIZE,
    WINDOW_MASK,
    HASH_BYTES,
    BUFFER_SIZE,
    updateHash,
    hash3Bytes,
    ChainedHashTable,
    filledHashTable,
    InputBuffer,
    MatchResult,
    getMatchLength,
    longestMatch,
    longestMatchFast,
    ProcessStatus,
    LZ77Result,
    processChunkGreedyRle,
    lz77CompressBlock,
    STORED_FIRST_BYTE_FINAL,
    MAX_STORED_BLOCK_LENGTH,
    BType,
    Flush,
    EncoderState,
    writeStoredHeader,
    writeStoredBlock,
    compressDataStored,
    flushToBitstream,
    compressDataFixed,
    flushDynamicBlock,
    DeflateState,
    DeflateEncoder,
    ZlibEncoder,
    GzipEncoder,
    LsbReader,
    HuffmanDecoder,
    inflateBytes,
    inflateBytesZlib,
    inflateBytesGzip,
    GZIP_FLAG_FTEXT,
    GZIP_FLAG_FHCRC,
    GZIP_FLAG_FEXTRA,
    GZIP_FLAG_FNAME,
    GZIP_FLAG_FCOMMENT,
    GzipHeader,
    ParsedGzipHeader,
    parseGzipHeader,
    deflateBytesGzipWithHeader,
    DeflateStreamStats,
    validateKraftInequality,
    countActiveSymbols,
    maxBitLength,
    inspectDeflateStream,
    inspectZlibStream,
    inspectGzipStream,
    DeflateDecoder,
    ZlibDecoder,
    GzipDecoder,
    isGzipStream,
    isZlibStream,
    inflateBytesBounded,
    inflateBytesZlibBounded,
    inflateBytesGzipBounded,
};

/// Compress `input` into raw RFC 1951 DEFLATE bytes with custom `CompressionOptions` (`deflate_bytes_conf`).
pub fn deflateBytesConf(allocator: std.mem.Allocator, input: []const u8, options: CompressionOptions): ![]u8 {
    let enc = try DeflateEncoder.initWithOptions(allocator, options);
    defer enc.deinit();
    try enc.writeAll(input);
    return try enc.finish();
}

/// Compress `input` into raw RFC 1951 DEFLATE bytes with default options (`deflate_bytes`).
pub fn deflateBytes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    return try deflateBytesConf(allocator, input, CompressionOptions.default());
}

/// Compress `input` into RFC 1950 Zlib bytes with custom `CompressionOptions` (`deflate_bytes_zlib_conf`).
pub fn deflateBytesZlibConf(allocator: std.mem.Allocator, input: []const u8, options: CompressionOptions): ![]u8 {
    let enc = try ZlibEncoder.initWithOptions(allocator, options);
    defer enc.deinit();
    try enc.writeAll(input);
    return try enc.finish();
}

/// Compress `input` into RFC 1950 Zlib bytes with default options (`deflate_bytes_zlib`).
pub fn deflateBytesZlib(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    return try deflateBytesZlibConf(allocator, input, CompressionOptions.default());
}

/// Compress `input` into RFC 1952 Gzip bytes with custom `CompressionOptions` (`deflate_bytes_gzip_conf`).
pub fn deflateBytesGzipConf(allocator: std.mem.Allocator, input: []const u8, options: CompressionOptions): ![]u8 {
    let enc = try GzipEncoder.initWithOptions(allocator, options);
    defer enc.deinit();
    try enc.writeAll(input);
    return try enc.finish();
}

/// Compress `input` into RFC 1952 Gzip bytes with default options (`deflate_bytes_gzip`).
pub fn deflateBytesGzip(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    return try deflateBytesGzipConf(allocator, input, CompressionOptions.default());
}
