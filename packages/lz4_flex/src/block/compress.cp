// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// The LZ4 block compression algorithm (1:1 port of Rust `lz4_flex::block::compress`).
///
/// Uses fixed-size hash tables (`HashTable4KU16`, `HashTable4K`, `HashTable8K`) to find
/// duplicates with fixed memory usage and high throughput, supporting prefix mode, external
/// dictionaries (`ext_dict`), streaming stream offsets, and reusable `CompressTable` instances.

import { writeU16LE, writeU32LE } from "cap:bin";
import { SliceSink, PtrSink } from "../sink.cp";
import {
    WINDOW_SIZE,
    MFLIMIT,
    END_OFFSET,
    LZ4_MIN_LENGTH,
    MAX_DISTANCE,
    MINMATCH,
    CompressError,
    CompressResult,
} from "./types.cp";
import {
    HashTable4KU16,
    HashTable4K,
    HashTable8K,
    getBatch,
    getBatchArch,
    hash4,
    hash5,
} from "./hashtable.cp";

/// Compile-time feature flag mirroring Cargo `alloc`.
pub const FEATURE_ALLOC: bool = true;

/// Compile-time feature flag mirroring Cargo `safe-encode`.
pub const FEATURE_SAFE_ENCODE: bool = true;

/// Increase step size after `1 << INCREASE_STEPSIZE_BITSHIFT` consecutive non-matches (32 bytes).
pub const INCREASE_STEPSIZE_BITSHIFT: usize = 5;

/// Encodes the upper nibble of a token byte for a literals-only final sequence.
///
/// Mirrors `lz4_flex::block::compress::token_from_literal`.
pub fn tokenFromLiteral(lit_len: usize): u8 {
    if (lit_len < 0xF) {
        return @as(u8, @truncate(lit_len)) << 4;
    }
    return 0xF0;
}

/// Encodes a token byte combining `lit_len` (high nibble) and `duplicate_length` (low nibble).
///
/// Mirrors `lz4_flex::block::compress::token_from_literal_and_match_length`.
pub fn tokenFromLiteralAndMatchLength(lit_len: usize, duplicate_length: usize): u8 {
    let token: u8 = if (lit_len < 0xF) (@as(u8, @truncate(lit_len)) << 4) else 0xF0;
    if (duplicate_length < 0xF) {
        token |= @as(u8, @truncate(duplicate_length));
    } else {
        token |= 0x0F;
    }
    return token;
}

/// Counts trailing matching bytes between `input[cur..]` and `source[candidate..]` using
/// 8-byte word comparisons (falling back to 4/2/1-byte tail checks).
///
/// Ignores the last `END_OFFSET` bytes in `input` as those must remain literals.
/// Advances `*cur` by the number of matched bytes and returns that count.
///
/// Mirrors `lz4_flex::block::compress::count_same_bytes`.
pub fn countSameBytes(input: []const u8, cur: *usize, source: []const u8, candidate: usize): usize {
    if (input.len <= cur.* + END_OFFSET || candidate >= source.len) {
        return 0;
    }
    const max_input_match = input.len - (cur.* + END_OFFSET);
    const max_cand_match = source.len - candidate;
    const max_match = if (max_input_match < max_cand_match) max_input_match else max_cand_match;

    const start = cur.*;
    const input_end = start + max_match;
    let c_pos = candidate;

    // Compare 8-byte blocks at a time
    while (cur.* + 8 <= input_end) {
        const a: u64 = @as(u64, getBatchArch(input, cur.*));
        const b: u64 = @as(u64, getBatchArch(source, c_pos));
        const diff: u64 = a ^ b;
        if (diff == 0) {
            cur.* += 8;
            c_pos += 8;
        } else {
            const tz: usize = @as(usize, @ctz(diff)) / 8;
            cur.* += tz;
            return cur.* - start;
        }
    }

    // Compare 4-byte block
    if (cur.* + 4 <= input_end) {
        const a4: u32 = getBatch(input, cur.*);
        const b4: u32 = getBatch(source, c_pos);
        const diff4: u32 = a4 ^ b4;
        if (diff4 == 0) {
            cur.* += 4;
            c_pos += 4;
        } else {
            const tz4: usize = @as(usize, @ctz(diff4)) / 8;
            cur.* += tz4;
            return cur.* - start;
        }
    }

    // Compare 2-byte block
    if (cur.* + 2 <= input_end) {
        if (input[cur.*] == source[c_pos] && input[cur.* + 1] == source[c_pos + 1]) {
            cur.* += 2;
            c_pos += 2;
        }
    }

    // Compare remaining single byte
    if (cur.* < input_end && input[cur.*] == source[c_pos]) {
        cur.* += 1;
    }

    return cur.* - start;
}

