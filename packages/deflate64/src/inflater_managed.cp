// deflate64/src/inflater_managed.cp — Streaming Deflate64 InflaterManaged with checkpoint support.
// Ported 1:1 from crates.io/deflate64@0.1.12 `src/inflater_managed.rs` and `src/inflater_checkpoint.rs`.

import {
    BlockType,
    blockTypeFromInt,
    blockTypeToU8,
    InflaterState,
    inflaterStateToU8,
    InternalStatus,
    FastLoopResult,
    InflateResult,
    CheckpointStreamPositions,
    CheckpointData,
    arrayCopy,
    arrayCopy1,
} from "./types.cp";
import { BitsBuffer, InputBuffer } from "./input_buffer.cp";
import { OutputWindow, WINDOW_SIZE } from "./output_window.cp";
import {
    HuffmanTree,
    MAX_LITERAL_TREE_ELEMENTS,
    MAX_DIST_TREE_ELEMENTS,
    END_OF_BLOCK_CODE,
    NUMBER_OF_CODE_LENGTH_TREE_ELEMENTS,
} from "./huffman_tree.cp";

/// Extra bits for length codes 257..=285 (note: code 285 has 16 extra bits in Deflate64).
pub const EXTRA_LENGTH_BITS: [29]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 16,
];

/// Base lengths for length codes 257..=285.
/// Formula: `LENGTH_BASE[code - 257] + extra_bits_value`.
pub const LENGTH_BASE: [29]u8 = [
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131,
    163, 195, 227, 3,
];

/// Base distances for distance codes 0..=31 (codes 30 and 31 extend Deflate64 to 64 KiB).
/// Formula: `DISTANCE_BASE_POSITION[code] + extra_bits_value`.
pub const DISTANCE_BASE_POSITION: [32]u16 = [
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537,
    2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577, 32769, 49153,
];

/// Permutation order for dynamic block code-length alphabet (19 entries).
pub const CODE_ORDER: [19]u8 = [
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
];

/// Bit-reversed 5-bit static distance codes (32 entries).
pub const STATIC_DISTANCE_TREE_TABLE: [32]u8 = [
    0x00, 0x10, 0x08, 0x18, 0x04, 0x14, 0x0c, 0x1c, 0x02, 0x12, 0x0a, 0x1a, 0x06, 0x16, 0x0e, 0x1e,
    0x01, 0x11, 0x09, 0x19, 0x05, 0x15, 0x0d, 0x1d, 0x03, 0x13, 0x0b, 0x1b, 0x07, 0x17, 0x0f, 0x1f,
];

/// Maximum Deflate64 match length (`(2^16 - 1) + 3 = 65538`).
pub const TABLE_LOOKUP_LENGTH_MAX: usize = 65538;
/// Maximum Deflate64 back-reference distance (`65536`).
pub const TABLE_LOOKUP_DISTANCE_MAX: usize = 65536;

/// Binary checkpoint header size in bytes (346 bytes).
pub const CHECKPOINT_HEADER_SIZE: usize = 346;
/// Current binary checkpoint format version (`0x1001`).
pub const CHECKPOINT_VERSION: u16 = 0x1001;

/// Computes the Fletcher-32 checksum over `data` matching `inflater_checkpoint.rs`.
pub fn fletcher32Checksum(data: []const u8): u32 {
    let a: u32 = 0;
    let b: u32 = 0;
    let i: usize = 0;
    while (i < data.len) {
        a = a +% @as(u32, @intCast(data[i]));
        b = b +% a;
        i += 1;
    }
    return (b << 16) | (a & 0xFFFF);
}

fn appendU16Le(list: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u16) {
    const bytes: [2]u8 = [
        @as(u8, @truncate(v)),
        @as(u8, @truncate(v >> 8)),
    ];
    list.appendSlice(alloc, &bytes) catch @panic("deflate64 out of memory");
}

fn appendU32Le(list: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u32) {
    const bytes: [4]u8 = [
        @as(u8, @truncate(v)),
        @as(u8, @truncate(v >> 8)),
        @as(u8, @truncate(v >> 16)),
        @as(u8, @truncate(v >> 24)),
    ];
    list.appendSlice(alloc, &bytes) catch @panic("deflate64 out of memory");
}

fn appendU64Le(list: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u64) {
    const bytes: [8]u8 = [
        @as(u8, @truncate(v)),
        @as(u8, @truncate(v >> 8)),
        @as(u8, @truncate(v >> 16)),
        @as(u8, @truncate(v >> 24)),
        @as(u8, @truncate(v >> 32)),
        @as(u8, @truncate(v >> 40)),
        @as(u8, @truncate(v >> 48)),
        @as(u8, @truncate(v >> 56)),
    ];
    list.appendSlice(alloc, &bytes) catch @panic("deflate64 out of memory");
}

fn readU16Le(slice: []const u8): u16 {
    return @as(u16, @intCast(slice[0])) | (@as(u16, @intCast(slice[1])) << 8);
}

fn readU32Le(slice: []const u8): u32 {
    return @as(u32, @intCast(slice[0]))
        | (@as(u32, @intCast(slice[1])) << 8)
        | (@as(u32, @intCast(slice[2])) << 16)
        | (@as(u32, @intCast(slice[3])) << 24);
}

