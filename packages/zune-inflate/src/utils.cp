// Low-level inflate utilities: decode table entry encoding, LZ77 copy helpers,
// bit-counting, and slice fill/copy primitives.
// 1:1 port of `zune-inflate/src/utils.rs`.

import { Vec } from "cap:collections";

/// Increment by which the output buffer grows when resizing (4 KiB).
pub const RESIZE_BY: usize = 4096;

/// Combines the static part `decode_results[sym]` with the dynamic codeword
/// length `len` (remaining bits for main table or subtable entries).
///
/// Mirrors `zune_inflate::utils::make_decode_table_entry`.
pub fn makeDecodeTableEntry(decode_results: []const u32, sym: usize, len: u32): u32 {
    return decode_results[sym] + (len << 8) + len;
}

/// Returns the minimum of two `usize` values.
pub fn minUsize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}

/// Saturating subtraction for `usize`.
pub fn saturatingSub(a: usize, b: usize): usize {
    return if (a > b) a - b else 0;
}

/// Counts leading zero bits in a 64-bit unsigned integer (`usize::leading_zeros`).
pub fn leadingZerosU64(x: u64): u32 {
    if (x == 0) return 64;
    let n: u32 = 0;
    let v: u64 = x;
    if ((v & 0xFFFFFFFF00000000) == 0) { n += 32; v = v << 32; }
    if ((v & 0xFFFF000000000000) == 0) { n += 16; v = v << 16; }
    if ((v & 0xFF00000000000000) == 0) { n += 8; v = v << 8; }
    if ((v & 0xF000000000000000) == 0) { n += 4; v = v << 4; }
    if ((v & 0xC000000000000000) == 0) { n += 2; v = v << 2; }
    if ((v & 0x8000000000000000) == 0) { n += 1; }
    return n;
}

/// Copies `count` bytes within `dest` from `src_offset` to `dest_offset`.
/// Handles overlapping LZ77 matches byte-by-byte when `src_offset < dest_offset < src_offset + count`.
pub fn copyWithinU8(dest: []u8, src_offset: usize, dest_offset: usize, count: usize) {
    let i: usize = 0;
    while (i < count) {
        dest[dest_offset + i] = dest[src_offset + i];
        i += 1;
    }
}

/// Fixed 16-byte copy within `dest` from `src_offset` to `dest_offset`.
/// Mirrors `zune_inflate::utils::fixed_copy_within::<16>`.
pub fn fixedCopyWithin16(dest: []u8, src_offset: usize, dest_offset: usize) {
    if (dest_offset >= src_offset && dest_offset < src_offset + 16) {
        // Overlapping region: copy sequentially so RLE patterns propagate accurately.
        let i: usize = 0;
        while (i < 16) {
            dest[dest_offset + i] = dest[src_offset + i];
            i += 1;
        }
    } else {
        let i: usize = 0;
        while (i < 16) {
            dest[dest_offset + i] = dest[src_offset + i];
            i += 1;
        }
    }
}

/// Copies an overlapping LZ77 repeat match of `length` bytes from `offset` to `dest_offset`.
/// Mirrors `zune_inflate::utils::copy_rep_matches`.
pub fn copyRepMatches(dest: []u8, src_offset: usize, dest_offset: usize, length: usize) {
    let i: usize = 0;
    while (i < length) {
        dest[dest_offset + i] = dest[src_offset + i];
        i += 1;
    }
}

/// Copies `count` `u32` entries within `table` from `src_offset` to `dest_offset`.
pub fn copyWithinU32(table: []u32, src_offset: usize, dest_offset: usize, count: usize) {
    let i: usize = 0;
    while (i < count) {
        table[dest_offset + i] = table[src_offset + i];
        i += 1;
    }
}

/// Fills a range `[start..end)` of a `u8` slice with `val`.
pub fn fillRangeU8(buf: []u8, start: usize, end: usize, val: u8) {
    let i: usize = start;
    while (i < end) {
        buf[i] = val;
        i += 1;
    }
}

/// Fills an entire `u32` slice with `val`.
pub fn fillAllU32(buf: []u32, val: u32) {
    let i: usize = 0;
    while (i < buf.len) {
        buf[i] = val;
        i += 1;
    }
}

/// Ensures `buf` has length at least `new_len`, zero-extending if needed.
pub fn ensureVecLen(buf: *Vec<u8>, new_len: usize) {
    while (buf.len < new_len) {
        buf.push(0);
    }
}

/// Truncates `buf` to `new_len` bytes.
pub fn truncateVec(buf: *Vec<u8>, new_len: usize) {
    while (buf.len > new_len) {
        * = buf.pop();
    }
}

/// Resizes `buf` if `position >= buf.len` and writes `elm` at `position`.
/// Mirrors `zune_inflate::decoder::resize_and_push`.
pub fn resizeAndPush(buf: *Vec<u8>, position: usize, elm: u8) {
    if (buf.len <= position) {
        ensureVecLen(buf, buf.len + RESIZE_BY);
    }
    let slice = buf.asMutSlice();
    slice[position] = elm;
}
