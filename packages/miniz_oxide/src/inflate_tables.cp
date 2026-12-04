// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Inflate Huffman tables, flags, `BlockBoundaryState`, `DecompressorOxide`, state machine
/// definitions, tree initialization, and bit-reader helpers.
///
/// 1:1 port of the data structures and table builders from Rust `miniz_oxide` v0.8.9
/// (`src/inflate/core.rs`).

import {
    FEATURE_WITH_ALLOC,
    FEATURE_BLOCK_BOUNDARY,
    FEATURE_RUSTC_DEP_OF_STD,
    HUFFMAN_LENGTH_ORDER,
} from "./shared.cp";
import {
    TINFLStatus,
    InputWrapper,
} from "./inflate_output_buffer.cp";

/// Size of the sliding window dictionary for inflate (32 KiB).
pub const TINFL_LZ_DICT_SIZE: usize = 32768;

/// The number of Huffman tables used by inflate.
pub const INFLATE_MAX_HUFF_TABLES: usize = 3;
/// Length of the literal/length Huffman table.
pub const INFLATE_MAX_HUFF_SYMBOLS_0: usize = 288;
/// Length of the distance Huffman table.
pub const INFLATE_MAX_HUFF_SYMBOLS_1: usize = 32;
/// Length of the code-length Huffman table.
pub const INFLATE_MAX_HUFF_SYMBOLS_2: usize = 19;
/// Maximum bit length handled by the fast lookup table.
pub const FAST_LOOKUP_BITS: u8 = 10;
/// Size of the fast lookup table (`1 << 10 = 1024`).
pub const FAST_LOOKUP_SIZE: usize = 1024;
/// Maximum size of the overflow Huffman binary tree (`288 * 2 = 576`).
pub const MAX_HUFF_TREE_SIZE: usize = INFLATE_MAX_HUFF_SYMBOLS_0 * 2;
/// Table index for literal/length codes.
pub const INFLATE_LITLEN_TABLE: usize = 0;
/// Table index for distance codes.
pub const INFLATE_DIST_TABLE: usize = 1;
/// Table index for code-length codes.
pub const INFLATE_HUFFLEN_TABLE: usize = 2;
/// Size of `len_codes` buffer (power of two for mask-based bounds elimination).
pub const LEN_CODES_SIZE: usize = 512;
/// Bitmask for indexing `len_codes`.
pub const LEN_CODES_MASK: usize = LEN_CODES_SIZE - 1;

/// Minimum sizes for `(litlen, dist, hufflen)` tables.
pub const MIN_TABLE_SIZES: [3]u16 = [257, 1, 4];

/// Flags to `decompress()` to control how inflation works (`inflate_flags`).
pub const TINFL_FLAG_PARSE_ZLIB_HEADER: u32 = 1;
/// Indicate that more compressed input will be provided in subsequent calls.
pub const TINFL_FLAG_HAS_MORE_INPUT: u32 = 2;
/// The output buffer should not wrap around.
pub const TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF: u32 = 4;
/// Calculate the Adler-32 checksum of the output data even if not inflating a zlib stream.
pub const TINFL_FLAG_COMPUTE_ADLER32: u32 = 8;
/// Ignore Adler-32 checksum even if inflating a zlib stream.
pub const TINFL_FLAG_IGNORE_ADLER32: u32 = 64;
/// Return `TINFLStatus.BlockBoundary` on reaching the boundary between deflate blocks.
@cfg(FEATURE_BLOCK_BOUNDARY)
pub const TINFL_FLAG_STOP_ON_BLOCK_BOUNDARY: u32 = 128;

/// Bit buffer type (64-bit on 64-bit targets).
pub type InflateBitBuffer = u64;

/// Result pair returned by `HuffmanTable.lookup` and `HuffmanTable.tree_lookup`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LookupResult {
    pub symbol: i32 = 0;
    pub code_len: u32 = 0;
}

