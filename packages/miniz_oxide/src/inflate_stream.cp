// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// High-level and streaming inflate decompression APIs (`decompress_to_vec*`,
/// `decompress_slice_iter_to_slice`, `ResetPolicy`, `MinReset`, `ZeroReset`, `FullReset`,
/// `InflateState`, and `inflate`).
///
/// 1:1 port of Rust `miniz_oxide` v0.8.9 (`src/inflate/mod.rs` + `src/inflate/stream.rs`).

import { Vec } from "cap:collections";
import {
    FEATURE_WITH_ALLOC,
    FEATURE_RUSTC_DEP_OF_STD,
    DataFormat,
    data_format_from_window_bits,
    MZError,
    MZFlush,
    MZResult,
    MZStatus,
    StreamResult,
} from "./shared.cp";
import {
    TINFLStatus,
    DecompressError,
    DecompressVecResult,
} from "./inflate_output_buffer.cp";
import {
    TINFL_LZ_DICT_SIZE,
    TINFL_FLAG_PARSE_ZLIB_HEADER,
    TINFL_FLAG_HAS_MORE_INPUT,
    TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF,
    TINFL_FLAG_COMPUTE_ADLER32,
    TINFL_FLAG_IGNORE_ADLER32,
    DecompressorOxide,
} from "./inflate_tables.cp";
import {
    decompress,
} from "./inflate_core.cp";

const USIZE_MAX_LIMIT: usize = ~(0 as usize);

// ============================================================================
// High-level Vec / Slice decompression APIs (`src/inflate/mod.rs`)
// ============================================================================

/// Decompress the deflate-encoded data in `input` to a `Vec<u8>`.
@cfg(FEATURE_WITH_ALLOC)
pub fn decompress_to_vec(input: []const u8): DecompressVecResult {
    return decompress_to_vec_inner(input, 0, USIZE_MAX_LIMIT);
}

/// Decompress the zlib-wrapped deflate data in `input` to a `Vec<u8>`.
@cfg(FEATURE_WITH_ALLOC)
pub fn decompress_to_vec_zlib(input: []const u8): DecompressVecResult {
    return decompress_to_vec_inner(input, TINFL_FLAG_PARSE_ZLIB_HEADER, USIZE_MAX_LIMIT);
}

/// Decompress the deflate-encoded data in `input` to a `Vec<u8>`, capped at `max_size` bytes.
@cfg(FEATURE_WITH_ALLOC)
pub fn decompress_to_vec_with_limit(input: []const u8, max_size: usize): DecompressVecResult {
    return decompress_to_vec_inner(input, 0, max_size);
}

/// Decompress the zlib-wrapped deflate data in `input` to a `Vec<u8>`, capped at `max_size` bytes.
@cfg(FEATURE_WITH_ALLOC)
pub fn decompress_to_vec_zlib_with_limit(input: []const u8, max_size: usize): DecompressVecResult {
    return decompress_to_vec_inner(input, TINFL_FLAG_PARSE_ZLIB_HEADER, max_size);
}

/// Backend of all `decompress_to_vec*` functions.
@cfg(FEATURE_WITH_ALLOC)
pub fn decompress_to_vec_inner(
    input_in: []const u8,
    base_flags: u32,
    max_output_size: usize,
): DecompressVecResult {
    const flags = base_flags | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF;
    let init_len: usize = if (input_in.len > (USIZE_MAX_LIMIT / 2)) {
        USIZE_MAX_LIMIT
    } else {
        input_in.len * 2
    };
    if (max_output_size < init_len) {
        init_len = max_output_size;
    }

    let ret = new Vec<u8>();
    ret.resize(init_len, 0);

    let decomp = DecompressorOxide.default();
    let input = input_in;
    let out_pos: usize = 0;

    while (true) {
        const res = decompress(&decomp, input, ret.asSliceMut(), out_pos, flags);
        out_pos += res.bytes_out;

        if (res.status == TINFLStatus.Done) {
            ret.truncate(out_pos);
            return DecompressVecResult{ Ok: move ret };
        } else if (res.status == TINFLStatus.HasMoreOutput) {
            if (res.bytes_in > input.len) {
                return DecompressVecResult{
                    Err: DecompressError{
                        status: TINFLStatus.HasMoreOutput,
                        output: move ret,
                    },
                };
            }
            input = input[res.bytes_in..];

            if (ret.len() >= max_output_size) {
                return DecompressVecResult{
                    Err: DecompressError{
                        status: TINFLStatus.HasMoreOutput,
                        output: move ret,
                    },
                };
            }

            let new_len: usize = if (ret.len() == 0) {
                64
            } else if (ret.len() > (USIZE_MAX_LIMIT / 2)) {
                USIZE_MAX_LIMIT
            } else {
                ret.len() * 2
            };
            if (max_output_size < new_len) {
                new_len = max_output_size;
            }
            ret.resize(new_len, 0);
        } else {
            return DecompressVecResult{
                Err: DecompressError{
                    status: res.status,
                    output: move ret,
                },
            };
        }
    }
}

