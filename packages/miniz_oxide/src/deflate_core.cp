// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Deflate core compression engine (`CompressorOxide`, `DictOxide`, `ParamsOxide`, `LZOxide`,
/// `compress_stored`, `compress_normal`, `compress_fast`, `flush_block`, `compress`,
/// and `compress_to_output`).
///
/// 1:1 port of Rust `miniz_oxide` v0.8.9 (`src/deflate/core.rs` + `src/deflate/stored.rs`).

import {
    MZ_ADLER32_INIT,
    DataFormat,
    data_format_to_window_bits,
    update_adler32,
} from "./shared.cp";
import {
    MAX_PROBES_MASK,
    LZ_DICT_SIZE,
    LZ_DICT_SIZE_MASK,
    MIN_MATCH_LEN,
    MAX_MATCH_LEN,
    LZ_CODE_BUF_SIZE,
    LZ_CODE_BUF_MASK,
    OUT_BUF_SIZE,
    LZ_DICT_FULL_SIZE,
    LZ_HASH_BITS,
    LZ_HASH_SHIFT,
    LZ_HASH_SIZE,
    TDEFL_WRITE_ZLIB_HEADER,
    TDEFL_COMPUTE_ADLER32,
    TDEFL_GREEDY_PARSING_FLAG,
    TDEFL_RLE_MATCHES,
    TDEFL_FILTER_MATCHES,
    TDEFL_FORCE_ALL_STATIC_BLOCKS,
    TDEFL_FORCE_ALL_RAW_BLOCKS,
    DEFAULT_FLAGS,
    CompressionLevel,
    CompressionStrategy,
    TDEFLFlush,
    TDEFLStatus,
    update_hash,
    HashBuffers,
    LocalBuf,
    header_from_flags,
    create_comp_flags_from_zip_params,
} from "./deflate_buffer.cp";
import {
    DeflateError,
    LEN_SYM,
    LEN_SYM_OFFSET,
    LEN_EXTRA,
    SMALL_DIST_SYM,
    SMALL_DIST_EXTRA,
    LARGE_DIST_SYM,
    LARGE_DIST_EXTRA,
    BITMASKS,
    LEVEL1_HASH_SIZE_MASK,
    MAX_HUFF_SYMBOLS_0,
    MAX_HUFF_SYMBOLS_1,
    SavedOutputBufferOxide,
    OutputBufferOxide,
    BitBuffer,
    HuffmanOxide,
} from "./deflate_huff.cp";

/// Lookahead window size used by fast compression mode (`compress_fast`).
const COMP_FAST_LOOKAHEAD_SIZE: usize = 4096;

/// Result tuple returned by `compress` and `compress_inner`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CompressResult {
    /// Current status of the compressor.
    pub status: TDEFLStatus = TDEFLStatus.Okay;
    /// Number of bytes consumed from `in_buf`.
    pub bytes_in: usize = 0;
    /// Number of bytes written to `out_buf`.
    pub bytes_out: usize = 0;
}

/// Result tuple returned by `compress_to_output`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CompressToOutputResult {
    /// Current status of the compressor.
    pub status: TDEFLStatus = TDEFLStatus.Okay;
    /// Number of bytes consumed from `in_buf`.
    pub bytes_in: usize = 0;
}

/// Result tuple returned by `DictOxide.find_match`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct MatchResult {
    pub match_dist: u32 = 0;
    pub match_len: u32 = 0;
}

/// Read two bytes starting at `pos` as a little-endian `u16`.
pub fn read_u16_le_dict(slice: []const u8, pos: usize): u16 {
    return (slice[pos] as u16) | ((slice[pos + 1] as u16) << 8);
}

/// Write a `u16` in little-endian order into `slice` at `pos`.
pub fn write_u16_le(val: u16, slice: []u8, pos: usize) {
    slice[pos] = (val & 0xFF) as u8;
    slice[pos + 1] = ((val >> 8) & 0xFF) as u8;
}

/// Compute initial and lazy match probe limits from compressor flags.
pub fn probes_from_flags(flags: u32): [2]u32 {
    return [
        1 + ((flags & 0xFFF) + 2) / 3,
        1 + (((flags & 0xFFF) >> 2) + 2) / 3,
    ];
}

/// Sliding dictionary and hash-chain match finder.
///
/// Mirrors `crate::deflate::core::DictOxide`.
pub struct DictOxide {
    /// The maximum number of checks in the hash chain, for initial and lazy matches.
    pub max_probes: [2]u32 = [0, 0];
    /// Dictionary and hash chain buffers (padded with +1 byte for `compress_fast`).
    pub b: HashBuffers = HashBuffers.default();
    pub code_buf_dict_pos: usize = 0;
    pub lookahead_size: usize = 0;
    pub lookahead_pos: usize = 0;
    pub size: usize = 0;
    loop_len: u8 = 32;

    /// Construct a new `DictOxide` initialized for `flags`.
    pub static fn new(flags: u32): DictOxide {
        return DictOxide{
            max_probes: probes_from_flags(flags),
            b: HashBuffers.default(),
            code_buf_dict_pos: 0,
            lookahead_size: 0,
            lookahead_pos: 0,
            size: 0,
            loop_len: 32,
        };
    }

    /// Update probe limits when compression flags change.
    pub fn update_flags(*_, flags: u32) {
        _.max_probes = probes_from_flags(flags);
    }

    /// Reset dictionary state and zero out buffers.
    pub fn reset(*_) {
        _.b.reset();
        _.code_buf_dict_pos = 0;
        _.lookahead_size = 0;
        _.lookahead_pos = 0;
        _.size = 0;
    }

    /// Unaligned little-endian `u32` read at `pos` masked into the dictionary.
    pub fn read_unaligned_u32(pos_in: usize): u32 {
        const pos = pos_in & LZ_DICT_SIZE_MASK;
        const b0 = _.b.dict[pos + 0] as u32;
        const b1 = _.b.dict[pos + 1] as u32;
        const b2 = _.b.dict[pos + 2] as u32;
        const b3 = _.b.dict[pos + 3] as u32;
        return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    }

    /// Unaligned little-endian `u64` read at `pos` masked into the dictionary.
    pub fn read_unaligned_u64(pos_in: usize): u64 {
        const pos = pos_in & LZ_DICT_SIZE_MASK;
        const b0 = _.b.dict[pos + 0] as u64;
        const b1 = _.b.dict[pos + 1] as u64;
        const b2 = _.b.dict[pos + 2] as u64;
        const b3 = _.b.dict[pos + 3] as u64;
        const b4 = _.b.dict[pos + 4] as u64;
        const b5 = _.b.dict[pos + 5] as u64;
        const b6 = _.b.dict[pos + 6] as u64;
        const b7 = _.b.dict[pos + 7] as u64;
        return b0
            | (b1 << 8)
            | (b2 << 16)
            | (b3 << 24)
            | (b4 << 32)
            | (b5 << 40)
            | (b6 << 48)
            | (b7 << 56);
    }

