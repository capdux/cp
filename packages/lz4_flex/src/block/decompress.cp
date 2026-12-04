// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// High-throughput LZ4 block decompression path (1:1 port of Rust `lz4_flex::block::decompress`).
///
/// Mirrors the fast wild-copy 16-byte loop (`wildCopyMatch16`), 2x-unrolled overlapping duplicate
/// loop (`duplicateOverlappingFast`), and pointer-style cursor arithmetic from `decompress.rs`.

import { sliceCopyFast, copyWithinOverlapping } from "../fastcpy.cp";
import { SliceSink } from "../sink.cp";
import {
    MINMATCH,
    DecompressError,
    DecompressResult,
    uncompressedSize,
} from "./types.cp";
import {
    ReadIntResult,
    ReadOffsetResult,
    DecompressVecResult,
    doesTokenFit,
} from "./decompress_safe.cp";

/// Compile-time feature flag mirroring Cargo `alloc`.
pub const FEATURE_ALLOC: bool = true;

/// Wild-copies `num_items` bytes in 16-byte non-overlapping steps within `buf` from `src_pos`
/// to `dst_pos`.
///
/// Requires `dst_pos - src_pos >= num_items + 15` and `buf.len - dst_pos >= num_items + 15`.
/// Mirrors `lz4_flex::block::decompress::wild_copy_from_src_16`.
pub fn wildCopyMatch16(buf: []u8, src_pos: usize, dst_pos: usize, num_items: usize) {
    let s = src_pos;
    let d = dst_pos;
    const d_end = dst_pos + num_items;
    while (d < d_end) {
        @memcpy(buf[d..(d + 16)], buf[s..(s + 16)]);
        s += 16;
        d += 16;
    }
}

/// Self-referential copy from `start_pos` to `*out_pos` in `buf` for `match_length` bytes.
///
/// Defers to 2x-unrolled `copyWithinOverlapping` if the match overlaps or if 16-byte wild copy
/// would exceed `buf.len`; otherwise uses `wildCopyMatch16`.
/// Mirrors `lz4_flex::block::decompress::duplicate`.
pub fn duplicateFast(buf: []u8, out_pos: *usize, start_pos: usize, match_length: usize) {
    const dist = out_pos.* - start_pos;
    const rem = buf.len - out_pos.*;
    if (dist < match_length + 15 || rem < match_length + 15) {
        copyWithinOverlapping(buf, start_pos, out_pos.*, match_length);
        out_pos.* += match_length;
    } else {
        wildCopyMatch16(buf, start_pos, out_pos.*, match_length);
        out_pos.* += match_length;
    }
}

/// Copies up to `match_length` bytes from `ext_dict` directly into `buf[*out_pos..]`.
///
/// Mirrors `lz4_flex::block::decompress::copy_from_dict`.
pub fn copyFromDictFast(
    buf: []u8,
    out_pos: *usize,
    ext_dict: []const u8,
    offset: usize,
    match_length: usize,
): usize {
    const dict_offset = ext_dict.len + out_pos.* - offset;
    const avail = ext_dict.len - dict_offset;
    const dict_match_length = if (match_length < avail) match_length else avail;
    if (dict_match_length > 0) {
        @memcpy(
            buf[out_pos.*..(out_pos.* + dict_match_length)],
            ext_dict[dict_offset..(dict_offset + dict_match_length)],
        );
        out_pos.* += dict_match_length;
    }
    return dict_match_length;
}

/// Reads an LZ4 variable-length integer with explicit end bound check.
///
/// Mirrors `lz4_flex::block::decompress::read_integer_ptr`.
pub fn readIntegerFast(input: []const u8, in_pos: *usize, in_end: usize): ReadIntResult {
    let n: usize = 0;
    while (true) {
        if (in_pos.* >= in_end) {
            return ReadIntResult.fail(DecompressError.expectedAnotherByte());
        }
        const extra = input[in_pos.*];
        in_pos.* += 1;
        n += @as(usize, extra);
        if (extra != 0xFF) {
            break;
        }
    }
    return ReadIntResult.ok(n);
}

/// Reads a 16-bit little-endian match offset directly at `*in_pos` (caller ensures >= 2 bytes).
///
/// Mirrors `lz4_flex::block::decompress::read_match_offset`.
pub fn readMatchOffsetFast(input: []const u8, in_pos: *usize): ReadOffsetResult {
    const lo: u16 = @as(u16, input[in_pos.*]);
    const hi: u16 = @as(u16, input[in_pos.* + 1]);
    in_pos.* += 2;
    const offset: u16 = lo | (hi << 8);
    if (offset == 0) {
        return ReadOffsetResult.fail(DecompressError.offsetZero());
    }
    return ReadOffsetResult.ok(offset);
}

