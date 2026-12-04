// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Deflate constants, flags, enums, dictionary/hash buffers, and zlib header generation.
///
/// 1:1 port of Rust `miniz_oxide` v0.8.9 (`src/deflate/buffer.rs`, `src/deflate/zlib.rs`,
/// and flag/enum definitions from `src/deflate/core.rs` and `src/deflate/mod.rs`).

import { MZFlush, MZError, DataFormat, data_format_to_window_bits } from "./shared.cp";

/// Mask for the maximum probe count bits stored in compression flags.
pub const MAX_PROBES_MASK: u32 = 0xFFF;

/// Size of the chained hash table (32 KiB sliding window).
pub const LZ_DICT_SIZE: usize = 32768;

/// Mask used when stepping through the hash chains.
pub const LZ_DICT_SIZE_MASK: usize = LZ_DICT_SIZE - 1;

/// The minimum length of a match.
pub const MIN_MATCH_LEN: u8 = 3;

/// The maximum length of a match.
pub const MAX_MATCH_LEN: usize = 258;

/// Size of the buffer of LZ77 encoded data.
pub const LZ_CODE_BUF_SIZE: usize = 64 * 1024;

/// Bitmask for indexing into the LZ77 code buffer.
pub const LZ_CODE_BUF_MASK: usize = LZ_CODE_BUF_SIZE - 1;

/// Size of the internal output buffer.
pub const OUT_BUF_SIZE: usize = (LZ_CODE_BUF_SIZE * 13) / 10;

/// Full dictionary size including lookahead wrap-around padding (+1 byte for `compress_fast`).
pub const LZ_DICT_FULL_SIZE: usize = LZ_DICT_SIZE + MAX_MATCH_LEN - 1 + 1;

/// Size of hash values in the hash chains (in bits).
pub const LZ_HASH_BITS: i32 = 15;

/// How many bits to shift when updating the current hash value.
pub const LZ_HASH_SHIFT: i32 = (LZ_HASH_BITS + 2) / 3;

/// Size of the chained hash tables.
pub const LZ_HASH_SIZE: usize = 1 << 15;

/// The maximum number of checks for matches in the hash table the compressor will make for each
/// compression level (0..=10).
pub const NUM_PROBES: [11]u16 = [0, 1, 6, 32, 16, 32, 128, 256, 512, 768, 1500];

/// Compression flags matching `miniz_oxide::deflate::core::deflate_flags`.
pub const TDEFL_WRITE_ZLIB_HEADER: u32 = 0x00001000;
/// Should we compute the adler32 checksum.
pub const TDEFL_COMPUTE_ADLER32: u32 = 0x00002000;
/// Should we use greedy parsing (as opposed to lazy parsing where look ahead one or more
/// bytes to check for better matches).
pub const TDEFL_GREEDY_PARSING_FLAG: u32 = 0x00004000;
/// Used in miniz to skip zero-initializing hash and dict. Ignored in miniz_oxide.
pub const TDEFL_NONDETERMINISTIC_PARSING_FLAG: u32 = 0x00008000;
/// Only look for matches with a distance of 1 (RLE).
pub const TDEFL_RLE_MATCHES: u32 = 0x00010000;
/// Only use matches that are at least 6 bytes long.
pub const TDEFL_FILTER_MATCHES: u32 = 0x00020000;
/// Force the compressor to only output static blocks.
pub const TDEFL_FORCE_ALL_STATIC_BLOCKS: u32 = 0x00040000;
/// Force the compressor to only output raw/uncompressed blocks.
pub const TDEFL_FORCE_ALL_RAW_BLOCKS: u32 = 0x00080000;

/// Default compression flags (level 4 + zlib header).
pub const DEFAULT_FLAGS: u32 = 16 | TDEFL_WRITE_ZLIB_HEADER;

/// How much processing the compressor should do to compress the data.
/// `NoCompression` and `BestSpeed` have special meanings; the other levels determine the number
/// of checks for matches in the hash chains and whether to use lazy or greedy parsing.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum CompressionLevel: i32 {
    /// Don't do any compression, only output uncompressed blocks.
    NoCompression = 0,
    /// Fast compression. Uses a special compression routine that is optimized for speed.
    BestSpeed = 1,
    /// Slow/high compression. Do a lot of checks to try to find good matches.
    BestCompression = 9,
    /// Even more checks, can be very slow.
    UberCompression = 10,
    /// Default compromise between speed and compression.
    DefaultLevel = 6,
    /// Use the default compression level.
    DefaultCompression = -1,
}

