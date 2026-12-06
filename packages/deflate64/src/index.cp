// Source: crates.io/deflate64@0.1.12 (https://github.com/anatawa12/deflate64-rs, MIT) | Upstream LOC: 2114 -> CP LOC: 2166 (102.5%)
//
// Deflate64 (PKWARE Enhanced Deflate, ZIP compression method 9) streaming decompressor
// based on .NET's `System.IO.Compression.DeflateManaged` implementation.
//
// Features:
// - Streaming `InflaterManaged` with 128 KiB sliding window (64 KiB back-reference distance, 65,538 max length)
// - Uncompressed (stored), static Huffman, and dynamic Huffman blocks
// - Fast inner decode loop + byte-by-byte streaming state machine fallback
// - Full checkpoint serialization (`checkpoint()`) and restoration (`restoreFromCheckpoint()`) with Fletcher-32
// - High-level `Deflate64Decoder` streaming reader and `decodeAll()` convenience helper

export {
    BlockType,
    blockTypeFromInt,
    blockTypeToU8,
    InflaterState,
    inflaterStateToU8,
    InternalStatus,
    U16Status,
    FastLoopResult,
    InflateResult,
    CheckpointStreamPositions,
    CheckpointData,
    arrayCopy,
    arrayCopy1,
} from "./types.cp";

export {
    BitsBuffer,
    InputBuffer,
} from "./input_buffer.cp";

export {
    WINDOW_SIZE,
    WINDOW_MASK,
    CHECKPOINT_HISTORY_MAX,
    CheckpointWindowSlices,
    OutputWindow,
} from "./output_window.cp";

export {
    SYMBOL_BITS,
    SYMBOL_MASK,
    MAX_CODE_LENGTHS,
    TABLE_BITS,
    TABLE_SIZE,
    TABLE_BITS_MASK,
    MAX_TREE_NODES,
    MAX_LITERAL_TREE_ELEMENTS,
    MAX_DIST_TREE_ELEMENTS,
    END_OF_BLOCK_CODE,
    NUMBER_OF_CODE_LENGTH_TREE_ELEMENTS,
    UnpackedEntry,
    packEntry,
    unpackEntry,
    bitReverse,
    getStaticLiteralTreeLength,
    getStaticDistanceTreeLength,
    HuffmanTree,
} from "./huffman_tree.cp";

export {
    EXTRA_LENGTH_BITS,
    LENGTH_BASE,
    DISTANCE_BASE_POSITION,
    CODE_ORDER,
    STATIC_DISTANCE_TREE_TABLE,
    TABLE_LOOKUP_LENGTH_MAX,
    TABLE_LOOKUP_DISTANCE_MAX,
    CHECKPOINT_HEADER_SIZE,
    CHECKPOINT_VERSION,
    fletcher32Checksum,
    InflaterManaged,
} from "./inflater_managed.cp";

export {
    Deflate64Error,
    DecodedBuffer,
    Deflate64Decoder,
    decodeAll,
} from "./stream.cp";
