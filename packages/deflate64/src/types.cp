// deflate64/src/types.cp — Core enums, result structs, and slice copy utilities.
// Ported 1:1 from crates.io/deflate64@0.1.12 `src/lib.rs` and `src/inflater_checkpoint.rs`.

/// Deflate64 block type parsed from the 2-bit BTYPE header field.
pub enum BlockType {
    Uncompressed = 0,
    Static = 1,
    Dynamic = 2,
}

/// Converts a 2-bit integer into a `BlockType`, returning `null` for reserved value `3`.
pub fn blockTypeFromInt(val: u16): BlockType? {
    if (val == 0) return BlockType.Uncompressed;
    if (val == 1) return BlockType.Static;
    if (val == 2) return BlockType.Dynamic;
    return null;
}

/// Returns the numeric code (`0`, `1`, `2`) of a `BlockType`.
pub fn blockTypeToU8(bt: BlockType): u8 {
    return switch (bt) {
        .Uncompressed => 0,
        .Static => 1,
        .Dynamic => 2,
    };
}

/// Internal state machine states of `InflaterManaged`.
pub enum InflaterState {
    /// About to read BFINAL bit (1 bit).
    ReadingBFinal = 2,
    /// About to read BTYPE bits (2 bits).
    ReadingBType = 3,
    /// About to read # literal/length codes (HLIT, 5 bits).
    ReadingNumLitCodes = 4,
    /// About to read # distance codes (HDIST, 5 bits).
    ReadingNumDistCodes = 5,
    /// About to read # code length codes (HCLEN, 4 bits).
    ReadingNumCodeLengthCodes = 6,
    /// Reading the (HCLEN + 4) 3-bit code length codes.
    ReadingCodeLengthCodes = 7,
    /// Reading dynamic tree code lengths (loop top).
    ReadingTreeCodesBefore = 8,
    /// Reading dynamic tree code length repeat extension (code 16/17/18).
    ReadingTreeCodesAfter = 9,
    /// About to decode a literal or match length symbol in a compressed block.
    DecodeTop = 10,
    /// Decoding a match: have initial length code, need extra length bits.
    HaveInitialLength = 11,
    /// Decoding a match: have full length, need distance code.
    HaveFullLength = 12,
    /// Decoding a match: have distance code, need extra distance bits.
    HaveDistCode = 13,
    /// Uncompressed block: aligning bit buffer to next byte boundary.
    UncompressedAligning = 15,
    /// Uncompressed block: reading byte 1 of LEN/NLEN header.
    UncompressedByte1 = 16,
    /// Uncompressed block: reading byte 2 of LEN/NLEN header.
    UncompressedByte2 = 17,
    /// Uncompressed block: reading byte 3 of LEN/NLEN header.
    UncompressedByte3 = 18,
    /// Uncompressed block: reading byte 4 of LEN/NLEN header.
    UncompressedByte4 = 19,
    /// Uncompressed block: copying raw payload bytes.
    DecodingUncompressed = 20,
    /// Finished decompressing final block.
    Done = 24,
    /// Unrecoverable stream corruption encountered.
    DataErrored = 100,
}

/// Returns the numeric discriminant of an `InflaterState` for ordering/subtraction.
pub fn inflaterStateToU8(st: InflaterState): u8 {
    return switch (st) {
        .ReadingBFinal => 2,
        .ReadingBType => 3,
        .ReadingNumLitCodes => 4,
        .ReadingNumDistCodes => 5,
        .ReadingNumCodeLengthCodes => 6,
        .ReadingCodeLengthCodes => 7,
        .ReadingTreeCodesBefore => 8,
        .ReadingTreeCodesAfter => 9,
        .DecodeTop => 10,
        .HaveInitialLength => 11,
        .HaveFullLength => 12,
        .HaveDistCode => 13,
        .UncompressedAligning => 15,
        .UncompressedByte1 => 16,
        .UncompressedByte2 => 17,
        .UncompressedByte3 => 18,
        .UncompressedByte4 => 19,
        .DecodingUncompressed => 20,
        .Done => 24,
        .DataErrored => 100,
    };
}

/// Internal decode status mirroring `Result<T, InternalErr>`.
pub enum InternalStatus {
    Ok,
    DataNeeded,
    DataError,
}

/// Result of a `u16` bit/symbol read.
pub struct U16Status {
    pub status: InternalStatus,
    pub value: u16,
}

/// Result of the fast inner decode loop: `(bytes_written, end_of_block)` plus status.
pub struct FastLoopResult {
    pub status: InternalStatus,
    pub bytes_written: usize,
    pub end_of_block: bool,
}

/// A structure containing the result of streaming inflate.
pub struct InflateResult {
    /// The number of bytes consumed from the input slice.
    pub bytes_consumed: usize,
    /// The number of bytes written to the output slice.
    pub bytes_written: usize,
    /// `true` if there is a data error in the input buffer.
    pub data_error: bool,

    /// Creates `InflateResult` with zero bytes consumed and written, and no error.
    pub static fn new(): InflateResult {
        return InflateResult {
            bytes_consumed: 0,
            bytes_written: 0,
            data_error: false,
        };
    }
}

/// Input and output stream positions corresponding to an inflater checkpoint.
pub struct CheckpointStreamPositions {
    /// Count of input bytes already consumed before checkpoint.
    pub input_bytes_to_skip: u64,
    /// Count of output bytes already returned before checkpoint.
    pub output_bytes_already_returned: u64,
}

/// Serialized checkpoint blob paired with stream seek positions.
pub struct CheckpointData {
    /// Owned serialized checkpoint bytes (346-byte header + history window + 4-byte Fletcher-32).
    pub data: std.ArrayList(u8),
    /// Allocator owning `data`.
    pub allocator: std.mem.Allocator,
    /// Stream positions for seeking input and output upon restore.
    pub positions: CheckpointStreamPositions,

    /// Releases the serialized checkpoint buffer.
    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    /// Returns the serialized checkpoint bytes as a slice.
    pub fn asSlice(): []const u8 {
        return _.data.items;
    }
}

/// Copies `length` bytes from `source[0..length]` into `dst[0..length]`.
pub fn arrayCopy(source: []const u8, dst: []u8, length: usize) {
    let i: usize = 0;
    while (i < length) {
        dst[i] = source[i];
        i += 1;
    }
}

/// Copies `length` bytes from `source[source_index..]` into `dst[dst_index..]`.
pub fn arrayCopy1(
    source: []const u8,
    source_index: usize,
    dst: []u8,
    dst_index: usize,
    length: usize,
) {
    let i: usize = 0;
    while (i < length) {
        dst[dst_index + i] = source[source_index + i];
        i += 1;
    }
}