    /// Try to find a match for the data at `lookahead_pos` in the dictionary that is
    /// longer than `init_match_len`.
    pub fn find_match(
        lookahead_pos: usize,
        max_dist: usize,
        max_match_len_in: u32,
        init_match_dist: u32,
        init_match_len: u32,
    ): MatchResult {
        const max_match_len: u32 = if ((MAX_MATCH_LEN as u32) < max_match_len_in) {
            MAX_MATCH_LEN as u32
        } else {
            max_match_len_in
        };
        let match_dist: u32 = init_match_dist;
        let match_len: u32 = if (init_match_len > 1) { init_match_len } else { 1 };

        if (max_match_len <= match_len) {
            return MatchResult{ match_dist: match_dist, match_len: match_len };
        }

        const pos = lookahead_pos & LZ_DICT_SIZE_MASK;
        let probe_pos = pos;
        let num_probes_left: u32 = if (match_len < 32) {
            _.max_probes[0]
        } else {
            _.max_probes[1]
        };

        let c01: u16 = read_u16_le_dict(_.b.dict[0..], pos + (match_len as usize) - 1);
        const s01: u16 = read_u16_le_dict(_.b.dict[0..], pos);

        while (true) {
            let dist: usize = 0;
            let found_candidate = false;
            while (!found_candidate) {
                num_probes_left -= 1;
                if (num_probes_left == 0) {
                    return MatchResult{ match_dist: match_dist, match_len: match_len };
                }

                let step: usize = 0;
                while (step < 3) {
                    const next_probe_pos = _.b.next[probe_pos] as usize;
                    dist = (lookahead_pos - next_probe_pos) & 0xFFFF;

                    if (next_probe_pos == 0
                        || dist > max_dist
                        || (match_len as usize) - 1 >= MAX_MATCH_LEN)
                    {
                        return MatchResult{ match_dist: match_dist, match_len: match_len };
                    }

                    probe_pos = next_probe_pos & LZ_DICT_SIZE_MASK;

                    if (read_u16_le_dict(_.b.dict[0..], probe_pos + (match_len as usize) - 1) == c01) {
                        found_candidate = true;
                        break;
                    }
                    step += 1;
                }
            }

            if (dist == 0) {
                return MatchResult{ match_dist: match_dist, match_len: match_len };
            }

            if (read_u16_le_dict(_.b.dict[0..], probe_pos) != s01) {
                continue;
            }

            let p = pos + 2;
            let q = probe_pos + 2;
            let iter_count: usize = 0;
            const limit = _.loop_len as usize;
            let mismatched = false;

            while (iter_count < limit) {
                const p_data = _.read_unaligned_u64(p);
                const q_data = _.read_unaligned_u64(q);
                const xor_data = p_data ^ q_data;
                if (xor_data == 0) {
                    p += 8;
                    q += 8;
                } else {
                    const trailing = @ctz(xor_data) as usize;
                    const probe_len = p - pos + (trailing >> 3);
                    if (probe_len > (match_len as usize)) {
                        match_dist = dist as u32;
                        const probe_len_u32 = probe_len as u32;
                        match_len = if (max_match_len < probe_len_u32) {
                            max_match_len
                        } else {
                            probe_len_u32
                        };
                        if (match_len >= max_match_len) {
                            return MatchResult{ match_dist: match_dist, match_len: match_len };
                        }
                        const end_idx = pos + (match_len as usize);
                        const c01_pos = if (end_idx > 0) { end_idx - 1 } else { 0 };
                        c01 = read_u16_le_dict(_.b.dict[0..], c01_pos);
                    }
                    mismatched = true;
                    break;
                }
                iter_count += 1;
            }

            if (!mismatched) {
                const clamped = if (max_match_len < (MAX_MATCH_LEN as u32)) {
                    max_match_len
                } else {
                    MAX_MATCH_LEN as u32
                };
                return MatchResult{ match_dist: dist as u32, match_len: clamped };
            }
        }
    }
}

/// Compressor parameter and state block.
///
/// Mirrors `crate::deflate::core::ParamsOxide`.
pub struct ParamsOxide {
    pub flags: u32 = DEFAULT_FLAGS;
    pub greedy_parsing: bool = false;
    pub block_index: u32 = 0;

    pub saved_match_dist: u32 = 0;
    pub saved_match_len: u32 = 0;
    pub saved_lit: u8 = 0;

    pub flush: TDEFLFlush = TDEFLFlush.None;
    pub flush_ofs: u32 = 0;
    pub flush_remaining: u32 = 0;
    pub finished: bool = false;

    pub adler32: u32 = MZ_ADLER32_INIT;

    pub src_pos: usize = 0;
    pub out_buf_ofs: usize = 0;
    pub prev_return_status: TDEFLStatus = TDEFLStatus.Okay;

    pub saved_bit_buffer: u32 = 0;
    pub saved_bits_in: u32 = 0;

    pub local_buf: LocalBuf = LocalBuf.default();

    /// Create a new `ParamsOxide` initialized with `flags`.
    pub static fn new(flags: u32): ParamsOxide {
        return ParamsOxide{
            flags: flags,
            greedy_parsing: (flags & TDEFL_GREEDY_PARSING_FLAG) != 0,
            block_index: 0,
            saved_match_dist: 0,
            saved_match_len: 0,
            saved_lit: 0,
            flush: TDEFLFlush.None,
            flush_ofs: 0,
            flush_remaining: 0,
            finished: false,
            adler32: MZ_ADLER32_INIT,
            src_pos: 0,
            out_buf_ofs: 0,
            prev_return_status: TDEFLStatus.Okay,
            saved_bit_buffer: 0,
            saved_bits_in: 0,
            local_buf: LocalBuf.default(),
        };
    }

    /// Update flags and greedy parsing mode.
    pub fn update_flags(*_, flags: u32) {
        _.flags = flags;
        _.greedy_parsing = (_.flags & TDEFL_GREEDY_PARSING_FLAG) != 0;
    }

    /// Reset transient compression state while preserving settings.
    pub fn reset(*_) {
        _.block_index = 0;
        _.saved_match_len = 0;
        _.saved_match_dist = 0;
        _.saved_lit = 0;
        _.flush = TDEFLFlush.None;
        _.flush_ofs = 0;
        _.flush_remaining = 0;
        _.finished = false;
        _.adler32 = MZ_ADLER32_INIT;
        _.src_pos = 0;
        _.out_buf_ofs = 0;
        _.prev_return_status = TDEFLStatus.Okay;
        _.saved_bit_buffer = 0;
        _.saved_bits_in = 0;
        _.local_buf.clear();
    }
}

/// Intermediate LZ77 token buffer storing literals and (length, distance) pairs.
///
/// Mirrors `crate::deflate::core::LZOxide`.
pub struct LZOxide {
    pub codes: [LZ_CODE_BUF_SIZE]u8 = [0; LZ_CODE_BUF_SIZE];
    pub code_position: usize = 1;
    pub flag_position: usize = 0;
    /// The total number of uncompressed bytes in the current block.
    pub total_bytes: u32 = 0;
    pub num_flags_left: u32 = 8;

    /// Construct a fresh `LZOxide` ready to record a block.
    pub static fn new(): LZOxide {
        return LZOxide{
            codes: [0; LZ_CODE_BUF_SIZE],
            code_position: 1,
            flag_position: 0,
            total_bytes: 0,
            num_flags_left: 8,
        };
    }

    /// Append a byte to the LZ77 code buffer.
    pub fn write_code(*_, val: u8) {
        _.codes[(_.code_position as u16) as usize] = val;
        _.code_position += 1;
    }

    /// Finalize the current flag byte before flushing a block.
    pub fn init_flag(*_) {
        const fp = (_.flag_position as u16) as usize;
        if (_.num_flags_left == 8) {
            _.codes[fp] = 0;
            _.code_position -= 1;
        } else {
            _.codes[fp] >>= (_.num_flags_left as u3);
        }
    }

    /// Shift the active flag byte right by 1 (literal marker).
    pub fn shift_flag_literal(*_) {
        const fp = (_.flag_position as u16) as usize;
        _.codes[fp] >>= 1;
    }

    /// Shift the active flag byte right by 1 and set bit 7 (match marker).
    pub fn shift_flag_match(*_) {
        const fp = (_.flag_position as u16) as usize;
        _.codes[fp] = (_.codes[fp] >> 1) | 0x80;
    }

    /// Reserve the next flag byte slot.
    pub fn plant_flag(*_) {
        _.flag_position = _.code_position;
        _.code_position += 1;
    }

