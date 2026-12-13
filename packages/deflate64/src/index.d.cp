// Type definitions for CP

export enum BlockType {
    Uncompressed = 0,
    Static = 1,
    Dynamic = 2
}

export fn blockTypeFromInt(val: u16): BlockType?;
export fn blockTypeToU8(bt: BlockType): u8;
export enum InflaterState {
    ReadingBFinal = 2,
    ReadingBType = 3,
    ReadingNumLitCodes = 4,
    ReadingNumDistCodes = 5,
    ReadingNumCodeLengthCodes = 6,
    ReadingCodeLengthCodes = 7,
    ReadingTreeCodesBefore = 8,
    ReadingTreeCodesAfter = 9,
    DecodeTop = 10,
    HaveInitialLength = 11,
    HaveFullLength = 12,
    HaveDistCode = 13,
    UncompressedAligning = 15,
    UncompressedByte1 = 16,
    UncompressedByte2 = 17,
    UncompressedByte3 = 18,
    UncompressedByte4 = 19,
    DecodingUncompressed = 20,
    Done = 24,
    DataErrored = 100
}

export fn inflaterStateToU8(st: InflaterState): u8;
export enum InternalStatus {
    Ok,
    DataNeeded,
    DataError
}

export class U16Status {
    status: InternalStatus,
    value: u16,
}

export class FastLoopResult {
    status: InternalStatus,
    bytes_written: usize,
    end_of_block: bool,
}

export class InflateResult {
    bytes_consumed: usize,
    bytes_written: usize,
    data_error: bool,
    fn new(): InflateResult;
}

export class CheckpointStreamPositions {
    input_bytes_to_skip: u64,
    output_bytes_already_returned: u64,
}

export class CheckpointData {
    data: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    positions: CheckpointStreamPositions,
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
}

export fn arrayCopy(source: &[]u8, dst: []u8, length: usize);
export fn arrayCopy1(source: &[]u8, source_index: usize, dst: []u8, dst_index: usize, length: usize);
export class BitsBuffer {
    bit_buffer: u32,
    bits_in_buffer: i32,
    fn new(): BitsBuffer;
    fn fromBits(bits: u32, num_bits: i32): BitsBuffer;
}

export class InputBuffer {
    bits: BitsBuffer,
    buffer: &[]u8,
    read_bytes: usize,
    fn new(initial_bits: BitsBuffer, input_slice: &[]u8): InputBuffer;
    fn availableBits(): i32;
    fn peekAvailableBits(): u32;
    fn availableBytes(): usize;
    fn ensureBitsAvailable(_: auto, count: i32): bool;
    fn tryLoad16Bits(_: auto): u32;
    fn getBitMask(count: i32): u32;
    fn getBits(_: auto, count: i32): U16Status;
    fn load16BitsAssumeInput(_: auto): u32;
    fn getBitsAssumeInput(_: auto, count: i32): u32;
    fn copyTo(_: auto, output: []u8): usize;
    fn needsInput(): bool;
    fn skipBits(_: auto, n: i32);
    fn skipToByteBoundary(_: auto);
    fn advance(_: auto, n: usize);
}

export class CheckpointWindowSlices {
    first: &[]u8,
    second: &[]u8,
}

export class OutputWindow {
    window: [131072]u8,
    end: usize,
    bytes_used: usize,
    fn new(): OutputWindow;
    fn clearBytesUsed(_: auto);
    fn write(_: auto, b: u8);
    fn writeLengthDistance(_: auto, length: usize, distance: usize);
    fn copyFrom(_: auto, input: &mut InputBuffer, req_len: usize): usize;
    fn freeBytes(): usize;
    fn availableBytes(): usize;
    fn copyTo(_: auto, output: []u8): usize;
    fn getCheckpointData(_: auto, total_output_written: u64): CheckpointWindowSlices;
    fn restoreFromCheckpoint(_: auto, data: &[]u8, unread_bytes: usize);
}

export class UnpackedEntry {
    symbol: u16,
    code_length: i32,
}