fn readU64Le(slice: []const u8): u64 {
    return @as(u64, @intCast(slice[0]))
        | (@as(u64, @intCast(slice[1])) << 8)
        | (@as(u64, @intCast(slice[2])) << 16)
        | (@as(u64, @intCast(slice[3])) << 24)
        | (@as(u64, @intCast(slice[4])) << 32)
        | (@as(u64, @intCast(slice[5])) << 40)
        | (@as(u64, @intCast(slice[6])) << 48)
        | (@as(u64, @intCast(slice[7])) << 56);
}

fn divCeilU64(n: u64, d: u64): u64 {
    if (n == 0) return 0;
    return ((n - 1) / d) + 1;
}

/// The streaming Inflater for Deflate64 (PKWARE Enhanced Deflate, method 9).
///
/// This struct embeds a 128 KiB circular `OutputWindow`, so heap allocation via
/// `InflaterManaged.newHeap(allocator)` is recommended for stack-constrained contexts.
pub struct InflaterManaged {
    /// 128 KiB circular sliding output window.
    pub output: OutputWindow,
    /// Persistent bit accumulator across streaming calls.
    pub bits: BitsBuffer,
    /// Active literal/length Huffman decoding tree.
    pub literal_length_tree: HuffmanTree,
    /// Active distance Huffman decoding tree.
    pub distance_tree: HuffmanTree,

    /// Current state machine phase.
    pub state: InflaterState,
    /// Whether the current block has BFINAL=1.
    pub bfinal: bool,
    /// Current block type (Uncompressed, Static, Dynamic).
    pub block_type: BlockType,

    /// 4-byte LEN/NLEN buffer for uncompressed blocks.
    pub block_length_buffer: [4]u8,
    /// Remaining raw bytes in current uncompressed block.
    pub block_length: usize,

    /// Active LZ77 match length.
    pub length: usize,
    /// Active LZ77 distance code (`0..=31`).
    pub distance_code: u16,
    /// Pending extra bits count for length or distance.
    pub extra_bits: i32,

    /// Dynamic header loop index.
    pub loop_counter: u32,
    /// HLIT + 257.
    pub literal_length_code_count: u32,
    /// HDIST + 1.
    pub distance_code_count: u32,
    /// HCLEN + 4.
    pub code_length_code_count: u32,
    /// Total dynamic code lengths (`HLIT + HDIST + 258`).
    pub code_array_size: u32,
    /// Last decoded code-length symbol (`0..=18`).
    pub length_code: u16,

    /// Scratch buffer for dynamic literal/length + distance code lengths (`288 + 32 = 320`).
    pub code_list: [320]u8,
    /// Scratch buffer for the 19 code-length tree lengths.
    pub code_length_tree_code_length: [19]u8,
    /// Enables Deflate64 16-bit extra length on symbol 285 and 64 KiB distances.
    pub deflate64: bool,
    /// Code-length Huffman tree used to parse dynamic block headers.
    pub code_length_tree: HuffmanTree,
    /// Optional upper bound on total uncompressed bytes (`maxInt(usize)` = unlimited).
    pub uncompressed_size: usize,

    /// Total input bytes loaded into the bit reader across all `inflate()` calls.
    pub total_input_loaded: u64,
    /// Total decompressed output bytes returned to the caller.
    pub total_output_consumed: u64,

    /// Exact input bit position of the latest checkpoint.
    pub checkpoint_input_bits: u64,
    /// Low byte of input `bit_buffer` at the latest checkpoint.
    pub checkpoint_bit_buffer: u8,
    /// Packed `(bfinal << 7) | block_type` at the latest checkpoint.
    pub checkpoint_bfinal_block_type: u8,

    /// Initializes a new `InflaterManaged` with no uncompressed size limit.
    pub static fn new(): InflaterManaged {
        return InflaterManaged.withUncompressedSize(std.math.maxInt(usize));
    }

    /// Initializes a new `InflaterManaged` with an expected uncompressed byte limit.
    pub static fn withUncompressedSize(limit_size: usize): InflaterManaged {
        return InflaterManaged {
            output: OutputWindow.new(),
            bits: BitsBuffer.new(),
            literal_length_tree: HuffmanTree.invalid(),
            distance_tree: HuffmanTree.invalid(),
            state: InflaterState.ReadingBFinal,
            bfinal: false,
            block_type: BlockType.Uncompressed,
            block_length_buffer: std.mem.zeroes([4]u8),
            block_length: 0,
            length: 0,
            distance_code: 0,
            extra_bits: 0,
            loop_counter: 0,
            literal_length_code_count: 0,
            distance_code_count: 0,
            code_length_code_count: 0,
            code_array_size: 0,
            length_code: 0,
            code_list: std.mem.zeroes([320]u8),
            code_length_tree_code_length: std.mem.zeroes([19]u8),
            deflate64: true,
            code_length_tree: HuffmanTree.invalid(),
            uncompressed_size: limit_size,
            total_input_loaded: 0,
            total_output_consumed: 0,
            checkpoint_input_bits: 0,
            checkpoint_bit_buffer: 0,
            checkpoint_bfinal_block_type: 0,
        };
    }

    /// Allocates and initializes a new `InflaterManaged` on the heap.
    pub static fn newHeap(allocator: std.mem.Allocator): !*InflaterManaged {
        let ptr = try unsafe { allocator.create(InflaterManaged) };
        ptr.* = InflaterManaged.new();
        return ptr;
    }