/// Result union returned by `decompress_slice_iter_to_slice`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub union DecompressSliceResult {
    Ok: usize,
    Err: TINFLStatus,
}

/// Decompress one or more source slices into `out`.
///
/// Mirrors `miniz_oxide::inflate::decompress_slice_iter_to_slice`.
@cfg(!FEATURE_RUSTC_DEP_OF_STD)
pub fn decompress_slice_iter_to_slice(
    out: []u8,
    slices: []const []const u8,
    zlib_header: bool,
    ignore_adler32: bool,
): DecompressSliceResult {
    let r = DecompressorOxide.new();
    let out_pos: usize = 0;
    let idx: usize = 0;
    while (idx < slices.len) {
        const in_buf = slices[idx];
        const has_more = (idx + 1) < slices.len;
        let flags = TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF;
        if (zlib_header) {
            flags |= TINFL_FLAG_PARSE_ZLIB_HEADER;
        }
        if (ignore_adler32) {
            flags |= TINFL_FLAG_IGNORE_ADLER32;
        }
        if (has_more) {
            flags |= TINFL_FLAG_HAS_MORE_INPUT;
        }

        const res = decompress(&r, in_buf, out, out_pos, flags);
        out_pos += res.bytes_out;
        if (res.status == TINFLStatus.NeedsMoreInput) {
            idx += 1;
            continue;
        } else if (res.status == TINFLStatus.Done) {
            return DecompressSliceResult{ Ok: out_pos };
        } else {
            return DecompressSliceResult{ Err: res.status };
        }
    }
    return DecompressSliceResult{ Err: TINFLStatus.FailedCannotMakeProgress };
}

// ============================================================================
// Streaming decompression state & ResetPolicy (`src/inflate/stream.rs`)
// ============================================================================

/// Tag trait that determines the reset policy of `InflateState`.
///
/// Mirrors `miniz_oxide::inflate::stream::ResetPolicy`.
pub trait ResetPolicy {
    /// Performs reset on `state`.
    fn reset(state: *InflateState);
}

/// Resets state without performing expensive operations (e.g. zeroing the 32 KiB dictionary).
///
/// Note that not zeroing the buffer can expose prior output when dealing with untrusted input.
@[Copy, Clone, Debug]
pub struct MinReset {
    pub _marker: u8 = 0;
}

impl ResetPolicy for MinReset {
    fn reset(state: *InflateState) {
        state.decomp.init();
        state.dict_ofs = 0;
        state.dict_avail = 0;
        state.first_call = true;
        state.has_flushed = false;
        state.last_status = TINFLStatus.NeedsMoreInput;
    }
}

/// Resets state and zeroes dictionary memory, continuing to use the same data format.
@[Copy, Clone, Debug]
pub struct ZeroReset {
    pub _marker: u8 = 0;
}

impl ResetPolicy for ZeroReset {
    fn reset(state: *InflateState) {
        let mr = MinReset{ _marker: 0 };
        mr.reset(state);
        let i: usize = 0;
        while (i < TINFL_LZ_DICT_SIZE) {
            state.dict[i] = 0;
            i += 1;
        }
    }
}

/// Full reset of the state, including zeroing dictionary memory and applying a new `DataFormat`.
@[Copy, Clone, Debug]
pub struct FullReset {
    pub format: DataFormat = DataFormat.Raw;

    /// Create a `FullReset` policy targeting `fmt`.
    pub static fn new(fmt: DataFormat): FullReset {
        return FullReset{ format: fmt };
    }
}

impl ResetPolicy for FullReset {
    fn reset(state: *InflateState) {
        let zr = ZeroReset{ _marker: 0 };
        zr.reset(state);
        state.data_format = _.format;
    }
}