/// Fast-path LZ4 block decompression loop operating directly on `output.output` slice indices.
///
/// Mirrors `lz4_flex::block::decompress::decompress_internal`.
pub fn decompressInternalFast(
    input: []const u8,
    output: *SliceSink,
    ext_dict_in: []const u8,
    use_dict: bool,
): DecompressResult {
    if (input.len == 0) {
        return DecompressResult.fail(DecompressError.expectedAnotherByte());
    }

    const ext_dict: []const u8 = if (use_dict) ext_dict_in else "";
    const out_buf = output.asMutSlice();
    const out_cap = output.capacity();
    const out_start = output.pos();
    let out_pos = out_start;

    let in_pos: usize = 0;
    const in_end = input.len;
    const safe_dist: usize = if (in_end < 19) in_end else 19;
    const in_safe = in_end - safe_dist;

    let safe_out_bytes: usize = if (out_cap > 34) (out_cap - 34) else 0;
    if (use_dict) {
        safe_out_bytes = if (safe_out_bytes > 17) (safe_out_bytes - 17) else 0;
    }

    while (true) {
        const token = input[in_pos];
        in_pos += 1;

        if (doesTokenFit(token) && in_pos <= in_safe && out_pos < safe_out_bytes) {
            const literal_length: usize = @as(usize, token >> 4);
            let match_length: usize = MINMATCH + @as(usize, token & 0x0F);

            // Wild-copy 16 bytes of literals
            @memcpy(out_buf[out_pos..(out_pos + 16)], input[in_pos..(in_pos + 16)]);
            in_pos += literal_length;
            out_pos += literal_length;

            const off_res = readMatchOffsetFast(input, &in_pos);
            if (!off_res.is_ok) {
                return DecompressResult.fail(off_res.err);
            }
            const offset: usize = @as(usize, off_res.value);

            if (offset > out_pos + ext_dict.len) {
                return DecompressResult.fail(DecompressError.offsetOutOfBounds());
            }

            if (use_dict && offset > out_pos) {
                const copied = copyFromDictFast(out_buf, &out_pos, ext_dict, offset, match_length);
                if (copied == match_length) {
                    continue;
                }
                match_length -= copied;
            }

            const start_pos = out_pos - offset;
            if (offset >= match_length) {
                // Non-overlapping match up to 18 bytes: safe wild-copy if offset >= 18
                if (offset >= 18) {
                    @memcpy(out_buf[out_pos..(out_pos + 18)], out_buf[start_pos..(start_pos + 18)]);
                } else {
                    @memcpy(
                        out_buf[out_pos..(out_pos + match_length)],
                        out_buf[start_pos..(start_pos + match_length)],
                    );
                }
                out_pos += match_length;
            } else {
                copyWithinOverlapping(out_buf, start_pos, out_pos, match_length);
                out_pos += match_length;
            }
            continue;
        }

        // Literal section
        let literal_length: usize = @as(usize, token >> 4);
        if (literal_length != 0) {
            if (literal_length == 15) {
                const ext_lit = readIntegerFast(input, &in_pos, in_end);
                if (!ext_lit.is_ok) {
                    return DecompressResult.fail(ext_lit.err);
                }
                literal_length += ext_lit.value;
            }
            if (literal_length > in_end - in_pos) {
                return DecompressResult.fail(DecompressError.literalOutOfBounds());
            }
            if (literal_length > out_cap - out_pos) {
                return DecompressResult.fail(DecompressError.outputTooSmall(
                    out_pos + literal_length,
                    out_cap,
                ));
            }
            sliceCopyFast(
                input[in_pos..(in_pos + literal_length)],
                out_buf[out_pos..(out_pos + literal_length)],
                literal_length,
            );
            out_pos += literal_length;
            in_pos += literal_length;
        }

        if (in_pos >= in_end) {
            break;
        }

        if (in_end - in_pos < 2) {
            return DecompressResult.fail(DecompressError.expectedAnotherByte());
        }
        const off_res2 = readMatchOffsetFast(input, &in_pos);
        if (!off_res2.is_ok) {
            return DecompressResult.fail(off_res2.err);
        }
        const offset2: usize = @as(usize, off_res2.value);

        let match_length2: usize = MINMATCH + @as(usize, token & 0x0F);
        if (match_length2 == MINMATCH + 15) {
            const ext_m2 = readIntegerFast(input, &in_pos, in_end);
            if (!ext_m2.is_ok) {
                return DecompressResult.fail(ext_m2.err);
            }
            match_length2 += ext_m2.value;
        }

        if (offset2 > out_pos + ext_dict.len) {
            return DecompressResult.fail(DecompressError.offsetOutOfBounds());
        }
        if (match_length2 > out_cap - out_pos) {
            return DecompressResult.fail(DecompressError.outputTooSmall(
                out_pos + match_length2,
                out_cap,
            ));
        }

        if (use_dict && offset2 > out_pos) {
            const copied2 = copyFromDictFast(out_buf, &out_pos, ext_dict, offset2, match_length2);
            if (copied2 == match_length2) {
                if (in_pos >= in_end) {
                    return DecompressResult.fail(DecompressError.expectedAnotherByte());
                }
                continue;
            }
            match_length2 -= copied2;
        }

        const start_pos2 = out_pos - offset2;
        duplicateFast(out_buf, &out_pos, start_pos2, match_length2);

        if (in_pos >= in_end) {
            return DecompressResult.fail(DecompressError.expectedAnotherByte());
        }
    }

    output.setPos(out_pos);
    return DecompressResult.ok(out_pos - out_start);
}

