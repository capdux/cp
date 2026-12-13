// Type definitions for CP

export enum LzmaErrorKind {
    Ok = 0,
    InvalidInput = 1,
    InvalidData = 2,
    CorruptInput = 3,
    UnexpectedEof = 4,
    UnsupportedProperties = 5,
    UnsupportedFilter = 6,
    UnsupportedCheck = 7,
    ChecksumMismatch = 8,
    DictSizeTooSmall = 9,
    DictSizeTooLarge = 10,
    RangeCoderError = 11,
    InvalidHeader = 12,
    InvalidFooter = 13,
    InvalidIndex = 14,
    BufferTooSmall = 15,
    OutOfMemory = 16
}

export class LzmaError {
    kind: LzmaErrorKind,
    detail: &[]u8,
    fn ok(): LzmaError;
    fn init(kind: LzmaErrorKind, detail: &[]u8): LzmaError;
    fn isOk(): bool;
    fn message(): &[]u8;
    fn toErrorSet(): LzmaErrorSet;
}

export { LzmaErrorKind, LzmaErrorSet, LzmaError };
export class State {
    state: u8,
    fn init(): State;
    fn fromU8(s: u8): State;
    fn reset(_: auto);
    fn get(): usize;
    fn updateLiteral(_: auto);
    fn updateMatch(_: auto);
    fn updateLongRep(_: auto);
    fn updateShortRep(_: auto);
    fn isLiteral(): bool;
}

export fn getDistState(len: usize): usize;
export class LzmaProps {
    lc: u32,
    lp: u32,
    pb: u32,
    fn fromByte(prop: u8): !LzmaProps;
    fn toByte(): !u8;
}

export fn decodeLzma2DictSize(prop: u8): !u32;
export fn encodeLzma2DictSize(dict_size: u32): u8;
export fn initProbs(probs: []u16);
export { STATES, LIT_STATES, POS_STATES_MAX, MATCH_LEN_MIN, MATCH_LEN_MAX, DIST_STATES, DIST_SLOTS, DIST_MODEL_START, DIST_MODEL_END, FULL_DISTANCES, ALIGN_BITS, ALIGN_SIZE, ALIGN_MASK, REPS, LC_MAX, LP_MAX, PB_MAX, LC_LP_MAX, DICT_SIZE_MIN, DICT_SIZE_MAX, DEFAULT_DICT_SIZE, LZMA2_UNCOMPRESSED_MAX, LZMA2_COMPRESSED_MAX, BIT_MODEL_TOTAL_BITS, BIT_MODEL_TOTAL, PROB_INIT, MOVE_BITS, State, getDistState, LzmaProps, decodeLzma2DictSize, encodeLzma2DictSize, initProbs };
export enum CheckType {
    None = 0,
    Crc32 = 1,
    Crc64 = 4,
    Sha256 = 10
}

export class Crc32Hasher {
    state: u32,
    fn init(): Crc32Hasher;
    fn update(_: auto, data: &[]u8);
    fn finalize(): u32;
    fn reset(_: auto);
}

export fn crc32(data: &[]u8): u32;
export class Crc64Hasher {
    state: u64,
    fn init(): Crc64Hasher;
    fn update(_: auto, data: &[]u8);
    fn finalize(): u64;
    fn reset(_: auto);
}

export fn crc64(data: &[]u8): u64;
export class ChecksumState {
    check_type: CheckType,
    crc32_state: Crc32Hasher,
    crc64_state: Crc64Hasher,
    sha256_state: std.crypto.hash.sha2.Sha256,
    fn init(check_type: CheckType): ChecksumState;
    fn update(_: auto, data: &[]u8);
    fn finalize(_: auto, out: &mut [32]u8): usize;
}

export { CheckType, CRC32_TABLE, CRC64_TABLE, Crc32Hasher, crc32, Crc64Hasher, crc64, ChecksumState };
export fn getBitPrice(prob: u16, bit: u32): u32;
export fn getBitTreePrice(probs: &[]u16, symbol: u32): u32;
export fn getReverseBitTreePrice(probs: &[]u16, symbol: u32): u32;
export fn getDirectBitsPrice(count: u32): u32;
export class RangeDecoder {
    buf: &[]u8,
    pos: usize,
    end: usize,
    range: u32,
    code: u32,
    fn init(input: &[]u8): !RangeDecoder;
    fn initRaw(input: &[]u8, first_byte: u8): !RangeDecoder;
    fn isFinishedOk(): bool;
    fn isInBufferOk(): bool;
    fn remaining(): usize;
    fn normalize(_: auto): !void;
    fn decodeBit(_: auto, prob: &mut u16): !u32;
    fn decodeBitTree(_: auto, probs: []u16): !u32;
    fn decodeReverseBitTree(_: auto, probs: []u16): !u32;
    fn decodeDirectBits(_: auto, count: u32): !u32;
}

export class RangeEncoder {
    allocator: std.mem.Allocator,
    out: std.ArrayList(u8),
    low: u64,
    range: u32,
    cache_size: u64,
    cache: u8,
    fn init(allocator: std.mem.Allocator): RangeEncoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn pendingSize(): usize;
    fn shiftLow(_: auto): !void;
    fn encodeBit(_: auto, prob: &mut u16, bit: u32): !void;
    fn encodeBitTree(_: auto, probs: []u16, symbol: u32): !void;
    fn encodeReverseBitTree(_: auto, probs: []u16, symbol: u32): !void;
    fn encodeDirectBits(_: auto, value: u32, count: u32): !void;
    fn finish(_: auto): !void;
    fn bytes(): &[]u8;
}

export { SHIFT_BITS, TOP_MASK, BIT_PRICE_SHIFT_BITS, MOVE_REDUCING_BITS, PRICES, getBitPrice, getBitTreePrice, getReverseBitTreePrice, getDirectBitsPrice, RangeDecoder, RangeEncoder };
export fn normalizeDictSize(dict_size: u32): !u32;
export fn validateDictSize(dict_size: u32): !void;
export class LzWindowStats {
    buf_size: usize,
    allocated_len: usize,
    start: usize,
    pos: usize,
    full: usize,
    limit: usize,
    pending_len: usize,
    pending_dist: usize,
    unflushed_bytes: usize,
    available_space: usize,
    total_written: u64,
    total_flushed: u64,
    wrap_count: u64,
    has_wrapped: bool,
}

export class LzDecoder {
    allocator: std.mem.Allocator,
    buf: []u8,
    buf_size: usize,
    start: usize,
    pos: usize,
    full: usize,
    limit: usize,
    pending_len: usize,
    pending_dist: usize,
    allocated: bool,
    spec_end: usize?,
    total_written: u64,
    total_flushed: u64,
    wrap_count: u64,
    fn init(allocator: std.mem.Allocator, dict_size: usize, preset_dict: (&[]u8)?): !LzDecoder;
    fn initEmpty(allocator: std.mem.Allocator, dict_size: usize): !LzDecoder;
    fn deinit(_: auto);
    fn ensureCapacity(_: auto): !void;
    fn growTo(_: auto, len: usize): !void;
    fn growSlow(_: auto, len: usize): !void;
    fn setPresetDict(_: auto, preset: &[]u8): !void;
    fn reset(_: auto);
    fn resetZeroed(_: auto);
    fn setLimit(_: auto, out_max: usize): !void;
    fn setLimitClamped(_: auto, out_max: usize, max_cap: usize): !void;
    fn hasSpace(): bool;
    fn hasPending(): bool;
    fn hasOutput(): bool;
    fn isFull(): bool;
    fn hasWrapped(): bool;
    fn getPos(): usize;
    fn getStart(): usize;
    fn getFull(): usize;
    fn getLimit(): usize;
    fn getDictSize(): usize;
    fn getAllocatedLen(): usize;
    fn getPendingLen(): usize;
    fn getPendingDist(): usize;
    fn availableSpace(): usize;
    fn spaceUntilLimit(): usize;
    fn unflushedCount(): usize;
    fn stats(): LzWindowStats;
    fn ringOffset(dist: usize): usize?;
    fn getByte(dist: usize): u8;
    fn getByteChecked(dist: usize): !u8;
    fn peekLastByte(): u8;
    fn putByte(_: auto, b: u8);
    fn putByteChecked(_: auto, b: u8): !void;
    fn putSlice(_: auto, data: &[]u8): !usize;
    fn repeat(_: auto, dist: usize, len: usize): !void;
    fn repeatPending(_: auto): !void;
    fn copyUncompressed(_: auto, src: &[]u8, len: usize): !usize;
    fn copyUncompressedSlice(_: auto, data: &[]u8): !usize;
    fn copyUncompressedPartial(_: auto, data: &[]u8): !LzCopyResult;
    fn beginSpeculation(_: auto, max_output: usize): !LzSpeculation;
    fn commitSpeculation(_: auto, spec: &mut LzSpeculation);
    fn rollbackSpeculation(_: auto, spec: &mut LzSpeculation);
    fn flush(_: auto, out: []u8, out_off: usize): !usize;
    fn flushPartial(_: auto, out: []u8): usize;
    fn flushToList(_: auto, list: &mut std.ArrayList(u8), list_alloc: std.mem.Allocator): !usize;
    fn flushToListLimit(_: auto, list: &mut std.ArrayList(u8), list_alloc: std.mem.Allocator, max_bytes: usize): !usize;
    fn flushAllAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn discardOutput(_: auto): usize;
    fn readHistory(dist: usize, out: []u8): usize;
    fn copyHistoryAlloc(allocator: std.mem.Allocator, max_bytes: usize): ![]u8;
    fn compareHistory(dist: usize, expected: &[]u8): LzHistoryMatch;
    fn commonPrefixLen(dist_a: usize, dist_b: usize, max_len: usize): usize;
    fn findLastByte(needle_byte: u8, max_search: usize): usize?;
}