    /// Decrement remaining flag bits and plant a new flag byte when exhausted.
    pub fn consume_flag(*_) {
        _.num_flags_left -= 1;
        if (_.num_flags_left == 0) {
            _.num_flags_left = 8;
            _.plant_flag();
        }
    }
}

/// Main compression struct.
///
/// Mirrors `crate::deflate::core::CompressorOxide`.
pub struct CompressorOxide {
    pub lz: LZOxide = LZOxide.new();
    pub params: ParamsOxide = ParamsOxide.new(DEFAULT_FLAGS);
    pub huff: HuffmanOxide = HuffmanOxide.default();
    pub dict: DictOxide = DictOxide.new(DEFAULT_FLAGS);

    /// Create a new `CompressorOxide` with the given flags.
    pub static fn new(comp_flags: u32): CompressorOxide {
        return CompressorOxide{
            lz: LZOxide.new(),
            params: ParamsOxide.new(comp_flags),
            huff: HuffmanOxide.default(),
            dict: DictOxide.new(comp_flags),
        };
    }

    /// Initialize the compressor with level 4, zlib wrapper, and default strategy.
    pub static fn default(): CompressorOxide {
        return CompressorOxide.new(DEFAULT_FLAGS);
    }

    /// Get the Adler-32 checksum of the currently encoded data.
    pub fn adler32(): u32 {
        return _.params.adler32;
    }

    /// Get the return status of the previous `compress` call with this compressor.
    pub fn prev_return_status(): TDEFLStatus {
        return _.params.prev_return_status;
    }

    /// Get the raw compressor flags.
    pub fn flags(): i32 {
        return _.params.flags as i32;
    }

    /// Returns whether the compressor is wrapping the data in a zlib format or not.
    pub fn data_format(): DataFormat {
        if ((_.params.flags & TDEFL_WRITE_ZLIB_HEADER) != 0) {
            return DataFormat.Zlib;
        }
        return DataFormat.Raw;
    }

    /// Reset the state of the compressor, keeping the same parameters.
    pub fn reset(*_) {
        _.lz = LZOxide.new();
        _.params.reset();
        _.huff.reset();
        _.dict.reset();
    }

    /// Set the compression level of the compressor.
    pub fn set_compression_level(*_, level: CompressionLevel) {
        const format = _.data_format();
        const raw_level: u8 = if ((level as i32) < 0) {
            CompressionLevel.DefaultLevel as u8
        } else {
            level as u8
        };
        _.set_format_and_level(format, raw_level);
    }

    /// Set the compression level of the compressor using an integer value (0..=10).
    pub fn set_compression_level_raw(*_, level: u8) {
        const format = _.data_format();
        _.set_format_and_level(format, level);
    }

    /// Update the compression settings of the compressor.
    pub fn set_format_and_level(*_, fmt: DataFormat, level: u8) {
        const comp_flags = create_comp_flags_from_zip_params(
            level as i32,
            data_format_to_window_bits(fmt),
            CompressionStrategy.Default as i32,
        );
        _.params.update_flags(comp_flags);
        _.dict.update_flags(comp_flags);
    }
}

/// Callback function wrapper used by `compress_to_output`.
pub struct CallbackFunc {
    pub put_buf_func: fn([]const u8): bool;

    /// Flush staged local buffer bytes through the callback function.
    pub fn flush_output(
        *_,
        saved_output: SavedOutputBufferOxide,
        params: *ParamsOxide,
    ): i32 {
        const out_pos = saved_output.pos;
        const call_success = _.put_buf_func(params.local_buf.b[0..out_pos]);
        if (!call_success) {
            params.prev_return_status = TDEFLStatus.PutBufFailed;
            return params.prev_return_status as i32;
        }
        return params.flush_remaining as i32;
    }
}

/// Slice output buffer wrapper used by `compress`.
pub struct CallbackBuf {
    pub out_buf: []u8;

    /// Flush staged output into `out_buf` or advance `out_buf_ofs` for direct writes.
    pub fn flush_output(
        *_,
        saved_output: SavedOutputBufferOxide,
        params: *ParamsOxide,
    ): i32 {
        if (saved_output.local) {
            const avail = _.out_buf.len - params.out_buf_ofs;
            const n = if (saved_output.pos < avail) { saved_output.pos } else { avail };
            let i: usize = 0;
            while (i < n) {
                _.out_buf[params.out_buf_ofs + i] = params.local_buf.b[i];
                i += 1;
            }
            params.out_buf_ofs += n;
            if (saved_output.pos != n) {
                params.flush_ofs = n as u32;
                params.flush_remaining = (saved_output.pos - n) as u32;
            }
        } else {
            params.out_buf_ofs += saved_output.pos;
        }
        return params.flush_remaining as i32;
    }
}

/// Output sink tagged union for `CallbackOxide` (either a callback function or a byte slice).
pub union CallbackOut {
    Func: CallbackFunc,
    Buf: CallbackBuf,

    /// Construct an `OutputBufferOxide` pointing either directly into `out_buf` or `local_buf`.
    pub fn new_output_buffer(
        *_,
        local_buf: []u8,
        out_buf_ofs: usize,
    ): OutputBufferOxide {
        const buf_len = OUT_BUF_SIZE - 16;
        switch (_.*) {
            .Buf(cb) => {
                if (cb.out_buf.len >= out_buf_ofs + OUT_BUF_SIZE) {
                    return OutputBufferOxide{
                        inner: cb.out_buf[out_buf_ofs..(out_buf_ofs + buf_len)],
                        inner_pos: 0,
                        local: false,
                        bit_buffer: 0,
                        bits_in: 0,
                    };
                }
            }
            .Func => {}
        }
        return OutputBufferOxide{
            inner: local_buf[0..buf_len],
            inner_pos: 0,
            local: true,
            bit_buffer: 0,
            bits_in: 0,
        };
    }
}

/// Input/output coordinator passed through deflate compression routines.
pub struct CallbackOxide {
    pub in_buf: ([]const u8)? = null;
    pub out: CallbackOut;

    /// Create a `CallbackOxide` backed by an output byte slice.
    pub static fn new_callback_buf(in_buf: []const u8, out_buf: []u8): CallbackOxide {
        return CallbackOxide{
            in_buf: in_buf,
            out: CallbackOut{ Buf: CallbackBuf{ out_buf: out_buf } },
        };
    }

    /// Create a `CallbackOxide` backed by an output callback function.
    pub static fn new_callback_func(in_buf: []const u8, callback_func: CallbackFunc): CallbackOxide {
        return CallbackOxide{
            in_buf: in_buf,
            out: CallbackOut{ Func: callback_func },
        };
    }

    /// Flush buffered output to the underlying sink.
    pub fn flush_output(
        *_,
        saved_output: SavedOutputBufferOxide,
        params: *ParamsOxide,
    ): i32 {
        if (saved_output.pos == 0) {
            return params.flush_remaining as i32;
        }
        switch (_.out) {
            .Func(cf) => {
                let mut_cf = cf;
                return mut_cf.flush_output(saved_output, params);
            }
            .Buf(cb) => {
                let mut_cb = cb;
                return mut_cb.flush_output(saved_output, params);
            }
        }
    }

    /// Return the optional input buffer slice.
    pub fn buf(): ([]const u8)? {
        return _.in_buf;
    }
}

