// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Inflate core decompression state machine (`transfer`, `apply_match`, `decompress_fast`,
/// and `decompress`).
///
/// 1:1 port of the decompression loop from Rust `miniz_oxide` v0.8.9 (`src/inflate/core.rs`).

import {
    FEATURE_BLOCK_BOUNDARY,
    HUFFMAN_LENGTH_ORDER,
    update_adler32,
} from "./shared.cp";
import {
    TINFLStatus,
    OutputBuffer,
    InputWrapper,
} from "./inflate_output_buffer.cp";
import {
    INFLATE_MAX_HUFF_SYMBOLS_1,
    INFLATE_MAX_HUFF_SYMBOLS_2,
    INFLATE_LITLEN_TABLE,
    INFLATE_DIST_TABLE,
    INFLATE_HUFFLEN_TABLE,
    LEN_CODES_MASK,
    MIN_TABLE_SIZES,
    TINFL_FLAG_PARSE_ZLIB_HEADER,
    TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF,
    TINFL_FLAG_COMPUTE_ADLER32,
    TINFL_FLAG_IGNORE_ADLER32,
    TINFL_FLAG_STOP_ON_BLOCK_BOUNDARY,
    InflateBitBuffer,
    InflateInternalState,
    DecompressorOxide,
    LENGTH_BASE,
    LENGTH_EXTRA,
    DIST_BASE,
    BASE_EXTRA_MASK,
    num_extra_bits_for_distance_code,
    LocalVars,
    Action,
    fill_bit_buffer,
    validate_zlib_header,
    end_of_input,
    undo_bytes,
    start_static_table,
    read_bits_val,
    pad_to_bytes_step,
    decode_huffman_symbol,
    init_tree,
} from "./inflate_tables.cp";

/// Maximum `usize` sentinel used for non-wrapping output buffers.
const USIZE_MAX: usize = ~(0 as usize);

/// Result tuple returned by `decompress_fast`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DecompressFastResult {
    pub status: TINFLStatus = TINFLStatus.Done;
    pub state: InflateInternalState = InflateInternalState.DecodeLitlen;
}

/// Result tuple returned by `decompress`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DecompressResult {
    /// Status of the decompressor.
    pub status: TINFLStatus = TINFLStatus.Done;
    /// Number of input bytes consumed from `in_buf`.
    pub bytes_in: usize = 0;
    /// Number of decompressed bytes written to `out`.
    pub bytes_out: usize = 0;
}

/// Copy `match_len` bytes from `source_pos` to `out_pos` in `out_slice`, handling overlapping
/// runs and circular buffer wrap-around via `out_buf_size_mask`.
pub fn transfer(
    out_slice: []u8,
    init_source_pos: usize,
    init_out_pos: usize,
    match_len: usize,
    out_buf_size_mask: usize,
) {
    let source_pos = init_source_pos;
    let out_pos = init_out_pos;

    const source_diff = if (source_pos > out_pos) {
        source_pos - out_pos
    } else {
        out_pos - source_pos
    };

    const sum_len = source_pos + match_len;
    const not_wrapping = (out_buf_size_mask == USIZE_MAX)
        || (sum_len >= 3 && (sum_len - 3) < out_slice.len);

    const end_pos_raw = ((match_len >> 2) * 4) + out_pos;
    if (not_wrapping && source_diff == 1 && out_pos > source_pos) {
        const end = ((match_len >> 2) * 4) + out_pos;
        const init_byte = out_slice[out_pos - 1];
        let k = out_pos;
        while (k < end) {
            out_slice[k] = init_byte;
            k += 1;
        }
        out_pos = end;
        source_pos = end - 1;
    } else if (not_wrapping && out_pos > source_pos && (out_pos - source_pos) >= 4) {
        const sat_lim = if (out_slice.len >= 3) { out_slice.len - 3 } else { 0 };
        const end_pos = if (end_pos_raw < sat_lim) { end_pos_raw } else { sat_lim };
        while (out_pos < end_pos) {
            out_slice[out_pos] = out_slice[source_pos];
            out_slice[out_pos + 1] = out_slice[source_pos + 1];
            out_slice[out_pos + 2] = out_slice[source_pos + 2];
            out_slice[out_pos + 3] = out_slice[source_pos + 3];
            source_pos += 4;
            out_pos += 4;
        }
    } else {
        const sat_lim = if (out_slice.len >= 3) { out_slice.len - 3 } else { 0 };
        const end_pos = if (end_pos_raw < sat_lim) { end_pos_raw } else { sat_lim };
        while (out_pos < end_pos) {
            out_slice[out_pos] = out_slice[source_pos & out_buf_size_mask];
            out_slice[out_pos + 1] = out_slice[(source_pos + 1) & out_buf_size_mask];
            out_slice[out_pos + 2] = out_slice[(source_pos + 2) & out_buf_size_mask];
            out_slice[out_pos + 3] = out_slice[(source_pos + 3) & out_buf_size_mask];
            source_pos += 4;
            out_pos += 4;
        }
    }

    const rem = match_len & 3;
    if (rem == 1) {
        out_slice[out_pos] = out_slice[source_pos & out_buf_size_mask];
    } else if (rem == 2) {
        out_slice[out_pos] = out_slice[source_pos & out_buf_size_mask];
        out_slice[out_pos + 1] = out_slice[(source_pos + 1) & out_buf_size_mask];
    } else if (rem == 3) {
        out_slice[out_pos] = out_slice[source_pos & out_buf_size_mask];
        out_slice[out_pos + 1] = out_slice[(source_pos + 1) & out_buf_size_mask];
        out_slice[out_pos + 2] = out_slice[(source_pos + 2) & out_buf_size_mask];
    }
}