/// A struct containing Huffman fast-lookup and overflow tree tables used by `DecompressorOxide`.
@[Clone]
pub struct HuffmanTable {
    /// Fast lookup table for codes up to `FAST_LOOKUP_BITS` bits.
    /// Lower 9 bits store symbol, next 6 bits store length; negative means overflow tree node.
    pub look_up: [FAST_LOOKUP_SIZE]i16 = [0; FAST_LOOKUP_SIZE];
    /// Full Huffman tree for codes longer than `FAST_LOOKUP_BITS`.
    /// Positive values are leaf symbols; negative values are internal node offsets.
    pub tree: [MAX_HUFF_TREE_SIZE]i16 = [0; MAX_HUFF_TREE_SIZE];

    /// Create a zero-initialized `HuffmanTable`.
    pub static fn new(): HuffmanTable {
        return HuffmanTable{
            look_up: [0; FAST_LOOKUP_SIZE],
            tree: [0; MAX_HUFF_TREE_SIZE],
        };
    }

    /// Look up a symbol in the fast lookup table.
    pub fn fast_lookup(bit_buf: InflateBitBuffer): i16 {
        return _.look_up[(bit_buf & ((FAST_LOOKUP_SIZE - 1) as InflateBitBuffer)) as usize];
    }

    /// Traverse the overflow Huffman binary tree to find the symbol and bit length.
    pub fn tree_lookup(fast_symbol: i32, bit_buf: InflateBitBuffer, init_code_len: u8): LookupResult {
        let symbol = fast_symbol;
        let code_len = init_code_len;
        while (true) {
            const bit = ((bit_buf >> (code_len as u6)) & 1) as i32;
            const tree_index = ((~symbol) + bit) as usize;
            if (tree_index < MAX_HUFF_TREE_SIZE) {
                symbol = _.tree[tree_index] as i32;
            } else {
                symbol = 32767;
            }
            code_len += 1;
            if (symbol >= 0) {
                break;
            }
        }
        return LookupResult{
            symbol: symbol,
            code_len: code_len as u32,
        };
    }

    /// Look up a symbol and code length from the bits in `bit_buf`.
    pub fn lookup(bit_buf: InflateBitBuffer): LookupResult {
        const symbol = _.fast_lookup(bit_buf) as i32;
        if (symbol >= 0) {
            const length = (symbol >> 9) as u32;
            return LookupResult{ symbol: symbol, code_len: length };
        }
        return _.tree_lookup(symbol, bit_buf, FAST_LOOKUP_BITS);
    }
}

/// Internal state of the inflate state machine.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum InflateInternalState: i32 {
    Start = 0,
    ReadZlibCmf,
    ReadZlibFlg,
    ReadBlockHeader,
    BlockTypeNoCompression,
    RawHeader,
    RawMemcpy1,
    RawMemcpy2,
    ReadTableSizes,
    ReadHufflenTableCodeSize,
    ReadLitlenDistTablesCodeSize,
    ReadExtraBitsCodeSize,
    DecodeLitlen,
    WriteSymbol,
    ReadExtraBitsLitlen,
    DecodeDistance,
    ReadExtraBitsDistance,
    RawReadFirstByte,
    RawStoreFirstByte,
    WriteLenBytesToEnd,
    BlockDone,
    HuffDecodeOuterLoop1,
    HuffDecodeOuterLoop2,
    ReadAdler32,

    DoneForever,

    // Failure states.
    BlockTypeUnexpected,
    BadCodeSizeSum,
    BadDistOrLiteralTableLength,
    BadTotalSymbols,
    BadZlibHeader,
    DistanceOutOfBounds,
    BadRawLength,
    BadCodeSizeDistPrevLookup,
    InvalidLitlen,
    InvalidDist,
}