/// Encode buffered LZ77 tokens into `output` using the Huffman tables in `huff`.
pub fn compress_lz_codes(
    huff: *HuffmanOxide,
    output: *OutputBufferOxide,
    lz_code_buf: []const u8,
    lz_code_buf_used_len_in: usize,
): bool!DeflateError {
    let flags: u32 = 1;
    let bb = BitBuffer{
        bit_buffer: output.bit_buffer as u64,
        bits_in: output.bits_in,
    };

    const lz_code_buf_used_len = if (lz_code_buf.len < lz_code_buf_used_len_in) {
        lz_code_buf.len
    } else {
        lz_code_buf_used_len_in
    };

    let i: usize = 0;
    while (i < lz_code_buf_used_len) {
        if (flags == 1) {
            flags = (lz_code_buf[i] as u32) | 0x100;
            i += 1;
        }

        if ((flags & 1) == 1) {
            flags >>= 1;

            const match_len = lz_code_buf[i & LZ_CODE_BUF_MASK] as usize;
            const match_dist: u16 = (lz_code_buf[(i + 1) & LZ_CODE_BUF_MASK] as u16)
                | ((lz_code_buf[(i + 2) & LZ_CODE_BUF_MASK] as u16) << 8);
            i += 3;

            const len_sym = ((LEN_SYM[match_len] & 31) as usize) + LEN_SYM_OFFSET;
            bb.put_fast(
                huff.codes[0][len_sym] as u64,
                huff.code_sizes[0][len_sym] as u32,
            );
            bb.put_fast(
                (match_len as u64) & (BITMASKS[(LEN_EXTRA[match_len] & 7) as usize] as u64),
                LEN_EXTRA[match_len] as u32,
            );

            let sym: usize = 0;
            let num_extra_bits: usize = 0;
            if (match_dist < 512) {
                sym = SMALL_DIST_SYM[match_dist as usize] as usize;
                num_extra_bits = SMALL_DIST_EXTRA[match_dist as usize] as usize;
            } else {
                sym = LARGE_DIST_SYM[(match_dist >> 8) as usize] as usize;
                num_extra_bits = LARGE_DIST_EXTRA[(match_dist >> 8) as usize] as usize;
            }

            bb.put_fast(
                huff.codes[1][sym] as u64,
                huff.code_sizes[1][sym] as u32,
            );
            bb.put_fast(
                (match_dist as u64) & (BITMASKS[num_extra_bits & 15] as u64),
                num_extra_bits as u32,
            );
        } else {
            let lit_iter: usize = 0;
            while (lit_iter < 3) {
                flags >>= 1;
                const lit = lz_code_buf[i & LZ_CODE_BUF_MASK];
                i += 1;

                bb.put_fast(
                    huff.codes[0][lit as usize] as u64,
                    huff.code_sizes[0][lit as usize] as u32,
                );

                if ((flags & 1) == 1 || i >= lz_code_buf_used_len) {
                    break;
                }
                lit_iter += 1;
            }
        }

        bb.flush(output)?;
    }

    output.bits_in = 0;
    output.bit_buffer = 0;
    while (bb.bits_in != 0) {
        const n: u32 = if (bb.bits_in < 16) { bb.bits_in } else { 16 };
        output.put_bits((bb.bit_buffer as u32) & BITMASKS[n as usize], n);
        bb.bit_buffer >>= (n as u6);
        bb.bits_in -= n;
    }

    // Output the end-of-block symbol (256).
    output.put_bits(
        huff.codes[0][256] as u32,
        huff.code_sizes[0][256] as u32,
    );

    return true;
}

/// Emit a static or dynamic DEFLATE block from the current LZ77 buffer.
pub fn compress_block(
    huff: *HuffmanOxide,
    output: *OutputBufferOxide,
    lz: *LZOxide,
    static_block: bool,
): bool!DeflateError {
    if (static_block) {
        huff.start_static_block(output);
    } else {
        huff.start_dynamic_block(output)?;
    }

    return compress_lz_codes(huff, output, lz.codes[0..], lz.code_position);
}

/// Flush the current block (compressed or stored) and handle sync/full/finish trailers.
pub fn flush_block(
    d: *CompressorOxide,
    callback: *CallbackOxide,
    flush: TDEFLFlush,
): i32!DeflateError {
    let output = callback.out.new_output_buffer(d.params.local_buf.b[0..], d.params.out_buf_ofs);
    output.bit_buffer = d.params.saved_bit_buffer;
    output.bits_in = d.params.saved_bits_in;

    const use_raw_block = ((d.params.flags & TDEFL_FORCE_ALL_RAW_BLOCKS) != 0)
        && ((d.dict.lookahead_pos - d.dict.code_buf_dict_pos) <= d.dict.size);

    d.params.flush_ofs = 0;
    d.params.flush_remaining = 0;

    d.lz.init_flag();

    // If at the start of the stream, write the zlib header if requested.
    if (((d.params.flags & TDEFL_WRITE_ZLIB_HEADER) != 0) && d.params.block_index == 0) {
        const header = header_from_flags(d.params.flags);
        output.put_bits_no_flush(header[0] as u32, 8);
        output.put_bits(header[1] as u32, 8);
    }

    // Output the BFINAL bit.
    const bfinal: u32 = if (flush == TDEFLFlush.Finish) { 1 } else { 0 };
    output.put_bits(bfinal, 1);

    let saved_buffer = output.save();

    let comp_success = false;
    if (!use_raw_block) {
        const use_static = ((d.params.flags & TDEFL_FORCE_ALL_STATIC_BLOCKS) != 0)
            || (d.lz.total_bytes < 48);
        comp_success = compress_block(&d.huff, &output, &d.lz, use_static)?;
    }

    const expanded = (d.lz.total_bytes > 32)
        && ((output.inner_pos - saved_buffer.pos + 1) >= (d.lz.total_bytes as usize))
        && ((d.dict.lookahead_pos - d.dict.code_buf_dict_pos) <= d.dict.size);

    if (use_raw_block || expanded) {
        output.load(saved_buffer);

        // Stored block header (BTYPE = 00).
        output.put_bits(0, 2);
        output.pad_to_bytes();

        // Block length and one's complement of block length.
        output.put_bits(d.lz.total_bytes & 0xFFFF, 16);
        output.put_bits((~d.lz.total_bytes) & 0xFFFF, 16);

        const start = d.dict.code_buf_dict_pos & LZ_DICT_SIZE_MASK;
        const end = (d.dict.code_buf_dict_pos + (d.lz.total_bytes as usize)) & LZ_DICT_SIZE_MASK;
        if (start < end) {
            output.write_bytes(d.dict.b.dict[start..end]);
        } else if (d.lz.total_bytes > 0) {
            output.write_bytes(d.dict.b.dict[start..LZ_DICT_SIZE]);
            output.write_bytes(d.dict.b.dict[0..end]);
        }
    } else if (!comp_success) {
        output.load(saved_buffer);
        * = compress_block(&d.huff, &output, &d.lz, true)?;
    }

    if (flush != TDEFLFlush.None) {
        if (flush == TDEFLFlush.Finish) {
            output.pad_to_bytes();
            if ((d.params.flags & TDEFL_WRITE_ZLIB_HEADER) != 0) {
                let adler = d.params.adler32;
                let k: usize = 0;
                while (k < 4) {
                    output.put_bits((adler >> 24) & 0xFF, 8);
                    adler <<= 8;
                    k += 1;
                }
            }
        } else {
            // Sync or Full flush: output an empty stored block.
            output.put_bits(0, 3);
            output.pad_to_bytes();
            output.put_bits(0, 16);
            output.put_bits(0xFFFF, 16);
        }
    }

    let i: usize = 0;
    while (i < MAX_HUFF_SYMBOLS_0) {
        d.huff.count[0][i] = 0;
        i += 1;
    }
    i = 0;
    while (i < MAX_HUFF_SYMBOLS_1) {
        d.huff.count[1][i] = 0;
        i += 1;
    }

    // Clear LZ buffer for the next block.
    d.lz.code_position = 1;
    d.lz.flag_position = 0;
    d.lz.num_flags_left = 8;
    d.dict.code_buf_dict_pos += d.lz.total_bytes as usize;
    d.lz.total_bytes = 0;
    d.params.block_index += 1;

    saved_buffer = output.save();
    d.params.saved_bit_buffer = saved_buffer.bit_buffer;
    d.params.saved_bits_in = saved_buffer.bits_in;

    return callback.flush_output(saved_buffer, &d.params);
}

