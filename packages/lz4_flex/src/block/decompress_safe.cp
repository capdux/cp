// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// Safe LZ4 block decompression algorithm (1:1 port of Rust `lz4_flex::block::decompress_safe`).
///
/// Implements full bounds-checked LZ4 raw block decoding with hot-loop optimization,
/// external dictionary support (`ext_dict`), RLE offset == 1 fill fast path, overlapping match
/// copy, and size-prepended helpers.

import { readU16LE } from "cap:bin";
import { SliceSink } from "../sink.cp";
import {
    MINMATCH,
    DecompressError,
    DecompressResult,
    uncompressedSize,
} from "./types.cp";

/// Compile-time feature flag mirroring Cargo `alloc`.
pub const FEATURE_ALLOC: bool = true;

/// Compile-time feature flag mirroring Cargo `safe-decode`.
pub const FEATURE_SAFE_DECODE: bool = true;

/// Mask checking whether the match length nibble in a token byte is saturated (`15`).
pub const FIT_TOKEN_MASK_LITERAL: u8 = 0b00001111;

/// Mask checking whether the literal length nibble in a token byte is saturated (`15`).
pub const FIT_TOKEN_MASK_MATCH: u8 = 0b11110000;

/// Result of reading a variable-length LZ4 integer from the input stream.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadIntResult {
    /// True if reading succeeded.
    pub is_ok: bool,
    /// Decoded integer sum when `is_ok == true`.
    pub value: usize = 0,
    /// Error when `is_ok == false`.
    pub err: DecompressError = DecompressError.expectedAnotherByte(),

    /// Creates a successful `ReadIntResult`.
    pub static fn ok(v: usize): ReadIntResult {
        return ReadIntResult{ is_ok: true, value: v };
    }

    /// Creates a failed `ReadIntResult`.
    pub static fn fail(e: DecompressError): ReadIntResult {
        return ReadIntResult{ is_ok: false, err: e };
    }
}

/// Result of reading a 16-bit little-endian match offset from the input stream.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadOffsetResult {
    /// True if reading succeeded and offset != 0.
    pub is_ok: bool,
    /// Decoded non-zero 16-bit offset when `is_ok == true`.
    pub value: u16 = 0,
    /// Error when `is_ok == false`.
    pub err: DecompressError = DecompressError.expectedAnotherByte(),

    /// Creates a successful `ReadOffsetResult`.
    pub static fn ok(v: u16): ReadOffsetResult {
        return ReadOffsetResult{ is_ok: true, value: v };
    }

    /// Creates a failed `ReadOffsetResult`.
    pub static fn fail(e: DecompressError): ReadOffsetResult {
        return ReadOffsetResult{ is_ok: false, err: e };
    }
}

/// Reads an LZ4 variable-length extended integer from `input` starting at `*input_pos`.
///
/// Repeatedly reads bytes and adds them to the sum until a byte `< 255` is encountered.
/// Mirrors `lz4_flex::block::decompress_safe::read_integer`.
pub fn readInteger(input: []const u8, input_pos: *usize): ReadIntResult {
    let n: usize = 0;
    while (true) {
        if (input_pos.* >= input.len) {
            return ReadIntResult.fail(DecompressError.expectedAnotherByte());
        }
        const extra = input[input_pos.*];
        input_pos.* += 1;
        n += @as(usize, extra);
        if (extra != 0xFF) {
            break;
        }
    }
    return ReadIntResult.ok(n);
}

/// Reads the 16-bit little-endian match offset from `input` at `*input_pos`.
///
/// Returns `DecompressError.OffsetZero` if the decoded offset is `0`.
/// Mirrors `lz4_flex::block::decompress_safe::read_match_offset`.
pub fn readMatchOffset(input: []const u8, input_pos: *usize): ReadOffsetResult {
    const off_opt = readU16LE(input, input_pos.*);
    if (off_opt == null) {
        return ReadOffsetResult.fail(DecompressError.expectedAnotherByte());
    }
    input_pos.* += 2;
    const offset = off_opt.?;
    if (offset == 0) {
        return ReadOffsetResult.fail(DecompressError.offsetZero());
    }
    return ReadOffsetResult.ok(offset);
}

