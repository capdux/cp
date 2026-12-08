// Source: crates.io/ruzstd@0.9.1 (https://github.com/KillingSpark/zstd-rs, MIT) | Upstream LOC: 10155 -> CP LOC: 8169 (80.4%)
// Pure CP implementation of Zstandard (RFC 8878) compression and decompression.
// Port of crates.io/ruzstd@0.9.1.

const std = @import("std");

export {
    FrameHeaderError,
    BlockHeaderError,
    FseTableError,
    HuffmanTableError,
    LiteralsSectionError,
    SequencesSectionError,
    DictionaryError,
    FrameDecoderError,
    BitIoError,
    CompressionError,
    ZstdErrorDomain,
    ZstdDiagnostic,
} from "./errors.cp";

export {
    BitReader,
    BitReaderReversed,
    BitWriter,
    ByteCursor,
    highBit32,
    highBit64,
} from "./bit_io.cp";

export {
    ZSTD_MAGIC_NUMBER,
    SKIPPABLE_MAGIC_LOW,
    SKIPPABLE_MAGIC_HIGH,
    DICT_MAGIC_NUMBER,
    MAX_BLOCK_SIZE,
    MAX_WINDOW_SIZE,
    BlockType,
    BlockHeader,
    LiteralsBlockType,
    LiteralsSectionHeader,
    SymbolCompressionMode,
    SequencesHeader,
    Sequence,
    LL_BASELINES,
    LL_EXTRA_BITS,
    ML_BASELINES,
    ML_EXTRA_BITS,
    llToCode,
    mlToCode,
    ofToCode,
} from "./blocks.cp";

export {
    FSE_MAX_ACCURACY_LOG,
    FSE_LL_MAX_ACCURACY_LOG,
    FSE_ML_MAX_ACCURACY_LOG,
    FSE_OF_MAX_ACCURACY_LOG,
    FSE_HUF_MAX_ACCURACY_LOG,
    PREDEFINED_LL_DIST,
    PREDEFINED_LL_ACCURACY_LOG,
    PREDEFINED_ML_DIST,
    PREDEFINED_ML_ACCURACY_LOG,
    PREDEFINED_OF_DIST,
    PREDEFINED_OF_ACCURACY_LOG,
    FseDecodeEntry,
    FseTable,
    FseDecoder,
    FseSymbolTransform,
    FseEncodeTable,
    normalizeCounts,
} from "./fse.cp";

export {
    HUFFMAN_MAX_BITS,
    HUFFMAN_MAX_SYMBOLS,
    HuffmanDecodeEntry,
    HuffmanTable,
    HuffmanCode,
    HuffmanEncodeTable,
} from "./huff0.cp";

export {
    RingBuffer,
    DecodeBuffer,
    DecoderScratch,
} from "./ringbuffer.cp";

export {
    ZstdDictionary,
    FrequencyTable,
    ReservoirSampler,
    trainRawDictionary,
} from "./dictionary.cp";

export {
    FrameHeader,
    isZstdFrame,
    isSkippableFrame,
    decodeLiteralsSection,
    decodeSequencesSection,
    executeSequences,
    FrameDecoder,
    StreamingDecoder,
    decompressToVec,
    decompressWithDict,
} from "./decoder.cp";

export {
    CompressionLevel,
    writeFrameHeader,
    BlockMatchResult,
    generateMatches,
    FrameCompressor,
    compressToVec,
    writeSkippableFrame,
} from "./encoder.cp";

export {
    writeNCount,
    FseValidationReport,
    validateFseTable,
    SymbolHistogram,
} from "./fse_ncount.cp";

export {
    HuffmanBuildResult,
    buildHuffmanWeightsFromData,
    encodeFourStreamsHuff0,
    compressLiteralsSection,
} from "./huff0_tree.cp";

export {
    MatchStats,
    MatchFinderConfig,
    MatchCandidate,
    HashChainMatchFinder,
} from "./match_finder.cp";

export {
    StreamingCompressor,
    SEEKABLE_SKIPPABLE_MAGIC,
    SEEKABLE_FOOTER_MAGIC,
    SeekableEntry,
    SeekableFrameIndex,
    FrameInspection,
    inspectFrame,
    decompressBounded,
} from "./streaming_io.cp";

export {
    CoverParams,
    ScoredSegment,
    trainCoverContent,
    buildFormattedDictionary,
} from "./dict_cover.cp";

export {
    PreparedFseStream,
    AdaptiveBlockStats,
    encodeSequencesAdaptive,
    compressAdaptive,
} from "./custom_fse_enc.cp";

export {
    DictCompressor,
    compressWithDict,
} from "./dict_compressor.cp";

export {
    SeekableArchiveWriter,
    SeekableArchiveReader,
} from "./seekable_archive.cp";

export {
    SliceReader,
    SliceWriter,
    LimitedReader,
    CountingWriter,
    CompressionMetrics,
    describeFrameHeaderError,
    describeBlockHeaderError,
    describeFseTableError,
    describeHuffmanTableError,
    describeLiteralsError,
    describeSequencesError,
    describeDictionaryError,
    describeFrameDecoderError,
    describeBitIoError,
    describeCompressionError,
} from "./io_adapters.cp";

export {
    PriceModel,
    OptimalConfig,
    DpState,
    OptMatch,
    OptimalParser,
} from "./optimal_parser.cp";

export {
    BlockTrace,
    VerificationReport,
    verifyZstdStream,
} from "./frame_verifier.cp";

export {
    CircularWindowBuffer,
    BlockDecodingStrategyKind,
    BlockDecodingStrategy,
    IncrementalBlockDecoder,
} from "./chunked_ring.cp";

export {
    writeFseCompressedHuffWeights,
    TreelessLiteralsEncoder,
} from "./fse_huff_weights.cp";

export {
    decodeWindowDescriptor,
    encodeWindowDescriptorExact,
    FrameHeaderBuilder,
    FrameSpan,
    ZstdStreamSplitter,
    estimateDecompressedSize,
    FrameCounts,
    countFrames,
    SequenceSummary,
    summarizeSequences,
} from "./zstd_format_utils.cp";

export {
    CompressionProfileKind,
    CompressionProfile,
    PipelineStats,
    PipelineResult,
    PipelineCompressor,
    compressWithProfile,
} from "./compress_pipeline.cp";

import { CompressionLevel, compressToVec } from "./encoder.cp";
import { decompressToVec } from "./decoder.cp";

/// Convenience: compress `input` with default compression level.
pub fn compress(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return try compressToVec(alloc, input, CompressionLevel.default_level);
}

/// Convenience: decompress Zstandard frame(s) into an owned byte slice.
pub fn decompress(alloc: std.mem.Allocator, compressed: []const u8): ![]u8 {
    return try decompressToVec(alloc, compressed);
}
