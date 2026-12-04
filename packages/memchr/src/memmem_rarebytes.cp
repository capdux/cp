// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Heuristic byte frequency ranker trait, default English/UTF-8 frequency table,
// `Pair` rare-byte selector, and architecture-independent `PackedPairFallbackFinder`,
// mirrored from `src/arch/all/packedpair/default_rank.rs` and `src/arch/all/packedpair/mod.rs`.

import { memchr } from "./memchr_iter.cp";

const FEATURE_CUSTOM_RANKERS: bool = true;

// ============================================================================
// Default Byte Frequency Rank Table (mirrored from `default_rank.rs`)
// ============================================================================

/// Default empirical byte frequency rank table (0 = rarest, 255 = most common).
///
/// Derived from a corpus of English text, source code, and UTF-8 documents.
/// Used by `DefaultFrequencyRank` to select the rarest two bytes of a needle
/// for packed-pair prefiltering and SIMD substring search.
///
/// Mirrors Rust `memchr::arch::all::packedpair::default_rank::RANK`.
pub const DEFAULT_FREQUENCY_RANK: [256]u8 = [
    55,  // '\x00'
    52,  // '\x01'
    51,  // '\x02'
    50,  // '\x03'
    49,  // '\x04'
    48,  // '\x05'
    47,  // '\x06'
    46,  // '\x07'
    45,  // '\x08'
    103, // '\t'
    242, // '\n'
    66,  // '\x0b'
    67,  // '\x0c'
    229, // '\r'
    44,  // '\x0e'
    43,  // '\x0f'
    42,  // '\x10'
    41,  // '\x11'
    40,  // '\x12'
    39,  // '\x13'
    38,  // '\x14'
    37,  // '\x15'
    36,  // '\x16'
    35,  // '\x17'
    34,  // '\x18'
    33,  // '\x19'
    56,  // '\x1a'
    32,  // '\x1b'
    31,  // '\x1c'
    30,  // '\x1d'
    29,  // '\x1e'
    28,  // '\x1f'
    255, // ' '
    148, // '!'
    164, // '"'
    149, // '#'
    136, // '$'
    160, // '%'
    155, // '&'
    173, // '\''
    221, // '('
    222, // ')'
    134, // '*'
    122, // '+'
    232, // ','
    202, // '-'
    215, // '.'
    224, // '/'
    208, // '0'
    220, // '1'
    204, // '2'
    187, // '3'
    183, // '4'
    179, // '5'
    177, // '6'
    168, // '7'
    178, // '8'
    200, // '9'
    226, // ':'
    195, // ';'
    154, // '<'
    184, // '='
    174, // '>'
    126, // '?'
    120, // '@'
    191, // 'A'
    157, // 'B'
    194, // 'C'
    170, // 'D'
    189, // 'E'
    162, // 'F'
    161, // 'G'
    150, // 'H'
    193, // 'I'
    142, // 'J'
    137, // 'K'
    171, // 'L'
    176, // 'M'
    185, // 'N'
    167, // 'O'
    186, // 'P'
    112, // 'Q'
    175, // 'R'
    192, // 'S'
    188, // 'T'
    156, // 'U'
    140, // 'V'
    143, // 'W'
    123, // 'X'
    133, // 'Y'
    128, // 'Z'
    147, // '['
    138, // '\\'
    146, // ']'
    114, // '^'
    223, // '_'
    151, // '`'
    249, // 'a'
    216, // 'b'
    238, // 'c'
    236, // 'd'
    253, // 'e'
    227, // 'f'
    218, // 'g'
    230, // 'h'
    247, // 'i'
    135, // 'j'
    180, // 'k'
    241, // 'l'
    233, // 'm'
    246, // 'n'
    244, // 'o'
    231, // 'p'
    139, // 'q'
    245, // 'r'
    243, // 's'
    251, // 't'
    235, // 'u'
    201, // 'v'
    196, // 'w'
    240, // 'x'
    214, // 'y'
    152, // 'z'
    182, // '{'
    205, // '|'
    181, // '}'
    127, // '~'
    27,  // '\x7f'
    212, // '\x80'
    211, // '\x81'
    210, // '\x82'
    213, // '\x83'
    228, // '\x84'
    197, // '\x85'
    169, // '\x86'
    159, // '\x87'
    131, // '\x88'
    172, // '\x89'
    105, // '\x8a'
    80,  // '\x8b'
    98,  // '\x8c'
    96,  // '\x8d'
    97,  // '\x8e'
    81,  // '\x8f'
    207, // '\x90'
    145, // '\x91'
    116, // '\x92'
    115, // '\x93'
    144, // '\x94'
    130, // '\x95'
    153, // '\x96'
    121, // '\x97'
    107, // '\x98'
    132, // '\x99'
    109, // '\x9a'
    110, // '\x9b'
    124, // '\x9c'
    111, // '\x9d'
    82,  // '\x9e'
    108, // '\x9f'
    118, // '\xa0'
    141, // '\xa1'
    113, // '\xa2'
    129, // '\xa3'
    119, // '\xa4'
    125, // '\xa5'
    165, // '\xa6'
    117, // '\xa7'
    92,  // '\xa8'
    106, // '\xa9'
    83,  // '\xaa'
    72,  // '\xab'
    99,  // '\xac'
    93,  // '\xad'
    65,  // '\xae'
    79,  // '\xaf'
    166, // '\xb0'
    237, // '\xb1'
    163, // '\xb2'
    199, // '\xb3'
    190, // '\xb4'
    225, // '\xb5'
    209, // '\xb6'
    203, // '\xb7'
    198, // '\xb8'
    217, // '\xb9'
    219, // '\xba'
    206, // '\xbb'
    234, // '\xbc'
    248, // '\xbd'
    158, // '\xbe'
    239, // '\xbf'
    255, // '\xc0'
    255, // '\xc1'
    255, // '\xc2'
    255, // '\xc3'
    255, // '\xc4'
    255, // '\xc5'
    255, // '\xc6'
    255, // '\xc7'
    255, // '\xc8'
    255, // '\xc9'
    255, // '\xca'
    255, // '\xcb'
    255, // '\xcc'
    255, // '\xcd'
    255, // '\xce'
    255, // '\xcf'
    255, // '\xd0'
    255, // '\xd1'
    255, // '\xd2'
    255, // '\xd3'
    255, // '\xd4'
    255, // '\xd5'
    255, // '\xd6'
    255, // '\xd7'
    255, // '\xd8'
    255, // '\xd9'
    255, // '\xda'
    255, // '\xdb'
    255, // '\xdc'
    255, // '\xdd'
    255, // '\xde'
    255, // '\xdf'
    255, // '\xe0'
    255, // '\xe1'
    255, // '\xe2'
    255, // '\xe3'
    255, // '\xe4'
    255, // '\xe5'
    255, // '\xe6'
    255, // '\xe7'
    255, // '\xe8'
    255, // '\xe9'
    255, // '\xea'
    255, // '\xeb'
    255, // '\xec'
    255, // '\xed'
    255, // '\xee'
    255, // '\xef'
    255, // '\xf0'
    255, // '\xf1'
    255, // '\xf2'
    255, // '\xf3'
    255, // '\xf4'
    255, // '\xf5'
    255, // '\xf6'
    255, // '\xf7'
    255, // '\xf8'
    255, // '\xf9'
    255, // '\xfa'
    255, // '\xfb'
    255, // '\xfc'
    255, // '\xfd'
    255, // '\xfe'
    255, // '\xff'
];