    /// Allocates and initializes a new `InflaterManaged` with `limit_size` on the heap.
    pub static fn withUncompressedSizeHeap(
        allocator: std.mem.Allocator,
        limit_size: usize,
    ): !*InflaterManaged {
        let ptr = try unsafe { allocator.create(InflaterManaged) };
        ptr.* = InflaterManaged.withUncompressedSize(limit_size);
        return ptr;
    }

    /// Returns `true` if decompression finished and no more buffered output is available,
    /// or if the inflater is in an error state.
    pub fn finished(): bool {
        return (_.state == InflaterState.Done && _.availableOutput() == 0)
            || _.state == InflaterState.DataErrored;
    }

    /// Returns `true` if input decompression finished (even if buffered output remains)
    /// or if the inflater is in an error state.
    pub fn inputFinished(): bool {
        return _.state == InflaterState.Done || _.state == InflaterState.DataErrored;
    }

    /// Returns `true` if this inflater encountered corrupted stream data.
    pub fn errored(): bool {
        return _.state == InflaterState.DataErrored;
    }

    /// Returns the number of decompressed bytes currently buffered in the output window.
    pub fn availableOutput(): usize {
        return _.output.availableBytes();
    }

    /// Decompresses from `input_data` into `output_data`.
    ///
    /// Runs until `output_data` is full, `input_data` is exhausted, the end of the
    /// Deflate64 stream is reached, or a stream error is detected.
    pub fn inflate(*_, input_data: []const u8, output_data: []u8): InflateResult {
        let result = InflateResult.new();
        let input = InputBuffer.new(_.bits, input_data);
        let out_slice: []u8 = output_data;

        while (true) {
            let copied: usize = 0;
            if (_.uncompressed_size == std.math.maxInt(usize)) {
                copied = _.output.copyTo(out_slice);
            } else if (@as(u64, @intCast(_.uncompressed_size)) > _.total_output_consumed) {
                const rem_u64 = @as(u64, @intCast(_.uncompressed_size)) - _.total_output_consumed;
                const remaining: usize = @as(usize, @intCast(rem_u64));
                const cap_len = if (out_slice.len < remaining) out_slice.len else remaining;
                out_slice = out_slice[0..cap_len];
                copied = _.output.copyTo(out_slice);
            } else {
                _.state = InflaterState.Done;
                _.output.clearBytesUsed();
            }

            if (copied > 0) {
                out_slice = out_slice[copied..];
                result.bytes_written += copied;
                _.total_output_consumed += @as(u64, @intCast(copied));
            }

            if (out_slice.len == 0) {
                break;
            }

            if (_.errored()) {
                result.data_error = true;
                break;
            } else if (_.inputFinished()) {
                break;
            }

            const dec_status = _.decode(&input);
            if (dec_status == InternalStatus.Ok) {
                continue;
            } else if (dec_status == InternalStatus.DataNeeded) {
                break;
            } else {
                _.state = InflaterState.DataErrored;
                result.data_error = true;
                break;
            }
        }

        _.bits = input.bits;
        _.total_input_loaded += @as(u64, @intCast(input.read_bytes));
        result.bytes_consumed = input.read_bytes;
        return result;
    }

    /// Advances the top-level block state machine by one step.
    pub fn decode(*_, input: *InputBuffer): InternalStatus {
        let eob: bool = false;
        let st: InternalStatus = InternalStatus.Ok;

        if (_.errored()) {
            return InternalStatus.DataError;
        } else if (_.inputFinished()) {
            return InternalStatus.Ok;
        }

        if (_.state == InflaterState.ReadingBFinal) {
            const b = input.getBits(1);
            if (b.status != InternalStatus.Ok) {
                return b.status;
            }
            _.bfinal = b.value != 0;
            _.state = InflaterState.ReadingBType;
        }

        if (_.state == InflaterState.ReadingBType) {
            const b = input.getBits(2);
            if (b.status != InternalStatus.Ok) {
                return b.status;
            }
            const maybe_bt = blockTypeFromInt(b.value);
            if (bt := maybe_bt) {
                _.block_type = bt;
            } else {
                return InternalStatus.DataError;
            }
            if (_.block_type == BlockType.Dynamic) {
                _.state = InflaterState.ReadingNumLitCodes;
            } else if (_.block_type == BlockType.Static) {
                _.literal_length_tree = HuffmanTree.staticLiteralLengthTree();
                _.distance_tree = HuffmanTree.staticDistanceTree();
                _.state = InflaterState.DecodeTop;
            } else {
                _.state = InflaterState.UncompressedAligning;
            }
        }

        if (_.block_type == BlockType.Dynamic) {
            if (inflaterStateToU8(_.state) < inflaterStateToU8(InflaterState.DecodeTop)) {
                st = _.decodeDynamicBlockHeader(input);
            } else {
                st = _.decodeBlock(input, &eob);
            }
        } else if (_.block_type == BlockType.Static) {
            st = _.decodeBlock(input, &eob);
        } else {
            st = _.decodeUncompressedBlock(input, &eob);
        }

        if (eob && _.bfinal) {
            _.state = InflaterState.Done;
        }
        return st;
    }