/// Record a single literal byte into the LZ77 buffer and Huffman frequency table.
pub fn record_literal(h: *HuffmanOxide, lz: *LZOxide, lit: u8) {
    lz.total_bytes += 1;
    lz.write_code(lit);
    lz.shift_flag_literal();
    lz.consume_flag();
    h.count[0][lit as usize] += 1;
}

/// Record a `(match_len, match_dist)` back-reference into the LZ77 buffer and frequency tables.
pub fn record_match(h: *HuffmanOxide, lz: *LZOxide, match_len: u32, match_dist_in: u32) {
    lz.total_bytes += match_len;
    const match_dist = match_dist_in - 1;
    const enc_len = (match_len - (MIN_MATCH_LEN as u32)) as u8;
    lz.write_code(enc_len);
    lz.write_code((match_dist & 0xFF) as u8);
    lz.write_code(((match_dist >> 8) & 0xFF) as u8);

    lz.shift_flag_match();
    lz.consume_flag();

    const symbol: usize = if (match_dist < 512) {
        SMALL_DIST_SYM[match_dist as usize] as usize
    } else {
        LARGE_DIST_SYM[((match_dist >> 8) & 127) as usize] as usize
    };
    h.count[1][symbol] += 1;
    h.count[0][((LEN_SYM[enc_len as usize] as usize) & 31) + LEN_SYM_OFFSET] += 1;
}

/// Level-0 stored-blocks-only compression path (`src/deflate/stored.rs`).
pub fn compress_stored(d: *CompressorOxide, callback: *CallbackOxide): bool {
    let in_buf: []const u8 = "";
    if (b := callback.buf()) {
        in_buf = b;
    } else {
        return true;
    }

    d.params.saved_match_len = 0;
    let bytes_written = d.lz.total_bytes;
    let src_pos = d.params.src_pos;
    let lookahead_size = d.dict.lookahead_size;
    let lookahead_pos = d.dict.lookahead_pos;

    while (src_pos < in_buf.len || (d.params.flush != TDEFLFlush.None && lookahead_size != 0)) {
        const src_buf_left = in_buf.len - src_pos;
        const max_fill = MAX_MATCH_LEN - lookahead_size;
        const num_bytes_to_process = if (src_buf_left < max_fill) { src_buf_left } else { max_fill };

        if (lookahead_size + d.dict.size >= ((MIN_MATCH_LEN as usize) - 1)
            && num_bytes_to_process > 0)
        {
            let dst_pos = (lookahead_pos + lookahead_size) & LZ_DICT_SIZE_MASK;
            let ins_pos = lookahead_pos + lookahead_size - 2;
            let hash = update_hash(
                d.dict.b.dict[ins_pos & LZ_DICT_SIZE_MASK] as u16,
                d.dict.b.dict[(ins_pos + 1) & LZ_DICT_SIZE_MASK],
            );

            lookahead_size += num_bytes_to_process;

            let k: usize = 0;
            while (k < num_bytes_to_process) {
                const c = in_buf[src_pos + k];
                d.dict.b.dict[dst_pos] = c;
                if (dst_pos < MAX_MATCH_LEN - 1) {
                    d.dict.b.dict[LZ_DICT_SIZE + dst_pos] = c;
                }

                hash = update_hash(hash, c);
                d.dict.b.next[ins_pos & LZ_DICT_SIZE_MASK] = d.dict.b.hash[hash as usize];
                d.dict.b.hash[hash as usize] = (ins_pos & 0xFFFF) as u16;
                dst_pos = (dst_pos + 1) & LZ_DICT_SIZE_MASK;
                ins_pos += 1;
                k += 1;
            }
            src_pos += num_bytes_to_process;
        } else {
            let k: usize = 0;
            while (k < num_bytes_to_process) {
                const c = in_buf[src_pos + k];
                const dst_pos = (lookahead_pos + lookahead_size) & LZ_DICT_SIZE_MASK;
                d.dict.b.dict[dst_pos] = c;
                if (dst_pos < MAX_MATCH_LEN - 1) {
                    d.dict.b.dict[LZ_DICT_SIZE + dst_pos] = c;
                }

                lookahead_size += 1;
                if (lookahead_size + d.dict.size >= (MIN_MATCH_LEN as usize)) {
                    const ins_pos = lookahead_pos + lookahead_size - 3;
                    const h0 = (d.dict.b.dict[ins_pos & LZ_DICT_SIZE_MASK] as u32) << ((LZ_HASH_SHIFT * 2) as u5);
                    const h1 = (d.dict.b.dict[(ins_pos + 1) & LZ_DICT_SIZE_MASK] as u32) << (LZ_HASH_SHIFT as u5);
                    const hash = (h0 ^ (h1 ^ (c as u32))) & ((LZ_HASH_SIZE as u32) - 1);

                    d.dict.b.next[ins_pos & LZ_DICT_SIZE_MASK] = d.dict.b.hash[hash as usize];
                    d.dict.b.hash[hash as usize] = (ins_pos & 0xFFFF) as u16;
                }
                k += 1;
            }
            src_pos += num_bytes_to_process;
        }

        const dict_cap = LZ_DICT_SIZE - lookahead_size;
        if (dict_cap < d.dict.size) {
            d.dict.size = dict_cap;
        }
        if (d.params.flush == TDEFLFlush.None && lookahead_size < MAX_MATCH_LEN) {
            break;
        }

        const len_to_move: usize = 1;
        bytes_written += 1;
        lookahead_pos += len_to_move;
        lookahead_size -= len_to_move;
        const next_dict_size = d.dict.size + len_to_move;
        d.dict.size = if (next_dict_size < LZ_DICT_SIZE) { next_dict_size } else { LZ_DICT_SIZE };

        if (bytes_written > 31 * 1024) {
            d.lz.total_bytes = bytes_written;
            d.params.src_pos = src_pos;
            d.dict.lookahead_size = lookahead_size;
            d.dict.lookahead_pos = lookahead_pos;

            const fail_code: i32 = TDEFLStatus.PutBufFailed as i32;
            const n = flush_block(d, callback, TDEFLFlush.None) catch fail_code;
            if (n != 0) {
                return n > 0;
            }
            bytes_written = d.lz.total_bytes;
        }
    }

    d.lz.total_bytes = bytes_written;
    d.params.src_pos = src_pos;
    d.dict.lookahead_size = lookahead_size;
    d.dict.lookahead_pos = lookahead_pos;
    return true;
}

