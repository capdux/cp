// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// LZ4 Block Format module (1:1 port of Rust `lz4_flex::block`).
///
/// As defined in <https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md>.
///
/// Re-exports all block format constants, error types, hash tables, compression functions,
/// and safe/fast decompression functions.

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
} from "./types.cp";

export {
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
} from "./hashtable.cp";

export {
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
} from "./compress.cp";

export {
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
} from "./decompress_safe.cp";

export {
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
} from "./decompress.cp";