/// Returns `true` if both the literal length (upper 4 bits) and match length (lower 4 bits)
/// of `token` are strictly less than `15` (so no extended length bytes follow).
///
/// Mirrors `lz4_flex::block::decompress_safe::does_token_fit`.
pub fn doesTokenFit(token: u8): bool {
    return !((token & FIT_TOKEN_MASK_LITERAL) == FIT_TOKEN_MASK_LITERAL ||
        (token & FIT_TOKEN_MASK_MATCH) == FIT_TOKEN_MASK_MATCH);
}

/// Copies up to `match_length` bytes from `ext_dict` when `offset > output.pos()`.
///
/// Returns the number of bytes actually copied from `ext_dict` (which may be less than
/// `match_length` when a match crosses from `ext_dict` into `output`).
/// Mirrors `lz4_flex::block::decompress_safe::copy_from_dict`.
pub fn copyFromDict(
    output: *SliceSink,
    ext_dict: []const u8,
    offset: usize,
    match_length: usize,
): DecompressResult {
    const dist_into_dict = offset - output.pos();
    if (dist_into_dict > ext_dict.len) {
        return DecompressResult.fail(DecompressError.offsetOutOfBounds());
    }
    const dict_offset = ext_dict.len - dist_into_dict;
    const avail = ext_dict.len - dict_offset;
    const dict_match_length = if (match_length < avail) match_length else avail;
    if (dict_match_length > 0) {
        output.extendFromSlice(ext_dict[dict_offset..(dict_offset + dict_match_length)]);
    }
    return DecompressResult.ok(dict_match_length);
}

/// Self-referential overlapping copy when `match_length > offset`.
///
/// Uses `extendWithFill` fast path when `offset == 1` (single-byte RLE), otherwise
/// `extendFromWithinOverlapping`.
/// Mirrors `lz4_flex::block::decompress_safe::duplicate_overlapping_slice`.
pub fn duplicateOverlappingSlice(
    sink: *SliceSink,
    offset: usize,
    match_length: usize,
): DecompressResult {
    if (offset > sink.pos()) {
        return DecompressResult.fail(DecompressError.offsetOutOfBounds());
    }
    const start = sink.pos() - offset;
    if (offset == 1) {
        const val = sink.byteAt(start);
        sink.extendWithFill(val, match_length);
    } else {
        sink.extendFromWithinOverlapping(start, match_length);
    }
    return DecompressResult.ok(match_length);
}

/// Extends `output` by copying `match_length` bytes from `output.pos() - offset`.
///
/// Mirrors `lz4_flex::block::decompress_safe::duplicate_slice`.
pub fn duplicateSlice(
    output: *SliceSink,
    offset: usize,
    match_length: usize,
): DecompressResult {
    if (match_length > offset) {
        return duplicateOverlappingSlice(output, offset, match_length);
    }
    if (offset > output.pos()) {
        return DecompressResult.fail(DecompressError.offsetOutOfBounds());
    }
    const start = output.pos() - offset;
    if (match_length <= 32 && output.pos() + 32 <= output.capacity()) {
        output.extendFromWithin(start, 32, match_length);
    } else if (match_length <= 64 && output.pos() + 64 <= output.capacity()) {
        output.extendFromWithin(start, 64, match_length);
    } else {
        output.extendFromWithin(start, match_length, match_length);
    }
    return DecompressResult.ok(match_length);
}

