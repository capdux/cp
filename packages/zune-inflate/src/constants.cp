// Deflate & Gzip constants and static Huffman decode-result tables.
// 1:1 port of `zune-inflate/src/constants.rs` and `zune-inflate/src/gzip_constants.rs`.

// ============================================================================
// 1. Gzip Header & Footer Constants (`gzip_constants.rs`)
// ============================================================================

pub const GZIP_ID1: u8 = 0x1F;
pub const GZIP_ID2: u8 = 0x8B;
pub const GZIP_CM_DEFLATE: u8 = 8;
pub const GZIP_FRESERVED: u8 = 0xE0;
pub const GZIP_FEXTRA: u8 = 0x04;
pub const GZIP_FOOTER_SIZE: usize = 8;
pub const GZIP_FHCRC: u8 = 0x02;
pub const GZIP_FNAME: u8 = 0x08;
pub const GZIP_FCOMMENT: u8 = 0x10;

// ============================================================================
// 2. Deflate Huffman & Block Constants (`constants.rs`)
// ============================================================================

/// Number of symbols in each Huffman code.
pub const DEFLATE_NUM_PRECODE_SYMS: usize = 19;
pub const DEFLATE_NUM_LITLEN_SYMS: usize = 288;
pub const DEFLATE_NUM_OFFSET_SYMS: usize = 32;

/// Maximum possible overrun when decoding codeword lengths.
pub const DEFLATE_MAX_LENS_OVERRUN: usize = 137;

/// Order in which precode lengths are stored in the dynamic Huffman header.
pub const DEFLATE_PRECODE_LENS_PERMUTATION: [19]u8 = [
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
];

pub const PRECODE_ENOUGH: usize = 128;

/// Maximum codeword length across all codes.
pub const DEFLATE_MAX_CODEWORD_LENGTH: usize = 15;
pub const DEFLATE_MAX_OFFSET_CODEWORD_LENGTH: usize = 15;
pub const DEFLATE_MAX_LITLEN_CODEWORD_LENGTH: usize = 15;

pub const PRECODE_TABLE_BITS: usize = 7;
pub const LITLEN_TABLE_BITS: usize = 11;
pub const LITLEN_ENOUGH: usize = 2342;

/// Maximum bits found in the primary lookup table for offsets;
/// offsets larger than this require a lookup into a sub-table.
pub const OFFSET_TABLEBITS: usize = 8;

/// Power-of-two table size (512) allowing branchless `& 511` masking.
pub const OFFSET_ENOUGH: usize = 512;

/// Maximum number of symbols across all codes.
pub const DEFLATE_MAX_NUM_SYMS: usize = 288;

/// Maximum codeword length in bits for each precode symbol.
pub const DEFLATE_MAX_PRE_CODEWORD_LEN: u8 = 7;

/// Presence of a literal entry in the litlen decode table.
pub const HUFFDEC_LITERAL: u32 = 0x80000000;
/// Presence of `HUFFDEC_SUBTABLE_POINTER` or `HUFFDEC_END_OF_BLOCK`.
pub const HUFFDEC_EXCEPTIONAL: u32 = 0x00008000;
/// Subtable pointer entry in the litlen or offset decode table.
pub const HUFFDEC_SUBTABLE_POINTER: u32 = 0x00004000;
/// End-of-block entry in the litlen decode table.
pub const HUFFDEC_END_OF_BLOCK: u32 = 0x00002000;

/// Deflate block type tags (2-bit BTYPE field).
pub const DEFLATE_BLOCKTYPE_UNCOMPRESSED: u64 = 0;
pub const DEFLATE_BLOCKTYPE_STATIC: u64 = 1;
pub const DEFLATE_BLOCKTYPE_DYNAMIC_HUFFMAN: u64 = 2;
pub const DEFLATE_BLOCKTYPE_RESERVED: u64 = 3;

/// Effective primary lookup bits for litlen table (`min(15, 11) = 11`).
pub const LITLEN_DECODE_BITS: usize = 11;

/// Maximum length of a deflate LZ77 match.
pub const DEFLATE_MAX_MATCH_LEN: usize = 258;

/// Number of bytes copied per fast-copy iteration.
pub const FASTCOPY_BYTES: usize = 16;

/// Worst-case maximum number of output bytes written during each fastloop iteration.
pub const FASTLOOP_MAX_BYTES_WRITTEN: usize = 6 + DEFLATE_MAX_MATCH_LEN + (2 * FASTCOPY_BYTES);

/// Precode decode result static parts (`presym << 16`).
pub const PRECODE_DECODE_RESULTS: [19]u32 = [
    0 << 16, 1 << 16, 2 << 16, 3 << 16, 4 << 16,
    5 << 16, 6 << 16, 7 << 16, 8 << 16, 9 << 16,
    10 << 16, 11 << 16, 12 << 16, 13 << 16, 14 << 16,
    15 << 16, 16 << 16, 17 << 16, 18 << 16,
];

/// Offset decode result static parts (`(offset_base << 16) | extra_bits`).
pub const OFFSET_DECODE_RESULTS: [32]u32 = [
    (1 << 16) | 0, (2 << 16) | 0, (3 << 16) | 0, (4 << 16) | 0,
    (5 << 16) | 1, (7 << 16) | 1, (9 << 16) | 2, (13 << 16) | 2,
    (17 << 16) | 3, (25 << 16) | 3, (33 << 16) | 4, (49 << 16) | 4,
    (65 << 16) | 5, (97 << 16) | 5, (129 << 16) | 6, (193 << 16) | 6,
    (257 << 16) | 7, (385 << 16) | 7, (513 << 16) | 8, (769 << 16) | 8,
    (1025 << 16) | 9, (1537 << 16) | 9, (2049 << 16) | 10, (3073 << 16) | 10,
    (4097 << 16) | 11, (6145 << 16) | 11, (8193 << 16) | 12, (12289 << 16) | 12,
    (16385 << 16) | 13, (24577 << 16) | 13, (24577 << 16) | 13, (24577 << 16) | 13,
];

/// Length base values for litlen symbols 257..287.
pub const LITLEN_LENGTH_BASES: [31]u32 = [
    3, 4, 5, 6, 7, 8, 9, 10,
    11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115,
    131, 163, 195, 227, 258, 258, 258,
];

/// Extra bit counts for litlen symbols 257..287.
pub const LITLEN_EXTRA_BITS: [31]u32 = [
    0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4,
    5, 5, 5, 5, 0, 0, 0,
];

/// Constructs the 288-entry `LITLEN_DECODE_RESULTS` table matching upstream
/// `construct_litlen_decode_table()`.
pub fn buildLitlenDecodeResults(): [288]u32 {
    let results: [288]u32 = [0; 288];
    let i: usize = 0;
    while (i < 256) {
        results[i] = ((i as u32) << 16) | HUFFDEC_LITERAL;
        i += 1;
    }
    results[256] = HUFFDEC_EXCEPTIONAL | HUFFDEC_END_OF_BLOCK;
    i = 257;
    let j: usize = 0;
    while (i < 288) {
        results[i] = (LITLEN_LENGTH_BASES[j] << 16) | LITLEN_EXTRA_BITS[j];
        i += 1;
        j += 1;
    }
    return results;
}