/// Byte frequency table tuned for scanning binary executables (from Rust `memchr` docs).
@cfg(FEATURE_CUSTOM_RANKERS)
pub const BINARY_FREQUENCY_RANK: [256]u8 = [
    255, 128, 61, 43, 50, 41, 27, 28, 57, 15, 21, 13, 24, 17, 17, 89,
    58, 16, 11, 7, 14, 23, 7, 6, 24, 9, 6, 5, 9, 4, 7, 16,
    68, 11, 9, 6, 88, 7, 4, 4, 23, 9, 4, 8, 8, 5, 10, 4,
    30, 11, 9, 24, 11, 5, 5, 5, 19, 11, 6, 17, 9, 9, 6, 8,
    48, 58, 11, 14, 53, 40, 9, 9, 254, 35, 3, 6, 52, 23, 6, 6,
    27, 4, 7, 11, 14, 13, 10, 11, 11, 5, 2, 10, 16, 12, 6, 19,
    19, 20, 5, 14, 16, 31, 19, 7, 14, 20, 4, 4, 19, 8, 18, 20,
    24, 1, 25, 19, 58, 29, 10, 5, 15, 20, 2, 2, 9, 4, 3, 5,
    51, 11, 4, 53, 23, 39, 6, 4, 13, 81, 4, 186, 5, 67, 3, 2,
    15, 0, 0, 1, 3, 2, 0, 0, 5, 0, 0, 0, 2, 0, 0, 0,
    12, 2, 1, 1, 3, 1, 1, 1, 6, 1, 2, 1, 3, 1, 1, 2,
    9, 1, 1, 0, 2, 2, 4, 4, 11, 6, 7, 3, 6, 9, 4, 5,
    46, 18, 8, 18, 17, 3, 8, 20, 16, 10, 3, 7, 175, 4, 6, 7,
    13, 3, 7, 3, 3, 1, 3, 3, 10, 3, 1, 5, 2, 0, 1, 2,
    16, 3, 5, 1, 6, 1, 1, 2, 58, 20, 3, 14, 12, 2, 1, 3,
    16, 3, 5, 8, 3, 1, 8, 6, 17, 6, 5, 3, 8, 6, 13, 175,
];