/// Returns `true` if `st` is one of the terminal failure states.
@cfg(!FEATURE_RUSTC_DEP_OF_STD)
pub fn inflate_state_is_failure(st: InflateInternalState): bool {
    return switch (st) {
        .BlockTypeUnexpected,
        .BadCodeSizeSum,
        .BadDistOrLiteralTableLength,
        .BadTotalSymbols,
        .BadZlibHeader,
        .DistanceOutOfBounds,
        .BadRawLength,
        .BadCodeSizeDistPrevLookup,
        .InvalidLitlen,
        .InvalidDist => true,
        else => false,
    };
}

/// Minimal data representing the `DecompressorOxide` state when paused between deflate blocks
/// (i.e. `decompress()` returned `TINFLStatus.BlockBoundary`).
@cfg(FEATURE_BLOCK_BOUNDARY)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BlockBoundaryState {
    /// Number of bits from the last consumed input byte needed for the next block (`0..=7`).
    pub num_bits: u8 = 0;
    /// The `num_bits` MSBs from the last consumed input byte, stored in the LSBs.
    pub bit_buf: u8 = 0;
    /// Zlib CMF byte.
    pub z_header0: u32 = 0;
    /// Zlib FLG byte.
    pub z_header1: u32 = 0;
    /// Adler-32 checksum of the data decompressed so far.
    pub check_adler32: u32 = 1;

    /// Construct a default `BlockBoundaryState`.
    pub static fn default(): BlockBoundaryState {
        return BlockBoundaryState{
            num_bits: 0,
            bit_buf: 0,
            z_header0: 0,
            z_header1: 0,
            check_adler32: 1,
        };
    }
}

/// Main decompression struct (`miniz_oxide::inflate::core::DecompressorOxide`).
@[Clone]
pub struct DecompressorOxide {
    /// Current state of the decompressor.
    pub state: InflateInternalState = InflateInternalState.Start;
    /// Number of bits in the bit buffer.
    pub num_bits: u32 = 0;
    /// Zlib CMF byte.
    pub z_header0: u32 = 0;
    /// Zlib FLG byte.
    pub z_header1: u32 = 0;
    /// Adler-32 checksum read from the zlib trailer.
    pub z_adler32: u32 = 0;
    /// 1 if the current block is the last block, 0 otherwise.
    pub finish: u8 = 0;
    /// Type of the current block or active Huffman table being initialized.
    pub block_type: u8 = 0;
    /// Running Adler-32 checksum of decompressed output.
    pub check_adler32: u32 = 0;
    /// Last match distance.
    pub dist: u32 = 0;
    /// Multi-purpose counter (match length, symbol index, header bytes, etc.).
    pub counter: u32 = 0;
    /// Number of extra bits for the last length or distance code.
    pub num_extra: u8 = 0;
    /// Number of entries in each Huffman table.
    pub table_sizes: [INFLATE_MAX_HUFF_TABLES]u16 = [0; INFLATE_MAX_HUFF_TABLES];
    /// Input bit buffer.
    pub bit_buf: InflateBitBuffer = 0;
    /// Decoded Huffman tables (litlen, dist, hufflen).
    pub tables: [INFLATE_MAX_HUFF_TABLES]HuffmanTable = [
        HuffmanTable.new(),
        HuffmanTable.new(),
        HuffmanTable.new(),
    ];
    /// Code lengths for the literal/length table.
    pub code_size_literal: [INFLATE_MAX_HUFF_SYMBOLS_0]u8 = [0; INFLATE_MAX_HUFF_SYMBOLS_0];
    /// Code lengths for the distance table.
    pub code_size_dist: [INFLATE_MAX_HUFF_SYMBOLS_1]u8 = [0; INFLATE_MAX_HUFF_SYMBOLS_1];
    /// Code lengths for the code-length Huffman table.
    pub code_size_huffman: [INFLATE_MAX_HUFF_SYMBOLS_2]u8 = [0; INFLATE_MAX_HUFF_SYMBOLS_2];
    /// Raw stored-block header bytes (LEN + NLEN).
    pub raw_header: [4]u8 = [0; 4];
    /// Scratch buffer for RLE-decoded literal/length + distance code lengths.
    pub len_codes: [LEN_CODES_SIZE]u8 = [0; LEN_CODES_SIZE];