/// Writes an LZ4 variable-length extended integer (`255, 255, ..., rem`) to `output`.
///
/// Mirrors `lz4_flex::block::compress::write_integer`.
pub fn writeInteger(output: *SliceSink, n_in: usize) {
    let n = n_in;
    while (n >= 0xFF) {
        n -= 0xFF;
        output.push(0xFF);
    }
    output.push(@as(u8, @truncate(n)));
}

/// Writes the final literal-only sequence from `input[start..]` into `output`.
///
/// Mirrors `lz4_flex::block::compress::handle_last_literals`.
pub fn handleLastLiterals(output: *SliceSink, input: []const u8, start: usize) {
    const lit_len = input.len - start;
    const token = tokenFromLiteral(lit_len);
    output.push(token);
    if (lit_len >= 0xF) {
        writeInteger(output, lit_len - 0xF);
    }
    if (lit_len > 0) {
        output.extendFromSlice(input[start..input.len]);
    }
}

/// Moves `cur` and `candidate` backwards as long as preceding bytes match and `cur > literal_start`.
///
/// Mirrors `lz4_flex::block::compress::backtrack_match`.
pub fn backtrackMatch(
    input: []const u8,
    cur: *usize,
    literal_start: usize,
    source: []const u8,
    candidate: *usize,
) {
    while (candidate.* > 0 && cur.* > literal_start && input[cur.* - 1] == source[candidate.* - 1]) {
        cur.* -= 1;
        candidate.* -= 1;
    }
}

/// Pushes a 16-bit little-endian match offset to `output`.
fn pushU16LE(output: *SliceSink, val: u16) {
    let tmp: [2]u8 = [0; 2];
    * = writeU16LE(tmp[0..2], 0, val);
    output.extendFromSlice(tmp[0..2]);
}

/// Copies `len` literal bytes from `input[input_start..]` to `output`.
fn copyLiteralsWild(output: *SliceSink, input: []const u8, input_start: usize, len: usize) {
    if (len == 0) {
        return;
    }
    output.extendFromSliceWild(input[input_start..(input_start + len)], len);
}

/// Returns the maximum output size of the compressed data for an input of `input_len` bytes.
///
/// Can be used to preallocate capacity on the output buffer before calling `compressInto`.
/// Mirrors `lz4_flex::block::compress::get_maximum_output_size`.
pub fn getMaximumOutputSize(input_len: usize): usize {
    return 16 + 4 + @as(usize, (@as(u64, input_len) * 110) / 100);
}

/// Populates a `HashTable4KU16` with entries sampled every 3 bytes from the trailing `WINDOW_SIZE`
/// bytes of `dict_data`.
fn initDictU16(dict: *HashTable4KU16, dict_data_in: []const u8): []const u8 {
    let dict_data = dict_data_in;
    if (dict_data.len > WINDOW_SIZE) {
        dict_data = dict_data[(dict_data.len - WINDOW_SIZE)..dict_data.len];
    }
    let i: usize = 0;
    while (i + 8 <= dict_data.len) {
        const h = dict.getHashAt(dict_data, i);
        dict.putAt(h, i);
        i += 3;
    }
    return dict_data;
}

/// Populates a `HashTable4K` with entries sampled every 3 bytes from the trailing `WINDOW_SIZE`
/// bytes of `dict_data`.
fn initDict4K(dict: *HashTable4K, dict_data_in: []const u8): []const u8 {
    let dict_data = dict_data_in;
    if (dict_data.len > WINDOW_SIZE) {
        dict_data = dict_data[(dict_data.len - WINDOW_SIZE)..dict_data.len];
    }
    let i: usize = 0;
    while (i + 8 <= dict_data.len) {
        const h = dict.getHashAt(dict_data, i);
        dict.putAt(h, i);
        i += 3;
    }
    return dict_data;
}