    /// Decodes an uncompressed (stored, BTYPE=00) block.
    pub fn decodeUncompressedBlock(*_, input: *InputBuffer, end_of_block: *bool): InternalStatus {
        end_of_block.* = false;
        while (true) {
            if (_.state == InflaterState.UncompressedAligning) {
                input.skipToByteBoundary();
                _.state = InflaterState.UncompressedByte1;
                continue;
            }

            if (_.state == InflaterState.UncompressedByte1
                || _.state == InflaterState.UncompressedByte2
                || _.state == InflaterState.UncompressedByte3
                || _.state == InflaterState.UncompressedByte4)
            {
                const b = input.getBits(8);
                if (b.status != InternalStatus.Ok) {
                    return b.status;
                }
                const idx: usize = @as(
                    usize,
                    @intCast(inflaterStateToU8(_.state) - inflaterStateToU8(InflaterState.UncompressedByte1)),
                );
                _.block_length_buffer[idx] = @as(u8, @truncate(b.value));

                if (_.state == InflaterState.UncompressedByte4) {
                    const len_lo: usize = @as(usize, @intCast(_.block_length_buffer[0]));
                    const len_hi: usize = @as(usize, @intCast(_.block_length_buffer[1]));
                    _.block_length = len_lo + len_hi * 256;

                    const nlen_lo: u16 = @as(u16, @intCast(_.block_length_buffer[2]));
                    const nlen_hi: u16 = @as(u16, @intCast(_.block_length_buffer[3]));
                    const nlen: u16 = nlen_lo | (nlen_hi << 8);
                    const len_u16: u16 = @as(u16, @truncate(_.block_length));
                    if (len_u16 != ~nlen) {
                        return InternalStatus.DataError;
                    }
                }

                if (_.state == InflaterState.UncompressedByte1) {
                    _.state = InflaterState.UncompressedByte2;
                } else if (_.state == InflaterState.UncompressedByte2) {
                    _.state = InflaterState.UncompressedByte3;
                } else if (_.state == InflaterState.UncompressedByte3) {
                    _.state = InflaterState.UncompressedByte4;
                } else {
                    _.state = InflaterState.DecodingUncompressed;
                }
                continue;
            }

            if (_.state == InflaterState.DecodingUncompressed) {
                const bytes_copied = _.output.copyFrom(input, _.block_length);
                _.block_length -= bytes_copied;

                if (_.block_length == 0) {
                    _.state = InflaterState.ReadingBFinal;
                    end_of_block.* = true;
                    _.updateCheckpointAfterWriteOrEob(input, true);
                    return InternalStatus.Ok;
                }

                _.updateCheckpointAfterWriteOrEob(input, false);
                if (_.output.freeBytes() == 0) {
                    return InternalStatus.Ok;
                }
                return InternalStatus.DataNeeded;
            }

            return InternalStatus.DataError;
        }
    }

    /// Decodes symbols in a Static or Dynamic Huffman-compressed block.
    pub fn decodeBlock(*_, input: *InputBuffer, end_of_block_seen: *bool): InternalStatus {
        end_of_block_seen.* = false;

        if (_.state == InflaterState.DecodeTop) {
            const fast = _.decodeBlockFastInnerLoop(input);
            if (fast.status == InternalStatus.DataError) {
                return InternalStatus.DataError;
            }
            if (fast.end_of_block) {
                end_of_block_seen.* = true;
                _.state = InflaterState.ReadingBFinal;
                _.updateCheckpointAfterWriteOrEob(input, true);
                return InternalStatus.Ok;
            }
            if (fast.bytes_written > 0) {
                _.updateCheckpointAfterWriteOrEob(input, false);
                return InternalStatus.Ok;
            }
        }

        // State machine path handling partial input byte-by-byte
        let free_bytes = _.output.freeBytes();
        while (free_bytes >= TABLE_LOOKUP_LENGTH_MAX) {
            if (_.state == InflaterState.DecodeTop) {
                const sym_res = _.literal_length_tree.getNextSymbol(input);
                if (sym_res.status != InternalStatus.Ok) {
                    return sym_res.status;
                }
                let symbol = sym_res.value;
                if (symbol < 256) {
                    _.output.write(@as(u8, @truncate(symbol)));
                    free_bytes -= 1;
                    _.updateCheckpointAfterWriteOrEob(input, false);
                } else if (symbol == 256) {
                    end_of_block_seen.* = true;
                    _.state = InflaterState.ReadingBFinal;
                    _.updateCheckpointAfterWriteOrEob(input, true);
                    return InternalStatus.Ok;
                } else {
                    symbol -= 257;
                    if (symbol < 8) {
                        symbol += 3;
                        _.extra_bits = 0;
                    } else if (!_.deflate64 && symbol == 28) {
                        symbol = 258;
                        _.extra_bits = 0;
                    } else {
                        const sym_idx: usize = @as(usize, @intCast(symbol));
                        if (sym_idx >= EXTRA_LENGTH_BITS.len) {
                            return InternalStatus.DataError;
                        }
                        _.extra_bits = @as(i32, @intCast(EXTRA_LENGTH_BITS[sym_idx]));
                    }
                    _.length = @as(usize, @intCast(symbol));
                    _.state = InflaterState.HaveInitialLength;
                    continue;
                }
            } else if (_.state == InflaterState.HaveInitialLength) {
                if (_.extra_bits > 0) {
                    const b = input.getBits(_.extra_bits);
                    if (b.status != InternalStatus.Ok) {
                        return b.status;
                    }
                    if (_.length >= LENGTH_BASE.len) {
                        return InternalStatus.DataError;
                    }
                    _.length = @as(usize, @intCast(LENGTH_BASE[_.length])) + @as(usize, @intCast(b.value));
                }
                _.state = InflaterState.HaveFullLength;
                continue;
            } else if (_.state == InflaterState.HaveFullLength) {
                if (_.block_type == BlockType.Dynamic) {
                    const d = _.distance_tree.getNextSymbol(input);
                    if (d.status != InternalStatus.Ok) {
                        return d.status;
                    }
                    _.distance_code = d.value;
                } else {
                    const d = input.getBits(5);
                    if (d.status != InternalStatus.Ok) {
                        return d.status;
                    }
                    _.distance_code = @as(u16, @intCast(STATIC_DISTANCE_TREE_TABLE[@as(usize, @intCast(d.value))]));
                }
                _.state = InflaterState.HaveDistCode;
                continue;
            } else if (_.state == InflaterState.HaveDistCode) {
                let offset: usize = 0;
                if (_.distance_code > 3) {
                    _.extra_bits = @as(i32, @intCast((_.distance_code - 2) >> 1));
                    const b = input.getBits(_.extra_bits);
                    if (b.status != InternalStatus.Ok) {
                        return b.status;
                    }
                    const d_idx: usize = @as(usize, @intCast(_.distance_code));
                    if (d_idx >= DISTANCE_BASE_POSITION.len) {
                        return InternalStatus.DataError;
                    }
                    offset = @as(usize, @intCast(DISTANCE_BASE_POSITION[d_idx])) + @as(usize, @intCast(b.value));
                } else {
                    offset = @as(usize, @intCast(_.distance_code)) + 1;
                }

                if (_.length > TABLE_LOOKUP_LENGTH_MAX || offset > TABLE_LOOKUP_DISTANCE_MAX) {
                    return InternalStatus.DataError;
                }

                _.output.writeLengthDistance(_.length, offset);
                free_bytes -= _.length;
                _.state = InflaterState.DecodeTop;
                _.updateCheckpointAfterWriteOrEob(input, false);
            } else {
                return InternalStatus.DataError;
            }
        }

        return InternalStatus.Ok;
    }