/// Apply an LZ77 back-reference match of `(dist, match_len)` at `out_pos` in `out_slice`.
/// Presumes that there are at least `match_len` bytes of space remaining in `out_slice`.
pub fn apply_match(
    out_slice: []u8,
    out_pos: usize,
    dist: usize,
    match_len: usize,
    out_buf_size_mask: usize,
) {
    const source_pos = (out_pos -% dist) & out_buf_size_mask;

    if (match_len == 3) {
        if (out_pos + 3 <= out_slice.len) {
            const s0 = source_pos;
            const s1 = (source_pos + 1) & out_buf_size_mask;
            const s2 = (source_pos + 2) & out_buf_size_mask;
            if (s0 < out_slice.len && s1 < out_slice.len && s2 < out_slice.len) {
                out_slice[out_pos] = out_slice[s0];
                out_slice[out_pos + 1] = out_slice[s1];
                out_slice[out_pos + 2] = out_slice[s2];
            }
        }
        return;
    }

    if (source_pos >= out_pos && (source_pos - out_pos) < match_len) {
        transfer(out_slice, source_pos, out_pos, match_len, out_buf_size_mask);
    } else if (match_len <= dist && (source_pos + match_len) < out_slice.len) {
        let i: usize = 0;
        while (i < match_len) {
            out_slice[out_pos + i] = out_slice[source_pos + i];
            i += 1;
        }
    } else {
        transfer(out_slice, source_pos, out_pos, match_len, out_buf_size_mask);
    }
}