/// Strategy setting for compression.
///
/// The non-default settings offer some special-case compression variants.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum CompressionStrategy: i32 {
    /// Don't use any of the special strategies.
    Default = 0,
    /// Only use matches that are at least 5 bytes long.
    Filtered = 1,
    /// Don't look for matches, only huffman encode the literals.
    HuffmanOnly = 2,
    /// Only look for matches with a distance of 1, i.e. do run-length encoding only.
    RLE = 3,
    /// Only use static/fixed blocks (blocks using the default huffman codes
    /// specified in the deflate specification).
    Fixed = 4,
}

/// Convert a `CompressionStrategy` to its integer representation.
pub fn compression_strategy_to_i32(value: CompressionStrategy): i32 {
    return value as i32;
}

/// A list of deflate flush types.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum TDEFLFlush: i32 {
    /// Normal operation.
    /// Compress as much as there is space for, and then return waiting for more input.
    None = 0,
    /// Try to flush all the current data and output an empty raw block.
    Sync = 2,
    /// Same as `Sync`, but reset the dictionary so that the following data does not
    /// depend on previous data.
    Full = 3,
    /// Try to flush everything and end the deflate stream.
    /// On success this will yield a `TDEFLStatus.Done` return status.
    Finish = 4,
}

/// Convert an `MZFlush` into a `TDEFLFlush`.
pub fn tdefl_flush_from_mz(flush: MZFlush): TDEFLFlush {
    return switch (flush) {
        .None => TDEFLFlush.None,
        .Sync, .Partial => TDEFLFlush.Sync,
        .Full => TDEFLFlush.Full,
        .Finish => TDEFLFlush.Finish,
        .Block => TDEFLFlush.None,
    };
}

/// Construct a `TDEFLFlush` from an integer value, returning `null` if invalid.
pub fn tdefl_flush_new(flush: i32): TDEFLFlush? {
    return switch (flush) {
        0 => TDEFLFlush.None,
        2 => TDEFLFlush.Sync,
        3 => TDEFLFlush.Full,
        4 => TDEFLFlush.Finish,
        else => null,
    };
}

/// Return status of compression.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum TDEFLStatus: i32 {
    /// Usage error.
    /// Indicates that either the `CompressorOxide` experienced a previous error, or the
    /// stream has already been `TDEFLFlush.Finish`'d.
    BadParam = -2,
    /// Error putting data into output buffer.
    /// Usually indicates a too-small buffer.
    PutBufFailed = -1,
    /// Compression succeeded normally.
    Okay = 0,
    /// Compression succeeded and the deflate stream was ended.
    /// Result of calling compression with `TDEFLFlush.Finish`.
    Done = 1,
}

/// Update the rolling 3-byte hash value with a new input byte.
pub fn update_hash(current_hash: u16, byte: u8): u16 {
    return (((current_hash << 5) ^ (byte as u16)) & ((LZ_HASH_SIZE - 1) as u16));
}

/// Dictionary and hash-chain buffers used by `DictOxide`.
///
/// Mirrors `crate::deflate::buffer::HashBuffers`.
pub struct HashBuffers {
    /// Sliding window dictionary plus wrap-around lookahead padding.
    pub dict: [LZ_DICT_FULL_SIZE]u8 = [0; LZ_DICT_FULL_SIZE];
    /// Next-link array in the hash chain.
    pub next: [LZ_DICT_SIZE]u16 = [0; LZ_DICT_SIZE];
    /// Head pointers of the hash chains.
    pub hash: [LZ_DICT_SIZE]u16 = [0; LZ_DICT_SIZE];

    /// Create a zero-initialized `HashBuffers`.
    pub static fn default(): HashBuffers {
        return HashBuffers{
            dict: [0; LZ_DICT_FULL_SIZE],
            next: [0; LZ_DICT_SIZE],
            hash: [0; LZ_DICT_SIZE],
        };
    }

    /// Zero out the dictionary, next links, and hash table.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < LZ_DICT_FULL_SIZE) {
            _.dict[i] = 0;
            i += 1;
        }
        i = 0;
        while (i < LZ_DICT_SIZE) {
            _.next[i] = 0;
            _.hash[i] = 0;
            i += 1;
        }
    }
}

/// Fixed-size local output staging buffer (`OUT_BUF_SIZE` bytes).
///
/// Mirrors `crate::deflate::buffer::LocalBuf`.
pub struct LocalBuf {
    /// Raw byte array for staged compressed block output.
    pub b: [OUT_BUF_SIZE]u8 = [0; OUT_BUF_SIZE];

    /// Create a zero-initialized `LocalBuf`.
    pub static fn default(): LocalBuf {
        return LocalBuf{
            b: [0; OUT_BUF_SIZE],
        };
    }

