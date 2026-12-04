// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// LZ4 Frame Format module (1:1 port of Rust `lz4_flex::frame`).
///
/// As defined in <https://github.com/lz4/lz4/blob/dev/doc/lz4_Frame_format.md>.
///
/// Re-exports `FrameEncoder`, `AutoFinishEncoder`, `FrameDecoder`, `FrameInfo`, `BlockSize`,
/// `BlockMode`, `BlockInfo`, `FrameError`, streaming `Read`/`Write`/`BufRead` traits, and
/// one-shot `compressFrame` / `decompressFrame` helpers.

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
} from "./error.cp";

export {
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
} from "./header.cp";

export {
    vecCopyOverwriting,
    FrameEncoder,
    AutoFinishEncoder,
    compressFrameWithInfo,
    compressFrame,
} from "./compress.cp";

export {
    vecResizeAndGetMut,
    ChecksumResult,
    DecompressFrameResult,
    FrameDecoder,
    decompressFrame,
} from "./decompress.cp";