export fn packEntry(symbol: i16, code_len: u8): i16;
export fn unpackEntry(entry: i16): UnpackedEntry;
export fn bitReverse(code: u32, length: usize): u32;
export fn getStaticLiteralTreeLength(): [288]u8;
export fn getStaticDistanceTreeLength(): [32]u8;
export class HuffmanTree {
    code_lengths_length: u16,
    table: [512]i16,
    nodes: [1152]i16,
    code_length_array: [288]u8,
    fn invalid(): HuffmanTree;
    fn staticLiteralLengthTree(): HuffmanTree;
    fn staticDistanceTree(): HuffmanTree;
    fn new(lens: &[]u8): HuffmanTree?;
    fn newInPlace(_: auto, lens: &[]u8): InternalStatus;
    fn calculateHuffmanCode(): [288]u32;
    fn createTable(_: auto): InternalStatus;
    fn getNextSymbol(input: &mut InputBuffer): U16Status;
    fn getNextSymbolAssumeInput(input: &mut InputBuffer): U16Status;
    fn codeLengths(_: auto): &[]u8;
}

export fn fletcher32Checksum(data: &[]u8): u32;
export class InflaterManaged {
    output: OutputWindow,
    bits: BitsBuffer,
    literal_length_tree: HuffmanTree,
    distance_tree: HuffmanTree,
    state: InflaterState,
    bfinal: bool,
    block_type: BlockType,
    block_length_buffer: [4]u8,
    block_length: usize,
    length: usize,
    distance_code: u16,
    extra_bits: i32,
    loop_counter: u32,
    literal_length_code_count: u32,
    distance_code_count: u32,
    code_length_code_count: u32,
    code_array_size: u32,
    length_code: u16,
    code_list: [320]u8,
    code_length_tree_code_length: [19]u8,
    deflate64: bool,
    code_length_tree: HuffmanTree,
    uncompressed_size: usize,
    total_input_loaded: u64,
    total_output_consumed: u64,
    checkpoint_input_bits: u64,
    checkpoint_bit_buffer: u8,
    checkpoint_bfinal_block_type: u8,
    fn new(): InflaterManaged;
    fn withUncompressedSize(limit_size: usize): InflaterManaged;
    fn newHeap(allocator: std.mem.Allocator): !&mut InflaterManaged;
    fn withUncompressedSizeHeap(allocator: std.mem.Allocator, limit_size: usize): !&mut InflaterManaged;
    fn finished(): bool;
    fn inputFinished(): bool;
    fn errored(): bool;
    fn availableOutput(): usize;
    fn inflate(_: auto, input_data: &[]u8, output_data: []u8): InflateResult;
    fn decode(_: auto, input: &mut InputBuffer): InternalStatus;
    fn decodeUncompressedBlock(_: auto, input: &mut InputBuffer, end_of_block: &mut bool): InternalStatus;
    fn decodeBlock(_: auto, input: &mut InputBuffer, end_of_block_seen: &mut bool): InternalStatus;
    fn decodeBlockFastInnerLoop(_: auto, input: &mut InputBuffer): FastLoopResult;
    fn decodeDynamicBlockHeader(_: auto, input: &mut InputBuffer): InternalStatus;
    fn updateCheckpointAfterWriteOrEob(_: auto, input: &mut InputBuffer, end_of_block: bool);
    fn checkpoint(_: auto, allocator: std.mem.Allocator): CheckpointData?;
    fn restoreFromCheckpoint(_: auto, checkpoint_data: &[]u8): CheckpointStreamPositions?;
}

export class DecodedBuffer {
    data: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
}

export class Deflate64Decoder {
    inner: &[]u8,
    inflater: &mut InflaterManaged,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, compressed_input: &[]u8): !Deflate64Decoder;
    fn withUncompressedSize(allocator: std.mem.Allocator, compressed_input: &[]u8, limit_size: usize): !Deflate64Decoder;
    fn deinit(_: auto);
    fn intoInner(): &[]u8;
    fn getRef(): &[]u8;
    fn read(_: auto, buf: []u8): usize ! Deflate64Error;
    fn readToEnd(_: auto, out_alloc: std.mem.Allocator): DecodedBuffer ! Deflate64Error;
}

export fn decodeAll(allocator: std.mem.Allocator, compressed_input: &[]u8): DecodedBuffer ! Deflate64Error;
