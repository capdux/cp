// Source: crates.io/lzma-rust2@0.26.0 (https://github.com/hasenbanck/lzma-rust2/, Apache-2.0) | Upstream LOC: 19848 -> CP LOC: 18719 (94.3%)
//
// Pure-CP LZMA, LZMA2, MicroLZMA, LZIP, XZ, Delta, BCJ (8 architectures), and BCJ2
// compression and decompression library. 1:1 port of crates.io/lzma-rust2@0.26.0.

export {
    LzmaErrorKind,
    LzmaErrorSet,
    LzmaError,
} from "./error.cp";

export {
    STATES,
    LIT_STATES,
    POS_STATES_MAX,
    MATCH_LEN_MIN,
    MATCH_LEN_MAX,
    DIST_STATES,
    DIST_SLOTS,
    DIST_MODEL_START,
    DIST_MODEL_END,
    FULL_DISTANCES,
    ALIGN_BITS,
    ALIGN_SIZE,
    ALIGN_MASK,
    REPS,
    LC_MAX,
    LP_MAX,
    PB_MAX,
    LC_LP_MAX,
    DICT_SIZE_MIN,
    DICT_SIZE_MAX,
    DEFAULT_DICT_SIZE,
    LZMA2_UNCOMPRESSED_MAX,
    LZMA2_COMPRESSED_MAX,
    BIT_MODEL_TOTAL_BITS,
    BIT_MODEL_TOTAL,
    PROB_INIT,
    MOVE_BITS,
    State,
    getDistState,
    LzmaProps,
    decodeLzma2DictSize,
    encodeLzma2DictSize,
    initProbs,
} from "./state.cp";

export {
    CheckType,
    CRC32_TABLE,
    CRC64_TABLE,
    Crc32Hasher,
    crc32,
    Crc64Hasher,
    crc64,
    ChecksumState,
} from "./crc.cp";

export {
    SHIFT_BITS,
    TOP_MASK,
    BIT_PRICE_SHIFT_BITS,
    MOVE_REDUCING_BITS,
    PRICES,
    getBitPrice,
    getBitTreePrice,
    getReverseBitTreePrice,
    getDirectBitsPrice,
    RangeDecoder,
    RangeEncoder,
} from "./range_coder.cp";

export {
    LzDecoder,
    LzWindowStats,
    normalizeDictSize,
    validateDictSize,
} from "./lz_decoder.cp";

export {
    LengthDecoder,
    LiteralDecoder,
    LzmaDecoder,
    LzmaHeader,
    LzmaReader,
    decodeLzmaAlloc,
    decodeLzmaMemLimitAlloc,
    decodeLzmaRawAlloc,
    decodeLzmaWithPropsAlloc,
    lzmaGetMemoryUsage,
} from "./lzma_decoder.cp";

export {
    Lzma2ChunkType,
    Lzma2ChunkHeader,
    Lzma2Decoder,
    Lzma2Reader,
    Lzma2ReaderMt,
    decodeLzma2Alloc,
    decodeLzma2WithDictAlloc,
    decodeLzma2MtAlloc,
} from "./lzma2_decoder.cp";

export {
    MatchFinderMode,
    Matches,
    Hash234,
    Hc4MatchFinder,
    Bt4MatchFinder,
    LzEncoder,
} from "./lz_encoder.cp";

export {
    EncodeMode,
    LzmaOptions,
    LzmaEncoder,
    LzmaWriter,
    encodeLzmaAlloc,
    encodeLzmaRawAlloc,
} from "./lzma_encoder.cp";

export {
    Lzma2Options,
    Lzma2Writer,
    Lzma2WriterMt,
    MicroLzmaResult,
    MicroLzmaEncoder,
    encodeLzma2Alloc,
    encodeLzma2MtAlloc,
    encodeMicroLzmaAlloc,
} from "./lzma2_encoder.cp";

export {
    DeltaCoder,
    DeltaReader,
    DeltaWriter,
    deltaEncodeInPlace,
    deltaDecodeInPlace,
    deltaEncodeAlloc,
    deltaDecodeAlloc,
} from "./filter_delta.cp";

export {
    BcjKind,
    BcjFilter,
    BcjReader,
    BcjWriter,
    bcjX86Code,
    bcjArmCode,
    bcjArmThumbCode,
    bcjArm64Code,
    bcjIa64Code,
    bcjPpcCode,
    bcjSparcCode,
    bcjRiscVCode,
    bcjEncodeAlloc,
    bcjDecodeAlloc,
} from "./filter_bcj.cp";

export {
    Bcj2Options,
    Bcj2Streams,
    Bcj2RangeDecoder,
    Bcj2RangeEncoder,
    Bcj2Decoder,
    Bcj2Encoder,
    bcj2EncodeAlloc,
    bcj2DecodeAlloc,
} from "./filter_bcj2.cp";

export {
    WorkPoolConfig,
    WorkState,
    WorkQueue,
    WorkPool,
} from "./work_pool.cp";

export {
    LZIP_MAGIC,
    LZIP_VERSION,
    LzipHeader,
    LzipTrailer,
    LzipMemberInfo,
    LzipOptions,
    LzipReader,
    LzipReaderMt,
    LzipWriter,
    LzipWriterMt,
    encodeLzipAlloc,
    decodeLzipAlloc,
    verifyLzipIntegrity,
} from "./lzip.cp";

export {
    XZ_HEADER_MAGIC,
    XZ_FOOTER_MAGIC,
    encodeVli,
    decodeVli,
    vliSize,
    StreamFlags,
    FilterId,
    FilterConfig,
    BlockHeader,
    IndexRecord,
    XzIndex,
    XzOptions,
    XzReader,
    XzReaderMt,
    XzWriter,
    XzWriterMt,
    encodeXzAlloc,
    decodeXzAlloc,
    verifyXzIntegrity,
} from "./xz.cp";
