// Source: crates.io/libflate@2.3.2 (https://github.com/sile/libflate, MIT) | Upstream LOC: 4647 -> CP LOC: 4966 (106.9%)
//
// Pure-CP implementation of the DEFLATE algorithm (RFC 1951) and related formats
// ZLIB (RFC 1950) and GZIP (RFC 1952), including blocking and non-blocking decoders.
//
// Ported 1:1 from `crates.io/libflate@2.3.2` into pure CP:
// - `error.cp`:          `FlateErrorKind`, `FlateError`, `ReadResult`, `ByteReader`, `ByteWriter`
// - `finish.cp`:         `Finish`, `AutoFinishMode`, `CompleteResult`
// - `checksum.cp`:       `Adler32`, `Crc32`, `calcAdler32`, `calcCrc32`
// - `bit.cp`:            `BitWriter`, `BitReader`, `BitReaderState`, `ReadBitsResult`
// - `lz77.cp`:           `MAX_DISTANCE`, `MAX_WINDOW_SIZE`, `MAX_LENGTH`, `MIN_LENGTH`,
//                        `Lz77CompressionLevel`, `Lz77Code`, `Lz77EncoderMode`, `Lz77Encoder`, `Lz77Decoder`
// - `huffman.cp`:        `MAX_BITWIDTH`, `HuffmanCode`, `HuffmanDecoderBuilder`, `HuffmanDecoder`,
//                        `HuffmanEncoderBuilder`, `HuffmanEncoder`, `calcOptimalMaxBitwidth`,
//                        `calcLengthLimitedBitwidthes`
// - `deflate_symbol.cp`: `DeflateSymbol`, `SymbolEncoder`, `SymbolDecoder`,
//                        `fixedHuffmanBuild`, `fixedHuffmanLoad`, `dynamicHuffmanBuild`,
//                        `dynamicHuffmanSave`, `dynamicHuffmanLoad`
// - `deflate.cp`:        `DEFAULT_BLOCK_SIZE`, `MAX_NON_COMPRESSED_BLOCK_SIZE`, `MAX_INTERNAL_BUFFER`,
//                        `BlockType`, `DeflateEncodeOptions`, `DeflateEncoder`, `DeflateDecoder`,
//                        `deflateCompress`, `deflateCompressWithOptions`, `deflateDecompress`
// - `zlib.cp`:           `ZlibCompressionLevel`, `Lz77WindowSize`, `FlushMode`, `ZlibHeader`,
//                        `ZlibEncodeOptions`, `ZlibEncoder`, `ZlibDecoder`, `zlibCompress`, `zlibDecompress`
// - `gzip.cp`:           `GzipCompressionLevel`, `OsKind`, `Os`, `ExtraSubField`, `ExtraField`,
//                        `GzipHeader`, `GzipHeaderBuilder`, `GzipTrailer`, `GzipEncodeOptions`,
//                        `GzipEncoder`, `GzipDecoder`, `MultiDecoder`,
//                        `gzipCompress`, `gzipDecompress`, `gzipDecompressMulti`
// - `non_blocking.cp`:   `TransactionalBitReader`, `NonBlockingDeflateDecoder`,
//                        `NonBlockingZlibDecoder`, `NonBlockingGzipDecoder`

export {
    FlateErrorKind,
    FlateError,
    ReadResult,
    ByteReader,
    ByteWriter,
} from "./error.cp";

export {
    Finish,
    AutoFinishMode,
    CompleteResult,
} from "./finish.cp";

export {
    Adler32,
    Crc32,
    calcAdler32,
    calcCrc32,
} from "./checksum.cp";

export {
    BitWriter,
    BitReaderState,
    ReadBitsResult,
    BitReader,
} from "./bit.cp";

export {
    MAX_DISTANCE,
    MAX_WINDOW_SIZE,
    MAX_LENGTH,
    MIN_LENGTH,
    Lz77CompressionLevel,
    Lz77Code,
    Lz77EncoderMode,
    Lz77Encoder,
    Lz77Decoder,
} from "./lz77.cp";

export {
    MAX_BITWIDTH,
    HuffmanCode,
    HuffmanDecoderResult,
    HuffmanDecoderBuilder,
    DecodeSymbolResult,
    HuffmanDecoder,
    HuffmanEncoderResult,
    HuffmanEncoderBuilder,
    HuffmanEncoder,
    calcOptimalMaxBitwidth,
    calcLengthLimitedBitwidthes,
} from "./huffman.cp";

export {
    END_OF_BLOCK,
    MAX_DISTANCE_CODE_COUNT,
    BITWIDTH_CODE_ORDER,
    ExtraBits,
    DistanceBits,
    DeflateSymbol,
    SymbolEncoder,
    SymbolEncoderResult,
    SymbolDecoder,
    SymbolDecoderResult,
    fixedHuffmanBuild,
    fixedHuffmanLoad,
    dynamicHuffmanBuild,
    dynamicHuffmanSave,
    dynamicHuffmanLoad,
} from "./deflate_symbol.cp";

export {
    DEFAULT_BLOCK_SIZE,
    MAX_NON_COMPRESSED_BLOCK_SIZE,
    MAX_INTERNAL_BUFFER,
    BlockType,
    DeflateEncodeOptions,
    DeflateEncoder,
    DeflateDecoder,
    deflateCompress,
    deflateCompressWithOptions,
    deflateDecompress,
} from "./deflate.cp";

export {
    COMPRESSION_METHOD_DEFLATE,
    ZlibCompressionLevel,
    zlibLevelFromU2,
    zlibLevelAsU2,
    zlibLevelFromLz77,
    Lz77WindowSize,
    windowSizeFromU4,
    windowSizeAsU4,
    windowSizeFromU16,
    windowSizeToU16,
    FlushMode,
    ZlibHeaderResult,
    ZlibHeader,
    ZlibEncodeOptions,
    ZlibEncoder,
    ZlibDecoderResult,
    ZlibDecoder,
    zlibCompress,
    zlibDecompress,
} from "./zlib.cp";

export {
    GZIP_ID_0,
    GZIP_ID_1,
    GZIP_COMPRESSION_METHOD_DEFLATE,
    OS_FAT,
    OS_AMIGA,
    OS_VMS,
    OS_UNIX,
    OS_VM_CMS,
    OS_ATARI_TOS,
    OS_HPFS,
    OS_MACINTOSH,
    OS_Z_SYSTEM,
    OS_CPM,
    OS_TOPS20,
    OS_NTFS,
    OS_QDOS,
    OS_ACORN_RISCOS,
    OS_UNKNOWN,
    F_TEXT,
    F_HCRC,
    F_EXTRA,
    F_NAME,
    F_COMMENT,
    MAX_HEADER_STRING_LEN,
    GzipCompressionLevel,
    gzipLevelToU8,
    gzipLevelFromU8,
    gzipLevelFromLz77,
    OsKind,
    Os,
    ExtraSubField,
    ExtraField,
    GzipTrailer,
    GzipHeader,
    GzipHeaderBuilder,
    GzipEncodeOptions,
    GzipEncoder,
    GzipDecoderResult,
    GzipDecoder,
    MultiDecoderResult,
    MultiDecoder,
    gzipCompress,
    gzipDecompress,
    gzipDecompressMulti,
} from "./gzip.cp";

export {
    TransactionalBitReader,
    NonBlockingDeflateDecoder,
    NonBlockingZlibDecoder,
    NonBlockingGzipDecoder,
} from "./non_blocking.cp";