    /// Tight inner loop for decoding literals and length/distance pairs when >= 8 input bytes
    /// and >= 65538 output bytes are available.
    pub fn decodeBlockFastInnerLoop(*_, input: *InputBuffer): FastLoopResult {
        const initial_free = _.output.freeBytes();

        while (true) {
            if (_.output.freeBytes() < TABLE_LOOKUP_LENGTH_MAX || input.availableBytes() < 8) {
                return FastLoopResult {
                    status: InternalStatus.Ok,
                    bytes_written: initial_free - _.output.freeBytes(),
                    end_of_block: false,
                };
            }

            const sym_res = _.literal_length_tree.getNextSymbolAssumeInput(input);
            if (sym_res.status != InternalStatus.Ok) {
                return FastLoopResult {
                    status: InternalStatus.DataError,
                    bytes_written: 0,
                    end_of_block: false,
                };
            }
            const symbol = sym_res.value;

            if (symbol < 256) {
                _.output.write(@as(u8, @truncate(symbol)));
            } else if (symbol == 256) {
                return FastLoopResult {
                    status: InternalStatus.Ok,
                    bytes_written: initial_free - _.output.freeBytes(),
                    end_of_block: true,
                };
            } else if (symbol <= 285) {
                const length_index: usize = @as(usize, @intCast(symbol - 257));
                let match_len: usize = 0;
                if (length_index < 8) {
                    match_len = length_index + 3;
                } else {
                    const eb: i32 = @as(i32, @intCast(EXTRA_LENGTH_BITS[length_index]));
                    const extra_val = input.getBitsAssumeInput(eb);
                    match_len = @as(usize, @intCast(LENGTH_BASE[length_index])) + @as(usize, @intCast(extra_val));
                }

                let dist_code: usize = 0;
                if (_.block_type == BlockType.Dynamic) {
                    const d_res = _.distance_tree.getNextSymbolAssumeInput(input);
                    if (d_res.status != InternalStatus.Ok) {
                        return FastLoopResult {
                            status: InternalStatus.DataError,
                            bytes_written: 0,
                            end_of_block: false,
                        };
                    }
                    dist_code = @as(usize, @intCast(d_res.value));
                } else {
                    const raw5: usize = @as(usize, @intCast(input.getBitsAssumeInput(5)));
                    dist_code = @as(usize, @intCast(STATIC_DISTANCE_TREE_TABLE[raw5]));
                }

                let offset: usize = 0;
                if (dist_code <= 3) {
                    offset = dist_code + 1;
                } else {
                    if (dist_code >= DISTANCE_BASE_POSITION.len) {
                        return FastLoopResult {
                            status: InternalStatus.DataError,
                            bytes_written: 0,
                            end_of_block: false,
                        };
                    }
                    const eb: i32 = @as(i32, @intCast((dist_code - 2) >> 1));
                    const extra_val = input.getBitsAssumeInput(eb);
                    offset = @as(usize, @intCast(DISTANCE_BASE_POSITION[dist_code])) + @as(usize, @intCast(extra_val));
                }

                if (match_len > TABLE_LOOKUP_LENGTH_MAX || offset > TABLE_LOOKUP_DISTANCE_MAX) {
                    return FastLoopResult {
                        status: InternalStatus.DataError,
                        bytes_written: 0,
                        end_of_block: false,
                    };
                }
                _.output.writeLengthDistance(match_len, offset);
            } else {
                return FastLoopResult {
                    status: InternalStatus.DataError,
                    bytes_written: 0,
                    end_of_block: false,
                };
            }
        }
    }