/// Core safe LZ4 block decompression loop writing into `output` (`SliceSink`).
///
/// Supports optional external dictionary lookback (`use_dict = true`).
/// Returns the number of bytes written (decompressed) into `output`.
///
/// Mirrors `lz4_flex::block::decompress_safe::decompress_internal`.
pub fn decompressInternal(
    input: []const u8,
    output: *SliceSink,
    ext_dict: []const u8,
    use_dict: bool,
): DecompressResult {
    let input_pos: usize = 0;
    const initial_output_pos = output.pos();

    const safe_input_pos: usize = if (input.len > 18) (input.len - 18) else 0;
    let safe_output_pos: usize = if (output.capacity() > 34) (output.capacity() - 34) else 0;
    if (use_dict) {
        safe_output_pos = if (safe_output_pos > 17) (safe_output_pos - 17) else 0;
    }

    while (true) {
        if (input_pos >= input.len) {
            return DecompressResult.fail(DecompressError.expectedAnotherByte());
        }
        const token = input[input_pos];
        input_pos += 1;

        // Hot-loop: both literal_length < 15 and match_length < 19, and we are at a safe distance
        // from both input and output ends.
        if (doesTokenFit(token) && input_pos <= safe_input_pos && output.pos() < safe_output_pos) {
            const literal_length: usize = @as(usize, token >> 4);
            const lit_window = input[input_pos..(input_pos + 16)];

            // Wild-copy 16 bytes, advance by exact literal_length
            output.extendFromSliceWild(lit_window, literal_length);
            input_pos += literal_length;

            let tmp_off_pos = input_pos;
            const off_res = readMatchOffset(input, &tmp_off_pos);
            if (!off_res.is_ok) {
                return DecompressResult.fail(off_res.err);
            }
            const offset: usize = @as(usize, off_res.value);
            input_pos = tmp_off_pos;

            let match_length: usize = MINMATCH + @as(usize, token & 0x0F);

            if (use_dict && offset > output.pos()) {
                const dict_res = copyFromDict(output, ext_dict, offset, match_length);
                if (!dict_res.is_ok) {
                    return dict_res;
                }
                const copied = dict_res.value;
                if (copied == match_length) {
                    continue;
                }
                match_length -= copied;
            }

            if (offset > output.pos()) {
                return DecompressResult.fail(DecompressError.offsetOutOfBounds());
            }
            const start = output.pos() - offset;
            if (offset >= match_length) {
                output.extendFromWithin(start, 18, match_length);
            } else {
                output.extendFromWithinOverlapping(start, match_length);
            }
            continue;
        }

        // Literal section
        let literal_length: usize = @as(usize, token >> 4);
        if (literal_length != 0) {
            if (literal_length == 15) {
                const ext_res = readInteger(input, &input_pos);
                if (!ext_res.is_ok) {
                    return DecompressResult.fail(ext_res.err);
                }
                literal_length += ext_res.value;
            }

            if (literal_length > input.len - input_pos) {
                return DecompressResult.fail(DecompressError.literalOutOfBounds());
            }
            if (literal_length > output.capacity() - output.pos()) {
                return DecompressResult.fail(DecompressError.outputTooSmall(
                    output.pos() + literal_length,
                    output.capacity(),
                ));
            }
            output.extendFromSlice(input[input_pos..(input_pos + literal_length)]);
            input_pos += literal_length;
        }

        // End of block reached after final literals
        if (input_pos >= input.len) {
            break;
        }

        const off_res2 = readMatchOffset(input, &input_pos);
        if (!off_res2.is_ok) {
            return DecompressResult.fail(off_res2.err);
        }
        const offset2: usize = @as(usize, off_res2.value);

        let match_length2: usize = MINMATCH + @as(usize, token & 0x0F);
        if (match_length2 == MINMATCH + 15) {
            const ext_m = readInteger(input, &input_pos);
            if (!ext_m.is_ok) {
                return DecompressResult.fail(ext_m.err);
            }
            match_length2 += ext_m.value;
        }

        if (output.pos() + match_length2 > output.capacity()) {
            return DecompressResult.fail(DecompressError.outputTooSmall(
                output.pos() + match_length2,
                output.capacity(),
            ));
        }

        if (use_dict && offset2 > output.pos()) {
            const dict_res2 = copyFromDict(output, ext_dict, offset2, match_length2);
            if (!dict_res2.is_ok) {
                return dict_res2;
            }
            const copied2 = dict_res2.value;
            if (copied2 == match_length2) {
                continue;
            }
            match_length2 -= copied2;
        }

        const dup_res = duplicateSlice(output, offset2, match_length2);
        if (!dup_res.is_ok) {
            return dup_res;
        }
    }

    return DecompressResult.ok(output.pos() - initial_output_pos);
}

/// Decompresses all bytes of `input` into caller-provided `output`.
///
/// `output` should be preallocated with a size >= the uncompressed data length.
/// Mirrors `lz4_flex::block::decompress_safe::decompress_into`.
pub fn decompressInto(input: []const u8, output: []u8): DecompressResult {
    let sink = SliceSink.init(output, 0);
    return decompressInternal(input, &sink, "", false);
}

/// Decompresses all bytes of `input` into caller-provided `output` with an external dictionary.
///
/// Mirrors `lz4_flex::block::decompress_safe::decompress_into_with_dict`.
pub fn decompressIntoWithDict(
    input: []const u8,
    output: []u8,
    ext_dict: []const u8,
): DecompressResult {
    let sink = SliceSink.init(output, 0);
    return decompressInternal(input, &sink, ext_dict, true);
}