/// Standard greedy/lazy LZ77 compression path (`compress_normal`).
pub fn compress_normal(d: *CompressorOxide, callback: *CallbackOxide): bool {
    let in_buf: []const u8 = "";
    if (b := callback.in_buf) {
        in_buf = b;
    } else {
        return true;
    }

    let src_pos = d.params.src_pos;
    let lookahead_size = d.dict.lookahead_size;
    let lookahead_pos = d.dict.lookahead_pos;
    let saved_lit = d.params.saved_lit;
    let saved_match_dist = d.params.saved_match_dist;
    let saved_match_len = d.params.saved_match_len;

    while (src_pos < in_buf.len || (d.params.flush != TDEFLFlush.None && lookahead_size != 0)) {
        const src_buf_left = in_buf.len - src_pos;
        const max_fill = MAX_MATCH_LEN - lookahead_size;
        const num_bytes_to_process = if (src_buf_left < max_fill) { src_buf_left } else { max_fill };

        if (lookahead_size + d.dict.size >= ((MIN_MATCH_LEN as usize) - 1)
            && num_bytes_to_process > 0)
        {
            let dst_pos = (lookahead_pos + lookahead_size) & LZ_DICT_SIZE_MASK;
            let ins_pos = lookahead_pos + lookahead_size - 2;
            let hash = update_hash(
                d.dict.b.dict[ins_pos & LZ_DICT_SIZE_MASK] as u16,
                d.dict.b.dict[(ins_pos + 1) & LZ_DICT_SIZE_MASK],
            );

            lookahead_size += num_bytes_to_process;

            let k: usize = 0;
            while (k < num_bytes_to_process) {
                const c = in_buf[src_pos + k];
                d.dict.b.dict[dst_pos] = c;
                if (dst_pos < MAX_MATCH_LEN - 1) {
                    d.dict.b.dict[LZ_DICT_SIZE + dst_pos] = c;
                }

                hash = update_hash(hash, c);
                d.dict.b.next[ins_pos & LZ_DICT_SIZE_MASK] = d.dict.b.hash[hash as usize];
                d.dict.b.hash[hash as usize] = (ins_pos & 0xFFFF) as u16;
                dst_pos = (dst_pos + 1) & LZ_DICT_SIZE_MASK;
                ins_pos += 1;
                k += 1;
            }
            src_pos += num_bytes_to_process;
        } else {
            let k: usize = 0;
            while (k < num_bytes_to_process) {
                const c = in_buf[src_pos + k];
                const dst_pos = (lookahead_pos + lookahead_size) & LZ_DICT_SIZE_MASK;
                d.dict.b.dict[dst_pos] = c;
                if (dst_pos < MAX_MATCH_LEN - 1) {
                    d.dict.b.dict[LZ_DICT_SIZE + dst_pos] = c;
                }

                lookahead_size += 1;
                if (lookahead_size + d.dict.size >= (MIN_MATCH_LEN as usize)) {
                    const ins_pos = lookahead_pos + lookahead_size - 3;
                    const h0 = (d.dict.b.dict[ins_pos & LZ_DICT_SIZE_MASK] as u32) << ((LZ_HASH_SHIFT * 2) as u5);
                    const h1 = (d.dict.b.dict[(ins_pos + 1) & LZ_DICT_SIZE_MASK] as u32) << (LZ_HASH_SHIFT as u5);
                    const hash = (h0 ^ (h1 ^ (c as u32))) & ((LZ_HASH_SIZE as u32) - 1);

                    d.dict.b.next[ins_pos & LZ_DICT_SIZE_MASK] = d.dict.b.hash[hash as usize];
                    d.dict.b.hash[hash as usize] = (ins_pos & 0xFFFF) as u16;
                }
                k += 1;
            }
            src_pos += num_bytes_to_process;
        }

        const dict_cap = LZ_DICT_SIZE - lookahead_size;
        if (dict_cap < d.dict.size) {
            d.dict.size = dict_cap;
        }
        if (d.params.flush == TDEFLFlush.None && lookahead_size < MAX_MATCH_LEN) {
            break;
        }

        let len_to_move: usize = 1;
        let cur_match_dist: u32 = 0;
        let cur_match_len: u32 = if (saved_match_len != 0) {
            saved_match_len
        } else {
            (MIN_MATCH_LEN as u32) - 1
        };
        const cur_pos = lookahead_pos & LZ_DICT_SIZE_MASK;

        if ((d.params.flags & TDEFL_RLE_MATCHES) != 0) {
            if (d.dict.size != 0) {
                const prev_idx = (cur_pos + LZ_DICT_SIZE - 1) & LZ_DICT_SIZE_MASK;
                const c = d.dict.b.dict[prev_idx];
                let rle_len: u32 = 0;
                while ((rle_len as usize) < lookahead_size && d.dict.b.dict[cur_pos + (rle_len as usize)] == c) {
                    rle_len += 1;
                }
                if (rle_len < (MIN_MATCH_LEN as u32)) {
                    cur_match_len = 0;
                } else {
                    cur_match_len = rle_len;
                    cur_match_dist = 1;
                }
            }
        } else {
            const dist_len = d.dict.find_match(
                lookahead_pos,
                d.dict.size,
                lookahead_size as u32,
                cur_match_dist,
                cur_match_len,
            );
            cur_match_dist = dist_len.match_dist;
            cur_match_len = dist_len.match_len;
        }

        const far_and_small = (cur_match_len == (MIN_MATCH_LEN as u32)) && (cur_match_dist >= 8 * 1024);
        const filter_small = ((d.params.flags & TDEFL_FILTER_MATCHES) != 0) && (cur_match_len <= 5);
        if (far_and_small || filter_small || cur_pos == (cur_match_dist as usize)) {
            cur_match_dist = 0;
            cur_match_len = 0;
        }

        if (saved_match_len != 0) {
            if (cur_match_len > saved_match_len) {
                record_literal(&d.huff, &d.lz, saved_lit);
                if (cur_match_len >= 128) {
                    record_match(&d.huff, &d.lz, cur_match_len, cur_match_dist);
                    saved_match_len = 0;
                    len_to_move = cur_match_len as usize;
                } else {
                    saved_lit = d.dict.b.dict[cur_pos];
                    saved_match_dist = cur_match_dist;
                    saved_match_len = cur_match_len;
                }
            } else {
                record_match(&d.huff, &d.lz, saved_match_len, saved_match_dist);
                len_to_move = (saved_match_len - 1) as usize;
                saved_match_len = 0;
            }
        } else if (cur_match_dist == 0) {
            const safe_idx = if (cur_pos < LZ_DICT_FULL_SIZE - 1) { cur_pos } else { LZ_DICT_FULL_SIZE - 1 };
            record_literal(&d.huff, &d.lz, d.dict.b.dict[safe_idx]);
        } else if (d.params.greedy_parsing
            || ((d.params.flags & TDEFL_RLE_MATCHES) != 0)
            || cur_match_len >= 128)
        {
            record_match(&d.huff, &d.lz, cur_match_len, cur_match_dist);
            len_to_move = cur_match_len as usize;
        } else {
            const safe_idx = if (cur_pos < LZ_DICT_FULL_SIZE - 1) { cur_pos } else { LZ_DICT_FULL_SIZE - 1 };
            saved_lit = d.dict.b.dict[safe_idx];
            saved_match_dist = cur_match_dist;
            saved_match_len = cur_match_len;
        }

        lookahead_pos += len_to_move;
        lookahead_size -= len_to_move;
        const next_dict_size = d.dict.size + len_to_move;
        d.dict.size = if (next_dict_size < LZ_DICT_SIZE) { next_dict_size } else { LZ_DICT_SIZE };

        const lz_buf_tight = d.lz.code_position > LZ_CODE_BUF_SIZE - 8;
        const fat = ((d.lz.code_position * 115) >> 7) >= (d.lz.total_bytes as usize);
        const buf_fat = (d.lz.total_bytes > 31 * 1024) && fat;

        if (lz_buf_tight || buf_fat) {
            d.params.src_pos = src_pos;
            d.dict.lookahead_size = lookahead_size;
            d.dict.lookahead_pos = lookahead_pos;

            const fail_code: i32 = TDEFLStatus.PutBufFailed as i32;
            const n = flush_block(d, callback, TDEFLFlush.None) catch fail_code;
            if (n != 0) {
                d.params.saved_lit = saved_lit;
                d.params.saved_match_dist = saved_match_dist;
                d.params.saved_match_len = saved_match_len;
                return n > 0;
            }
        }
    }

    d.params.src_pos = src_pos;
    d.dict.lookahead_size = lookahead_size;
    d.dict.lookahead_pos = lookahead_pos;
    d.params.saved_lit = saved_lit;
    d.params.saved_match_dist = saved_match_dist;
    d.params.saved_match_len = saved_match_len;
    return true;
}