// ============================================================================
// `HeuristicFrequencyRank` Trait & Implementations
// ============================================================================

/// Allows callers to customize the heuristic used to determine the relative
/// frequency of a given byte in the dataset being searched.
///
/// A lower rank means the byte is believed to occur less frequently in the
/// haystack and therefore has higher predictive power as a prefilter predicate.
///
/// Mirrors Rust `memchr::arch::all::packedpair::HeuristicFrequencyRank`.
pub trait HeuristicFrequencyRank {
    /// Returns the heuristic frequency rank of `byte` (`0` = rarest, `255` = most common).
    fn rank(byte: u8): u8;
}

/// The default byte frequency heuristic (tuned for English/UTF-8 text and source code).
///
/// Mirrors Rust `memchr::arch::all::packedpair::DefaultFrequencyRank`.
@[Copy, Clone, Debug, Default, PartialEq, Eq]
pub struct DefaultFrequencyRank {
    /// Marker field (zero-state default ranker).
    _unused: u8 = 0,

    /// Creates a new `DefaultFrequencyRank`.
    pub static fn new(): DefaultFrequencyRank {
        return DefaultFrequencyRank { _unused: 0 };
    }
}

impl HeuristicFrequencyRank for DefaultFrequencyRank {
    fn rank(byte: u8): u8 {
        return DEFAULT_FREQUENCY_RANK[byte as usize];
    }
}

/// Byte frequency heuristic tuned for binary executable files (ELF/PE/Mach-O).
@cfg(FEATURE_CUSTOM_RANKERS)
@[Copy, Clone, Debug, Default, PartialEq, Eq]
pub struct BinaryFrequencyRank {
    _unused: u8 = 0,

    /// Creates a new `BinaryFrequencyRank`.
    pub static fn new(): BinaryFrequencyRank {
        return BinaryFrequencyRank { _unused: 0 };
    }
}