export { LZ_MIN_GROWTH, LZ_DEFAULT_DRAIN_MAX, LZ_SPEC_OUTPUT_MAX, LZ_MAX_ALLOC_SIZE, normalizeDictSize, validateDictSize, estimateDictMemoryKb, computeEffectiveDictSize, LzSpeculation, LzWindowStats, LzCopyResult, LzHistoryMatch, LzDecoder, LzHistoryReader };
export fn lzmaGetMemoryUsage(dict_size: u32, lc: u32, lp: u32): !u32;
export class LengthDecoder {
    choice: [2]u16,
    low: [POS_STATES_MAX][LOW_SYMBOLS]u16,
    mid: [POS_STATES_MAX][MID_SYMBOLS]u16,
    high: [HIGH_SYMBOLS]u16,
    fn init(): LengthDecoder;
    fn reset(_: auto);
    fn clone(): LengthDecoder;
    fn decode(_: auto, pos_state: usize, rc: &mut RangeDecoder): !u32;
}

export class LiteralDecoder {
    allocator: std.mem.Allocator,
    lc: u32,
    lp: u32,
    literal_pos_mask: u32,
    sub_decoders: []LiteralSubdecoder,
    fn init(allocator: std.mem.Allocator, lc: u32, lp: u32): !LiteralDecoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn tryClone(allocator: std.mem.Allocator): !LiteralDecoder;
    fn subDecoderCount(): usize;
    fn getSubCoderIndex(prev_byte: u32, pos: u32): usize;
    fn decode(_: auto, state: &mut State, rep0: u32, lz: &mut LzDecoder, rc: &mut RangeDecoder): !void;
}

export class LzmaDecoder {
    allocator: std.mem.Allocator,
    lc: u32,
    lp: u32,
    pb: u32,
    pos_mask: u32,
    reps: [REPS]u32,
    state: State,
    is_match: [STATES][POS_STATES_MAX]u16,
    is_rep: [STATES]u16,
    is_rep0: [STATES]u16,
    is_rep1: [STATES]u16,
    is_rep2: [STATES]u16,
    is_rep0_long: [STATES][POS_STATES_MAX]u16,
    dist_slots: [DIST_STATES][DIST_SLOTS]u16,
    dist_special: [DIST_SPECIAL_LEN]u16,
    dist_align: [ALIGN_SIZE]u16,
    literal_decoder: LiteralDecoder,
    match_len_decoder: LengthDecoder,
    rep_len_decoder: LengthDecoder,
    symbols_decoded: u64,
    literals_decoded: u64,
    matches_decoded: u64,
    short_reps_decoded: u64,
    long_reps_decoded: u64,
    fn init(allocator: std.mem.Allocator, lc: u32, lp: u32, pb: u32): !LzmaDecoder;
    fn initFromProps(allocator: std.mem.Allocator, props: LzmaProps): !LzmaDecoder;
    fn initFromPropsByte(allocator: std.mem.Allocator, props_byte: u8): !LzmaDecoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn tryClone(allocator: std.mem.Allocator): !LzmaDecoder;
    fn endMarkerDetected(): bool;
    fn stats(): LzmaDecoderStats;
    fn getDistSpecial(_: auto, i: usize): []u16;
    fn decode(_: auto, lz: &mut LzDecoder, rc: &mut RangeDecoder): !void;
    fn decodeStep(_: auto, lz: &mut LzDecoder, rc: &mut RangeDecoder): !bool;
    fn decodeMatch(_: auto, pos_state: usize, rc: &mut RangeDecoder): !u32;
    fn decodeRepMatch(_: auto, pos_state: usize, rc: &mut RangeDecoder): !u32;
}

export class LzmaHeader {
    props_byte: u8,
    props: LzmaProps,
    dict_size: u32,
    uncompressed_size: u64,
    fn parse(input: &[]u8): !LzmaHeader;
    fn init(lc: u32, lp: u32, pb: u32, dict_size: u32, uncompressed_size: u64): !LzmaHeader;
    fn encode(out: &mut [LZMA_HEADER_SIZE]u8);
    fn isSizeUnknown(): bool;
    fn knownSize(): u64?;
    fn memoryUsageKb(): !u32;
    fn effectiveDictSize(preset_len: usize): !u32;
    fn validate(mem_limit_kb: u32): !void;
}