/// Populates a `HashTable8K` with entries sampled every 3 bytes from the trailing `WINDOW_SIZE`
/// bytes of `dict_data`.
fn initDict8K(dict: *HashTable8K, dict_data_in: []const u8): []const u8 {
    let dict_data = dict_data_in;
    if (dict_data.len > WINDOW_SIZE) {
        dict_data = dict_data[(dict_data.len - WINDOW_SIZE)..dict_data.len];
    }
    let i: usize = 0;
    while (i + 8 <= dict_data.len) {
        const h = dict.getHashAt(dict_data, i);
        dict.putAt(h, i);
        i += 3;
    }
    return dict_data;
}

/// Core LZ4 block compression loop using a `HashTable4KU16` (16-bit positions, inputs < 64 KiB).
///
/// Mirrors `lz4_flex::block::compress::compress_internal::<HashTable4KU16, USE_DICT, SliceSink>`.
pub fn compressInternalU16(
    input: []const u8,
    input_pos: usize,
    output: *SliceSink,
    dict: *HashTable4KU16,
    ext_dict: []const u8,
    input_stream_offset: usize,
    use_dict: bool,
): CompressResult {
    if (input_pos > input.len) {
        @panic("compressInternalU16: input_pos exceeds input.len");
    }
    if (use_dict) {
        if (ext_dict.len > WINDOW_SIZE || ext_dict.len > input_stream_offset) {
            @panic("compressInternalU16: invalid ext_dict length");
        }
    }
    if (output.capacity() - output.pos() < getMaximumOutputSize(input.len - input_pos)) {
        return CompressResult.fail(.OutputTooSmall);
    }

    const output_start_pos = output.pos();
    if (input.len - input_pos < LZ4_MIN_LENGTH) {
        handleLastLiterals(output, input, input_pos);
        return CompressResult.ok(output.pos() - output_start_pos);
    }

    const ext_dict_stream_offset = input_stream_offset - ext_dict.len;
    const end_pos_check = input.len - MFLIMIT;
    let literal_start = input_pos;
    let cur = input_pos;

    if (cur == 0 && input_stream_offset == 0) {
        const h0 = dict.getHashAt(input, 0);
        dict.putAt(h0, 0);
        cur = 1;
    }

    while (true) {
        let step_size: usize = 1;
        let candidate: usize = 0;
        let candidate_source: []const u8 = input;
        let offset: u16 = 0;
        let non_match_count: usize = @as(usize, 1) << INCREASE_STEPSIZE_BITSHIFT;
        let next_cur = cur;

        while (true) {
            step_size = non_match_count >> INCREASE_STEPSIZE_BITSHIFT;
            non_match_count += 1;

            cur = next_cur;
            next_cur += step_size;

            if (cur > end_pos_check) {
                handleLastLiterals(output, input, literal_start);
                return CompressResult.ok(output.pos() - output_start_pos);
            }

            const h = dict.getHashAt(input, cur);
            candidate = dict.getAt(h);
            dict.putAt(h, cur + input_stream_offset);

            if (input_stream_offset + cur - candidate > MAX_DISTANCE) {
                continue;
            }

            if (candidate >= input_stream_offset) {
                offset = @as(u16, @truncate(input_stream_offset + cur - candidate));
                candidate -= input_stream_offset;
                candidate_source = input;
            } else if (use_dict) {
                offset = @as(u16, @truncate(input_stream_offset + cur - candidate));
                candidate -= ext_dict_stream_offset;
                candidate_source = ext_dict;
            } else {
                continue;
            }

            const cand_bytes = getBatch(candidate_source, candidate);
            const curr_bytes = getBatch(input, cur);
            if (cand_bytes == curr_bytes) {
                break;
            }
        }

        backtrackMatch(input, &cur, literal_start, candidate_source, &candidate);

        const lit_len = cur - literal_start;
        cur += MINMATCH;
        candidate += MINMATCH;
        const duplicate_length = countSameBytes(input, &cur, candidate_source, candidate);

        const h_prev = dict.getHashAt(input, cur - 2);
        dict.putAt(h_prev, cur - 2 + input_stream_offset);

        const token = tokenFromLiteralAndMatchLength(lit_len, duplicate_length);
        output.push(token);
        if (lit_len >= 0xF) {
            writeInteger(output, lit_len - 0xF);
        }

        copyLiteralsWild(output, input, literal_start, lit_len);
        pushU16LE(output, offset);

        if (duplicate_length >= 0xF) {
            writeInteger(output, duplicate_length - 0xF);
        }
        literal_start = cur;
    }
}