/// Fast-path decompression into caller-provided `output`.
///
/// Mirrors `lz4_flex::block::decompress::decompress_into`.
pub fn decompressIntoFast(input: []const u8, output: []u8): DecompressResult {
    let sink = SliceSink.init(output, 0);
    return decompressInternalFast(input, &sink, "", false);
}

/// Fast-path decompression into caller-provided `output` with an external dictionary.
///
/// Mirrors `lz4_flex::block::decompress::decompress_into_with_dict`.
pub fn decompressIntoWithDictFast(
    input: []const u8,
    output: []u8,
    ext_dict: []const u8,
): DecompressResult {
    let sink = SliceSink.init(output, 0);
    return decompressInternalFast(input, &sink, ext_dict, true);
}

/// Fast-path allocating decompression into a new `std.ArrayListUnmanaged(u8)`.
///
/// Mirrors `lz4_flex::block::decompress::decompress`.
@cfg(FEATURE_ALLOC)
pub fn decompressFast(
    allocator: std.mem.Allocator,
    input: []const u8,
    min_uncompressed_size: usize,
): DecompressVecResult {
    let decompressed: std.ArrayListUnmanaged(u8) = .empty;
    decompressed.resize(allocator, min_uncompressed_size) catch @panic("lz4_flex: out of memory");
    let sink = SliceSink.init(decompressed.items[0..min_uncompressed_size], 0);
    const res = decompressInternalFast(input, &sink, "", false);
    if (!res.is_ok) {
        decompressed.deinit(allocator);
        return DecompressVecResult.fail(res.err);
    }
    decompressed.items.len = res.value;
    return DecompressVecResult.ok(decompressed);
}

/// Fast-path allocating decompression of a size-prepended LZ4 block.
///
/// Mirrors `lz4_flex::block::decompress::decompress_size_prepended`.
@cfg(FEATURE_ALLOC)
pub fn decompressSizePrependedFast(
    allocator: std.mem.Allocator,
    input: []const u8,
): DecompressVecResult {
    const hdr = uncompressedSize(input);
    if (!hdr.is_ok) {
        return DecompressVecResult.fail(hdr.err);
    }
    return decompressFast(allocator, hdr.rest, hdr.size);
}

/// Fast-path allocating decompression with an external dictionary.
///
/// Mirrors `lz4_flex::block::decompress::decompress_with_dict`.
@cfg(FEATURE_ALLOC)
pub fn decompressWithDictFast(
    allocator: std.mem.Allocator,
    input: []const u8,
    min_uncompressed_size: usize,
    ext_dict: []const u8,
): DecompressVecResult {
    let decompressed: std.ArrayListUnmanaged(u8) = .empty;
    decompressed.resize(allocator, min_uncompressed_size) catch @panic("lz4_flex: out of memory");
    let sink = SliceSink.init(decompressed.items[0..min_uncompressed_size], 0);
    const res = decompressInternalFast(input, &sink, ext_dict, true);
    if (!res.is_ok) {
        decompressed.deinit(allocator);
        return DecompressVecResult.fail(res.err);
    }
    decompressed.items.len = res.value;
    return DecompressVecResult.ok(decompressed);
}

/// Fast-path allocating decompression of a size-prepended LZ4 block with an external dictionary.
///
/// Mirrors `lz4_flex::block::decompress::decompress_size_prepended_with_dict`.
@cfg(FEATURE_ALLOC)
pub fn decompressSizePrependedWithDictFast(
    allocator: std.mem.Allocator,
    input: []const u8,
    ext_dict: []const u8,
): DecompressVecResult {
    const hdr = uncompressedSize(input);
    if (!hdr.is_ok) {
        return DecompressVecResult.fail(hdr.err);
    }
    return decompressWithDictFast(allocator, hdr.rest, hdr.size, ext_dict);
}