    /// Create a new `DecompressorOxide` with all fields set to 0.
    pub static fn new(): DecompressorOxide {
        return DecompressorOxide.default();
    }

    /// Create a default zero-initialized `DecompressorOxide`.
    pub static fn default(): DecompressorOxide {
        return DecompressorOxide{
            state: InflateInternalState.Start,
            num_bits: 0,
            z_header0: 0,
            z_header1: 0,
            z_adler32: 0,
            finish: 0,
            block_type: 0,
            check_adler32: 0,
            dist: 0,
            counter: 0,
            num_extra: 0,
            table_sizes: [0; INFLATE_MAX_HUFF_TABLES],
            bit_buf: 0,
            tables: [HuffmanTable.new(), HuffmanTable.new(), HuffmanTable.new()],
            code_size_literal: [0; INFLATE_MAX_HUFF_SYMBOLS_0],
            code_size_dist: [0; INFLATE_MAX_HUFF_SYMBOLS_1],
            code_size_huffman: [0; INFLATE_MAX_HUFF_SYMBOLS_2],
            raw_header: [0; 4],
            len_codes: [0; LEN_CODES_SIZE],
        };
    }

    /// Reset the current state to `Start`.
    pub fn init(*_) {
        _.state = InflateInternalState.Start;
    }

    /// Returns the Adler-32 checksum of the currently decompressed data.
    /// Returns `Some(1)` if decompressing zlib while ignoring Adler-32.
    @cfg(!FEATURE_RUSTC_DEP_OF_STD)
    pub fn adler32(): u32? {
        if (_.state != InflateInternalState.Start
            && !inflate_state_is_failure(_.state)
            && _.z_header0 != 0)
        {
            return _.check_adler32;
        }
        return null;
    }

    /// Returns the Adler-32 checksum read from the zlib trailer if available.
    @cfg(!FEATURE_RUSTC_DEP_OF_STD)
    pub fn adler32_header(): u32? {
        if (_.state != InflateInternalState.Start
            && _.state != InflateInternalState.BadZlibHeader
            && _.z_header0 != 0)
        {
            return _.z_adler32;
        }
        return null;
    }

    /// Returns the current `BlockBoundaryState` when paused at a deflate block boundary.
    @cfg(FEATURE_BLOCK_BOUNDARY)
    pub fn block_boundary_state(): BlockBoundaryState? {
        if (_.state == InflateInternalState.ReadBlockHeader) {
            return BlockBoundaryState{
                num_bits: _.num_bits as u8,
                bit_buf: (_.bit_buf & 0xFF) as u8,
                z_header0: _.z_header0,
                z_header1: _.z_header1,
                check_adler32: _.check_adler32,
            };
        }
        return null;
    }

    /// Create a new `DecompressorOxide` resuming from a saved `BlockBoundaryState`.
    @cfg(FEATURE_BLOCK_BOUNDARY)
    pub static fn from_block_boundary_state(st: BlockBoundaryState): DecompressorOxide {
        let d = DecompressorOxide.default();
        d.state = InflateInternalState.ReadBlockHeader;
        d.num_bits = st.num_bits as u32;
        d.bit_buf = st.bit_buf as InflateBitBuffer;
        d.z_header0 = st.z_header0;
        d.z_header1 = st.z_header1;
        d.z_adler32 = 1;
        d.check_adler32 = st.check_adler32;
        return d;
    }
}

/// Base length for each length code (padded to 32 entries for mask-based bounds elimination).
pub const LENGTH_BASE: [32]u16 = [
    3,  4,  5,  6,  7,  8,  9,  10,  11,  13,  15,  17,  19,  23,  27,  31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258, 512, 512, 512,
];