/// Core LZ4 block compression loop using a `HashTable4K` (32-bit positions, arbitrary input size).
///
/// Mirrors `lz4_flex::block::compress::compress_internal::<HashTable4K, USE_DICT, SliceSink>`.
pub fn compressInternal4K(
    input: []const u8,
    input_pos: usize,
    output: *SliceSink,
    dict: *HashTable4K,
    ext_dict: []const u8,
    input_stream_offset: usize,
    use_dict: bool,
): CompressResult {
    if (input_pos > input.len) {
        @panic("compressInternal4K: input_pos exceeds input.len");
    }
    if (use_dict) {
        if (ext_dict.len > WINDOW_SIZE || ext_dict.len > input_stream_offset) {
            @panic("compressInternal4K: invalid ext_dict length");
        }
    }
    if (output.capacity() - output.pos() < getMaximumOutputSize(input.len - input_pos)) {
        return CompressResult.fail(.OutputTooSmall);
    }

    const output_start_pos = output.pos();
    if (input.len - input_pos < LZ4_MIN_LENGTH) {
        handleLastLiterals(output, input, input_pos);
        return CompressResult.ok(output.pos() - output_start_pos);
    }

    const ext_dict_stream_offset = input_stream_offset - ext_dict.len;
    const end_pos_check = input.len - MFLIMIT;
    let literal_start = input_pos;
    let cur = input_pos;

    if (cur == 0 && input_stream_offset == 0) {
        const h0 = dict.getHashAt(input, 0);
        dict.putAt(h0, 0);
        cur = 1;
    }

    while (true) {
        let step_size: usize = 1;
        let candidate: usize = 0;
        let candidate_source: []const u8 = input;
        let offset: u16 = 0;
        let non_match_count: usize = @as(usize, 1) << INCREASE_STEPSIZE_BITSHIFT;
        let next_cur = cur;

        while (true) {
            step_size = non_match_count >> INCREASE_STEPSIZE_BITSHIFT;
            non_match_count += 1;

            cur = next_cur;
            next_cur += step_size;

            if (cur > end_pos_check) {
                handleLastLiterals(output, input, literal_start);
                return CompressResult.ok(output.pos() - output_start_pos);
            }

            const h = dict.getHashAt(input, cur);
            candidate = dict.getAt(h);
            dict.putAt(h, cur + input_stream_offset);

            if (input_stream_offset + cur - candidate > MAX_DISTANCE) {
                continue;
            }

            if (candidate >= input_stream_offset) {
                offset = @as(u16, @truncate(input_stream_offset + cur - candidate));
                candidate -= input_stream_offset;
                candidate_source = input;
            } else if (use_dict) {
                offset = @as(u16, @truncate(input_stream_offset + cur - candidate));
                candidate -= ext_dict_stream_offset;
                candidate_source = ext_dict;
            } else {
                continue;
            }

            const cand_bytes = getBatch(candidate_source, candidate);
            const curr_bytes = getBatch(input, cur);
            if (cand_bytes == curr_bytes) {
                break;
            }
        }

        backtrackMatch(input, &cur, literal_start, candidate_source, &candidate);

        const lit_len = cur - literal_start;
        cur += MINMATCH;
        candidate += MINMATCH;
        const duplicate_length = countSameBytes(input, &cur, candidate_source, candidate);

        const h_prev = dict.getHashAt(input, cur - 2);
        dict.putAt(h_prev, cur - 2 + input_stream_offset);

        const token = tokenFromLiteralAndMatchLength(lit_len, duplicate_length);
        output.push(token);
        if (lit_len >= 0xF) {
            writeInteger(output, lit_len - 0xF);
        }

        copyLiteralsWild(output, input, literal_start, lit_len);
        pushU16LE(output, offset);

        if (duplicate_length >= 0xF) {
            writeInteger(output, duplicate_length - 0xF);
        }
        literal_start = cur;
    }
}