/// A struct that combines a `DecompressorOxide` with a 32 KiB sliding window dictionary
/// for streaming decompression.
///
/// Mirrors `miniz_oxide::inflate::stream::InflateState`.
@[Clone]
pub struct InflateState {
    /// Inner decompressor struct.
    pub decomp: DecompressorOxide = DecompressorOxide.default();
    /// Sliding window buffer of previously decompressed bytes for LZ77 matches.
    pub dict: [TINFL_LZ_DICT_SIZE]u8 = [0; TINFL_LZ_DICT_SIZE];
    /// Current read/write offset in `dict`.
    pub dict_ofs: usize = 0;
    /// Number of bytes waiting in `dict` to be flushed to the caller's output slice.
    pub dict_avail: usize = 0;

    pub first_call: bool = true;
    pub has_flushed: bool = false;

    /// Whether the input data is wrapped in a zlib header and checksum.
    pub data_format: DataFormat = DataFormat.Raw;
    pub last_status: TINFLStatus = TINFLStatus.NeedsMoreInput;

    /// Construct a default `InflateState` configured for `DataFormat.Raw`.
    pub static fn default(): InflateState {
        return InflateState{
            decomp: DecompressorOxide.default(),
            dict: [0; TINFL_LZ_DICT_SIZE],
            dict_ofs: 0,
            dict_avail: 0,
            first_call: true,
            has_flushed: false,
            data_format: DataFormat.Raw,
            last_status: TINFLStatus.NeedsMoreInput,
        };
    }

    /// Create a new `InflateState` for the given `fmt`.
    pub static fn new(fmt: DataFormat): InflateState {
        let st = InflateState.default();
        st.data_format = fmt;
        return st;
    }

    /// Create a new `InflateState` using a zlib-style `window_bits` parameter.
    /// Any positive (`> 0`) value selects `DataFormat.Zlib`; otherwise `DataFormat.Raw`.
    pub static fn new_with_window_bits(window_bits: i32): InflateState {
        return InflateState.new(data_format_from_window_bits(window_bits));
    }

    /// Access the inner `DecompressorOxide` mutably.
    pub fn decompressor(*_): *DecompressorOxide {
        return &_.decomp;
    }

    /// Return the status of the last call to `inflate` with this `InflateState`.
    pub fn get_last_status(): TINFLStatus {
        return _.last_status;
    }

    /// Reset the decompressor without re-allocating memory, using the given `fmt`.
    pub fn reset(*_, fmt: DataFormat) {
        const policy = FullReset.new(fmt);
        policy.reset(_);
    }

    /// Reset the state with `MinReset` policy (does not zero dictionary).
    pub fn reset_min(*_) {
        const policy = MinReset{ _marker: 0 };
        policy.reset(_);
    }

    /// Reset the state with `ZeroReset` policy (zeroes dictionary, preserves format).
    pub fn reset_zero(*_) {
        const policy = ZeroReset{ _marker: 0 };
        policy.reset(_);
    }
}

/// Copy buffered dictionary bytes out into `next_out[out_ofs..]`, advancing `out_ofs`.
fn push_dict_out(state: *InflateState, next_out: []u8, out_ofs: *usize): usize {
    const out_left = next_out.len - out_ofs.*;
    const n = if (state.dict_avail < out_left) { state.dict_avail } else { out_left };
    let i: usize = 0;
    while (i < n) {
        next_out[out_ofs.* + i] = state.dict[state.dict_ofs + i];
        i += 1;
    }
    out_ofs.* = out_ofs.* + n;
    state.dict_avail -= n;
    state.dict_ofs = (state.dict_ofs + n) & (TINFL_LZ_DICT_SIZE - 1);
    return n;
}