/// Number of extra bits for each length code.
pub const LENGTH_EXTRA: [32]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0, 0, 0, 0,
];

/// Base distance for each distance code (0..=29).
pub const DIST_BASE: [30]u16 = [
    1,    2,    3,    4,    5,    7,      9,      13,     17,     25,    33,
    49,   65,   97,   129,  193,  257,    385,    513,    769,    1025,  1537,
    2049, 3073, 4097, 6145, 8193, 12289,  16385,  24577,
];

/// Mask used when indexing `LENGTH_BASE` / `LENGTH_EXTRA`.
pub const BASE_EXTRA_MASK: usize = 31;

/// Compute the number of extra bits used for a distance code.
pub fn num_extra_bits_for_distance_code(code: u8): u8 {
    const c = code >> 1;
    if (c > 0) {
        return c - 1;
    }
    return 0;
}

/// Hot stack-resident state variables copied from `DecompressorOxide` during `decompress()`.
@[Copy, Clone, Debug]
pub struct LocalVars {
    pub bit_buf: InflateBitBuffer = 0;
    pub num_bits: u32 = 0;
    pub dist: u32 = 0;
    pub counter: u32 = 0;
    pub num_extra: u8 = 0;
}

/// State machine step action returned by inflate helper routines.
@[Copy, Clone, PartialEq, Eq, Debug]
pub union Action {
    None: void,
    Jump: InflateInternalState,
    End: TINFLStatus,
}

/// Migrated from Rust `macro_rules! generate_state!`:
/// Applies a state-machine `Action` to the current state variable, returning an optional
/// terminal `TINFLStatus` when the loop should exit.
macro GenerateStateHelper(target) {
    pub fn apply_action(*_, act: Action): TINFLStatus? {
        return switch (act) {
            .None => null,
            .Jump(next_st) => {
                _.state = next_st;
                return null;
            }
            .End(res) => res,
        };
    }
}

/// Read a little-endian `u16` from `iter` and advance by 2 bytes.
pub fn read_u16_le_in(iter: *InputWrapper): u16 {
    const s = iter.as_slice();
    let ret: u16 = 0;
    if (s.len >= 2) {
        ret = (s[0] as u16) | ((s[1] as u16) << 8);
    }
    iter.advance(2);
    return ret;
}

/// Ensure at least 30 bits are buffered in `l.bit_buf` by reading 4 bytes when needed.
pub fn fill_bit_buffer(l: *LocalVars, in_iter: *InputWrapper) {
    if (l.num_bits < 30) {
        l.bit_buf |= (in_iter.read_u32_le() as InflateBitBuffer) << (l.num_bits as u6);
        l.num_bits += 32;
    }
}

/// Check that the zlib header (`cmf`, `flg`) is valid per RFC 1950 and fits the output window.
pub fn validate_zlib_header(cmf: u32, flg: u32, flags: u32, mask: usize): Action {
    let failed = (((cmf * 256) + flg) % 31 != 0)
        || ((flg & 0b00100000) != 0)
        || ((cmf & 15) != 8);

    const shift_amt = ((cmf >> 4) + 8) as u6;
    const window_size: usize = (1 as usize) << shift_amt;
    if ((flags & TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) == 0) {
        if ((mask + 1) < window_size) {
            failed = true;
        }
    }
    if (window_size > 32768) {
        failed = true;
    }

    if (failed) {
        return Action{ Jump: InflateInternalState.BadZlibHeader };
    }
    return Action{ Jump: InflateInternalState.ReadBlockHeader };
}

/// Determine the appropriate end-of-input status based on `TINFL_FLAG_HAS_MORE_INPUT`.
pub fn end_of_input(flags: u32): Action {
    if ((flags & TINFL_FLAG_HAS_MORE_INPUT) != 0) {
        return Action{ End: TINFLStatus.NeedsMoreInput };
    }
    return Action{ End: TINFLStatus.FailedCannotMakeProgress };
}