/// Fast single-probe greedy compression path (level 1, `compress_fast`).
pub fn compress_fast(d: *CompressorOxide, callback: *CallbackOxide): bool {
    let src_pos = d.params.src_pos;
    let lookahead_size = d.dict.lookahead_size;
    let lookahead_pos = d.dict.lookahead_pos;

    let cur_pos = lookahead_pos & LZ_DICT_SIZE_MASK;
    let in_buf: []const u8 = "";
    if (b := callback.in_buf) {
        in_buf = b;
    } else {
        return true;
    }

    while (src_pos < in_buf.len || (d.params.flush != TDEFLFlush.None && lookahead_size > 0)) {
        let dst_pos = (lookahead_pos + lookahead_size) & LZ_DICT_SIZE_MASK;
        const src_left = in_buf.len - src_pos;
        const fill_cap = COMP_FAST_LOOKAHEAD_SIZE - lookahead_size;
        let num_bytes_to_process = if (src_left < fill_cap) { src_left } else { fill_cap };
        lookahead_size += num_bytes_to_process;

        while (num_bytes_to_process != 0) {
            const avail = LZ_DICT_SIZE - dst_pos;
            const n = if (avail < num_bytes_to_process) { avail } else { num_bytes_to_process };
            let i: usize = 0;
            while (i < n) {
                d.dict.b.dict[dst_pos + i] = in_buf[src_pos + i];
                i += 1;
            }

            if (dst_pos < MAX_MATCH_LEN - 1) {
                const pad_rem = MAX_MATCH_LEN - 1 - dst_pos;
                const m = if (n < pad_rem) { n } else { pad_rem };
                i = 0;
                while (i < m) {
                    d.dict.b.dict[dst_pos + LZ_DICT_SIZE + i] = in_buf[src_pos + i];
                    i += 1;
                }
            }

            src_pos += n;
            dst_pos = (dst_pos + n) & LZ_DICT_SIZE_MASK;
            num_bytes_to_process -= n;
        }

        const dict_cap = LZ_DICT_SIZE - lookahead_size;
        if (dict_cap < d.dict.size) {
            d.dict.size = dict_cap;
        }
        if (d.params.flush == TDEFLFlush.None && lookahead_size < COMP_FAST_LOOKAHEAD_SIZE) {
            break;
        }

        while (lookahead_size >= 4) {
            let cur_match_len: u32 = 1;
            const first_trigram = d.dict.read_unaligned_u32(cur_pos) & 0xFFFFFF;
            const hash = (first_trigram ^ (first_trigram >> ((24 - (LZ_HASH_BITS - 8)) as u5)))
                & LEVEL1_HASH_SIZE_MASK;

            let probe_pos = d.dict.b.hash[hash as usize] as usize;
            d.dict.b.hash[hash as usize] = (lookahead_pos & 0xFFFF) as u16;

            let cur_match_dist: u16 = ((lookahead_pos - probe_pos) & 0xFFFF) as u16;
            if ((cur_match_dist as usize) <= d.dict.size) {
                probe_pos &= LZ_DICT_SIZE_MASK;
                const trigram = d.dict.read_unaligned_u32(probe_pos) & 0xFFFFFF;

                if (first_trigram == trigram) {
                    let p = cur_pos + 3;
                    let q = probe_pos + 3;
                    let matched_len: u32 = if (cur_match_dist == 0) { 0 } else { MAX_MATCH_LEN as u32 };
                    let step: usize = 0;
                    while (step < 32) {
                        const p_data = d.dict.read_unaligned_u64(p);
                        const q_data = d.dict.read_unaligned_u64(q);
                        const xor_data = p_data ^ q_data;
                        if (xor_data == 0) {
                            p += 8;
                            q += 8;
                        } else {
                            const trailing = @ctz(xor_data) as u32;
                            matched_len = (p as u32) - (cur_pos as u32) + (trailing >> 3);
                            break;
                        }
                        step += 1;
                    }
                    cur_match_len = matched_len;

                    if (cur_match_len < (MIN_MATCH_LEN as u32)
                        || (cur_match_len == (MIN_MATCH_LEN as u32) && cur_match_dist >= 8 * 1024))
                    {
                        const lit = (first_trigram & 0xFF) as u8;
                        cur_match_len = 1;
                        d.lz.write_code(lit);
                        d.lz.shift_flag_literal();
                        d.huff.count[0][lit as usize] += 1;
                    } else {
                        const la_u32 = lookahead_size as u32;
                        if (la_u32 < cur_match_len) {
                            cur_match_len = la_u32;
                        }
                        cur_match_dist -= 1;

                        const enc_len = (cur_match_len - (MIN_MATCH_LEN as u32)) as u8;
                        d.lz.write_code(enc_len);
                        d.lz.write_code((cur_match_dist & 0xFF) as u8);
                        d.lz.write_code(((cur_match_dist >> 8) & 0xFF) as u8);

                        d.lz.shift_flag_match();
                        if (cur_match_dist < 512) {
                            d.huff.count[1][SMALL_DIST_SYM[cur_match_dist as usize] as usize] += 1;
                        } else {
                            d.huff.count[1][LARGE_DIST_SYM[(cur_match_dist >> 8) as usize] as usize] += 1;
                        }
                        d.huff.count[0][((LEN_SYM[(enc_len as usize) & 255] as usize) & 31) + LEN_SYM_OFFSET] += 1;
                    }
                } else {
                    const lit = (first_trigram & 0xFF) as u8;
                    d.lz.write_code(lit);
                    d.lz.shift_flag_literal();
                    d.huff.count[0][lit as usize] += 1;
                }

                d.lz.consume_flag();
                d.lz.total_bytes += cur_match_len;
                lookahead_pos += cur_match_len as usize;
                const next_dict_size = d.dict.size + (cur_match_len as usize);
                d.dict.size = if (next_dict_size < LZ_DICT_SIZE) { next_dict_size } else { LZ_DICT_SIZE };
                cur_pos = (cur_pos + (cur_match_len as usize)) & LZ_DICT_SIZE_MASK;
                lookahead_size -= cur_match_len as usize;

                if (d.lz.code_position > LZ_CODE_BUF_SIZE - 8) {
                    d.dict.lookahead_size = lookahead_size;
                    d.dict.lookahead_pos = lookahead_pos;

                    const n = flush_block(d, callback, TDEFLFlush.None) catch {
                        d.params.src_pos = src_pos;
                        d.params.prev_return_status = TDEFLStatus.PutBufFailed;
                        return false;
                    };
                    if (n != 0) {
                        d.params.src_pos = src_pos;
                        return n > 0;
                    }
                    lookahead_size = d.dict.lookahead_size;
                    lookahead_pos = d.dict.lookahead_pos;
                }
            } else {
                const lit = (first_trigram & 0xFF) as u8;
                d.lz.write_code(lit);
                d.lz.shift_flag_literal();
                d.huff.count[0][lit as usize] += 1;
                d.lz.consume_flag();
                d.lz.total_bytes += 1;
                lookahead_pos += 1;
                const next_dict_size = d.dict.size + 1;
                d.dict.size = if (next_dict_size < LZ_DICT_SIZE) { next_dict_size } else { LZ_DICT_SIZE };
                cur_pos = (cur_pos + 1) & LZ_DICT_SIZE_MASK;
                lookahead_size -= 1;

                if (d.lz.code_position > LZ_CODE_BUF_SIZE - 8) {
                    d.dict.lookahead_size = lookahead_size;
                    d.dict.lookahead_pos = lookahead_pos;

                    const n = flush_block(d, callback, TDEFLFlush.None) catch {
                        d.params.src_pos = src_pos;
                        d.params.prev_return_status = TDEFLStatus.PutBufFailed;
                        return false;
                    };
                    if (n != 0) {
                        d.params.src_pos = src_pos;
                        return n > 0;
                    }
                    lookahead_size = d.dict.lookahead_size;
                    lookahead_pos = d.dict.lookahead_pos;
                }
            }
        }

        while (lookahead_size != 0) {
            const lit = d.dict.b.dict[cur_pos];
            d.lz.total_bytes += 1;
            d.lz.write_code(lit);
            d.lz.shift_flag_literal();
            d.lz.consume_flag();

            d.huff.count[0][lit as usize] += 1;
            lookahead_pos += 1;
            const next_dict_size = d.dict.size + 1;
            d.dict.size = if (next_dict_size < LZ_DICT_SIZE) { next_dict_size } else { LZ_DICT_SIZE };
            cur_pos = (cur_pos + 1) & LZ_DICT_SIZE_MASK;
            lookahead_size -= 1;

            if (d.lz.code_position > LZ_CODE_BUF_SIZE - 8) {
                d.dict.lookahead_size = lookahead_size;
                d.dict.lookahead_pos = lookahead_pos;

                const n = flush_block(d, callback, TDEFLFlush.None) catch {
                    d.params.prev_return_status = TDEFLStatus.PutBufFailed;
                    d.params.src_pos = src_pos;
                    return false;
                };
                if (n != 0) {
                    d.params.src_pos = src_pos;
                    return n > 0;
                }
                lookahead_size = d.dict.lookahead_size;
                lookahead_pos = d.dict.lookahead_pos;
            }
        }
    }

    d.params.src_pos = src_pos;
    d.dict.lookahead_size = lookahead_size;
    d.dict.lookahead_pos = lookahead_pos;
    return true;
}