    /// Parses a dynamic Huffman block header (HLIT, HDIST, HCLEN, code-length tree,
    /// and literal/length + distance Huffman trees).
    pub fn decodeDynamicBlockHeader(*_, input: *InputBuffer): InternalStatus {
        while (true) {
            if (_.state == InflaterState.ReadingNumLitCodes) {
                const b = input.getBits(5);
                if (b.status != InternalStatus.Ok) return b.status;
                _.literal_length_code_count = @as(u32, @intCast(b.value)) + 257;
                _.state = InflaterState.ReadingNumDistCodes;
                continue;
            }
            if (_.state == InflaterState.ReadingNumDistCodes) {
                const b = input.getBits(5);
                if (b.status != InternalStatus.Ok) return b.status;
                _.distance_code_count = @as(u32, @intCast(b.value)) + 1;
                _.state = InflaterState.ReadingNumCodeLengthCodes;
                continue;
            }
            if (_.state == InflaterState.ReadingNumCodeLengthCodes) {
                const b = input.getBits(4);
                if (b.status != InternalStatus.Ok) return b.status;
                _.code_length_code_count = @as(u32, @intCast(b.value)) + 4;
                _.loop_counter = 0;
                _.state = InflaterState.ReadingCodeLengthCodes;
                continue;
            }
            if (_.state == InflaterState.ReadingCodeLengthCodes) {
                while (_.loop_counter < _.code_length_code_count) {
                    const b = input.getBits(3);
                    if (b.status != InternalStatus.Ok) return b.status;
                    const ord_idx: usize = @as(usize, @intCast(CODE_ORDER[@as(usize, @intCast(_.loop_counter))]));
                    _.code_length_tree_code_length[ord_idx] = @as(u8, @truncate(b.value));
                    _.loop_counter += 1;
                }

                let rem_idx: usize = @as(usize, @intCast(_.code_length_code_count));
                while (rem_idx < CODE_ORDER.len) {
                    const ord_idx: usize = @as(usize, @intCast(CODE_ORDER[rem_idx]));
                    _.code_length_tree_code_length[ord_idx] = 0;
                    rem_idx += 1;
                }

                const tree_st = _.code_length_tree.newInPlace(&_.code_length_tree_code_length);
                if (tree_st != InternalStatus.Ok) {
                    return tree_st;
                }
                _.code_array_size = _.literal_length_code_count + _.distance_code_count;
                _.loop_counter = 0;
                _.state = InflaterState.ReadingTreeCodesBefore;
                continue;
            }
            if (_.state == InflaterState.ReadingTreeCodesBefore
                || _.state == InflaterState.ReadingTreeCodesAfter)
            {
                while (_.loop_counter < _.code_array_size) {
                    if (_.state == InflaterState.ReadingTreeCodesBefore) {
                        const sym = _.code_length_tree.getNextSymbol(input);
                        if (sym.status != InternalStatus.Ok) return sym.status;
                        _.length_code = sym.value;
                    }

                    if (_.length_code <= 15) {
                        _.code_list[@as(usize, @intCast(_.loop_counter))] = @as(u8, @truncate(_.length_code));
                        _.loop_counter += 1;
                    } else if (_.length_code == 16) {
                        _.state = InflaterState.ReadingTreeCodesAfter;
                        if (_.loop_counter == 0) {
                            return InternalStatus.DataError;
                        }
                        const b = input.getBits(2);
                        if (b.status != InternalStatus.Ok) return b.status;
                        const prev_code = _.code_list[@as(usize, @intCast(_.loop_counter - 1))];
                        const repeat_count: u32 = @as(u32, @intCast(b.value)) + 3;
                        if (_.loop_counter + repeat_count > _.code_array_size) {
                            return InternalStatus.DataError;
                        }
                        let r: u32 = 0;
                        while (r < repeat_count) {
                            _.code_list[@as(usize, @intCast(_.loop_counter))] = prev_code;
                            _.loop_counter += 1;
                            r += 1;
                        }
                    } else if (_.length_code == 17) {
                        _.state = InflaterState.ReadingTreeCodesAfter;
                        const b = input.getBits(3);
                        if (b.status != InternalStatus.Ok) return b.status;
                        const repeat_count: u32 = @as(u32, @intCast(b.value)) + 3;
                        if (_.loop_counter + repeat_count > _.code_array_size) {
                            return InternalStatus.DataError;
                        }
                        let r: u32 = 0;
                        while (r < repeat_count) {
                            _.code_list[@as(usize, @intCast(_.loop_counter))] = 0;
                            _.loop_counter += 1;
                            r += 1;
                        }
                    } else {
                        _.state = InflaterState.ReadingTreeCodesAfter;
                        const b = input.getBits(7);
                        if (b.status != InternalStatus.Ok) return b.status;
                        const repeat_count: u32 = @as(u32, @intCast(b.value)) + 11;
                        if (_.loop_counter + repeat_count > _.code_array_size) {
                            return InternalStatus.DataError;
                        }
                        let r: u32 = 0;
                        while (r < repeat_count) {
                            _.code_list[@as(usize, @intCast(_.loop_counter))] = 0;
                            _.loop_counter += 1;
                            r += 1;
                        }
                    }
                    _.state = InflaterState.ReadingTreeCodesBefore;
                }
                break;
            }
            return InternalStatus.DataError;
        }

        let lit_lens = std.mem.zeroes([288]u8);
        let dist_lens = std.mem.zeroes([32]u8);

        const lit_cnt: usize = @as(usize, @intCast(_.literal_length_code_count));
        const dist_cnt: usize = @as(usize, @intCast(_.distance_code_count));
        if (lit_cnt > MAX_LITERAL_TREE_ELEMENTS || dist_cnt > MAX_DIST_TREE_ELEMENTS) {
            return InternalStatus.DataError;
        }

        arrayCopy(&_.code_list, &lit_lens, lit_cnt);
        arrayCopy1(&_.code_list, lit_cnt, &dist_lens, 0, dist_cnt);

        if (lit_lens[END_OF_BLOCK_CODE] == 0) {
            return InternalStatus.DataError;
        }

        const st1 = _.literal_length_tree.newInPlace(&lit_lens);
        if (st1 != InternalStatus.Ok) return st1;
        const st2 = _.distance_tree.newInPlace(&dist_lens);
        if (st2 != InternalStatus.Ok) return st2;

        _.state = InflaterState.DecodeTop;
        return InternalStatus.Ok;
    }