/// Core LZ4 block compression loop using a `HashTable8K` (32-bit positions, 8K buckets).
///
/// Mirrors `lz4_flex::block::compress::compress_internal::<HashTable8K, USE_DICT, SliceSink>`.
pub fn compressInternal8K(
    input: []const u8,
    input_pos: usize,
    output: *SliceSink,
    dict: *HashTable8K,
    ext_dict: []const u8,
    input_stream_offset: usize,
    use_dict: bool,
): CompressResult {
    if (input_pos > input.len) {
        @panic("compressInternal8K: input_pos exceeds input.len");
    }
    if (use_dict) {
        if (ext_dict.len > WINDOW_SIZE || ext_dict.len > input_stream_offset) {
            @panic("compressInternal8K: invalid ext_dict length");
        }
    }
    if (output.capacity() - output.pos() < getMaximumOutputSize(input.len - input_pos)) {
        return CompressResult.fail(.OutputTooSmall);
    }

    const output_start_pos = output.pos();
    if (input.len - input_pos < LZ4_MIN_LENGTH) {
        handleLastLiterals(output, input, input_pos);
        return CompressResult.ok(output.pos() - output_start_pos);
    }

    const ext_dict_stream_offset = input_stream_offset - ext_dict.len;
    const end_pos_check = input.len - MFLIMIT;
    let literal_start = input_pos;
    let cur = input_pos;

    if (cur == 0 && input_stream_offset == 0) {
        const h0 = dict.getHashAt(input, 0);
        dict.putAt(h0, 0);
        cur = 1;
    }

    while (true) {
        let step_size: usize = 1;
        let candidate: usize = 0;
        let candidate_source: []const u8 = input;
        let offset: u16 = 0;
        let non_match_count: usize = @as(usize, 1) << INCREASE_STEPSIZE_BITSHIFT;
        let next_cur = cur;

        while (true) {
            step_size = non_match_count >> INCREASE_STEPSIZE_BITSHIFT;
            non_match_count += 1;

            cur = next_cur;
            next_cur += step_size;

            if (cur > end_pos_check) {
                handleLastLiterals(output, input, literal_start);
                return CompressResult.ok(output.pos() - output_start_pos);
            }

            const h = dict.getHashAt(input, cur);
            candidate = dict.getAt(h);
            dict.putAt(h, cur + input_stream_offset);

            if (input_stream_offset + cur - candidate > MAX_DISTANCE) {
                continue;
            }

            if (candidate >= input_stream_offset) {
                offset = @as(u16, @truncate(input_stream_offset + cur - candidate));
                candidate -= input_stream_offset;
                candidate_source = input;
            } else if (use_dict) {
                offset = @as(u16, @truncate(input_stream_offset + cur - candidate));
                candidate -= ext_dict_stream_offset;
                candidate_source = ext_dict;
            } else {
                continue;
            }

            const cand_bytes = getBatch(candidate_source, candidate);
            const curr_bytes = getBatch(input, cur);
            if (cand_bytes == curr_bytes) {
                break;
            }
        }

        backtrackMatch(input, &cur, literal_start, candidate_source, &candidate);

        const lit_len = cur - literal_start;
        cur += MINMATCH;
        candidate += MINMATCH;
        const duplicate_length = countSameBytes(input, &cur, candidate_source, candidate);

        const h_prev = dict.getHashAt(input, cur - 2);
        dict.putAt(h_prev, cur - 2 + input_stream_offset);

        const token = tokenFromLiteralAndMatchLength(lit_len, duplicate_length);
        output.push(token);
        if (lit_len >= 0xF) {
            writeInteger(output, lit_len - 0xF);
        }

        copyLiteralsWild(output, input, literal_start, lit_len);
        pushU16LE(output, offset);

        if (duplicate_length >= 0xF) {
            writeInteger(output, duplicate_length - 0xF);
        }
        literal_start = cur;
    }
}

