// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// Fast small-slice copy utilities (1:1 port of Rust `lz4_flex::fastcpy` and `lz4_flex::fastcpy_unsafe`).
///
/// The standard library calls `memcpy` for slices of unknown length.
/// This module provides a faster implementation for slices up to 32 bytes (64 bytes with wide
/// vectorization) using the double-copy trick, falling back to `@memcpy` for larger transfers.
///
/// ## Double Copy Trick
/// Employs two unconditional fixed-size copies overlapping at the middle to copy slices of
/// length 4..=32 bytes without branching on exact length:
/// ```text
/// [1, 2, 3, 4, 5, 6]
/// [1, 2, 3, 4]
///       [3, 4, 5, 6]
/// ```

/// Compile-time feature flag mirroring Cargo `safe-encode` / `safe-decode`.
pub const FEATURE_SAFE_COPY: bool = true;

/// Compile-time feature flag for wide 64-byte double-copy path (mirrors `target_feature = "avx"`).
pub const FEATURE_WIDE_COPY: bool = false;

/// Copies 2 bytes from `src` to `dst` using the double-copy trick for slices of length 2..=3.
fn doubleCopyTrick2(src: []const u8, dst: []u8) {
    const len = src.len;
    @memcpy(dst[0..2], src[0..2]);
    @memcpy(dst[(len - 2)..len], src[(len - 2)..len]);
}

/// Copies 4 bytes from each end of `src` to `dst` using the double-copy trick (length 4..=7).
fn doubleCopyTrick4(src: []const u8, dst: []u8) {
    const len = src.len;
    @memcpy(dst[0..4], src[0..4]);
    @memcpy(dst[(len - 4)..len], src[(len - 4)..len]);
}

/// Copies 8 bytes from each end of `src` to `dst` using the double-copy trick (length 8..=16).
fn doubleCopyTrick8(src: []const u8, dst: []u8) {
    const len = src.len;
    @memcpy(dst[0..8], src[0..8]);
    @memcpy(dst[(len - 8)..len], src[(len - 8)..len]);
}

/// Copies 16 bytes from each end of `src` to `dst` using the double-copy trick (length 17..=32).
fn doubleCopyTrick16(src: []const u8, dst: []u8) {
    const len = src.len;
    @memcpy(dst[0..16], src[0..16]);
    @memcpy(dst[(len - 16)..len], src[(len - 16)..len]);
}

/// Copies 32 bytes from each end of `src` to `dst` using the double-copy trick (length 33..=64).
fn doubleCopyTrick32(src: []const u8, dst: []u8) {
    const len = src.len;
    @memcpy(dst[0..32], src[0..32]);
    @memcpy(dst[(len - 32)..len], src[(len - 32)..len]);
}

/// Copies a short slice of length 1..=3 bytes from `src` to `dst`.
fn shortCopy(src: []const u8, dst: []u8) {
    const len = src.len;
    dst[0] = src[0];
    if (len >= 2) {
        doubleCopyTrick2(src, dst);
    }
}

/// Fast non-overlapping slice copy optimized for small LZ4 literal and match slices.
///
/// Mirrors `lz4_flex::fastcpy::slice_copy`.
/// Uses the double-copy trick for lengths up to 32 bytes (64 bytes when wide copy is enabled)
/// and falls back to `@memcpy` for larger slices.
pub fn sliceCopy(src: []const u8, dst: []u8) {
    if (src.len != dst.len) {
        @panic("source slice length does not match destination slice length");
    }
    const len = src.len;

    if (len == 0) {
        return;
    }

    if (len < 4) {
        shortCopy(src, dst);
        return;
    }

    if (len < 8) {
        doubleCopyTrick4(src, dst);
        return;
    }

    if (len <= 16) {
        doubleCopyTrick8(src, dst);
        return;
    }

    if (len <= 32) {
        doubleCopyTrick16(src, dst);
        return;
    }

    if (FEATURE_WIDE_COPY && len <= 64) {
        doubleCopyTrick32(src, dst);
        return;
    }

    // For larger sizes we use the default, which calls memcpy.
    @memcpy(dst[0..len], src[0..len]);
}