/// Return whole unused bytes from `l.bit_buf` back to the input stream (up to `max`).
pub fn undo_bytes(l: *LocalVars, max_undo: u32): u32 {
    const avail = l.num_bits >> 3;
    const res = if (avail < max_undo) { avail } else { max_undo };
    l.num_bits -= res << 3;
    return res;
}

/// Populate `r` with RFC 1951 fixed/static Huffman code lengths.
pub fn start_static_table(r: *DecompressorOxide) {
    r.table_sizes[INFLATE_LITLEN_TABLE] = 288;
    r.table_sizes[INFLATE_DIST_TABLE] = 32;
    let i: usize = 0;
    while (i < 144) {
        r.code_size_literal[i] = 8;
        i += 1;
    }
    while (i < 256) {
        r.code_size_literal[i] = 9;
        i += 1;
    }
    while (i < 280) {
        r.code_size_literal[i] = 7;
        i += 1;
    }
    while (i < 288) {
        r.code_size_literal[i] = 8;
        i += 1;
    }
    i = 0;
    while (i < 32) {
        r.code_size_dist[i] = 5;
        i += 1;
    }
}

/// Reverse all 16 bits of `n`.
pub fn inflate_reverse_bits(n: u16): u16 {
    let x: u16 = ((n & 0xAAAA) >> 1) | ((n & 0x5555) << 1);
    x = ((x & 0xCCCC) >> 2) | ((x & 0x3333) << 2);
    x = ((x & 0xF0F0) >> 4) | ((x & 0x0F0F) << 4);
    return (x >> 8) | (x << 8);
}

/// Result of attempting to read `amount` bits from the input stream.
@[Copy, Clone, Debug]
pub struct ReadBitsResult {
    pub ok: bool = false;
    pub bits: InflateBitBuffer = 0;
    pub action: Action = Action{ None: {} };
}

/// Try to read `amount` bits from `l` / `in_iter`.
pub fn read_bits_val(
    l: *LocalVars,
    amount: u32,
    in_iter: *InputWrapper,
    flags: u32,
): ReadBitsResult {
    while (l.num_bits < amount) {
        if (b := in_iter.read_byte()) {
            l.bit_buf |= (b as InflateBitBuffer) << (l.num_bits as u6);
            l.num_bits += 8;
        } else {
            return ReadBitsResult{
                ok: false,
                bits: 0,
                action: end_of_input(flags),
            };
        }
    }

    const mask: InflateBitBuffer = ((1 as InflateBitBuffer) << (amount as u6)) - 1;
    const bits = l.bit_buf & mask;
    l.bit_buf >>= (amount as u6);
    l.num_bits -= amount;
    return ReadBitsResult{
        ok: true,
        bits: bits,
        action: Action{ None: {} },
    };
}

/// Discard `l.num_bits & 7` padding bits to reach the next byte boundary.
pub fn pad_to_bytes_step(l: *LocalVars, in_iter: *InputWrapper, flags: u32): Action {
    const pad = l.num_bits & 7;
    const res = read_bits_val(l, pad, in_iter, flags);
    if (!res.ok) {
        return res.action;
    }
    return Action{ None: {} };
}

/// Result of attempting to decode one Huffman symbol from `table`.
@[Copy, Clone, Debug]
pub struct DecodeHuffResult {
    pub ok: bool = false;
    pub symbol: i32 = 0;
    pub action: Action = Action{ None: {} };
}