/// Compresses all bytes of `input` into `output` sink, automatically selecting `HashTable4KU16`
/// or `HashTable4K` based on `dict_data.len + input.len`.
///
/// Mirrors `lz4_flex::block::compress::compress_into_sink_with_dict`.
pub fn compressIntoSinkWithDict(
    input: []const u8,
    output: *SliceSink,
    dict_data: []const u8,
    use_dict: bool,
): CompressResult {
    if (use_dict && dict_data.len < MINMATCH) {
        return compressIntoSinkWithDict(input, output, "", false);
    }

    if (dict_data.len + input.len < 65535) {
        let dict = HashTable4KU16.init();
        const trimmed = if (use_dict) initDictU16(&dict, dict_data) else "";
        return compressInternalU16(input, 0, output, &dict, trimmed, trimmed.len, use_dict);
    } else {
        let dict = HashTable4K.init();
        const trimmed = if (use_dict) initDict4K(&dict, dict_data) else "";
        return compressInternal4K(input, 0, output, &dict, trimmed, trimmed.len, use_dict);
    }
}

/// Compresses all bytes of `input` into preallocated `output`.
///
/// `output` should be preallocated with a size of at least `getMaximumOutputSize(input.len)`.
/// Returns the number of compressed bytes written into `output`, or `CompressError.OutputTooSmall`.
///
/// Mirrors `lz4_flex::block::compress::compress_into`.
pub fn compressInto(input: []const u8, output: []u8): CompressResult {
    let sink = SliceSink.init(output, 0);
    return compressIntoSinkWithDict(input, &sink, "", false);
}

/// Compresses all bytes of `input` into preallocated `output` using an external dictionary `dict_data`.
///
/// Mirrors `lz4_flex::block::compress::compress_into_with_dict`.
pub fn compressIntoWithDict(input: []const u8, output: []u8, dict_data: []const u8): CompressResult {
    let sink = SliceSink.init(output, 0);
    return compressIntoSinkWithDict(input, &sink, dict_data, true);
}

/// Internal helper that allocates a `std.ArrayListUnmanaged(u8)` buffer, optionally prepends the
/// 4-byte little-endian uncompressed length, and compresses `input` into it.
@cfg(FEATURE_ALLOC)
fn compressIntoVecWithDict(
    allocator: std.mem.Allocator,
    input: []const u8,
    prepend_size: bool,
    dict_data: []const u8,
    use_dict: bool,
): std.ArrayListUnmanaged(u8) {
    if (use_dict && dict_data.len < MINMATCH) {
        return compressIntoVecWithDict(allocator, input, prepend_size, "", false);
    }
    const prefix_bytes: usize = if (prepend_size) 4 else 0;
    const max_size = getMaximumOutputSize(input.len) + prefix_bytes;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    out.resize(allocator, max_size) catch @panic("lz4_flex: out of memory");

    let sink = if (prepend_size) {
        * = writeU32LE(out.items[0..4], 0, @as(u32, @truncate(input.len)));
        SliceSink.init(out.items[4..max_size], 0)
    } else {
        SliceSink.init(out.items[0..max_size], 0)
    };

    const res = compressIntoSinkWithDict(input, &sink, dict_data, use_dict);
    const comp_len = res.unwrap();
    out.items.len = prefix_bytes + comp_len;
    return out;
}

/// Compresses all bytes of `input` into a newly allocated byte list.
///
/// Caller owns the returned `std.ArrayListUnmanaged(u8)` and must call `.deinit(allocator)`.
/// Mirrors `lz4_flex::block::compress::compress`.
@cfg(FEATURE_ALLOC)
pub fn compress(allocator: std.mem.Allocator, input: []const u8): std.ArrayListUnmanaged(u8) {
    return compressIntoVecWithDict(allocator, input, false, "", false);
}