/// Fast inner decompression loop executed while at least 259 output bytes and 14 input bytes
/// remain available.
pub fn decompress_fast(
    r: *DecompressorOxide,
    in_iter: *InputWrapper,
    out_buf: *OutputBuffer,
    flags: u32,
    local_vars: *LocalVars,
    out_buf_size_mask: usize,
): DecompressFastResult {
    let l = local_vars.*;
    let state = InflateInternalState.DecodeLitlen;
    let status = TINFLStatus.Done;

    while (true) {
        state = InflateInternalState.DecodeLitlen;
        let exit_outer = false;

        while (true) {
            if (out_buf.bytes_left() < 259 || in_iter.bytes_left() < 14) {
                state = InflateInternalState.DecodeLitlen;
                status = TINFLStatus.Done;
                exit_outer = true;
                break;
            }

            fill_bit_buffer(&l, in_iter);

            const lk1 = r.tables[INFLATE_LITLEN_TABLE].lookup(l.bit_buf);
            l.counter = lk1.symbol as u32;
            l.bit_buf >>= (lk1.code_len as u6);
            l.num_bits -= lk1.code_len;

            if ((l.counter & 256) != 0) {
                break;
            } else {
                const lk2 = r.tables[INFLATE_LITLEN_TABLE].lookup(l.bit_buf);
                l.bit_buf >>= (lk2.code_len as u6);
                l.num_bits -= lk2.code_len;
                out_buf.write_byte((l.counter & 0xFF) as u8);
                if ((lk2.symbol & 256) != 0) {
                    l.counter = lk2.symbol as u32;
                    break;
                } else {
                    out_buf.write_byte((lk2.symbol & 0xFF) as u8);
                }
            }
        }

        if (exit_outer) {
            break;
        }

        l.counter &= 511;
        if (l.counter == 256) {
            state = InflateInternalState.BlockDone;
            status = TINFLStatus.Done;
            break;
        } else if (l.counter > 285) {
            state = InflateInternalState.InvalidLitlen;
            status = TINFLStatus.Failed;
            break;
        } else {
            const len_idx = ((l.counter - 257) as usize) & BASE_EXTRA_MASK;
            l.num_extra = LENGTH_EXTRA[len_idx];
            l.counter = LENGTH_BASE[len_idx] as u32;

            fill_bit_buffer(&l, in_iter);
            if (l.num_extra != 0) {
                const mask: u64 = ((1 as u64) << (l.num_extra as u6)) - 1;
                const extra_bits = l.bit_buf & mask;
                l.bit_buf >>= (l.num_extra as u6);
                l.num_bits -= l.num_extra as u32;
                l.counter += extra_bits as u32;
            }

            const dist_lk = r.tables[INFLATE_DIST_TABLE].lookup(l.bit_buf);
            const dist_sym = dist_lk.symbol & 511;
            l.bit_buf >>= (dist_lk.code_len as u6);
            l.num_bits -= dist_lk.code_len;
            if (dist_sym > 29) {
                state = InflateInternalState.InvalidDist;
                status = TINFLStatus.Failed;
                break;
            }

            l.num_extra = num_extra_bits_for_distance_code(dist_sym as u8);
            l.dist = DIST_BASE[dist_sym as usize] as u32;

            if (l.num_extra != 0) {
                fill_bit_buffer(&l, in_iter);
                const mask: u64 = ((1 as u64) << (l.num_extra as u6)) - 1;
                const extra_bits = l.bit_buf & mask;
                l.bit_buf >>= (l.num_extra as u6);
                l.num_bits -= l.num_extra as u32;
                l.dist += extra_bits as u32;
            }

            const position = out_buf.position();
            if (((l.dist as usize) > position && ((flags & TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) != 0))
                || ((l.dist as usize) > out_buf.get_ref().len))
            {
                state = InflateInternalState.DistanceOutOfBounds;
                status = TINFLStatus.Failed;
                break;
            }

            apply_match(
                out_buf.get_mut(),
                position,
                l.dist as usize,
                l.counter as usize,
                out_buf_size_mask,
            );
            out_buf.set_position(position + (l.counter as usize));
        }
    }

    local_vars.* = l;
    return DecompressFastResult{
        status: status,
        state: state,
    };
}