/// Try to decode the next Huffman symbol from `r.tables[table]`, refilling `l.bit_buf`
/// minimally when fewer than 2 input bytes remain.
pub fn decode_huffman_symbol(
    r: *DecompressorOxide,
    l: *LocalVars,
    table: usize,
    flags: u32,
    in_iter: *InputWrapper,
): DecodeHuffResult {
    if (l.num_bits < 15) {
        if (in_iter.bytes_left() < 2) {
            while (true) {
                let temp = r.tables[table].fast_lookup(l.bit_buf) as i32;
                if (temp >= 0) {
                    const code_len = (temp >> 9) as u32;
                    if (code_len != 0 && l.num_bits >= code_len) {
                        break;
                    }
                } else if (l.num_bits > (FAST_LOOKUP_BITS as u32)) {
                    let code_len: u32 = FAST_LOOKUP_BITS as u32;
                    while (true) {
                        const bit = ((l.bit_buf >> (code_len as u6)) & 1) as i32;
                        const tree_idx = ((~temp) + bit) as usize;
                        temp = r.tables[table].tree[tree_idx] as i32;
                        code_len += 1;
                        if (temp >= 0 || l.num_bits < code_len + 1) {
                            break;
                        }
                    }
                    if (temp >= 0) {
                        break;
                    }
                }

                if (byte := in_iter.read_byte()) {
                    l.bit_buf |= (byte as InflateBitBuffer) << (l.num_bits as u6);
                    l.num_bits += 8;
                } else {
                    return DecodeHuffResult{
                        ok: false,
                        symbol: 0,
                        action: end_of_input(flags),
                    };
                }

                if (l.num_bits >= 15) {
                    break;
                }
            }
        } else {
            l.bit_buf |= (read_u16_le_in(in_iter) as InflateBitBuffer) << (l.num_bits as u6);
            l.num_bits += 16;
        }
    }

    let symbol = r.tables[table].fast_lookup(l.bit_buf) as i32;
    let code_len: u32 = 0;
    if (symbol >= 0) {
        code_len = (symbol >> 9) as u32;
        symbol &= 511;
    } else {
        const res = r.tables[table].tree_lookup(symbol, l.bit_buf, FAST_LOOKUP_BITS);
        symbol = res.symbol;
        code_len = res.code_len;
    }

    l.bit_buf >>= (code_len as u6);
    l.num_bits -= code_len;
    return DecodeHuffResult{
        ok: true,
        symbol: symbol,
        action: Action{ None: {} },
    };
}