/// Compresses all bytes of `input` with a 4-byte little-endian uncompressed size prefix.
///
/// Can be used in conjunction with `decompressSizePrepended`.
/// Mirrors `lz4_flex::block::compress::compress_prepend_size`.
@cfg(FEATURE_ALLOC)
pub fn compressPrependSize(allocator: std.mem.Allocator, input: []const u8): std.ArrayListUnmanaged(u8) {
    return compressIntoVecWithDict(allocator, input, true, "", false);
}

/// Compresses all bytes of `input` using an external dictionary `ext_dict`.
///
/// Mirrors `lz4_flex::block::compress::compress_with_dict`.
@cfg(FEATURE_ALLOC)
pub fn compressWithDict(
    allocator: std.mem.Allocator,
    input: []const u8,
    ext_dict: []const u8,
): std.ArrayListUnmanaged(u8) {
    return compressIntoVecWithDict(allocator, input, false, ext_dict, true);
}

/// Compresses all bytes of `input` with an external dictionary and prepends the 4-byte
/// little-endian uncompressed size.
///
/// Can be used in conjunction with `decompressSizePrependedWithDict`.
/// Mirrors `lz4_flex::block::compress::compress_prepend_size_with_dict`.
@cfg(FEATURE_ALLOC)
pub fn compressPrependSizeWithDict(
    allocator: std.mem.Allocator,
    input: []const u8,
    ext_dict: []const u8,
): std.ArrayListUnmanaged(u8) {
    return compressIntoVecWithDict(allocator, input, true, ext_dict, true);
}

/// Variant tag for `CompressTable`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CompressTableKind {
    /// 16-bit hash table (`HashTable4KU16`), suitable for inputs `< 65535` bytes.
    Small,
    /// 32-bit hash table (`HashTable4K`), suitable for any input size.
    Large,
}

/// A reusable compression table that avoids re-allocating the internal hash table on every call.
///
/// Useful when compressing many inputs in a loop. Create one table and pass it to
/// `compressIntoWithTable` repeatedly.
///
/// Mirrors `lz4_flex::block::compress::CompressTable`.
@[Debug]
pub struct CompressTable {
    /// Active table kind (`Small` or `Large`).
    pub kind: CompressTableKind,
    /// Small 16-bit table storage.
    pub small_table: HashTable4KU16,
    /// Large 32-bit table storage.
    pub large_table: HashTable4K,

    /// Creates a default `CompressTable` (`Small` variant).
    pub static fn default(): CompressTable {
        return CompressTable.small();
    }

    /// Creates a small table (16-bit entries, suitable for inputs < 65535 bytes).
    pub static fn small(): CompressTable {
        return CompressTable{
            kind: .Small,
            small_table: HashTable4KU16.init(),
            large_table: HashTable4K.init(),
        };
    }

    /// Creates a large table (32-bit entries, works for any input size).
    pub static fn large(): CompressTable {
        return CompressTable{
            kind: .Large,
            small_table: HashTable4KU16.init(),
            large_table: HashTable4K.init(),
        };
    }

    /// Clears the active hash table entries to zero.
    pub fn clear(*_) {
        match (_.kind) {
            .Small => _.small_table.clear(),
            .Large => _.large_table.clear(),
        }
    }
}

/// Compresses all bytes of `input` into `output`, reusing a `CompressTable` to avoid
/// re-allocating the internal hash table.
///
/// If a `Small` table is passed with `input.len >= 65535`, the table is transparently upgraded
/// to `Large`.
///
/// Mirrors `lz4_flex::block::compress::compress_into_with_table`.
pub fn compressIntoWithTable(
    input: []const u8,
    output: []u8,
    table: *CompressTable,
): CompressResult {
    if (input.len >= 65535 && table.kind == .Small) {
        table.kind = .Large;
    }

    let sink = SliceSink.init(output, 0);
    match (table.kind) {
        .Small => {
            table.small_table.clear();
            return compressInternalU16(input, 0, &sink, &table.small_table, "", 0, false);
        }
        .Large => {
            table.large_table.clear();
            return compressInternal4K(input, 0, &sink, &table.large_table, "", 0, false);
        }
    }
}