@cfg(FEATURE_CUSTOM_RANKERS)
impl HeuristicFrequencyRank for BinaryFrequencyRank {
    fn rank(byte: u8): u8 {
        return BINARY_FREQUENCY_RANK[byte as usize];
    }
}

/// Uniform byte frequency heuristic assigning every byte the same rank (`128`).
@cfg(FEATURE_CUSTOM_RANKERS)
@[Copy, Clone, Debug, Default, PartialEq, Eq]
pub struct UniformFrequencyRank {
    /// Fixed rank value returned for every byte.
    pub fixed_rank: u8 = 128,

    /// Creates a new `UniformFrequencyRank` with a custom constant rank.
    pub static fn new(fixed_rank: u8): UniformFrequencyRank {
        return UniformFrequencyRank { fixed_rank: fixed_rank };
    }
}

@cfg(FEATURE_CUSTOM_RANKERS)
impl HeuristicFrequencyRank for UniformFrequencyRank {
    fn rank(_byte: u8): u8 {
        return _.fixed_rank;
    }
}

/// Custom table-backed byte frequency ranker allowing arbitrary 256-byte rank tables.
@cfg(FEATURE_CUSTOM_RANKERS)
@[Copy, Clone, Debug]
pub struct TableFrequencyRank {
    /// User-supplied 256-entry frequency rank table.
    pub table: [256]u8,

    /// Creates a `TableFrequencyRank` from an explicit 256-byte table.
    pub static fn new(table: [256]u8): TableFrequencyRank {
        return TableFrequencyRank { table: table };
    }
}

@cfg(FEATURE_CUSTOM_RANKERS)
impl HeuristicFrequencyRank for TableFrequencyRank {
    fn rank(byte: u8): u8 {
        return _.table[byte as usize];
    }
}

// ============================================================================
// `Pair` — Pair of Rare Byte Offsets into a Needle
// ============================================================================

/// A pair of distinct byte offsets into a needle used as a fast prefilter predicate.
///
/// Offsets are capped at `255` (`u8`) to keep memory footprint tiny. By convention,
/// `index1` corresponds to the byte believed to be rarest (most predictive), and
/// `index2` is a distinct secondary byte offset (`index1 != index2`).
///
/// Mirrors Rust `memchr::arch::all::packedpair::Pair`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Pair {
    /// First (rarest) byte offset into the needle.
    idx1: u8,
    /// Second (distinct) byte offset into the needle.
    idx2: u8,

    /// Creates a new `Pair` from `needle` using `DefaultFrequencyRank`.
    ///
    /// Returns `null` if `needle.len <= 1`.
    pub static fn new(needle: []const u8): Pair? {
        return Pair.with_rank_table(needle, DEFAULT_FREQUENCY_RANK);
    }

    /// Creates a new `Pair` from `needle` using a custom 256-entry rank table.
    ///
    /// Mirrors Rust `Pair::with_ranker`.
    pub static fn with_rank_table(needle: []const u8, rank_table: [256]u8): Pair? {
        if (needle.len <= 1) {
            return null;
        }
        let rare1 = needle[0];
        let pos1: u8 = 0;
        let rare2 = needle[1];
        let pos2: u8 = 1;
        if (rank_table[rare2 as usize] < rank_table[rare1 as usize]) {
            const tmp_b = rare1;
            rare1 = rare2;
            rare2 = tmp_b;
            const tmp_i = pos1;
            pos1 = pos2;
            pos2 = tmp_i;
        }
        let limit: usize = needle.len;
        if (limit > 255) {
            limit = 255;
        }
        let i: usize = 2;
        while (i < limit) : (i += 1) {
            const b = needle[i];
            const rb = rank_table[b as usize];
            if (rb < rank_table[rare1 as usize]) {
                rare2 = rare1;
                pos2 = pos1;
                rare1 = b;
                pos1 = i as u8;
            } else if (b != rare1 && rb < rank_table[rare2 as usize]) {
                rare2 = b;
                pos2 = i as u8;
            }
        }
        return Pair {
            idx1: pos1,
            idx2: pos2,
        };
    }

    /// Creates a new `Pair` from `needle` using a `BinaryFrequencyRank`.
    @cfg(FEATURE_CUSTOM_RANKERS)
    pub static fn with_binary_ranker(needle: []const u8): Pair? {
        return Pair.with_rank_table(needle, BINARY_FREQUENCY_RANK);
    }

    /// Creates a new `Pair` using explicit offsets `(i1, i2)` validated against `needle`.
    ///
    /// Returns `null` if `i1 == i2` or either offset is out of bounds for `needle`.
    pub static fn with_indices(needle: []const u8, pos1: u8, pos2: u8): Pair? {
        if (pos1 == pos2) {
            return null;
        }
        if ((pos1 as usize) >= needle.len || (pos2 as usize) >= needle.len) {
            return null;
        }
        return Pair {
            idx1: pos1,
            idx2: pos2,
        };
    }

    /// Returns the first offset of the pair.
    pub fn index1(): u8 {
        return _.idx1;
    }

    /// Returns the second offset of the pair.
    pub fn index2(): u8 {
        return _.idx2;
    }

    /// Returns the maximum of `index1` and `index2`.
    pub fn max_index(): u8 {
        if (_.idx1 >= _.idx2) {
            return _.idx1;
        }
        return _.idx2;
    }
}

