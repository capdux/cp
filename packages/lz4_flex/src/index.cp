// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// Pure CP, high-performance 1:1 port of Rust `lz4_flex` (v0.11 parity).
///
/// # Overview
///
/// This package provides two LZ4 format families:
/// 1. **LZ4 Frame Format** (`frame/`): `FrameEncoder`, `AutoFinishEncoder`, `FrameDecoder`,
///    `FrameInfo`, `BlockSize`, `BlockMode`, `compressFrame`, `decompressFrame` — streaming
///    compression/decompression with XXH32 header/block/content checksums, linked blocks,
///    skippable frames, and legacy 8 MiB frame decoding.
/// 2. **LZ4 Block Format** (`block/`): `compressInto`, `compressIntoWithDict`,
///    `compressIntoWithTable`, `compress`, `compressPrependSize`, `decompressInto`,
///    `decompressIntoWithDict`, `decompress`, `decompressSizePrepended`, `CompressTable`,
///    `HashTable4KU16`, `HashTable4K`, `HashTable8K`.
///
/// # Feature Flags
/// - `FEATURE_SAFE_ENCODE` (default: `true`)
/// - `FEATURE_SAFE_DECODE` (default: `true`)
/// - `FEATURE_FRAME` (default: `true`)
/// - `FEATURE_STD` (default: `true`)
/// - `FEATURE_ALLOC` (default: `true`)

import { readU32LE, writeU32LE } from "cap:bin";
import { compressInto } from "./block/compress.cp";
import { decompressInto } from "./block/decompress_safe.cp";

/// Compile-time feature flag mirroring Cargo `safe-encode`.
pub const FEATURE_SAFE_ENCODE: bool = true;

/// Compile-time feature flag mirroring Cargo `safe-decode`.
pub const FEATURE_SAFE_DECODE: bool = true;

/// Compile-time feature flag mirroring Cargo `frame`.
pub const FEATURE_FRAME: bool = true;

/// Compile-time feature flag mirroring Cargo `std`.
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag mirroring Cargo `alloc`.
pub const FEATURE_ALLOC: bool = true;

// ============================================================================
// Re-exports: Sink & FastCpy
// ============================================================================

export {
    sliceCopy,
    wildCopyFromSrc16,
    sliceCopyFast,
    copyWithin,
    copyWithinOverlapping,
    fillBytes,
} from "./fastcpy.cp";

export {
    Sink,
    SliceSink,
    PtrSink,
    vecSinkForCompression,
    vecSinkForDecompression,
} from "./sink.cp";

// ============================================================================
// Re-exports: Block Format (lz4_flex::block)
// ============================================================================

export {
    WINDOW_SIZE,
    MFLIMIT,
    LAST_LITERALS,
    END_OFFSET,
    LZ4_MIN_LENGTH,
    MAXD_LOG,
    MAX_DISTANCE,
    MATCH_LENGTH_MASK,
    MINMATCH,
    FASTLOOP_SAFE_DISTANCE,
    LZ4_64KLIMIT,
    Display,
    DecompressErrorKind,
    DecompressError,
    CompressError,
    CompressResult,
    DecompressResult,
    UncompressedSizeResult,
    uncompressedSize,
    HASHTABLE_SIZE_4K,
    HASHTABLE_BIT_SHIFT_4K,
    HASHTABLE_SIZE_8K,
    HASH_TABLE_BIT_SHIFT_8K,
    getBatch,
    getBatchArch,
    hash4,
    hash5,
    HashTable,
    HashTable4KU16,
    HashTable4K,
    HashTable8K,
    INCREASE_STEPSIZE_BITSHIFT,
    tokenFromLiteral,
    tokenFromLiteralAndMatchLength,
    countSameBytes,
    writeInteger,
    handleLastLiterals,
    backtrackMatch,
    getMaximumOutputSize,
    compressInternalU16,
    compressInternal4K,
    compressInternal8K,
    compressIntoSinkWithDict,
    compressInto,
    compressIntoWithDict,
    compress,
    compressPrependSize,
    compressWithDict,
    compressPrependSizeWithDict,
    CompressTableKind,
    CompressTable,
    compressIntoWithTable,
    FIT_TOKEN_MASK_LITERAL,
    FIT_TOKEN_MASK_MATCH,
    ReadIntResult,
    ReadOffsetResult,
    readInteger,
    readMatchOffset,
    doesTokenFit,
    copyFromDict,
    duplicateOverlappingSlice,
    duplicateSlice,
    decompressInternal,
    decompressInto,
    decompressIntoWithDict,
    DecompressVecResult,
    decompress,
    decompressSizePrepended,
    decompressWithDict,
    decompressSizePrependedWithDict,
    wildCopyMatch16,
    duplicateFast,
    copyFromDictFast,
    readIntegerFast,
    readMatchOffsetFast,
    decompressInternalFast,
    decompressIntoFast,
    decompressIntoWithDictFast,
    decompressFast,
    decompressSizePrependedFast,
    decompressWithDictFast,
    decompressSizePrependedWithDictFast,
} from "./block/mod.cp";