/// Inner streaming inflate loop pumping data through `state.dict`.
fn inflate_loop(
    state: *InflateState,
    input: []const u8,
    output: []u8,
    total_in: *usize,
    total_out: *usize,
    decomp_flags: u32,
    flush: MZFlush,
): MZResult {
    const orig_in_len = input.len;
    let in_ofs: usize = 0;
    let out_ofs: usize = 0;

    while (true) {
        const res = decompress(
            &state.decomp,
            input[in_ofs..],
            state.dict[0..],
            state.dict_ofs,
            decomp_flags,
        );

        const in_bytes = res.bytes_in;
        const out_bytes = res.bytes_out;
        const status = res.status;

        state.last_status = status;
        in_ofs += in_bytes;
        total_in.* = total_in.* + in_bytes;

        state.dict_avail = out_bytes;
        total_out.* = total_out.* + push_dict_out(state, output, &out_ofs);

        if (status == TINFLStatus.FailedCannotMakeProgress) {
            return MZResult{ Err: MZError.Buf };
        } else if ((status as i32) < 0) {
            return MZResult{ Err: MZError.Data };
        }

        if (status == TINFLStatus.NeedsMoreInput && orig_in_len == 0) {
            return MZResult{ Err: MZError.Buf };
        }

        if (flush == MZFlush.Finish) {
            if (status == TINFLStatus.Done) {
                if (state.dict_avail != 0) {
                    return MZResult{ Err: MZError.Buf };
                }
                return MZResult{ Ok: MZStatus.StreamEnd };
            } else if (out_ofs >= output.len) {
                return MZResult{ Err: MZError.Buf };
            }
        } else {
            const empty_buf = (in_ofs >= input.len) || (out_ofs >= output.len);
            if (status == TINFLStatus.Done || empty_buf || state.dict_avail != 0) {
                if (status == TINFLStatus.Done && state.dict_avail == 0) {
                    return MZResult{ Ok: MZStatus.StreamEnd };
                }
                return MZResult{ Ok: MZStatus.Ok };
            }
        }
    }
}

/// Try to decompress from `input` to `output` with the given `InflateState`.
///
/// Mirrors `miniz_oxide::inflate::stream::inflate`.
pub fn inflate(
    state: *InflateState,
    input: []const u8,
    output: []u8,
    flush: MZFlush,
): StreamResult {
    let bytes_consumed: usize = 0;
    let bytes_written: usize = 0;

    if (flush == MZFlush.Full) {
        return StreamResult.from_error(MZError.Stream);
    }

    let decomp_flags: u32 = if (state.data_format == DataFormat.Zlib) {
        TINFL_FLAG_COMPUTE_ADLER32
    } else {
        TINFL_FLAG_IGNORE_ADLER32
    };

    if (state.data_format == DataFormat.Zlib
        || state.data_format == DataFormat.ZLibIgnoreChecksum)
    {
        decomp_flags |= TINFL_FLAG_PARSE_ZLIB_HEADER;
    }

    const first_call = state.first_call;
    state.first_call = false;

    if (state.last_status == TINFLStatus.FailedCannotMakeProgress) {
        return StreamResult.from_error(MZError.Buf);
    }
    if ((state.last_status as i32) < 0) {
        return StreamResult.from_error(MZError.Data);
    }

    if (state.has_flushed && flush != MZFlush.Finish) {
        return StreamResult.from_error(MZError.Stream);
    }
    if (flush == MZFlush.Finish) {
        state.has_flushed = true;
    }

    if (flush == MZFlush.Finish && first_call) {
        decomp_flags |= TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF;

        const res = decompress(&state.decomp, input, output, 0, decomp_flags);
        const status = res.status;
        state.last_status = status;

        bytes_consumed += res.bytes_in;
        bytes_written += res.bytes_out;

        let ret_status = MZResult{ Ok: MZStatus.StreamEnd };
        if (status == TINFLStatus.FailedCannotMakeProgress) {
            ret_status = MZResult{ Err: MZError.Buf };
        } else if ((status as i32) < 0) {
            ret_status = MZResult{ Err: MZError.Data };
        } else if (status != TINFLStatus.Done) {
            state.last_status = TINFLStatus.Failed;
            ret_status = MZResult{ Err: MZError.Buf };
        }

        return StreamResult{
            bytes_consumed: bytes_consumed,
            bytes_written: bytes_written,
            status: ret_status,
        };
    }

    if (flush != MZFlush.Finish) {
        decomp_flags |= TINFL_FLAG_HAS_MORE_INPUT;
    }

    if (state.dict_avail != 0) {
        let out_ofs: usize = 0;
        bytes_written += push_dict_out(state, output, &out_ofs);
        const st_val = if (state.last_status == TINFLStatus.Done && state.dict_avail == 0) {
            MZStatus.StreamEnd
        } else {
            MZStatus.Ok
        };
        return StreamResult{
            bytes_consumed: bytes_consumed,
            bytes_written: bytes_written,
            status: MZResult{ Ok: st_val },
        };
    }

    const status = inflate_loop(
        state,
        input,
        output,
        &bytes_consumed,
        &bytes_written,
        decomp_flags,
        flush,
    );
    return StreamResult{
        bytes_consumed: bytes_consumed,
        bytes_written: bytes_written,
        status: status,
    };
}