/// Main decompression function. Keeps decompressing data from `in_buf` until `in_buf` is
/// empty, `out` is full, the end of the deflate stream is hit, or there is an error in the
/// deflate stream.
///
/// # Arguments
/// - `r`: `DecompressorOxide` struct holding stream state.
/// - `in_buf`: Compressed input slice.
/// - `out`: Output slice (and history window for back-references).
/// - `out_pos`: Starting offset in `out` where newly decompressed bytes are written.
/// - `flags`: Bitmask of `TINFL_FLAG_*` flags.
///
/// # Returns
/// `DecompressResult` containing `(status, bytes_in, bytes_out)`.
pub fn decompress(
    r: *DecompressorOxide,
    in_buf: []const u8,
    out: []u8,
    out_pos: usize,
    flags: u32,
): DecompressResult {
    let out_buf_size_mask: usize = USIZE_MAX;
    if ((flags & TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) == 0) {
        out_buf_size_mask = if (out.len > 0) { out.len - 1 } else { 0 };
    }

    // Ensure the output buffer's size is a power of 2 (when wrapping), and out_pos <= out.len.
    if ((((out_buf_size_mask +% 1) & out_buf_size_mask) != 0) || out_pos > out.len) {
        return DecompressResult{
            status: TINFLStatus.BadParam,
            bytes_in: 0,
            bytes_out: 0,
        };
    }

    let in_iter = InputWrapper.from_slice(in_buf);
    let state = r.state;
    let out_buf = OutputBuffer.from_slice_and_pos(out, out_pos);

    let l = LocalVars{
        bit_buf: r.bit_buf,
        num_bits: r.num_bits,
        dist: r.dist,
        counter: r.counter,
        num_extra: r.num_extra,
    };

    let status = TINFLStatus.Failed;
    let running = true;

    while (running) {
        let act = Action{ None: {} };

        switch (state) {
            .Start => {
                l.bit_buf = 0;
                l.num_bits = 0;
                l.dist = 0;
                l.counter = 0;
                l.num_extra = 0;
                r.z_header0 = 0;
                r.z_header1 = 0;
                r.z_adler32 = 1;
                r.check_adler32 = 1;
                if ((flags & TINFL_FLAG_PARSE_ZLIB_HEADER) != 0) {
                    act = Action{ Jump: InflateInternalState.ReadZlibCmf };
                } else {
                    act = Action{ Jump: InflateInternalState.ReadBlockHeader };
                }
            }

            .ReadZlibCmf => {
                if (cmf := in_iter.read_byte()) {
                    r.z_header0 = cmf as u32;
                    act = Action{ Jump: InflateInternalState.ReadZlibFlg };
                } else {
                    act = end_of_input(flags);
                }
            }

            .ReadZlibFlg => {
                if (flg := in_iter.read_byte()) {
                    r.z_header1 = flg as u32;
                    act = validate_zlib_header(r.z_header0, r.z_header1, flags, out_buf_size_mask);
                } else {
                    act = end_of_input(flags);
                }
            }

            .ReadBlockHeader => {
                const rb = read_bits_val(&l, 3, &in_iter, flags);
                if (!rb.ok) {
                    act = rb.action;
                } else {
                    r.finish = (rb.bits & 1) as u8;
                    r.block_type = ((rb.bits >> 1) & 3) as u8;
                    if (r.block_type == 0) {
                        act = Action{ Jump: InflateInternalState.BlockTypeNoCompression };
                    } else if (r.block_type == 1) {
                        start_static_table(r);
                        if (tree_act := init_tree(r, &l)) {
                            act = tree_act;
                        } else {
                            act = Action{ End: TINFLStatus.Failed };
                        }
                    } else if (r.block_type == 2) {
                        l.counter = 0;
                        act = Action{ Jump: InflateInternalState.ReadTableSizes };
                    } else {
                        act = Action{ Jump: InflateInternalState.BlockTypeUnexpected };
                    }
                }
            }

            .BlockTypeNoCompression => {
                const pad_act = pad_to_bytes_step(&l, &in_iter, flags);
                switch (pad_act) {
                    .None => {
                        l.counter = 0;
                        act = Action{ Jump: InflateInternalState.RawHeader };
                    }
                    else => {
                        act = pad_act;
                    }
                }
            }

            .RawHeader => {
                if (l.counter < 4) {
                    if (l.num_bits != 0) {
                        const rb = read_bits_val(&l, 8, &in_iter, flags);
                        if (!rb.ok) {
                            act = rb.action;
                        } else {
                            r.raw_header[l.counter as usize] = (rb.bits & 0xFF) as u8;
                            l.counter += 1;
                            act = Action{ None: {} };
                        }
                    } else {
                        if (byte := in_iter.read_byte()) {
                            r.raw_header[l.counter as usize] = byte;
                            l.counter += 1;
                            act = Action{ None: {} };
                        } else {
                            act = end_of_input(flags);
                        }
                    }
                } else {
                    const length: u16 = (r.raw_header[0] as u16) | ((r.raw_header[1] as u16) << 8);
                    const check: u16 = (r.raw_header[2] as u16) | ((r.raw_header[3] as u16) << 8);
                    const valid = length == (~check);
                    l.counter = length as u32;

                    if (!valid) {
                        act = Action{ Jump: InflateInternalState.BadRawLength };
                    } else if (l.counter == 0) {
                        act = Action{ Jump: InflateInternalState.BlockDone };
                    } else if (l.num_bits != 0) {
                        act = Action{ Jump: InflateInternalState.RawReadFirstByte };
                    } else {
                        act = Action{ Jump: InflateInternalState.RawMemcpy1 };
                    }
                }
            }

            .RawReadFirstByte => {
                const rb = read_bits_val(&l, 8, &in_iter, flags);
                if (!rb.ok) {
                    act = rb.action;
                } else {
                    l.dist = rb.bits as u32;
                    act = Action{ Jump: InflateInternalState.RawStoreFirstByte };
                }
            }

            .RawStoreFirstByte => {
                if (out_buf.bytes_left() == 0) {
                    act = Action{ End: TINFLStatus.HasMoreOutput };
                } else {
                    out_buf.write_byte((l.dist & 0xFF) as u8);
                    l.counter -= 1;
                    if (l.counter == 0 || l.num_bits == 0) {
                        act = Action{ Jump: InflateInternalState.RawMemcpy1 };
                    } else {
                        act = Action{ Jump: InflateInternalState.RawReadFirstByte };
                    }
                }
            }

            .RawMemcpy1 => {
                if (l.counter == 0) {
                    act = Action{ Jump: InflateInternalState.BlockDone };
                } else if (out_buf.bytes_left() == 0) {
                    act = Action{ End: TINFLStatus.HasMoreOutput };
                } else {
                    act = Action{ Jump: InflateInternalState.RawMemcpy2 };
                }
            }

            .RawMemcpy2 => {
                if (in_iter.bytes_left() > 0) {
                    const space_left = out_buf.bytes_left();
                    const in_left = in_iter.bytes_left();
                    const min_buf = if (space_left < in_left) { space_left } else { in_left };
                    const cnt = l.counter as usize;
                    const bytes_to_copy = if (min_buf < cnt) { min_buf } else { cnt };

                    out_buf.write_slice(in_iter.as_slice()[0..bytes_to_copy]);
                    in_iter.advance(bytes_to_copy);
                    l.counter -= bytes_to_copy as u32;
                    act = Action{ Jump: InflateInternalState.RawMemcpy1 };
                } else {
                    act = end_of_input(flags);
                }
            }

            .ReadTableSizes => {
                if (l.counter < 3) {
                    let bits_table: [3]u32 = [5, 5, 4];
                    const num_bits = bits_table[l.counter as usize];
                    const rb = read_bits_val(&l, num_bits, &in_iter, flags);
                    if (!rb.ok) {
                        act = rb.action;
                    } else {
                        r.table_sizes[l.counter as usize] =
                            (rb.bits as u16) + MIN_TABLE_SIZES[l.counter as usize];
                        l.counter += 1;
                        act = Action{ None: {} };
                    }
                } else {
                    let i: usize = 0;
                    while (i < INFLATE_MAX_HUFF_SYMBOLS_2) {
                        r.code_size_huffman[i] = 0;
                        i += 1;
                    }
                    l.counter = 0;
                    if (r.table_sizes[INFLATE_LITLEN_TABLE] <= 286
                        && r.table_sizes[INFLATE_DIST_TABLE] <= 30)
                    {
                        act = Action{ Jump: InflateInternalState.ReadHufflenTableCodeSize };
                    } else {
                        act = Action{ Jump: InflateInternalState.BadDistOrLiteralTableLength };
                    }
                }
            }

            .ReadHufflenTableCodeSize => {
                if (l.counter < (r.table_sizes[INFLATE_HUFFLEN_TABLE] as u32)) {
                    const rb = read_bits_val(&l, 3, &in_iter, flags);
                    if (!rb.ok) {
                        act = rb.action;
                    } else {
                        const ord = HUFFMAN_LENGTH_ORDER[l.counter as usize] as usize;
                        r.code_size_huffman[ord] = (rb.bits & 0xFF) as u8;
                        l.counter += 1;
                        act = Action{ None: {} };
                    }
                } else {
                    r.table_sizes[INFLATE_HUFFLEN_TABLE] = INFLATE_MAX_HUFF_SYMBOLS_2 as u16;
                    if (tree_act := init_tree(r, &l)) {
                        act = tree_act;
                    } else {
                        act = Action{ End: TINFLStatus.Failed };
                    }
                }
            }

            .ReadLitlenDistTablesCodeSize => {
                const total_sizes: u32 = (r.table_sizes[INFLATE_LITLEN_TABLE] as u32)
                    + (r.table_sizes[INFLATE_DIST_TABLE] as u32);
                if (l.counter < total_sizes) {
                    const dh = decode_huffman_symbol(r, &l, INFLATE_HUFFLEN_TABLE, flags, &in_iter);
                    if (!dh.ok) {
                        act = dh.action;
                    } else {
                        l.dist = dh.symbol as u32;
                        if (l.dist < 16) {
                            r.len_codes[(l.counter as usize) & LEN_CODES_MASK] = (l.dist & 0xFF) as u8;
                            l.counter += 1;
                            act = Action{ None: {} };
                        } else if (l.dist == 16 && l.counter == 0) {
                            act = Action{ Jump: InflateInternalState.BadCodeSizeDistPrevLookup };
                        } else {
                            let extra_tbl: [4]u8 = [2, 3, 7, 0];
                            l.num_extra = extra_tbl[((l.dist as usize) - 16) & 3];
                            act = Action{ Jump: InflateInternalState.ReadExtraBitsCodeSize };
                        }
                    }
                } else if (l.counter != total_sizes) {
                    act = Action{ Jump: InflateInternalState.BadCodeSizeSum };
                } else {
                    const lit_len = r.table_sizes[INFLATE_LITLEN_TABLE] as usize;
                    let i: usize = 0;
                    while (i < lit_len) {
                        r.code_size_literal[i] = r.len_codes[i & LEN_CODES_MASK];
                        i += 1;
                    }

                    const dist_len = (r.table_sizes[INFLATE_DIST_TABLE] as usize) & (INFLATE_MAX_HUFF_SYMBOLS_1 - 1);
                    i = 0;
                    while (i < dist_len) {
                        r.code_size_dist[i] = r.len_codes[(lit_len + i) & LEN_CODES_MASK];
                        i += 1;
                    }

                    r.block_type -= 1;
                    if (tree_act := init_tree(r, &l)) {
                        act = tree_act;
                    } else {
                        act = Action{ End: TINFLStatus.Failed };
                    }
                }
            }

            .ReadExtraBitsCodeSize => {
                const rb = read_bits_val(&l, l.num_extra as u32, &in_iter, flags);
                if (!rb.ok) {
                    act = rb.action;
                } else {
                    let base_tbl: [3]u64 = [3, 3, 11];
                    const extra_bits = rb.bits + base_tbl[((l.dist as usize) - 16) & 2];
                    let val: u8 = 0;
                    if (l.dist == 16) {
                        val = r.len_codes[((l.counter as usize) - 1) & LEN_CODES_MASK];
                    }
                    const fill_start = l.counter as usize;
                    const count = extra_bits as usize;
                    let i: usize = 0;
                    while (i < count) {
                        r.len_codes[(fill_start + i) & LEN_CODES_MASK] = val;
                        i += 1;
                    }
                    l.counter += extra_bits as u32;
                    act = Action{ Jump: InflateInternalState.ReadLitlenDistTablesCodeSize };
                }
            }

            .DecodeLitlen => {
                if (in_iter.bytes_left() < 4 || out_buf.bytes_left() < 2) {
                    const dh = decode_huffman_symbol(r, &l, INFLATE_LITLEN_TABLE, flags, &in_iter);
                    if (!dh.ok) {
                        act = dh.action;
                    } else {
                        l.counter = dh.symbol as u32;
                        act = Action{ Jump: InflateInternalState.WriteSymbol };
                    }
                } else if (out_buf.bytes_left() >= 259 && in_iter.bytes_left() >= 14) {
                    const fast_res = decompress_fast(
                        r,
                        &in_iter,
                        &out_buf,
                        flags,
                        &l,
                        out_buf_size_mask,
                    );
                    state = fast_res.state;
                    if (fast_res.status == TINFLStatus.Done) {
                        act = Action{ Jump: fast_res.state };
                    } else {
                        act = Action{ End: fast_res.status };
                    }
                } else {
                    fill_bit_buffer(&l, &in_iter);
                    const lk1 = r.tables[INFLATE_LITLEN_TABLE].lookup(l.bit_buf);
                    l.counter = lk1.symbol as u32;
                    l.bit_buf >>= (lk1.code_len as u6);
                    l.num_bits -= lk1.code_len;

                    if ((l.counter & 256) != 0) {
                        act = Action{ Jump: InflateInternalState.HuffDecodeOuterLoop1 };
                    } else {
                        const lk2 = r.tables[INFLATE_LITLEN_TABLE].lookup(l.bit_buf);
                        l.bit_buf >>= (lk2.code_len as u6);
                        l.num_bits -= lk2.code_len;
                        out_buf.write_byte((l.counter & 0xFF) as u8);
                        if ((lk2.symbol & 256) != 0) {
                            l.counter = lk2.symbol as u32;
                            act = Action{ Jump: InflateInternalState.HuffDecodeOuterLoop1 };
                        } else {
                            out_buf.write_byte((lk2.symbol & 0xFF) as u8);
                            act = Action{ None: {} };
                        }
                    }
                }
            }

            .WriteSymbol => {
                if (l.counter >= 256) {
                    act = Action{ Jump: InflateInternalState.HuffDecodeOuterLoop1 };
                } else if (out_buf.bytes_left() > 0) {
                    out_buf.write_byte((l.counter & 0xFF) as u8);
                    act = Action{ Jump: InflateInternalState.DecodeLitlen };
                } else {
                    act = Action{ End: TINFLStatus.HasMoreOutput };
                }
            }

            .HuffDecodeOuterLoop1 => {
                l.counter &= 511;
                if (l.counter == 256) {
                    act = Action{ Jump: InflateInternalState.BlockDone };
                } else if (l.counter > 285) {
                    act = Action{ Jump: InflateInternalState.InvalidLitlen };
                } else {
                    const len_idx = ((l.counter - 257) as usize) & BASE_EXTRA_MASK;
                    l.num_extra = LENGTH_EXTRA[len_idx];
                    l.counter = LENGTH_BASE[len_idx] as u32;
                    if (l.num_extra != 0) {
                        act = Action{ Jump: InflateInternalState.ReadExtraBitsLitlen };
                    } else {
                        act = Action{ Jump: InflateInternalState.DecodeDistance };
                    }
                }
            }

            .ReadExtraBitsLitlen => {
                const rb = read_bits_val(&l, l.num_extra as u32, &in_iter, flags);
                if (!rb.ok) {
                    act = rb.action;
                } else {
                    l.counter += rb.bits as u32;
                    act = Action{ Jump: InflateInternalState.DecodeDistance };
                }
            }

            .DecodeDistance => {
                const dh = decode_huffman_symbol(r, &l, INFLATE_DIST_TABLE, flags, &in_iter);
                if (!dh.ok) {
                    act = dh.action;
                } else {
                    const sym = dh.symbol as usize;
                    if (sym > 29) {
                        act = Action{ Jump: InflateInternalState.InvalidDist };
                    } else {
                        l.num_extra = num_extra_bits_for_distance_code(sym as u8);
                        l.dist = DIST_BASE[sym] as u32;
                        if (l.num_extra != 0) {
                            act = Action{ Jump: InflateInternalState.ReadExtraBitsDistance };
                        } else {
                            act = Action{ Jump: InflateInternalState.HuffDecodeOuterLoop2 };
                        }
                    }
                }
            }

            .ReadExtraBitsDistance => {
                const rb = read_bits_val(&l, l.num_extra as u32, &in_iter, flags);
                if (!rb.ok) {
                    act = rb.action;
                } else {
                    l.dist += rb.bits as u32;
                    act = Action{ Jump: InflateInternalState.HuffDecodeOuterLoop2 };
                }
            }

            .HuffDecodeOuterLoop2 => {
                const cur_pos = out_buf.position();
                if (((l.dist as usize) > cur_pos && ((flags & TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) != 0))
                    || ((l.dist as usize) > out_buf.get_ref().len))
                {
                    act = Action{ Jump: InflateInternalState.DistanceOutOfBounds };
                } else {
                    const source_pos = (cur_pos -% (l.dist as usize)) & out_buf_size_mask;
                    const out_len = out_buf.get_ref().len;
                    const match_end_pos = cur_pos + (l.counter as usize);

                    if (match_end_pos > out_len
                        || (source_pos >= cur_pos && (source_pos - cur_pos) < (l.counter as usize)))
                    {
                        if (l.counter == 0) {
                            act = Action{ Jump: InflateInternalState.DecodeLitlen };
                        } else {
                            act = Action{ Jump: InflateInternalState.WriteLenBytesToEnd };
                        }
                    } else {
                        apply_match(
                            out_buf.get_mut(),
                            cur_pos,
                            l.dist as usize,
                            l.counter as usize,
                            out_buf_size_mask,
                        );
                        out_buf.set_position(cur_pos + (l.counter as usize));
                        act = Action{ Jump: InflateInternalState.DecodeLitlen };
                    }
                }
            }

            .WriteLenBytesToEnd => {
                if (out_buf.bytes_left() > 0) {
                    const cur_pos = out_buf.position();
                    const source_pos = (cur_pos -% (l.dist as usize)) & out_buf_size_mask;
                    const avail = out_buf.bytes_left();
                    const cnt = l.counter as usize;
                    const len = if (avail < cnt) { avail } else { cnt };

                    transfer(out_buf.get_mut(), source_pos, cur_pos, len, out_buf_size_mask);
                    out_buf.set_position(cur_pos + len);
                    l.counter -= len as u32;
                    if (l.counter == 0) {
                        act = Action{ Jump: InflateInternalState.DecodeLitlen };
                    } else {
                        act = Action{ None: {} };
                    }
                } else {
                    act = Action{ End: TINFLStatus.HasMoreOutput };
                }
            }

            .BlockDone => {
                if (r.finish != 0) {
                    * = pad_to_bytes_step(&l, &in_iter, flags);

                    const in_consumed = in_buf.len - in_iter.bytes_left();
                    const undo = undo_bytes(&l, in_consumed as u32) as usize;
                    in_iter = InputWrapper.from_slice(in_buf[(in_consumed - undo)..]);

                    const bit_mask: u64 = ((1 as u64) << (l.num_bits as u6)) - 1;
                    l.bit_buf &= bit_mask;

                    if ((flags & TINFL_FLAG_PARSE_ZLIB_HEADER) != 0) {
                        l.counter = 0;
                        act = Action{ Jump: InflateInternalState.ReadAdler32 };
                    } else {
                        act = Action{ Jump: InflateInternalState.DoneForever };
                    }
                } else {
                    if (FEATURE_BLOCK_BOUNDARY && ((flags & TINFL_FLAG_STOP_ON_BLOCK_BOUNDARY) != 0)) {
                        act = Action{ End: TINFLStatus.BlockBoundary };
                    } else {
                        act = Action{ Jump: InflateInternalState.ReadBlockHeader };
                    }
                }
            }

            .ReadAdler32 => {
                if (l.counter < 4) {
                    if (l.num_bits != 0) {
                        const rb = read_bits_val(&l, 8, &in_iter, flags);
                        if (!rb.ok) {
                            act = rb.action;
                        } else {
                            r.z_adler32 = (r.z_adler32 << 8) | (rb.bits as u32);
                            l.counter += 1;
                            act = Action{ None: {} };
                        }
                    } else {
                        if (byte := in_iter.read_byte()) {
                            r.z_adler32 = (r.z_adler32 << 8) | (byte as u32);
                            l.counter += 1;
                            act = Action{ None: {} };
                        } else {
                            act = end_of_input(flags);
                        }
                    }
                } else {
                    act = Action{ Jump: InflateInternalState.DoneForever };
                }
            }

            .DoneForever => {
                status = TINFLStatus.Done;
                running = false;
            }

            else => {
                status = TINFLStatus.Failed;
                running = false;
            }
        }

        if (running) {
            switch (act) {
                .None => {}
                .Jump(next_state) => {
                    state = next_state;
                }
                .End(res_status) => {
                    status = res_status;
                    running = false;
                }
            }
        }
    }

    let in_undo: usize = 0;
    if (status != TINFLStatus.NeedsMoreInput && status != TINFLStatus.FailedCannotMakeProgress) {
        in_undo = undo_bytes(&l, (in_buf.len - in_iter.bytes_left()) as u32) as usize;
    }

    if (FEATURE_BLOCK_BOUNDARY && status == TINFLStatus.BlockBoundary) {
        state = InflateInternalState.ReadBlockHeader;
    }

    if (status == TINFLStatus.NeedsMoreInput
        && out_buf.bytes_left() == 0
        && state != InflateInternalState.ReadAdler32)
    {
        status = TINFLStatus.HasMoreOutput;
    }

    r.state = state;
    r.bit_buf = l.bit_buf;
    r.num_bits = l.num_bits;
    r.dist = l.dist;
    r.counter = l.counter;
    r.num_extra = l.num_extra;

    const final_mask: u64 = ((1 as u64) << (r.num_bits as u6)) - 1;
    r.bit_buf &= final_mask;

    let need_adler = false;
    if ((flags & TINFL_FLAG_IGNORE_ADLER32) == 0) {
        need_adler = (flags & (TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_COMPUTE_ADLER32)) != 0;
    }

    if (need_adler && (status as i32) >= 0) {
        const out_buf_pos = out_buf.position();
        r.check_adler32 = update_adler32(r.check_adler32, out_buf.get_ref()[out_pos..out_buf_pos]);

        if (status == TINFLStatus.Done
            && ((flags & TINFL_FLAG_PARSE_ZLIB_HEADER) != 0)
            && r.check_adler32 != r.z_adler32)
        {
            status = TINFLStatus.Adler32Mismatch;
        }
    }

    return DecompressResult{
        status: status,
        bytes_in: in_buf.len - in_iter.bytes_left() - in_undo,
        bytes_out: out_buf.position() - out_pos,
    };
}
