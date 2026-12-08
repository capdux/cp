// Source: npm/brotli@2.2.0 (https://github.com/devongovett/brotli.js, MIT) | Upstream LOC: 1869 -> CP LOC: 1685 (90.2%)
// Pure CP migration of devongovett/brotli.js@2.2.0 — RFC 7932 Brotli compressor & decompressor.
// Reuses RFC 7932 static dictionary & native encoder from cap:pack (`lib/pack/`).

export {
    BrotliJsError,
    BrotliInput,
    BrotliOutput,
    BrotliDynamicOutput,
} from "./streams.cp";

export {
    BROTLI_READ_SIZE,
    BROTLI_IBUF_SIZE,
    BROTLI_IBUF_MASK,
    BIT_MASK,
    BrotliBitReader,
    SliceBitReader,
} from "./bit_reader.cp";

export {
    PrefixCodeRange,
    prefixCodeRange,
    kBlockLengthPrefixCode,
    kInsertLengthPrefixCode,
    kCopyLengthPrefixCode,
    kInsertRangeLut,
    kCopyRangeLut,
} from "./prefix.cp";

export {
    HUFFMAN_MAX_TABLE_SIZE,
    HUFFMAN_MAX_CODE_LENGTH,
    HUFFMAN_TABLE_BITS,
    HuffmanCode,
    HuffmanTreeGroup,
    getNextKey,
    replicateValue,
    nextTableBitSize,
    buildHuffmanTable,
} from "./huffman.cp";

export {
    CONTEXT_LSB6,
    CONTEXT_MSB6,
    CONTEXT_UTF8,
    CONTEXT_SIGNED,
    ContextMode,
    kContextLookupOffsets,
    computeLiteralContext,
    computeDistanceContext,
    contextLookupTable,
} from "./context.cp";

export {
    MIN_DICTIONARY_WORD_LENGTH,
    MAX_DICTIONARY_WORD_LENGTH,
    NUM_TRANSFORMS,
    kIdentity,
    kUppercaseFirst,
    kUppercaseAll,
    Transform,
    kTransforms,
    toUpperCase,
    transformDictionaryWord,
    getDictionaryWord,
    dictionarySizeBits,
} from "./transform.cp";

export {
    MetaBlockHeader,
    decodeWindowBits,
    decodeVarLenUint8,
    decodeMetaBlockLength,
    readSymbol,
    readHuffmanCodeLengths,
    readHuffmanCode,
    readBlockLength,
    inverseMoveToFrontTransform,
    decodeContextMap,
    translateShortCodes,
    brotliDecompressedSize,
    decompress,
    brotliDecompressBuffer,
} from "./decode.cp";

export {
    CompressMode,
    CompressOptions,
    compressBound,
    compress,
    compressInto,
    compressUncompressed,
} from "./compress.cp";