    /// Zero out the staging buffer.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < OUT_BUF_SIZE) {
            _.b[i] = 0;
            i += 1;
        }
    }
}

// ============================================================================
// Zlib header generation (1:1 port of `src/deflate/zlib.rs`)
// ============================================================================

const DEFAULT_CM: u8 = 8;
const DEFAULT_CINFO: u8 = 7 << 4;
const DEFAULT_CMF: u8 = DEFAULT_CM | DEFAULT_CINFO;
/// CMF used for RLE or uncompressed mode (minimum window size).
const MIN_CMF: u8 = DEFAULT_CM;
/// The 16-bit value consisting of CMF and FLG must be divisible by this to be valid.
const FCHECK_DIVISOR: u8 = 31;

/// Generate FCHECK from CMF and FLG (without FCHECK) so that `(CMF * 256 + FLG) % 31 == 0`.
/// Returns `flg` with the FCHECK bits added (any existing FCHECK bits are ignored).
pub fn add_fcheck(cmf: u8, flg: u8): u8 {
    const rem: usize = ((cmf as usize) * 256 + (flg as usize)) % (FCHECK_DIVISOR as usize);
    const cleared_flg: u8 = flg & 0b11100000;
    return cleared_flg + (FCHECK_DIVISOR - (rem as u8));
}

/// Determine the 2-bit zlib FLEVEL field from compressor flags.
pub fn zlib_level_from_flags(flags: u32): u8 {
    const num_probes = flags & MAX_PROBES_MASK;
    if ((flags & TDEFL_GREEDY_PARSING_FLAG) != 0 || (flags & TDEFL_RLE_MATCHES) != 0) {
        if (num_probes <= 1) {
            return 0;
        }
        return 1;
    } else if (num_probes >= (NUM_PROBES[9] as u32)) {
        return 3;
    } else {
        return 2;
    }
}

/// Determine the zlib CMF header byte from compressor flags.
pub fn cmf_from_flags(flags: u32): u8 {
    if ((flags & TDEFL_RLE_MATCHES) == 0 && (flags & TDEFL_FORCE_ALL_RAW_BLOCKS) == 0) {
        return DEFAULT_CMF;
    }
    return MIN_CMF;
}

/// Get the 2-byte zlib header for the given FLEVEL and compressor flags.
pub fn header_from_level(level: u8, flags: u32): [2]u8 {
    const cmf = cmf_from_flags(flags);
    return [cmf, add_fcheck(cmf, level << 6)];
}

/// Create a 2-byte zlib header from the given compression flags.
/// Only level and window flags are considered.
pub fn header_from_flags(flags: u32): [2]u8 {
    const level = zlib_level_from_flags(flags);
    return header_from_level(level, flags);
}

/// Create a set of compression flags using parameters used by zlib and other compressors.
///
/// # Parameters
/// - `level`: determines compression level. Clamped to maximum of 10. Negative values result in
///   `CompressionLevel.DefaultLevel`.
/// - `window_bits`: Above 0 wraps the stream in a zlib wrapper; 0 or negative for a raw deflate stream.
/// - `strategy`: Sets the strategy if this conforms to any of the values in `CompressionStrategy`.
pub fn create_comp_flags_from_zip_params(level: i32, window_bits: i32, strategy: i32): u32 {
    let clamped_level: i32 = CompressionLevel.DefaultLevel as i32;
    if (level >= 0) {
        clamped_level = if (level < 10) { level } else { 10 };
    }
    const num_probes = clamped_level as usize;
    const greedy: u32 = if (level <= 3) { TDEFL_GREEDY_PARSING_FLAG } else { 0 };
    let comp_flags: u32 = (NUM_PROBES[num_probes] as u32) | greedy;

    if (window_bits > 0) {
        comp_flags |= TDEFL_WRITE_ZLIB_HEADER;
    }

    if (level == 0) {
        comp_flags |= TDEFL_FORCE_ALL_RAW_BLOCKS;
    } else if (strategy == (CompressionStrategy.Filtered as i32)) {
        comp_flags |= TDEFL_FILTER_MATCHES;
    } else if (strategy == (CompressionStrategy.HuffmanOnly as i32)) {
        comp_flags &= ~MAX_PROBES_MASK;
    } else if (strategy == (CompressionStrategy.Fixed as i32)) {
        comp_flags |= TDEFL_FORCE_ALL_STATIC_BLOCKS;
    } else if (strategy == (CompressionStrategy.RLE as i32)) {
        comp_flags |= TDEFL_RLE_MATCHES;
    }

    return comp_flags;
}