/// Wild-copies `num_bytes` from `src` into `dst` in 16-byte chunks, followed by an overlapping
/// trailing 16-byte copy at the end of the range.
///
/// Mirrors `lz4_flex::fastcpy_unsafe::wild_copy_from_src::<16>`.
/// Requires `src.len >= num_bytes`, `dst.len >= num_bytes`, and `num_bytes >= 16`.
pub fn wildCopyFromSrc16(src: []const u8, dst: []u8, num_bytes: usize) {
    if (num_bytes < 16) {
        sliceCopy(src[0..num_bytes], dst[0..num_bytes]);
        return;
    }
    const last_off = num_bytes - 16;
    const aligned_bytes = (num_bytes / 16) * 16;
    let offset: usize = 0;
    while (offset < aligned_bytes) {
        @memcpy(dst[offset..(offset + 16)], src[offset..(offset + 16)]);
        offset += 16;
    }
    @memcpy(dst[last_off..(last_off + 16)], src[last_off..(last_off + 16)]);
}

/// Pointer-style fast slice copy mirroring `lz4_flex::fastcpy_unsafe::slice_copy`.
///
/// Operates on explicit `[0..num_bytes]` ranges using the double-copy trick for small copies
/// (`num_bytes <= 16`) and `wildCopyFromSrc16` for larger copies.
pub fn sliceCopyFast(src: []const u8, dst: []u8, num_bytes: usize) {
    if (num_bytes == 0) {
        return;
    }
    if (num_bytes < 4) {
        shortCopy(src[0..num_bytes], dst[0..num_bytes]);
        return;
    }
    if (num_bytes < 8) {
        doubleCopyTrick4(src[0..num_bytes], dst[0..num_bytes]);
        return;
    }
    if (num_bytes <= 16) {
        doubleCopyTrick8(src[0..num_bytes], dst[0..num_bytes]);
        return;
    }
    wildCopyFromSrc16(src, dst, num_bytes);
}

/// Copies `count` bytes within `buf` from `src_start` to `dst_start`, handling arbitrary
/// overlapping ranges accurately (equivalent to `memmove` / `slice::copy_within`).
pub fn copyWithin(buf: []u8, src_start: usize, dst_start: usize, count: usize) {
    if (count == 0 || src_start == dst_start) {
        return;
    }
    if (dst_start < src_start || dst_start >= src_start + count) {
        @memcpy(buf[dst_start..(dst_start + count)], buf[src_start..(src_start + count)]);
        return;
    }
    // Backward copy when dst_start overlaps the tail of [src_start..src_start+count]
    let i: usize = count;
    while (i > 0) {
        i -= 1;
        buf[dst_start + i] = buf[src_start + i];
    }
}

/// Copies `num_bytes` forward byte-by-byte from `src_start` to `dst_start` within `buf`
/// for LZ4 overlapping RLE matches where `dst_start - src_start < num_bytes`.
///
/// Mirrors `lz4_flex::block::decompress::duplicate_overlapping` with 2x unrolling.
pub fn copyWithinOverlapping(buf: []u8, src_start: usize, dst_start: usize, num_bytes: usize) {
    let s = src_start;
    let d = dst_start;
    const d_end = dst_start + num_bytes;

    while (d + 1 < d_end) {
        buf[d] = buf[s];
        s += 1;
        d += 1;

        buf[d] = buf[s];
        s += 1;
        d += 1;
    }

    if (d < d_end) {
        buf[d] = buf[s];
    }
}

/// Fills `dst[start..start + len]` with repeated copies of `byte`.
pub fn fillBytes(dst: []u8, start: usize, len: usize, byte: u8) {
    if (len == 0) {
        return;
    }
    @memset(dst[start..(start + len)], byte);
}