/// Build the fast-lookup and overflow Huffman trees for the active table(s) in `r`.
pub fn init_tree(r: *DecompressorOxide, l: *LocalVars): Action? {
    while (true) {
        const bt = r.block_type as usize;
        if (bt > INFLATE_HUFFLEN_TABLE) {
            return null;
        }

        let code_sizes_len: usize = INFLATE_MAX_HUFF_SYMBOLS_2;
        if (bt == INFLATE_LITLEN_TABLE) {
            code_sizes_len = INFLATE_MAX_HUFF_SYMBOLS_0;
        } else if (bt == INFLATE_DIST_TABLE) {
            code_sizes_len = INFLATE_MAX_HUFF_SYMBOLS_1;
        }

        let total_symbols: [16]u16 = [0; 16];
        let next_code: [17]u32 = [0; 17];
        const INVALID_CODE: i16 = (1 << 9) | 286;

        let i: usize = 0;
        while (i < FAST_LOOKUP_SIZE) {
            r.tables[bt].look_up[i] = INVALID_CODE;
            i += 1;
        }
        if (bt != INFLATE_HUFFLEN_TABLE) {
            i = 0;
            while (i < MAX_HUFF_TREE_SIZE) {
                r.tables[bt].tree[i] = 0;
                i += 1;
            }
        }

        const table_size = r.table_sizes[bt] as usize;
        if (table_size > code_sizes_len) {
            return null;
        }

        i = 0;
        while (i < table_size) {
            let cs_u8: u8 = 0;
            if (bt == INFLATE_LITLEN_TABLE) {
                cs_u8 = r.code_size_literal[i];
            } else if (bt == INFLATE_DIST_TABLE) {
                cs_u8 = r.code_size_dist[i];
            } else {
                cs_u8 = r.code_size_huffman[i];
            }
            const cs = cs_u8 as usize;
            if (cs >= 16) {
                return null;
            }
            total_symbols[cs] += 1;
            i += 1;
        }

        let used_symbols: u16 = 0;
        let total: u32 = 0;
        let k: usize = 1;
        while (k < 16) {
            const ts = total_symbols[k];
            used_symbols += ts;
            total += ts as u32;
            total <<= 1;
            next_code[k + 1] = total;
            k += 1;
        }

        if (total != 65536 && (used_symbols > 1 || bt == INFLATE_HUFFLEN_TABLE)) {
            return Action{ Jump: InflateInternalState.BadTotalSymbols };
        }

        let tree_next: i16 = -1;
        let symbol_index: usize = 0;
        while (symbol_index < table_size) {
            let raw_cs: u8 = 0;
            if (bt == INFLATE_LITLEN_TABLE) {
                raw_cs = r.code_size_literal[symbol_index];
            } else if (bt == INFLATE_DIST_TABLE) {
                raw_cs = r.code_size_dist[symbol_index];
            } else {
                raw_cs = r.code_size_huffman[symbol_index];
            }
            const code_size = raw_cs & 15;
            if (code_size == 0) {
                symbol_index += 1;
                continue;
            }

            const cur_code = next_code[code_size as usize];
            next_code[code_size as usize] += 1;

            const shift_mask = (32 - (code_size as u32)) as u5;
            const n = (cur_code & (0xFFFFFFFF >> shift_mask)) as u16;
            let rev_code = inflate_reverse_bits(n) >> ((16 - code_size) as u4);

            if (code_size <= FAST_LOOKUP_BITS) {
                const entry: i16 = ((code_size as i16) << 9) | (symbol_index as i16);
                const step: u16 = (1 as u16) << (code_size as u4);
                while ((rev_code as usize) < FAST_LOOKUP_SIZE) {
                    r.tables[bt].look_up[rev_code as usize] = entry;
                    rev_code += step;
                }
                symbol_index += 1;
                continue;
            }

            const fast_idx = (rev_code as usize) & (FAST_LOOKUP_SIZE - 1);
            let tree_cur = r.tables[bt].look_up[fast_idx];
            if (tree_cur == INVALID_CODE) {
                r.tables[bt].look_up[fast_idx] = tree_next;
                tree_cur = tree_next;
                tree_next -= 2;
            }

            rev_code >>= ((FAST_LOOKUP_BITS - 1) as u4);
            let depth: u8 = FAST_LOOKUP_BITS + 1;
            while (depth < code_size) {
                rev_code >>= 1;
                tree_cur -= (rev_code & 1) as i16;
                const tree_index = ((-tree_cur) - 1) as usize;
                if (tree_index >= MAX_HUFF_TREE_SIZE) {
                    return null;
                }
                if (r.tables[bt].tree[tree_index] == 0) {
                    r.tables[bt].tree[tree_index] = tree_next;
                    tree_cur = tree_next;
                    tree_next -= 2;
                } else {
                    tree_cur = r.tables[bt].tree[tree_index];
                }
                depth += 1;
            }

            rev_code >>= 1;
            tree_cur -= (rev_code & 1) as i16;
            const leaf_idx = ((-tree_cur) - 1) as usize;
            if (leaf_idx >= MAX_HUFF_TREE_SIZE) {
                return null;
            }
            r.tables[bt].tree[leaf_idx] = symbol_index as i16;
            symbol_index += 1;
        }

        if (r.block_type == (INFLATE_HUFFLEN_TABLE as u8)) {
            l.counter = 0;
            return Action{ Jump: InflateInternalState.ReadLitlenDistTablesCodeSize };
        }

        if (r.block_type == (INFLATE_LITLEN_TABLE as u8)) {
            break;
        }
        r.block_type -= 1;
    }

    l.counter = 0;
    return Action{ Jump: InflateInternalState.DecodeLitlen };
}