/// Owned decompression result returning a `std.ArrayListUnmanaged(u8)` or `DecompressError`.
@cfg(FEATURE_ALLOC)
@[Debug]
pub struct DecompressVecResult {
    /// True if decompression succeeded.
    pub is_ok: bool,
    /// Decompressed byte list when `is_ok == true`.
    pub data: std.ArrayListUnmanaged(u8) = .empty,
    /// Error detail when `is_ok == false`.
    pub err: DecompressError = DecompressError.expectedAnotherByte(),

    /// Creates a successful `DecompressVecResult`.
    pub static fn ok(data: std.ArrayListUnmanaged(u8)): DecompressVecResult {
        return DecompressVecResult{ is_ok: true, data: data };
    }

    /// Creates a failed `DecompressVecResult`.
    pub static fn fail(e: DecompressError): DecompressVecResult {
        return DecompressVecResult{ is_ok: false, err: e };
    }
}

/// Decompresses all bytes of `input` into a newly allocated byte list.
///
/// `min_uncompressed_size` must be equal to or larger than the uncompressed size.
/// Mirrors `lz4_flex::block::decompress_safe::decompress`.
@cfg(FEATURE_ALLOC)
pub fn decompress(
    allocator: std.mem.Allocator,
    input: []const u8,
    min_uncompressed_size: usize,
): DecompressVecResult {
    let decompressed: std.ArrayListUnmanaged(u8) = .empty;
    decompressed.resize(allocator, min_uncompressed_size) catch @panic("lz4_flex: out of memory");
    if (min_uncompressed_size > 0) {
        @memset(decompressed.items[0..min_uncompressed_size], 0);
    }
    let sink = SliceSink.init(decompressed.items[0..min_uncompressed_size], 0);
    const res = decompressInternal(input, &sink, "", false);
    if (!res.is_ok) {
        decompressed.deinit(allocator);
        return DecompressVecResult.fail(res.err);
    }
    decompressed.items.len = res.value;
    return DecompressVecResult.ok(decompressed);
}

/// Decompresses a size-prepended LZ4 block into a newly allocated byte list.
///
/// The first 4 bytes are read as a little-endian `u32` uncompressed size.
/// Can be used in conjunction with `compressPrependSize`.
/// Mirrors `lz4_flex::block::decompress_safe::decompress_size_prepended`.
@cfg(FEATURE_ALLOC)
pub fn decompressSizePrepended(
    allocator: std.mem.Allocator,
    input: []const u8,
): DecompressVecResult {
    const hdr = uncompressedSize(input);
    if (!hdr.is_ok) {
        return DecompressVecResult.fail(hdr.err);
    }
    return decompress(allocator, hdr.rest, hdr.size);
}

/// Decompresses all bytes of `input` into a newly allocated byte list using an external dictionary.
///
/// Mirrors `lz4_flex::block::decompress_safe::decompress_with_dict`.
@cfg(FEATURE_ALLOC)
pub fn decompressWithDict(
    allocator: std.mem.Allocator,
    input: []const u8,
    min_uncompressed_size: usize,
    ext_dict: []const u8,
): DecompressVecResult {
    let decompressed: std.ArrayListUnmanaged(u8) = .empty;
    decompressed.resize(allocator, min_uncompressed_size) catch @panic("lz4_flex: out of memory");
    if (min_uncompressed_size > 0) {
        @memset(decompressed.items[0..min_uncompressed_size], 0);
    }
    let sink = SliceSink.init(decompressed.items[0..min_uncompressed_size], 0);
    const res = decompressInternal(input, &sink, ext_dict, true);
    if (!res.is_ok) {
        decompressed.deinit(allocator);
        return DecompressVecResult.fail(res.err);
    }
    decompressed.items.len = res.value;
    return DecompressVecResult.ok(decompressed);
}

/// Decompresses a size-prepended LZ4 block into a newly allocated byte list using `ext_dict`.
///
/// Can be used in conjunction with `compressPrependSizeWithDict`.
/// Mirrors `lz4_flex::block::decompress_safe::decompress_size_prepended_with_dict`.
@cfg(FEATURE_ALLOC)
pub fn decompressSizePrependedWithDict(
    allocator: std.mem.Allocator,
    input: []const u8,
    ext_dict: []const u8,
): DecompressVecResult {
    const hdr = uncompressedSize(input);
    if (!hdr.is_ok) {
        return DecompressVecResult.fail(hdr.err);
    }
    return decompressWithDict(allocator, hdr.rest, hdr.size, ext_dict);
}