    /// Updates lightweight checkpoint tracking metadata after each output write or EOB.
    pub fn updateCheckpointAfterWriteOrEob(*_, input: *InputBuffer, end_of_block: bool) {
        const loaded_bits = (_.total_input_loaded + @as(u64, @intCast(input.read_bytes))) * 8;
        _.checkpoint_input_bits = loaded_bits - @as(u64, @intCast(input.availableBits()));
        _.checkpoint_bit_buffer = @as(u8, @truncate(input.peekAvailableBits()));
        const bfinal_flag: u8 = if (_.bfinal) 128 else 0;
        if (end_of_block) {
            _.checkpoint_bfinal_block_type = blockTypeToU8(BlockType.Uncompressed) | bfinal_flag;
        } else {
            _.checkpoint_bfinal_block_type = blockTypeToU8(_.block_type) | bfinal_flag;
        }
    }

    /// Serializes the most recent inflater checkpoint for use with `restoreFromCheckpoint()`.
    ///
    /// Returns `null` if no checkpoint is available (no data processed yet, inflater errored,
    /// or decompression already complete with output drained).
    pub fn checkpoint(*_, allocator: std.mem.Allocator): CheckpointData? {
        if (_.checkpoint_input_bits == 0
            || _.errored()
            || (_.output.availableBytes() == 0 && _.state == InflaterState.Done))
        {
            return null;
        }

        const maybe_bt = blockTypeFromInt(@as(u16, @intCast(_.checkpoint_bfinal_block_type & 0x7F)));
        const ck_block_type = maybe_bt orelse return null;

        const uncompressed_remaining: u16 = if (ck_block_type == BlockType.Uncompressed)
            @as(u16, @truncate(_.block_length))
        else
            0;

        let lit_codes = std.mem.zeroes([288]u8);
        let dist_codes = std.mem.zeroes([32]u8);
        if (ck_block_type == BlockType.Dynamic) {
            const l_lens = _.literal_length_tree.codeLengths();
            arrayCopy(l_lens, &lit_codes, l_lens.len);
            const d_lens = _.distance_tree.codeLengths();
            arrayCopy(d_lens, &dist_codes, d_lens.len);
        }

        const bytes_unread: u32 = @as(u32, @intCast(_.output.availableBytes()));
        const output_bytes_written: u64 = _.total_output_consumed + @as(u64, @intCast(bytes_unread));
        const win_slices = _.output.getCheckpointData(output_bytes_written);

        const num_buf_bits: u3 = @as(u3, @truncate((8 - (_.checkpoint_input_bits & 7)) & 7));
        const mask_u16: u16 = (@as(u16, 1) << @as(u4, @intCast(num_buf_bits))) - 1;
        const buffered_value: u8 = _.checkpoint_bit_buffer & @as(u8, @truncate(mask_u16));

        let out: std.ArrayList(u8) = .empty;
        const total_cap = CHECKPOINT_HEADER_SIZE + win_slices.first.len + win_slices.second.len + 4;
        out.ensureTotalCapacity(allocator, total_cap) catch @panic("deflate64 out of memory");

        appendU16Le(&out, allocator, CHECKPOINT_VERSION);
        appendU64Le(&out, allocator, _.checkpoint_input_bits);
        out.append(allocator, buffered_value) catch @panic("deflate64 out of memory");
        out.append(allocator, _.checkpoint_bfinal_block_type) catch @panic("deflate64 out of memory");
        appendU16Le(&out, allocator, uncompressed_remaining);
        out.appendSlice(allocator, &lit_codes) catch @panic("deflate64 out of memory");
        out.appendSlice(allocator, &dist_codes) catch @panic("deflate64 out of memory");
        appendU64Le(&out, allocator, output_bytes_written);
        appendU32Le(&out, allocator, bytes_unread);
        out.appendSlice(allocator, win_slices.first) catch @panic("deflate64 out of memory");
        out.appendSlice(allocator, win_slices.second) catch @panic("deflate64 out of memory");

        const checksum = fletcher32Checksum(out.items);
        appendU32Le(&out, allocator, checksum);

        return CheckpointData {
            data: out,
            allocator: allocator,
            positions: CheckpointStreamPositions {
                input_bytes_to_skip: divCeilU64(_.checkpoint_input_bits, 8),
                output_bytes_already_returned: output_bytes_written - @as(u64, @intCast(bytes_unread)),
            },
        };
    }