/// Drain any remaining bytes from `local_buf` into `CallbackOut.Buf` and compute final status.
pub fn flush_output_buffer(c: *CallbackOxide, p: *ParamsOxide): CompressResult {
    let res = CompressResult{
        status: TDEFLStatus.Okay,
        bytes_in: p.src_pos,
        bytes_out: 0,
    };

    switch (c.out) {
        .Buf(cb) => {
            const out_avail = cb.out_buf.len - p.out_buf_ofs;
            const rem = p.flush_remaining as usize;
            const n = if (out_avail < rem) { out_avail } else { rem };
            if (n != 0) {
                let i: usize = 0;
                const fofs = p.flush_ofs as usize;
                while (i < n) {
                    cb.out_buf[p.out_buf_ofs + i] = p.local_buf.b[fofs + i];
                    i += 1;
                }
            }
            p.flush_ofs += n as u32;
            p.flush_remaining -= n as u32;
            p.out_buf_ofs += n;
            res.bytes_out = p.out_buf_ofs;
        }
        .Func => {}
    }

    if (p.finished && p.flush_remaining == 0) {
        res.status = TDEFLStatus.Done;
    }
    return res;
}

/// Main compression function. Tries to compress as much as possible from `in_buf` and
/// puts compressed output into `out_buf`.
///
/// The value of `flush` determines if the compressor should attempt to flush all output
/// and alternatively try to finish the stream.
///
/// Use `TDEFLFlush.Finish` on the final call to signal that the stream is finishing.
pub fn compress(
    d: *CompressorOxide,
    in_buf: []const u8,
    out_buf: []u8,
    flush: TDEFLFlush,
): CompressResult {
    let cb = CallbackOxide.new_callback_buf(in_buf, out_buf);
    return compress_inner(d, &cb, flush);
}

/// Main compression function delivering output chunks to `callback_func`.
pub fn compress_to_output(
    d: *CompressorOxide,
    in_buf: []const u8,
    flush: TDEFLFlush,
    callback_func: fn([]const u8): bool,
): CompressToOutputResult {
    let cb = CallbackOxide.new_callback_func(
        in_buf,
        CallbackFunc{ put_buf_func: callback_func },
    );
    const res = compress_inner(d, &cb, flush);
    return CompressToOutputResult{
        status: res.status,
        bytes_in: res.bytes_in,
    };
}

/// Core compression driver shared by `compress` and `compress_to_output`.
pub fn compress_inner(
    d: *CompressorOxide,
    callback: *CallbackOxide,
    flush: TDEFLFlush,
): CompressResult {
    d.params.out_buf_ofs = 0;
    d.params.src_pos = 0;

    const prev_ok = d.params.prev_return_status == TDEFLStatus.Okay;
    const flush_finish_once = (d.params.flush != TDEFLFlush.Finish) || (flush == TDEFLFlush.Finish);

    d.params.flush = flush;
    if (!prev_ok || !flush_finish_once) {
        d.params.prev_return_status = TDEFLStatus.BadParam;
        return CompressResult{
            status: d.params.prev_return_status,
            bytes_in: 0,
            bytes_out: 0,
        };
    }

    if (d.params.flush_remaining != 0 || d.params.finished) {
        const res = flush_output_buffer(callback, &d.params);
        d.params.prev_return_status = res.status;
        return res;
    }

    const one_probe = (d.params.flags & MAX_PROBES_MASK) == 1;
    const greedy = (d.params.flags & TDEFL_GREEDY_PARSING_FLAG) != 0;
    const filter_or_rle = (d.params.flags & (TDEFL_FILTER_MATCHES | TDEFL_FORCE_ALL_RAW_BLOCKS)) != 0;
    const raw = (d.params.flags & TDEFL_FORCE_ALL_RAW_BLOCKS) != 0;

    let compress_success = false;
    if (raw) {
        compress_success = compress_stored(d, callback);
    } else if (one_probe && greedy && !filter_or_rle) {
        compress_success = compress_fast(d, callback);
    } else {
        compress_success = compress_normal(d, callback);
    }

    if (!compress_success) {
        return CompressResult{
            status: d.params.prev_return_status,
            bytes_in: d.params.src_pos,
            bytes_out: d.params.out_buf_ofs,
        };
    }

    if (in_buf := callback.in_buf) {
        if ((d.params.flags & (TDEFL_WRITE_ZLIB_HEADER | TDEFL_COMPUTE_ADLER32)) != 0) {
            d.params.adler32 = update_adler32(d.params.adler32, in_buf[0..d.params.src_pos]);
        }
    }

    const flush_none = d.params.flush == TDEFLFlush.None;
    let in_len: usize = 0;
    if (b := callback.in_buf) {
        in_len = b.len;
    }
    const in_left = in_len - d.params.src_pos;
    const remaining = (in_left != 0) || (d.params.flush_remaining != 0);

    if (!flush_none && d.dict.lookahead_size == 0 && !remaining) {
        const cur_flush = d.params.flush;
        const n = flush_block(d, callback, cur_flush) catch {
            d.params.prev_return_status = TDEFLStatus.PutBufFailed;
            return CompressResult{
                status: d.params.prev_return_status,
                bytes_in: d.params.src_pos,
                bytes_out: d.params.out_buf_ofs,
            };
        };
        if (n < 0) {
            return CompressResult{
                status: d.params.prev_return_status,
                bytes_in: d.params.src_pos,
                bytes_out: d.params.out_buf_ofs,
            };
        }
        d.params.finished = d.params.flush == TDEFLFlush.Finish;
        if (d.params.flush == TDEFLFlush.Full) {
            let i: usize = 0;
            while (i < LZ_DICT_SIZE) {
                d.dict.b.hash[i] = 0;
                d.dict.b.next[i] = 0;
                i += 1;
            }
            d.dict.size = 0;
        }
    }

    const res = flush_output_buffer(callback, &d.params);
    d.params.prev_return_status = res.status;
    return res;
}