export class LzmaReader {
    allocator: std.mem.Allocator,
    lz: LzDecoder,
    rc: RangeDecoder,
    lzma: LzmaDecoder,
    parsed_header: LzmaHeader?,
    header_bytes: usize,
    end_reached: bool,
    relaxed_end_cond: bool,
    defer_errors: bool,
    has_deferred_error: bool,
    deferred_error: anyerror,
    remaining_size: u64,
    total_out: u64,
    fn init(allocator: std.mem.Allocator, input: &[]u8, uncomp_size: u64, lc: u32, lp: u32, pb: u32, dict_size: u32, preset_dict: (&[]u8)?): !LzmaReader;
    fn initWithProps(allocator: std.mem.Allocator, input: &[]u8, uncomp_size: u64, props_byte: u8, dict_size: u32, preset_dict: (&[]u8)?): !LzmaReader;
    fn initMemLimit(allocator: std.mem.Allocator, input: &[]u8, mem_limit_kb: u32, preset_dict: (&[]u8)?): !LzmaReader;
    fn initWithOptions(allocator: std.mem.Allocator, input: &[]u8, opts: LzmaReaderOptions): !LzmaReader;
    fn deinit(_: auto);
    fn setRelaxedEndCondition(_: auto, relaxed: bool);
    fn setDeferErrors(_: auto, defer_err: bool);
    fn isEndReached(): bool;
    fn remainingUncompressed(): u64;
    fn totalIn(): u64;
    fn totalOut(): u64;
    fn unusedInput(): &[]u8;
    fn header(): LzmaHeader?;
    fn stats(): LzmaReaderStats;
    fn validateEndCondition(_: auto): !void;
    fn read(_: auto, buf: []u8): !usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn readToList(_: auto, list: &mut std.ArrayList(u8), list_alloc: std.mem.Allocator): !usize;
    fn readToEndAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export fn decodeLzmaAlloc(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn decodeLzmaMemLimitAlloc(allocator: std.mem.Allocator, input: &[]u8, mem_limit_kb: u32, preset_dict: (&[]u8)?): ![]u8;
export fn decodeLzmaRawAlloc(allocator: std.mem.Allocator, input: &[]u8, uncomp_size: u64, lc: u32, lp: u32, pb: u32, dict_size: u32, preset_dict: (&[]u8)?): ![]u8;
export fn decodeLzmaWithPropsAlloc(allocator: std.mem.Allocator, input: &[]u8, uncomp_size: u64, props_byte: u8, dict_size: u32, preset_dict: (&[]u8)?): ![]u8;
export { LOW_SYMBOLS, MID_SYMBOLS, HIGH_SYMBOLS, LZMA_HEADER_SIZE, LZMA_END_MARKER_DIST, LZMA_UNKNOWN_SIZE, LZMA_PROPS_BYTE_MAX, RC_INIT_SIZE, IN_REQUIRED, CARRY_CAP, DRAIN_SIZE_MAX, PASS_OUTPUT_MAX, DIST_SPECIAL_LEN, DIST_SPECIAL_INDEX, DIST_SPECIAL_END, lzmaProbabilityModelSize, lzmaGetMemoryUsage, lzmaGetMemoryUsageByProps, lzmaSpeculationMemoryUsage, decodeLzma1PropsByte, encodeLzma1PropsByte, LengthDecoder, LiteralSubdecoder, LiteralDecoder, LzmaDecoderStats, LzmaDecoder, LzmaHeader, LzmaReaderOptions, LzmaReaderStats, LzmaReader, LzmaAction, LzmaStatus, LzmaStreamResult, LzmaStreamPhase, LzmaStream, decodeLzmaAlloc, decodeLzmaMemLimitAlloc, decodeLzmaRawAlloc, decodeLzmaWithPropsAlloc, decodeLzmaIntoSlice };
export enum Lzma2ChunkType {
    End = 0,
    UncompressedResetDict = 1,
    Uncompressed = 2,
    Lzma = 3,
    LzmaResetState = 4,
    LzmaResetStateProps = 5,
    LzmaResetAll = 6
}

export class Lzma2ChunkHeader {
    control: u8,
    chunk_type: Lzma2ChunkType,
    uncompressed_size: usize,
    compressed_size: usize,
    props_byte: u8?,
    header_size: usize,
    fn parse(input: &[]u8): !Lzma2ChunkHeader;
    fn payloadSize(): usize;
    fn totalChunkBytes(): usize;
    fn isEnd(): bool;
    fn isLzma(): bool;
    fn isUncompressed(): bool;
    fn isIndependentStart(): bool;
}

export class Lzma2Decoder {
    allocator: std.mem.Allocator,
    lz: LzDecoder,
    lzma: LzmaDecoder?,
    need_dict_reset: bool,
    need_props: bool,
    end_reached: bool,
    chunks_decoded: u64,
    uncompressed_chunks: u64,
    lzma_chunks: u64,
    total_in: u64,
    total_out: u64,
    fn init(allocator: std.mem.Allocator, dict_size: u32, preset_dict: (&[]u8)?): !Lzma2Decoder;
    fn initMemLimit(allocator: std.mem.Allocator, dict_size: u32, mem_limit_kb: u32, preset_dict: (&[]u8)?): !Lzma2Decoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn stats(): Lzma2DecoderStats;
    fn applyChunkHeader(_: auto, hdr: Lzma2ChunkHeader): !void;
    fn decodeChunk(_: auto, input: &[]u8, out_list: &mut std.ArrayList(u8), list_alloc: std.mem.Allocator): !Lzma2ChunkDecodeResult;
    fn decodeAllAlloc(_: auto, allocator: std.mem.Allocator, input: &[]u8): ![]u8;
}

export class Lzma2Reader {
    allocator: std.mem.Allocator,
    input: &[]u8,
    in_pos: usize,
    lz: LzDecoder,
    rc: RangeDecoder,
    has_rc: bool,
    lzma: LzmaDecoder?,
    uncompressed_size: usize,
    is_lzma_chunk: bool,
    need_dict_reset: bool,
    need_props: bool,
    end_reached: bool,
    chunks_decoded: u64,
    uncompressed_chunks: u64,
    lzma_chunks: u64,
    total_out: u64,
    fn init(allocator: std.mem.Allocator, input: &[]u8, dict_size: u32, preset_dict: (&[]u8)?): !Lzma2Reader;
    fn initMemLimit(allocator: std.mem.Allocator, input: &[]u8, dict_size: u32, mem_limit_kb: u32, preset_dict: (&[]u8)?): !Lzma2Reader;
    fn initWithDictProp(allocator: std.mem.Allocator, input: &[]u8, dict_prop: u8, preset_dict: (&[]u8)?): !Lzma2Reader;
    fn deinit(_: auto);
    fn isEndReached(): bool;
    fn totalIn(): u64;
    fn totalOut(): u64;
    fn bytesConsumed(): usize;
    fn unusedInput(): &[]u8;
    fn chunksDecoded(): u64;
    fn stats(): Lzma2DecoderStats;
    fn decodeChunkHeader(_: auto): !void;
    fn read(_: auto, buf: []u8): !usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn readToList(_: auto, list: &mut std.ArrayList(u8), list_alloc: std.mem.Allocator): !usize;
    fn readToEndAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class Lzma2ReaderMt {
    allocator: std.mem.Allocator,
    dict_size: u32,
    preset_dict: (&[]u8)?,
    max_workers: u32,
    work_units: []Lzma2WorkUnit,
    next_unit_idx: usize,
    current_block: []u8,
    current_pos: usize,
    blocks_returned: u64,
    total_out: u64,
    end_reached: bool,
    fn init(allocator: std.mem.Allocator, input: &[]u8, dict_size: u32, preset_dict: (&[]u8)?, num_workers: u32): !Lzma2ReaderMt;
    fn deinit(_: auto);
    fn chunkCount(): u64;
    fn blockCount(): usize;
    fn maxWorkers(): u32;
    fn isEndReached(): bool;
    fn totalOut(): u64;
    fn loadNextBlock(_: auto): !bool;
    fn read(_: auto, buf: []u8): !usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn readToList(_: auto, list: &mut std.ArrayList(u8), list_alloc: std.mem.Allocator): !usize;
    fn readToEndAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export fn decodeLzma2Alloc(allocator: std.mem.Allocator, input: &[]u8, dict_size: u32): ![]u8;
export fn decodeLzma2WithDictAlloc(allocator: std.mem.Allocator, input: &[]u8, dict_size: u32, preset_dict: (&[]u8)?): ![]u8;
export fn decodeLzma2MtAlloc(allocator: std.mem.Allocator, input: &[]u8, dict_size: u32, preset_dict: (&[]u8)?, num_workers: u32): ![]u8;
export { LZMA2_COMPRESSED_SIZE_MAX, LZMA2_LZMA_UNCOMPRESSED_MAX, LZMA2_CONTROL_END, LZMA2_CONTROL_UNCOMP_RESET, LZMA2_CONTROL_UNCOMP, LZMA2_CONTROL_LZMA_MIN, LZMA2_CONTROL_LZMA_RESET_STATE, LZMA2_CONTROL_LZMA_RESET_PROPS, LZMA2_CONTROL_LZMA_RESET_ALL, LZMA2_MAX_WORKERS, LZMA2_DEFAULT_DRAIN_MAX, lzma2NormalizeDictSize, lzma2GetMemoryUsage, lzma2GetStreamMemoryUsage, decodeLzma2Props, Lzma2ChunkType, Lzma2ChunkHeader, Lzma2ChunkSummary, scanLzma2ChunksAlloc, countLzma2IndependentBlocks, computeLzma2UncompressedSize, Lzma2ChunkDecodeResult, Lzma2DecoderStats, Lzma2Decoder, Lzma2Reader, Lzma2StreamPhase, Lzma2Stream, Lzma2WorkUnit, Lzma2BlockResult, splitLzma2WorkUnitsAlloc, Lzma2ReaderMt, decodeLzma2Alloc, decodeLzma2WithDictAlloc, decodeLzma2MemLimitAlloc, decodeLzma2WithPropAlloc, decodeLzma2MtAlloc, decodeLzma2IntoSlice };
export enum MatchFinderMode {
    Hc4 = 0,
    Bt4 = 1
}

export class Matches {
    allocator: std.mem.Allocator,
    len: []u32,
    dist: []i32,
    count: u32,
    capacity: usize,
    fn init(allocator: std.mem.Allocator, count_max: usize): !Matches;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn push(_: auto, match_len: u32, match_dist: i32);
    fn isEmpty(): bool;
    fn longestLen(): u32;
    fn longestDist(): i32;
    fn activeLens(): &[]u32;
    fn activeDists(): &[]i32;
}

export class Hash234 {
    allocator: std.mem.Allocator,
    hash2_table: []i32,
    hash3_table: []i32,
    hash4_table: []i32,
    hash4_size: u32,
    hash4_mask: u32,
    hash2_value: i32,
    hash3_value: i32,
    hash4_value: i32,
    fn getHash4Size(dict_size: u32): u32;
    fn getMemUsage(dict_size: u32): u32;
    fn init(allocator: std.mem.Allocator, dict_size: u32): !Hash234;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn hashByteGolden(byte: u8): u32;
    fn calcHashes(_: auto, buf: &[]u8);
    fn getHash2Pos(): i32;
    fn getHash3Pos(): i32;
    fn getHash4Pos(): i32;
    fn updateTables(_: auto, pos: i32);
    fn normalize(_: auto, offset: i32);
}

export class Hc4MatchFinder {
    allocator: std.mem.Allocator,
    hash: Hash234,
    chain: []i32,
    depth_limit: i32,
    cyclic_size: i32,
    cyclic_pos: i32,
    lz_pos: i32,
    fn getMemUsage(dict_size: u32): u32;
    fn init(allocator: std.mem.Allocator, dict_size: u32, nice_len: u32, depth_limit: i32): !Hc4MatchFinder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn movePos(_: auto, encoder: &mut LzEncoderData): i32;
    fn findMatches(_: auto, encoder: &mut LzEncoderData, matches: &mut Matches);
    fn skip(_: auto, encoder: &mut LzEncoderData, len: usize);
}

export class Bt4MatchFinder {
    allocator: std.mem.Allocator,
    hash: Hash234,
    tree: []i32,
    depth_limit: i32,
    cyclic_size: i32,
    cyclic_pos: i32,
    lz_pos: i32,
    fn getMemUsage(dict_size: u32): u32;
    fn init(allocator: std.mem.Allocator, dict_size: u32, nice_len: u32, depth_limit: i32): !Bt4MatchFinder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn movePos(_: auto, encoder: &mut LzEncoderData): i32;
    fn skipTree(_: auto, encoder: &mut LzEncoderData, nice_len_limit: i32, initial_match: i32);
    fn findMatches(_: auto, encoder: &mut LzEncoderData, matches: &mut Matches);
    fn skip(_: auto, encoder: &mut LzEncoderData, len: usize);
}

export class LzEncoder {
    mode: MatchFinderMode,
    data: LzEncoderData,
    matches: Matches,
    hc4: Hc4MatchFinder?,
    bt4: Bt4MatchFinder?,
    fn getMemoryUsage(dict_size: u32, extra_size_before: u32, extra_size_after: u32, match_len_max: u32, mf: MatchFinderMode): u32;
    fn initHc4(allocator: std.mem.Allocator, dict_size: u32, extra_size_before: u32, extra_size_after: u32, nice_len: u32, match_len_max: u32, depth_limit: i32): !LzEncoder;
    fn initBt4(allocator: std.mem.Allocator, dict_size: u32, extra_size_before: u32, extra_size_after: u32, nice_len: u32, match_len_max: u32, depth_limit: i32): !LzEncoder;
    fn init(allocator: std.mem.Allocator, mf: MatchFinderMode, dict_size: u32, extra_size_before: u32, extra_size_after: u32, nice_len: u32, match_len_max: u32, depth_limit: i32): !LzEncoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn findMatches(_: auto);
    fn getMatches(_: auto): &mut Matches;
    fn matchesMut(_: auto): &mut Matches;
    fn matchesConst(_: auto): &Matches;
    fn skip(_: auto, len: usize);
    fn processPendingBytes(_: auto);
    fn setPresetDict(_: auto, dict_size: u32, preset_dict: &[]u8);
    fn fillWindow(_: auto, input: &[]u8): usize;
    fn setFlushing(_: auto);
    fn setFinishing(_: auto);
    fn isStarted(): bool;
    fn hasEnoughData(already_read_len: i32): bool;
    fn getAvail(): i32;
    fn getPos(): i32;
    fn getByte(forward: i32, backward: i32): u8;
    fn getByteByPos(pos: i32): u8;
    fn getByteBackward(backward: i32): u8;
    fn getCurrentByte(): u8;
    fn getMatchLen(dist: i32, len_limit: i32): usize;
    fn getMatchLen2(forward: i32, dist: i32, len_limit: i32): u32;
    fn getMatchLenFastReject(dist: i32, len_limit: i32): usize;
    fn copyUncompressed(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, backward: i32, len: usize): !void;
    fn copyUncompressedSlice(backward: i32, len: usize): &[]u8;
    fn verifyMatches(_: auto): bool;
    fn readBuffer(): &[]u8;
    fn stats(): LzEncoderStats;
}

export { HASH2_SIZE, HASH2_MASK, HASH3_SIZE, HASH3_MASK, HASH4_MIN_SIZE, HASH4_MAX_MASK, MOVE_BLOCK_ALIGN, MOVE_BLOCK_ALIGN_MASK, MAX_LZ_POS, HC4_REQUIRED_FLUSHING, HC4_REQUIRED_FINISHING, BT4_REQUIRED_FINISHING, HC4_MAX_DICT_SIZE, BT4_MAX_DICT_SIZE, extendMatchSafe, extendMatch, getBufSize, normalizePositions, MatchFinderMode, Matches, Hash234, LzEncoderData, Hc4MatchFinder, Bt4MatchFinder, LzEncoderStats, LzEncoder };
export enum EncodeMode {
    Fast = 0,
    Normal = 1
}

export class LzmaOptions {
    dict_size: u32,
    lc: u32,
    lp: u32,
    pb: u32,
    mode: EncodeMode,
    nice_len: u32,
    mf: MatchFinderMode,
    depth_limit: i32,
    preset_dict: (&[]u8)?,
    fn defaultOptions(): LzmaOptions;
    fn init(dict_size: u32, lc: u32, lp: u32, pb: u32, mode: EncodeMode, nice_len: u32, mf: MatchFinderMode, depth_limit: i32): LzmaOptions;
    fn withPreset(preset: u32): LzmaOptions;
    fn setPreset(_: auto, preset: u32);
    fn getProps(): u8;
    fn validate(): !void;
    fn getMemoryUsage(): u32;
}

export class LzmaEncoder {
    allocator: std.mem.Allocator,
    mode: EncodeMode,
    coder: LzmaCoder,
    lz: LzEncoder,
    literal_encoder: LiteralEncoder,
    match_len_encoder: LengthEncoder,
    rep_len_encoder: LengthEncoder,
    data: LzmaEncData,
    opts: []Optimum,
    opt_cur: usize,
    opt_end: usize,
    fn getDistSlot(dist: u32): u32;
    fn getMemUsage(mode: EncodeMode, lc: u32, lp: u32, dict_size: u32, extra_size_before: u32, mf: MatchFinderMode): u32;
    fn init(allocator: std.mem.Allocator, mode: EncodeMode, lc: u32, lp: u32, pb: u32, mf: MatchFinderMode, depth_limit: i32, dict_size: u32, nice_len: usize): !LzmaEncoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn resetStream(_: auto);
    fn resetUncompressedSize(_: auto);
    fn encodeForLzma1(_: auto, rc: &mut RangeEncoder): !void;
    fn encodeLzma1EndMarker(_: auto, rc: &mut RangeEncoder): !void;
    fn encodeForLzma2(_: auto, rc: &mut RangeEncoder): !bool;
    fn encodeForLimit(_: auto, rc: &mut RangeEncoder, limit: usize): !bool;
    fn encodeInit(_: auto, rc: &mut RangeEncoder): !bool;
    fn encodeSymbol(_: auto, rc: &mut RangeEncoder): !bool;
    fn encodeMatch(_: auto, dist: u32, len: u32, pos_state: u32, rc: &mut RangeEncoder): !void;
    fn encodeRepMatch(_: auto, rep: u32, len: u32, pos_state: u32, rc: &mut RangeEncoder): !void;
    fn findMatches(_: auto);
    fn skip(_: auto, len: usize);
    fn getAnyMatchPrice(state: State, pos_state: u32): u32;
    fn getNormalMatchPrice(any_match_price: u32, state: State): u32;
    fn getAnyRepPrice(any_match_price: u32, state: State): u32;
    fn getShortRepPrice(any_rep_price: u32, state: State, pos_state: u32): u32;
    fn getLongRepPrice(any_rep_price: u32, rep: u32, state: State, pos_state: u32): u32;
    fn getLongRepAndLenPrice(rep: u32, len: u32, state: State, pos_state: u32): u32;
    fn getMatchAndLenPrice(normal_match_price: u32, dist: u32, len: u32, pos_state: u32): u32;
    fn updateDistPrices(_: auto);
    fn updateAlignPrices(_: auto);
    fn updatePrices(_: auto);
    fn getNextSymbol(_: auto): u32;
    fn getNextSymbolFast(_: auto): u32;
    fn convertOpts(_: auto): usize;
    fn updateOptStateAndReps(_: auto);
    fn calc1BytePrices(_: auto, pos: u32, pos_state: u32, avail: i32, any_rep_price: u32);
    fn calcLongRepPrices(_: auto, pos: u32, pos_state: u32, avail: i32, any_rep_price: u32): usize;
    fn calcNormalMatchPrices(_: auto, pos: u32, pos_state: u32, avail: i32, any_match_price: u32, start_len: u32);
    fn getNextSymbolNormal(_: auto): u32;
}

export class LzmaWriter {
    allocator: std.mem.Allocator,
    rc: RangeEncoder,
    lzma: LzmaEncoder,
    use_end_marker: bool,
    current_uncompressed_size: u64,
    expected_uncompressed_size: u64?,
    props_byte: u8,
    finished: bool,
    fn init(allocator: std.mem.Allocator, options: LzmaOptions, use_header: bool, use_end_marker: bool, expected_uncompressed_size: u64?): !LzmaWriter;
    fn initUseHeader(allocator: std.mem.Allocator, options: LzmaOptions, input_size: u64?): !LzmaWriter;
    fn initNoHeader(allocator: std.mem.Allocator, options: LzmaOptions, use_end_marker: bool): !LzmaWriter;
    fn deinit(_: auto);
    fn props(): u8;
    fn getUncompressedSize(): u64;
    fn bytes(): &[]u8;
    fn write(_: auto, buf: &[]u8): !usize;
    fn finish(_: auto): !void;
    fn finishAlloc(_: auto, out_allocator: std.mem.Allocator): ![]u8;
}

export fn encodeLzmaAlloc(allocator: std.mem.Allocator, input: &[]u8, options: LzmaOptions): ![]u8;
export fn encodeLzmaRawAlloc(allocator: std.mem.Allocator, input: &[]u8, options: LzmaOptions, use_end_marker: bool): ![]u8;
export { LOW_SYMBOLS, MID_SYMBOLS, HIGH_SYMBOLS, LZMA2_UNCOMPRESSED_LIMIT, LZMA2_COMPRESSED_LIMIT, OPTS_COUNT, FAST_EXTRA_SIZE_BEFORE, FAST_EXTRA_SIZE_AFTER, NORMAL_EXTRA_SIZE_BEFORE, NORMAL_EXTRA_SIZE_AFTER, OPTIMUM_INFINITY_PRICE, PRESET_DICT_SIZES, PRESET_DEPTH_LIMITS, LC_DEFAULT, LP_DEFAULT, PB_DEFAULT, NICE_LEN_MIN, NICE_LEN_MAX, LZMA_HEADER_SIZE, LZMA_UNKNOWN_SIZE, EncodeMode, LzmaOptions, RangeEncoderCheckpoint, LzmaCoder, LengthEncoder, LiteralEncoder, Optimum, LzmaEncData, LzmaEncoder, LzmaWriter, encodeLzmaAlloc, encodeLzmaRawAlloc };
export class Lzma2Options {
    lzma_options: LzmaOptions,
    chunk_size: u64?,
    fn defaultOptions(): Lzma2Options;
    fn withPreset(preset: u32): Lzma2Options;
    fn fromLzmaOptions(lzma_options: LzmaOptions, chunk_size: u64?): Lzma2Options;
    fn setChunkSize(_: auto, chunk_size: u64?);
    fn getDictSizeProp(): u8;
    fn effectiveChunkSize(): u64?;
    fn validate(): !void;
}

export class Lzma2Writer {
    allocator: std.mem.Allocator,
    out: std.ArrayList(u8),
    rc: RangeEncoder,
    lzma: LzmaEncoder,
    dict_reset_needed: bool,
    state_reset_needed: bool,
    props_needed: bool,
    pending_size: u32,
    chunk_size: u64?,
    uncompressed_size: u64,
    total_uncompressed: u64,
    force_independent_chunk: bool,
    options: Lzma2Options,
    lzma_chunks_written: u64,
    uncompressed_chunks_written: u64,
    independent_chunks_started: u64,
    finished: bool,
    fn init(allocator: std.mem.Allocator, options: Lzma2Options): !Lzma2Writer;
    fn deinit(_: auto);
    fn bytes(): &[]u8;
    fn dictSizeProp(): u8;
    fn stats(): Lzma2Stats;
    fn shouldStartIndependentChunk(): bool;
    fn startIndependentChunk(_: auto): !void;
    fn writeLzma(_: auto, uncompressed_size: u32, compressed_size: u32): !void;
    fn writeUncompressed(_: auto, total_uncompressed: u32): !void;
    fn writeChunk(_: auto): !void;
    fn write(_: auto, buf: &[]u8): !usize;
    fn flush(_: auto): !void;
    fn finish(_: auto): !void;
    fn finishAlloc(_: auto, out_allocator: std.mem.Allocator): ![]u8;
}

export class Lzma2WriterMt {
    allocator: std.mem.Allocator,
    out: std.ArrayList(u8),
    options: Lzma2Options,
    chunk_size: usize,
    num_workers: u32,
    current_work_unit: std.ArrayList(u8),
    blocks_encoded: u64,
    total_uncompressed: u64,
    cancelled: bool,
    finished: bool,
    fn init(allocator: std.mem.Allocator, options: Lzma2Options, num_workers: u32): !Lzma2WriterMt;
    fn deinit(_: auto);
    fn cancel(_: auto);
    fn isCancelled(): bool;
    fn blocksEncoded(): u64;
    fn uncompressedBytes(): u64;
    fn bytes(): &[]u8;
    fn dispatchWorkUnit(_: auto): !void;
    fn write(_: auto, buf: &[]u8): !usize;
    fn flush(_: auto): !void;
    fn finish(_: auto): !void;
    fn finishAlloc(_: auto, out_allocator: std.mem.Allocator): ![]u8;
}

export class MicroLzmaResult {
    consumed: usize,
    written: usize,
}

export class MicroLzmaEncoder {
    allocator: std.mem.Allocator,
    lzma: LzmaEncoder,
    rc: RangeEncoder,
    props_byte: u8,
    dict_size: u32,
    fn init(allocator: std.mem.Allocator, options: LzmaOptions): !MicroLzmaEncoder;
    fn deinit(_: auto);
    fn props(): u8;
    fn negatedProps(): u8;
    fn compressPrefix(_: auto, input: &[]u8, output: []u8): !MicroLzmaResult;
    fn compressAlloc(_: auto, out_allocator: std.mem.Allocator, input: &[]u8): ![]u8;
}

export fn encodeLzma2Alloc(allocator: std.mem.Allocator, input: &[]u8, options: Lzma2Options): ![]u8;
export fn encodeLzma2MtAlloc(allocator: std.mem.Allocator, input: &[]u8, options: Lzma2Options, num_workers: u32): ![]u8;
export fn encodeMicroLzmaAlloc(allocator: std.mem.Allocator, input: &[]u8, options: LzmaOptions): ![]u8;
export { LZMA2_END_OF_STREAM, LZMA2_CONTROL_UNCOMPRESSED_RESET_DICT, LZMA2_CONTROL_UNCOMPRESSED_NO_RESET, LZMA2_CONTROL_LZMA_NO_RESET, LZMA2_CONTROL_LZMA_RESET_STATE, LZMA2_CONTROL_LZMA_RESET_PROPS, LZMA2_CONTROL_LZMA_RESET_ALL, LZMA2_CHUNK_PAYLOAD_MAX, LZMA2_MT_MAX_WORKERS, MICROLZMA_MIN_OUTPUT_LEN, getExtraSizeBefore, Lzma2Options, Lzma2Stats, Lzma2Writer, Lzma2WriterMt, MicroLzmaResult, MicroLzmaEncoder, encodeLzma2Alloc, encodeLzma2MtAlloc, encodeMicroLzmaAlloc };
export class DeltaCoder {
    distance: usize,
    history: [256]u8,
    pos: u8,
    bytes_processed: u64,
    fn init(distance: usize): !DeltaCoder;
    fn fromProperty(prop: u8): DeltaCoder;
    fn initClamped(distance: usize): DeltaCoder;
    fn reset(_: auto);
    fn getDistance(): usize;
    fn propertyByte(): u8;
    fn totalBytes(): u64;
    fn encodeByte(_: auto, original: u8): u8;
    fn decodeByte(_: auto, delta_byte: u8): u8;
    fn encodeInPlace(_: auto, buf: []u8);
    fn decodeInPlace(_: auto, buf: []u8);
    fn encodeSlice(_: auto, src: &[]u8, dst: []u8): !usize;
    fn decodeSlice(_: auto, src: &[]u8, dst: []u8): !usize;
    fn encodeAlloc(_: auto, allocator: std.mem.Allocator, src: &[]u8): ![]u8;
    fn decodeAlloc(_: auto, allocator: std.mem.Allocator, src: &[]u8): ![]u8;
}

export class DeltaReader {
    input: &[]u8,
    offset: usize,
    delta: DeltaCoder,
    fn init(input: &[]u8, distance: usize): !DeltaReader;
    fn fromProperty(input: &[]u8, prop: u8): DeltaReader;
    fn reset(_: auto, new_input: &[]u8);
    fn rewind(_: auto);
    fn remaining(): usize;
    fn isEof(): bool;
    fn bytesRead(): usize;
    fn unreadSlice(): &[]u8;
    fn read(_: auto, buf: []u8): usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn readToEndAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class DeltaWriter {
    allocator: std.mem.Allocator,
    delta: DeltaCoder,
    out: std.ArrayList(u8),
    scratch: std.ArrayList(u8),
    bytes_written: u64,
    flushed: bool,
    fn init(allocator: std.mem.Allocator, distance: usize): !DeltaWriter;
    fn fromProperty(allocator: std.mem.Allocator, prop: u8): DeltaWriter;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn write(_: auto, buf: &[]u8): !usize;
    fn writeAll(_: auto, buf: &[]u8): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn flush(_: auto): !void;
    fn bytes(): &[]u8;
    fn totalWritten(): u64;
    fn toOwnedSlice(_: auto): ![]u8;
}

export fn deltaEncodeInPlace(buf: []u8, distance: usize): !void;
export fn deltaDecodeInPlace(buf: []u8, distance: usize): !void;
export fn deltaEncodeAlloc(allocator: std.mem.Allocator, src: &[]u8, distance: usize): ![]u8;
export fn deltaDecodeAlloc(allocator: std.mem.Allocator, src: &[]u8, distance: usize): ![]u8;
export { DELTA_MIN_DISTANCE, DELTA_MAX_DISTANCE, DELTA_DISTANCE_MASK, DELTA_DEFAULT_BUF_SIZE, XZ_FILTER_ID_DELTA, validateDeltaDistance, encodeDeltaProperty, decodeDeltaProperty, DeltaCoder, DeltaReader, DeltaWriter, deltaEncodeInPlace, deltaDecodeInPlace, deltaEncodeAlloc, deltaDecodeAlloc, deltaZeroScore, selectBestDeltaDistance };
export enum BcjKind {
    X86 = 0,
    Arm = 1,
    ArmThumb = 2,
    Arm64 = 3,
    Ia64 = 4,
    PowerPc = 5,
    Sparc = 6,
    RiscV = 7
}

export fn bcjX86Code(buf: []u8, pos_ptr: &mut usize, prev_mask_ptr: &mut u32, is_encoder: bool): usize;
export fn bcjArmCode(buf: []u8, pos_ptr: &mut usize, is_encoder: bool): usize;
export fn bcjArmThumbCode(buf: []u8, pos_ptr: &mut usize, is_encoder: bool): usize;
export fn bcjArm64Code(buf: []u8, pos_ptr: &mut usize, is_encoder: bool): usize;
export fn bcjIa64Code(buf: []u8, pos_ptr: &mut usize, is_encoder: bool): usize;
export fn bcjPpcCode(buf: []u8, pos_ptr: &mut usize, is_encoder: bool): usize;
export fn bcjSparcCode(buf: []u8, pos_ptr: &mut usize, is_encoder: bool): usize;
export fn bcjRiscVCode(buf: []u8, pos_ptr: &mut usize, is_encoder: bool): usize;
export class BcjFilter {
    kind: BcjKind,
    start_offset: usize,
    pos: usize,
    prev_mask: u32,
    is_encoder: bool,
    bytes_processed: u64,
    fn init(kind: BcjKind, start_offset: usize, is_encoder: bool): BcjFilter;
    fn newX86(start_offset: usize, is_encoder: bool): BcjFilter;
    fn newArm(start_offset: usize, is_encoder: bool): BcjFilter;
    fn newArmThumb(start_offset: usize, is_encoder: bool): BcjFilter;
    fn newArm64(start_offset: usize, is_encoder: bool): BcjFilter;
    fn newIa64(start_offset: usize, is_encoder: bool): BcjFilter;
    fn newPowerPc(start_offset: usize, is_encoder: bool): BcjFilter;
    fn newSparc(start_offset: usize, is_encoder: bool): BcjFilter;
    fn newRiscV(start_offset: usize, is_encoder: bool): BcjFilter;
    fn reset(_: auto);
    fn resetWithOffset(_: auto, new_start_offset: usize);
    fn code(_: auto, buf: []u8): usize;
    fn totalProcessed(): u64;
}

export class BcjReader {
    input: &[]u8,
    input_pos: usize,
    filter: BcjFilter,
    filter_buf: [BCJ_FILTER_BUF_SIZE]u8,
    buf_pos: usize,
    filtered: usize,
    unfiltered: usize,
    end_reached: bool,
    fn init(input: &[]u8, kind: BcjKind, start_offset: usize): BcjReader;
    fn newX86(input: &[]u8, start_offset: usize): BcjReader;
    fn newArm(input: &[]u8, start_offset: usize): BcjReader;
    fn newArm64(input: &[]u8, start_offset: usize): BcjReader;
    fn newArmThumb(input: &[]u8, start_offset: usize): BcjReader;
    fn newPowerPc(input: &[]u8, start_offset: usize): BcjReader;
    fn newSparc(input: &[]u8, start_offset: usize): BcjReader;
    fn newIa64(input: &[]u8, start_offset: usize): BcjReader;
    fn newRiscV(input: &[]u8, start_offset: usize): BcjReader;
    fn reset(_: auto, new_input: &[]u8);
    fn isFinished(): bool;
    fn remaining(): usize;
    fn compactBuffer(_: auto);
    fn read(_: auto, buf: []u8): usize;
    fn readToEndAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class BcjWriter {
    allocator: std.mem.Allocator,
    filter: BcjFilter,
    pending: std.ArrayList(u8),
    out: std.ArrayList(u8),
    finished: bool,
    bytes_written: u64,
    fn init(allocator: std.mem.Allocator, kind: BcjKind, start_offset: usize): BcjWriter;
    fn newX86(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn newArm(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn newArm64(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn newArmThumb(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn newPowerPc(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn newSparc(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn newIa64(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn newRiscV(allocator: std.mem.Allocator, start_offset: usize): BcjWriter;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn write(_: auto, buf: &[]u8): !usize;
    fn writeAll(_: auto, buf: &[]u8): !void;
    fn finish(_: auto): !void;
    fn bytes(): &[]u8;
    fn pendingLen(): usize;
    fn totalWritten(): u64;
    fn toOwnedSlice(_: auto): ![]u8;
}

export fn bcjEncodeAlloc(allocator: std.mem.Allocator, kind: BcjKind, start_offset: usize, src: &[]u8): ![]u8;
export fn bcjDecodeAlloc(allocator: std.mem.Allocator, kind: BcjKind, start_offset: usize, src: &[]u8): ![]u8;
export { BCJ_FILTER_BUF_SIZE, XZ_FILTER_ID_DELTA, XZ_FILTER_ID_X86, XZ_FILTER_ID_POWERPC, XZ_FILTER_ID_IA64, XZ_FILTER_ID_ARM, XZ_FILTER_ID_ARMTHUMB, XZ_FILTER_ID_SPARC, XZ_FILTER_ID_ARM64, XZ_FILTER_ID_RISCV, XZ_FILTER_ID_LZMA2, FilterType, FilterConfig, BcjKind, bcjX86Code, bcjArmCode, bcjArmThumbCode, bcjArm64Code, bcjIa64Code, bcjPpcCode, bcjSparcCode, bcjRiscVCode, BcjFilter, StreamFilterTag, StreamFilter, BcjReader, BcjWriter, bcjEncodeAlloc, bcjDecodeAlloc, bcjEncodeInPlace, bcjDecodeInPlace, applyFilterChainEncodeAlloc, applyFilterChainDecodeAlloc };
export class Bcj2Options {
    uncompressed_size: u64?,
    relative_limit: u32,
    fn default(): Bcj2Options;
    fn withUncompressedSize(size: u64): Bcj2Options;
    fn init(uncompressed_size: u64?, relative_limit: u32): !Bcj2Options;
    fn validate(): !void;
}

export class Bcj2Streams {
    allocator: std.mem.Allocator,
    main: []u8,
    call: []u8,
    jump: []u8,
    range: []u8,
    fn deinit(_: auto);
    fn asSlices(): Bcj2StreamSlices;
    fn totalSize(): usize;
    fn isEmpty(): bool;
}

export class Bcj2RangeDecoder {
    buf: &[]u8,
    pos: usize,
    range: u32,
    code: u32,
    initialized: bool,
    fn init(rc_stream: &[]u8): !Bcj2RangeDecoder;
    fn normalize(_: auto): !void;
    fn tryNormalize(_: auto);
    fn decodeBit(_: auto, prob: &mut u16): !u32;
    fn isFinishedOk(): bool;
    fn remaining(): usize;
}

export class Bcj2RangeEncoder {
    allocator: std.mem.Allocator,
    out: std.ArrayList(u8),
    low: u64,
    range: u32,
    cache_size: u64,
    cache: u8,
    finished: bool,
    fn init(allocator: std.mem.Allocator): Bcj2RangeEncoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn shiftLow(_: auto): !void;
    fn encodeBit(_: auto, prob: &mut u16, bit: u32): !void;
    fn finish(_: auto): !void;
    fn bytes(): &[]u8;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class Bcj2Decoder {
    bufs: [BCJ2_NUM_STREAMS]usize,
    lims: [BCJ2_NUM_STREAMS]usize,
    dest: usize,
    state: usize,
    ip: u32,
    temp: [4]u8,
    range: u32,
    code: u32,
    probs: [BCJ2_NUM_PROBS]u16,
    fn init(): Bcj2Decoder;
    fn reset(_: auto);
    fn getDest(): usize;
    fn setDest(_: auto, d: usize);
    fn isFinishedOk(): bool;
    fn decodeStreams(_: auto, streams: Bcj2StreamSlices, dest_buf: []u8): bool;
    fn decodeExact(_: auto, streams: Bcj2StreamSlices, dest_buf: []u8): !void;
    fn decodeAlloc(_: auto, allocator: std.mem.Allocator, streams: Bcj2StreamSlices, uncompressed_size: usize): ![]u8;
}

export class Bcj2Encoder {
    allocator: std.mem.Allocator,
    main_out: std.ArrayList(u8),
    call_out: std.ArrayList(u8),
    jump_out: std.ArrayList(u8),
    rc: Bcj2RangeEncoder,
    options: Bcj2Options,
    ip: u64,
    prev_byte: u8,
    probs: [BCJ2_NUM_PROBS]u16,
    pending: [5]u8,
    pending_size: usize,
    uncompressed_size: u64,
    finished: bool,
    fn init(allocator: std.mem.Allocator, options: Bcj2Options): !Bcj2Encoder;
    fn initDefault(allocator: std.mem.Allocator): Bcj2Encoder;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn getUncompressedSize(): u64;
    fn appendU32BE(allocator: std.mem.Allocator, list: &mut std.ArrayList(u8), v: u32): !void;
    fn encodeChunk(_: auto, buf: &[]u8, is_finish: bool): !usize;
    fn write(_: auto, input: &[]u8): !usize;
    fn finish(_: auto): !void;
    fn streamsView(): Bcj2StreamSlices;
    fn finishToOwned(_: auto): !Bcj2Streams;
    fn encodeAlloc(allocator: std.mem.Allocator, input: &[]u8, options: Bcj2Options): !Bcj2Streams;
}

export fn bcj2EncodeAlloc(allocator: std.mem.Allocator, input: &[]u8): !Bcj2Streams;
export fn bcj2DecodeAlloc(allocator: std.mem.Allocator, streams: Bcj2StreamSlices, uncompressed_size: usize): ![]u8;
export { BCJ2_NUM_STREAMS, BCJ2_STREAM_MAIN, BCJ2_STREAM_CALL, BCJ2_STREAM_JUMP, BCJ2_STREAM_RC, BCJ2_DEC_STATE_ORIG_0, BCJ2_DEC_STATE_ORIG_1, BCJ2_DEC_STATE_ORIG_2, BCJ2_DEC_STATE_ORIG_3, BCJ2_DEC_STATE_ORIG, BCJ2_DEC_STATE_OK, BCJ2_NUM_MODEL_BITS, BCJ2_BIT_MODEL_TOTAL, BCJ2_NUM_MOVE_BITS, BCJ2_TOP_VALUE, BCJ2_NUM_PROBS, BCJ2_RELATIVE_LIMIT_DEFAULT, BCJ2_RELATIVE_LIMIT_MAX, BCJ2_OUTPUT_BUF_SIZE, bcj2Is32BitStream, bcj2IsMarker, bcj2ProbIndex, bcj2MarkerMask16, bcj2ContainsMarker16, bcj2FirstMarker16, bcj2LiteralPrefixExact32, bcj2LiteralPrefixHalf32, bcj2LiteralPrefix64, Bcj2Options, Bcj2StreamSlices, Bcj2Streams, Bcj2RangeDecoder, Bcj2RangeEncoder, Bcj2Decoder, Bcj2Reader, Bcj2Encoder, bcj2EncodeAlloc, bcj2DecodeAlloc };
export class WorkPoolConfig {
    num_workers: u32,
    num_work: u64,
    queue_capacity: usize,
    fn init(num_workers: u32, num_work: u64): WorkPoolConfig;
    fn withCapacity(num_workers: u32, num_work: u64, queue_capacity: usize): WorkPoolConfig;
    fn default(): WorkPoolConfig;
    fn clampedWorkers(): u32;
    fn effectiveQueueCapacity(): usize;
    fn validate(): !void;
}

export enum WorkState {
    Empty = 0,
    Queued = 1,
    InProgress = 2,
    Completed = 3,
    Failed = 4,
    Cancelled = 5
}

export class WorkQueue {
    allocator: std.mem.Allocator,
    ring: []u64,
    cap: usize,
    head: usize,
    tail: usize,
    count: usize,
    closed: bool,
    total_pushed: u64,
    total_popped: u64,
    total_discarded: u64,
    fn init(allocator: std.mem.Allocator, cap: usize): !WorkQueue;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn len(): usize;
    fn available(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn isClosed(): bool;
    fn isClosedAndEmpty(): bool;
    fn push(_: auto, item: u64): bool;
    fn pop(_: auto): u64?;
    fn trySteal(_: auto): u64?;
    fn peek(): u64?;
    fn close(_: auto);
    fn discardPending(_: auto): usize;
    fn reset(_: auto);
}

export class WorkPool {
    allocator: std.mem.Allocator,
    queue: WorkQueue,
    slots: []WorkSlot,
    slot_cap: usize,
    next_index_to_dispatch: u64,
    next_index_to_return: u64,
    completed_count: u64,
    failed_count: u64,
    out_of_order_ready: usize,
    num_workers: u32,
    num_work: u64,
    pool_state: WorkPoolState,
    cancelled: bool,
    stored_error: LzmaError,
    has_error: bool,
    fn init(allocator: std.mem.Allocator, config: WorkPoolConfig): !WorkPool;
    fn deinit(_: auto);
    fn slotIndex(seq: u64): usize;
    fn nextIndexToDispatch(): u64;
    fn nextIndexToReturn(): u64;
    fn inFlightCount(): u64;
    fn isFull(): bool;
    fn isWorkQueueEmpty(): bool;
    fn state(): WorkPoolState;
    fn setCancelled(_: auto, flag: bool);
    fn isCancelled(): bool;
    fn recordError(_: auto, kind: LzmaErrorKind, detail: &[]u8);
    fn checkErrorAndAbort(_: auto): !void;
    fn submit(_: auto, input: &[]u8): !u64?;
    fn popNextWork(_: auto): u64?;
    fn getWorkInput(seq: u64): (&[]u8)?;
    fn completeWork(_: auto, seq: u64, output: &[]u8, uncompressed_len: usize, compressed_len: usize, checksum: u64): !void;
    fn completeWorkOwned(_: auto, seq: u64, owned_output: []u8, uncompressed_len: usize, compressed_len: usize, checksum: u64): !void;
    fn failWork(_: auto, seq: u64, kind: LzmaErrorKind, detail: &[]u8);
    fn hasNextOrderedResult(): bool;
    fn tryGetResult(_: auto): !WorkResult?;
    fn finish(_: auto);
    fn abort(_: auto);
    fn reset(_: auto, new_num_work: u64);
    fn stats(): WorkPoolStats;
}

export { WORK_POOL_MIN_WORKERS, WORK_POOL_MAX_WORKERS, WORK_POOL_UNBOUNDED_WORK, WORK_POOL_DEFAULT_QUEUE_FACTOR, WorkPoolConfig, WorkState, WorkPoolState, WorkResult, WorkSlot, WorkQueue, WorkPoolStats, WorkPool };
export class LzipHeader {
    version: u8,
    dict_size_byte: u8,
    dict_size: u32,
    fn init(dict_size: u32): !LzipHeader;
    fn parse(bytes: &[]u8): !LzipHeader;
    fn encode(out: &mut [6]u8);
    fn toBytes(): [6]u8;
    fn isValid(): bool;
    fn estimatedMemoryKb(): u32;
}

export class LzipTrailer {
    crc32: u32,
    data_size: u64,
    member_size: u64,
    fn init(crc_val: u32, data_size: u64, member_size: u64): LzipTrailer;
    fn parse(bytes: &[]u8): !LzipTrailer;
    fn encode(out: &mut [20]u8);
    fn toBytes(): [20]u8;
    fn validate(computed_crc: u32, actual_data_size: u64, actual_member_size: u64): !void;
    fn payloadSize(): !u64;
}

export class LzipMemberInfo {
    index: usize,
    start_offset: u64,
    member_size: u64,
    payload_offset: u64,
    payload_size: u64,
    dict_size: u32,
    crc32: u32,
    data_size: u64,
    fn endOffset(): u64;
    fn trailerOffset(): u64;
    fn compressionRatio(): f64;
    fn estimatedMemoryKb(): u32;
}

export class LzipOptions {
    lzma_options: LzmaOptions,
    member_size: u64?,
    num_workers: u32,
    fn defaultOptions(): LzipOptions;
    fn withPreset(preset: u32): LzipOptions;
    fn setMemberSize(_: auto, size: u64?);
    fn setDictSize(_: auto, dict_size: u32);
    fn setNumWorkers(_: auto, workers: u32);
    fn normalized(): LzipOptions;
}

export class LzipReader {
    allocator: std.mem.Allocator,
    source: &[]u8,
    scanner: LzipStreamScanner,
    scanned: bool,
    single_member: bool,
    mem_limit_kb: u32,
    next_member_idx: usize,
    current_member_buf: std.ArrayList(u8),
    current_member_pos: usize,
    current_header: LzipHeader?,
    finished: bool,
    sticky_error: LzmaErrorKind?,
    total_consumed: u64,
    total_produced: u64,
    members_read: usize,
    fn init(allocator: std.mem.Allocator, source: &[]u8): LzipReader;
    fn initSingleMember(allocator: std.mem.Allocator, source: &[]u8): LzipReader;
    fn initWithMemLimit(allocator: std.mem.Allocator, source: &[]u8, mem_limit_kb: u32): LzipReader;
    fn deinit(_: auto);
    fn ensureScanned(_: auto): !void;
    fn loadNextMember(_: auto): !bool;
    fn read(_: auto, buf: []u8): !usize;
    fn readAllAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn memberCount(): usize;
    fn totalBytesRead(): u64;
    fn totalBytesProduced(): u64;
    fn isFinished(): bool;
    fn currentHeader(): LzipHeader?;
    fn stickyError(): LzmaErrorKind?;
}

export class LzipReaderMt {
    allocator: std.mem.Allocator,
    source: &[]u8,
    scanner: LzipStreamScanner,
    num_workers: u32,
    mem_limit_kb: u32,
    next_member_idx: usize,
    current_chunk: std.ArrayList(u8),
    current_chunk_pos: usize,
    finished: bool,
    total_produced: u64,
    fn init(allocator: std.mem.Allocator, source: &[]u8, num_workers: u32): !LzipReaderMt;
    fn initWithMemLimit(allocator: std.mem.Allocator, source: &[]u8, mem_limit_kb: u32, num_workers: u32): !LzipReaderMt;
    fn deinit(_: auto);
    fn memberCount(): usize;
    fn workerCount(): u32;
    fn memLimitKb(): u32;
    fn checkMemberMemoryBudget(m: LzipMemberInfo): !void;
    fn loadNextMemberChunk(_: auto): !bool;
    fn read(_: auto, buf: []u8): !usize;
    fn readAllAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn stats(): LzipReaderMtStats;
}

export class LzipWriter {
    allocator: std.mem.Allocator,
    options: LzipOptions,
    output: std.ArrayList(u8),
    member_buf: std.ArrayList(u8),
    finished: bool,
    members_written: usize,
    total_uncompressed: u64,
    total_compressed: u64,
    fn init(allocator: std.mem.Allocator, options: LzipOptions): LzipWriter;
    fn deinit(_: auto);
    fn flushCurrentMember(_: auto): !void;
    fn write(_: auto, buf: &[]u8): !usize;
    fn writeAll(_: auto, buf: &[]u8): !void;
    fn flush(_: auto): !void;
    fn finish(_: auto): !void;
    fn finishAlloc(_: auto): ![]u8;
    fn writtenBytes(): &[]u8;
    fn memberCount(): usize;
    fn totalUncompressed(): u64;
    fn totalCompressed(): u64;
    fn isFinished(): bool;
}

export class LzipWriterMt {
    allocator: std.mem.Allocator,
    options: LzipOptions,
    member_size: usize,
    num_workers: u32,
    output: std.ArrayList(u8),
    current_work_unit: std.ArrayList(u8),
    finished: bool,
    members_written: usize,
    progress_bytes: u64,
    total_compressed: u64,
    fn init(allocator: std.mem.Allocator, options: LzipOptions, num_workers: u32): !LzipWriterMt;
    fn deinit(_: auto);
    fn dispatchWorkUnit(_: auto): !void;
    fn write(_: auto, buf: &[]u8): !usize;
    fn writeAll(_: auto, buf: &[]u8): !void;
    fn flush(_: auto): !void;
    fn finish(_: auto): !void;
    fn finishAlloc(_: auto): ![]u8;
    fn writtenBytes(): &[]u8;
    fn progressBytes(): u64;
    fn memberCount(): usize;
    fn workerCount(): u32;
    fn isFinished(): bool;
}

export fn encodeLzipAlloc(allocator: std.mem.Allocator, input: &[]u8, options: LzipOptions): ![]u8;
export fn decodeLzipAlloc(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn verifyLzipIntegrity(allocator: std.mem.Allocator, input: &[]u8): !bool;
export { LZIP_MAGIC, LZIP_VERSION, LZIP_HEADER_SIZE, LZIP_TRAILER_SIZE, LZIP_MIN_MEMBER_SIZE, LZIP_MIN_DICT_SIZE, LZIP_MAX_DICT_SIZE, LZIP_LC, LZIP_LP, LZIP_PB, LZIP_MAX_WORKERS, LZIP_MT_PROGRESS_CHUNK_SIZE, LZIP_MEM_LIMIT_UNLIMITED, lzipLzmaProps, decodeLzipDictSize, encodeLzipDictSize, isValidLzipDictByte, estimateLzipDecoderMemoryKb, clampLzipDictSize, hasLzipMagic, LzipHeader, LzipTrailer, LzipMemberInfo, LzipStreamSummary, LzipStreamScanner, LzipOptions, LzipStreamAction, LzipStreamStatus, LzipStreamResult, LzipStreamState, LzipStream, LzipReader, LzipReaderMtStats, LzipReaderMt, LzipWriter, LzipWriterMt, encodeLzipAlloc, decodeLzipAlloc, decodeLzipSingleMemberAlloc, inspectLzipStream, verifyLzipIntegrity };
export fn vliSize(value: u64): usize;
export fn encodeVli(value: u64, out: []u8): !usize;
export fn decodeVli(data: &[]u8): !VliDecodeResult;
export class StreamFlags {
    check_type: CheckType,
    backward_size: u32,
    fn init(check_type: CheckType): StreamFlags;
    fn initFooter(check_type: CheckType, index_size: u64): !StreamFlags;
    fn rawFlagsBytes(): [2]u8;
    fn indexSizeBytes(): u64;
    fn matches(other: StreamFlags): bool;
    fn parseHeader(bytes: &[]u8): !StreamFlags;
    fn encodeHeader(out: &mut [12]u8);
    fn toHeaderBytes(): [12]u8;
    fn parseFooter(bytes: &[]u8): !StreamFlags;
    fn encodeFooter(out: &mut [12]u8, index_size: u64): !void;
    fn toFooterBytes(index_size: u64): ![12]u8;
}

export enum FilterId {
    Delta = 3,
    X86 = 4,
    PowerPc = 5,
    Ia64 = 6,
    Arm = 7,
    ArmThumb = 8,
    Sparc = 9,
    Arm64 = 10,
    RiscV = 11,
    Lzma2 = 33
}

export class FilterConfig {
    id: FilterId,
    property: u32,
    fn delta(distance: u32): FilterConfig;
    fn bcj(id: FilterId, start_offset: u32): FilterConfig;
    fn lzma2(dict_size: u32): FilterConfig;
    fn validate(): !void;
    fn encodeInto(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class BlockHeader {
    header_size: usize,
    compressed_size: u64?,
    uncompressed_size: u64?,
    filter_count: usize,
    filters: [4]FilterConfig,
    fn init(filter_slice: &[]FilterConfig, compressed_size: u64?, uncompressed_size: u64?): !BlockHeader;
    fn parse(bytes: &[]u8): !BlockHeader?;
    fn encodeInto(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !usize;
    fn encodeAlloc(allocator: std.mem.Allocator): ![]u8;
    fn lzma2DictSize(): !u32;
    fn activeFilters(): &[]FilterConfig;
    fn estimatedMemoryKb(): u32;
}

export class IndexRecord {
    unpadded_size: u64,
    uncompressed_size: u64,
    fn init(unpadded_size: u64, uncompressed_size: u64): IndexRecord;
    fn paddedBlockSize(): u64;
    fn validate(): !void;
}

export class XzIndex {
    allocator: std.mem.Allocator,
    records: std.ArrayList(IndexRecord),
    fn init(allocator: std.mem.Allocator): XzIndex;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn addRecord(_: auto, unpadded_size: u64, uncompressed_size: u64): !void;
    fn recordCount(): usize;
    fn recordAt(idx: usize): IndexRecord?;
    fn recordsSlice(): &[]IndexRecord;
    fn totalUncompressedSize(): !u64;
    fn totalBlocksPaddedSize(): !u64;
    fn encodedSize(): u64;
    fn backwardSize(): !u32;
    fn encodeInto(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !u64;
    fn encodeAlloc(allocator: std.mem.Allocator): ![]u8;
    fn parseFromBytes(_: auto, bytes: &[]u8): !usize;
}

export class XzOptions {
    lzma_options: LzmaOptions,
    check_type: CheckType,
    block_size: u64?,
    pre_filters: [3]FilterConfig,
    pre_filter_count: usize,
    num_workers: u32,
    fn defaultOptions(): XzOptions;
    fn withPreset(preset: u32): XzOptions;
    fn setCheckType(_: auto, check_type: CheckType);
    fn setBlockSize(_: auto, block_size: u64?);
    fn setDictSize(_: auto, dict_size: u32);
    fn setNumWorkers(_: auto, workers: u32);
    fn prependPreFilter(_: auto, config: FilterConfig): !void;
    fn appendPreFilter(_: auto, config: FilterConfig): !void;
    fn clearPreFilters(_: auto);
    fn buildFilterChain(out_buf: &mut [4]FilterConfig): !usize;
    fn normalized(): XzOptions;
}

export class XzReader {
    allocator: std.mem.Allocator,
    source: &[]u8,
    scanner: XzStreamScanner,
    scanned: bool,
    allow_multiple_streams: bool,
    mem_limit_kb: u32,
    next_block_idx: usize,
    current_block_buf: std.ArrayList(u8),
    current_block_pos: usize,
    finished: bool,
    total_produced: u64,
    blocks_decoded: usize,
    fn init(allocator: std.mem.Allocator, source: &[]u8, allow_multiple_streams: bool): XzReader;
    fn initWithMemLimit(allocator: std.mem.Allocator, source: &[]u8, allow_multiple_streams: bool, mem_limit_kb: u32): XzReader;
    fn deinit(_: auto);
    fn ensureScanned(_: auto): !void;
    fn loadNextBlock(_: auto): !bool;
    fn read(_: auto, buf: []u8): !usize;
    fn readAllAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn streamCount(): usize;
    fn blockCount(): usize;
    fn blocksDecoded(): usize;
    fn totalBytesProduced(): u64;
    fn isFinished(): bool;
}

export class XzReaderMt {
    allocator: std.mem.Allocator,
    source: &[]u8,
    scanner: XzStreamScanner,
    num_workers: u32,
    mem_limit_kb: u32,
    next_block_idx: usize,
    current_chunk: std.ArrayList(u8),
    current_chunk_pos: usize,
    finished: bool,
    total_produced: u64,
    fn init(allocator: std.mem.Allocator, source: &[]u8, allow_multiple_streams: bool, num_workers: u32): !XzReaderMt;
    fn initWithMemLimit(allocator: std.mem.Allocator, source: &[]u8, allow_multiple_streams: bool, mem_limit_kb: u32, num_workers: u32): !XzReaderMt;
    fn deinit(_: auto);
    fn blockCount(): usize;
    fn streamCount(): usize;
    fn workerCount(): u32;
    fn memLimitKb(): u32;
    fn loadNextBlockChunk(_: auto): !bool;
    fn read(_: auto, buf: []u8): !usize;
    fn readAllAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn stats(): XzReaderMtStats;
}

export class XzWriter {
    allocator: std.mem.Allocator,
    options: XzOptions,
    filters: [4]FilterConfig,
    filter_count: usize,
    output: std.ArrayList(u8),
    block_buf: std.ArrayList(u8),
    index: XzIndex,
    header_written: bool,
    finished: bool,
    total_uncompressed: u64,
    fn init(allocator: std.mem.Allocator, options: XzOptions): !XzWriter;
    fn deinit(_: auto);
    fn ensureStreamHeader(_: auto): !void;
    fn flushCurrentBlock(_: auto): !void;
    fn write(_: auto, buf: &[]u8): !usize;
    fn writeAll(_: auto, buf: &[]u8): !void;
    fn flush(_: auto): !void;
    fn finish(_: auto): !void;
    fn finishAlloc(_: auto): ![]u8;
    fn writtenBytes(): &[]u8;
    fn blockCount(): usize;
    fn totalUncompressed(): u64;
    fn isFinished(): bool;
}

export class XzWriterMt {
    allocator: std.mem.Allocator,
    options: XzOptions,
    filters: [4]FilterConfig,
    filter_count: usize,
    block_size: usize,
    num_workers: u32,
    output: std.ArrayList(u8),
    current_work_unit: std.ArrayList(u8),
    index: XzIndex,
    header_written: bool,
    finished: bool,
    progress_bytes: u64,
    fn init(allocator: std.mem.Allocator, options: XzOptions, num_workers: u32): !XzWriterMt;
    fn deinit(_: auto);
    fn ensureStreamHeader(_: auto): !void;
    fn dispatchWorkUnit(_: auto): !void;
    fn write(_: auto, buf: &[]u8): !usize;
    fn writeAll(_: auto, buf: &[]u8): !void;
    fn flush(_: auto): !void;
    fn finish(_: auto): !void;
    fn finishAlloc(_: auto): ![]u8;
    fn writtenBytes(): &[]u8;
    fn progressBytes(): u64;
    fn blockCount(): usize;
    fn workerCount(): u32;
    fn isFinished(): bool;
}

export fn encodeXzAlloc(allocator: std.mem.Allocator, input: &[]u8, options: XzOptions): ![]u8;
export fn decodeXzAlloc(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn verifyXzIntegrity(allocator: std.mem.Allocator, input: &[]u8): !bool;
export { XZ_HEADER_MAGIC, XZ_FOOTER_MAGIC, XZ_STREAM_HEADER_SIZE, XZ_STREAM_FOOTER_SIZE, XZ_MIN_STREAM_SIZE, XZ_MAX_FILTERS, XZ_MAX_PRE_FILTERS, XZ_BLOCK_HEADER_MIN_SIZE, XZ_BLOCK_HEADER_MAX_SIZE, XZ_VLI_MAX, XZ_VLI_MAX_BYTES, XZ_MAX_WORKERS, XZ_MEM_LIMIT_UNLIMITED, XZ_MT_PROGRESS_CHUNK_SIZE, VliDecodeResult, vliSize, vliEncodedLen, encodeVli, decodeVli, decodeVliValue, pad4Remainder, alignUp4, hasXzHeaderMagic, hasXzFooterMagic, StreamFlags, FilterId, FilterConfig, validateFilterChain, estimateXzBlockMemoryKb, BlockHeader, IndexRecord, XzIndex, XzOptions, XzBlockLocation, XzStreamInfo, XzStreamScanner, XzReader, XzReaderMtStats, XzReaderMt, XzWriter, XzWriterMt, encodeXzAlloc, decodeXzAlloc, decodeXzSingleStreamAlloc, xzUncompressedSize, verifyXzIntegrity };