    /// Restores inflater state from a previously serialized checkpoint.
    ///
    /// Returns `null` if the checkpoint is corrupt, truncated, has an invalid Fletcher-32
    /// checksum, or has an incompatible version.
    pub fn restoreFromCheckpoint(*_, checkpoint_data: []const u8): CheckpointStreamPositions? {
        if (checkpoint_data.len < CHECKPOINT_HEADER_SIZE + 4) {
            return null;
        }
        const payload_len = checkpoint_data.len - 4;
        const payload = checkpoint_data[0..payload_len];
        const stored_checksum = readU32Le(checkpoint_data[payload_len..checkpoint_data.len]);
        if (fletcher32Checksum(payload) != stored_checksum) {
            return null;
        }

        const version = readU16Le(payload[0..2]);
        if (version != CHECKPOINT_VERSION) {
            return null;
        }
        const input_bits = readU64Le(payload[2..10]);
        const buffered_value = payload[10];
        const bfinal_block_type = payload[11];
        const remaining_uncompressed = readU16Le(payload[12..14]);
        const lit_codes = payload[14..302];
        const dist_codes = payload[302..334];
        const output_bytes_written = readU64Le(payload[334..342]);
        const output_bytes_unread = readU32Le(payload[342..346]);
        const window_data = payload[346..payload_len];

        const num_buffered_bits: i32 = @as(i32, @intCast((8 - (input_bits & 7)) & 7));
        const restored_bits = BitsBuffer.fromBits(@as(u32, @intCast(buffered_value)), num_buffered_bits);

        const hist_u64 = if (output_bytes_written < @as(u64, TABLE_LOOKUP_DISTANCE_MAX))
            output_bytes_written
        else
            @as(u64, TABLE_LOOKUP_DISTANCE_MAX);
        const hist_u32: u32 = @as(u32, @intCast(hist_u64));
        const expected_u32: u32 = if (hist_u32 > output_bytes_unread) hist_u32 else output_bytes_unread;
        const expected_window_len: usize = @as(usize, @intCast(expected_u32));
        if (window_data.len != expected_window_len || window_data.len > WINDOW_SIZE) {
            return null;
        }

        if (output_bytes_written < @as(u64, @intCast(output_bytes_unread))) {
            return null;
        }
        const output_already_returned = output_bytes_written - @as(u64, @intCast(output_bytes_unread));
        if (_.uncompressed_size != std.math.maxInt(usize)
            && output_already_returned > @as(u64, @intCast(_.uncompressed_size)))
        {
            return null;
        }

        const is_bfinal = (bfinal_block_type & 128) != 0;
        const maybe_bt = blockTypeFromInt(@as(u16, @intCast(bfinal_block_type & 127)));
        const ck_bt = maybe_bt orelse return null;

        let lit_tree = HuffmanTree.invalid();
        let dist_tree = HuffmanTree.invalid();
        if (ck_bt == BlockType.Dynamic) {
            let i: usize = 0;
            while (i < lit_codes.len) {
                if (lit_codes[i] > 16) return null;
                i += 1;
            }
            let j: usize = 0;
            while (j < dist_codes.len) {
                if (dist_codes[j] > 16) return null;
                j += 1;
            }
            if (lit_tree.newInPlace(lit_codes) != InternalStatus.Ok) return null;
            if (dist_tree.newInPlace(dist_codes) != InternalStatus.Ok) return null;
        } else if (ck_bt == BlockType.Uncompressed
            && remaining_uncompressed > 0
            && restored_bits.bits_in_buffer != 0)
        {
            return null;
        }

        _.bits = restored_bits;
        _.checkpoint_input_bits = input_bits;
        _.checkpoint_bit_buffer = buffered_value;
        _.total_output_consumed = output_already_returned;
        _.total_input_loaded = divCeilU64(input_bits, 8);
        _.output.restoreFromCheckpoint(window_data, @as(usize, @intCast(output_bytes_unread)));
        _.checkpoint_bfinal_block_type = bfinal_block_type;

        _.bfinal = is_bfinal;
        _.block_type = ck_bt;
        if (ck_bt == BlockType.Uncompressed) {
            _.block_length = @as(usize, @intCast(remaining_uncompressed));
            if (remaining_uncompressed > 0) {
                _.state = InflaterState.DecodingUncompressed;
            } else if (!is_bfinal) {
                _.state = InflaterState.ReadingBFinal;
            } else {
                _.state = InflaterState.Done;
            }
        } else if (ck_bt == BlockType.Static) {
            _.literal_length_tree = HuffmanTree.staticLiteralLengthTree();
            _.distance_tree = HuffmanTree.staticDistanceTree();
            _.state = InflaterState.DecodeTop;
        } else {
            _.literal_length_tree = lit_tree;
            _.distance_tree = dist_tree;
            _.state = InflaterState.DecodeTop;
        }

        return CheckpointStreamPositions {
            input_bytes_to_skip: divCeilU64(input_bits, 8),
            output_bytes_already_returned: output_already_returned,
        };
    }
}