// ============================================================================
// Re-exports: Frame Format (lz4_flex::frame)
// ============================================================================

export {
    IoErrorKind,
    FrameErrorKind,
    FrameError,
    FrameUnitResult,
    FrameSizeResult,
    BufSliceResult,
    Read,
    BufRead,
    Write,
    SliceReader,
    SliceWriter,
    VecWriter,
    FLG_RESERVED_MASK,
    FLG_VERSION_MASK,
    FLG_SUPPORTED_VERSION_BITS,
    FLG_INDEPENDENT_BLOCKS,
    FLG_BLOCK_CHECKSUMS,
    FLG_CONTENT_SIZE,
    FLG_CONTENT_CHECKSUM,
    FLG_DICTIONARY_ID,
    BD_BLOCK_SIZE_MASK,
    BD_RESERVED_MASK,
    BD_BLOCK_SIZE_MASK_RSHIFT,
    BLOCK_UNCOMPRESSED_SIZE_BIT,
    LZ4F_MAGIC_NUMBER,
    LZ4F_LEGACY_MAGIC_NUMBER,
    LZ4F_SKIPPABLE_MAGIC_START,
    LZ4F_SKIPPABLE_MAGIC_END,
    MAGIC_NUMBER_SIZE,
    MIN_FRAME_INFO_SIZE,
    MAX_FRAME_INFO_SIZE,
    BLOCK_INFO_SIZE,
    BlockSize,
    BlockMode,
    FrameInfoResult,
    FrameInfo,
    BlockInfoKind,
    BlockInfoResult,
    BlockInfo,
    vecCopyOverwriting,
    FrameEncoder,
    AutoFinishEncoder,
    compressFrameWithInfo,
    compressFrame,
    vecResizeAndGetMut,
    ChecksumResult,
    DecompressFrameResult,
    FrameDecoder,
    decompressFrame,
} from "./frame/mod.cp";

// ============================================================================
// Thin Legacy Compatibility Wrappers (delegating to 1:1 block kernel)
// ============================================================================

/// Returns the worst-case LZ4 block compressed size in bytes (`input_len + input_len / 255 + 16`).
pub fn maxCompressedLen(input_len: usize): usize {
    return input_len + (input_len / 255) + 16;
}

/// Thin wrapper delegating to `block::compressInto`. Returns compressed length or `-1` on error.
pub fn compressBlock(src: []const u8, dst: []u8): i64 {
    if (src.len == 0) {
        return 0;
    }
    const res = compressInto(src, dst);
    return if (res.is_ok) @as(i64, @intCast(res.value)) else -1;
}

/// Thin wrapper delegating to `block::decompressInto`. Returns decoded length or `-1` on error.
pub fn decompressBlock(src: []const u8, dst: []u8): i64 {
    if (src.len == 0) {
        return 0;
    }
    const res = decompressInto(src, dst);
    return if (res.is_ok) @as(i64, @intCast(res.value)) else -1;
}

/// Thin wrapper prepending 4-byte LE uncompressed size and delegating to `compressBlock`.
pub fn compressWithSize(src: []const u8, dst: []u8): i64 {
    if (!writeU32LE(dst, 0, @as(u32, @truncate(src.len)))) {
        return -1;
    }
    const n = compressBlock(src, dst[4..dst.len]);
    return if (n < 0) -1 else (n + 4);
}

/// Thin wrapper reading 4-byte LE size prefix, delegating to `decompressBlock`, and verifying size.
pub fn decompressWithSize(src: []const u8, dst: []u8): i64 {
    const exp = readU32LE(src, 0) ?? return -1;
    const expected_len: usize = @as(usize, exp);
    if (expected_len > dst.len) {
        return -1;
    }
    if (expected_len == 0) {
        return if (src.len == 4) 0 else -1;
    }
    const n = decompressBlock(src[4..src.len], dst[0..expected_len]);
    return if (n == @as(i64, @intCast(expected_len))) n else -1;
}