// ============================================================================
// Architecture-Independent `PackedPairFallbackFinder`
// (mirrored from `src/arch/all/packedpair/mod.rs::Finder`)
// ============================================================================

/// Architecture-independent "packed pair" prefilter finder.
///
/// Uses `memchr` to scan for occurrences of the rarest byte (`byte1`), then
/// aligns and verifies `byte2` before returning a candidate match offset.
///
/// Mirrors Rust `memchr::arch::all::packedpair::Finder`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct PackedPairFallbackFinder {
    /// Selected rare byte offsets.
    pair_val: Pair,
    /// Rarest byte at `pair_val.index1()`.
    byte1: u8,
    /// Secondary rare byte at `pair_val.index2()`.
    byte2: u8,

    /// Creates a new fallback packed-pair prefilter for `needle`.
    pub static fn new(needle: []const u8): PackedPairFallbackFinder? {
        if (p := Pair.new(needle)) {
            return PackedPairFallbackFinder.with_pair(needle, p);
        }
        return null;
    }

    /// Creates a new fallback packed-pair prefilter using an explicit `Pair`.
    pub static fn with_pair(needle: []const u8, p: Pair): PackedPairFallbackFinder? {
        const off1 = p.index1() as usize;
        const off2 = p.index2() as usize;
        if (off1 >= needle.len || off2 >= needle.len) {
            return null;
        }
        return PackedPairFallbackFinder {
            pair_val: p,
            byte1: needle[off1],
            byte2: needle[off2],
        };
    }

    /// Runs this finder on `haystack` as a prefilter, returning the first offset
    /// where the needle *could* begin, or `null` if no candidate exists.
    pub fn find_prefilter(haystack: []const u8): usize? {
        let i: usize = 0;
        const index1 = _.pair_val.index1() as usize;
        const index2 = _.pair_val.index2() as usize;
        while (i < haystack.len) {
            if (rel := memchr(_.byte1, haystack[i..haystack.len])) {
                const found = i + rel;
                i = found + 1;
                if (found < index1) {
                    continue;
                }
                const aligned1 = found - index1;
                const aligned2 = aligned1 + index2;
                if (aligned2 >= haystack.len || haystack[aligned2] != _.byte2) {
                    continue;
                }
                return aligned1;
            }
            return null;
        }
        return null;
    }

    /// Returns the `Pair` of offsets used by this prefilter.
    pub fn pair(): Pair {
        return _.pair_val;
    }
}
