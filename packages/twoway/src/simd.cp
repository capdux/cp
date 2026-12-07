// packages/twoway/src/simd.cp — 16-byte SIMD-accelerated byte & substring search (mirrors pcmp.rs)

const std = @import("std");
import { TwoWaySearcher } from "./two_way.cp";

/// Width of SIMD vectors used for fast scanning (16 bytes = 128-bit SSE2/NEON/SIMD128).
pub const SIMD_LANES: usize = 16;

/// Fast SIMD forward single-byte search (`memchr` equivalent).
pub fn simdFindByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = 0;
    let splat: @Vector(16, u8) = @splat(needle);

    while (i + SIMD_LANES <= haystack.len) {
        let chunk: @Vector(16, u8) = haystack[i..(i + SIMD_LANES)][0..16].*;
        let eq = chunk == splat;
        let mask: u16 = @bitCast(eq);
        if (mask != 0) {
            return i + @as(usize, @ctz(mask));
        }
        i += SIMD_LANES;
    }

    while (i < haystack.len) {
        if (haystack[i] == needle) return i;
        i += 1;
    }
    return null;
}

/// Fast SIMD reverse single-byte search (`memrchr` equivalent).
pub fn simdRfindByte(haystack: []const u8, needle: u8): usize? {
    let end: usize = haystack.len;
    let splat: @Vector(16, u8) = @splat(needle);

    while (end >= SIMD_LANES) {
        let start = end - SIMD_LANES;
        let chunk: @Vector(16, u8) = haystack[start..end][0..16].*;
        let eq = chunk == splat;
        let mask: u16 = @bitCast(eq);
        if (mask != 0) {
            let highest_bit: usize = 15 - @as(usize, @clz(mask));
            return start + highest_bit;
        }
        end = start;
    }

    while (end > 0) {
        end -= 1;
        if (haystack[end] == needle) return end;
    }
    return null;
}

/// Fast SIMD byte-slice equality check for slices of equal length.
pub fn simdSliceEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i + SIMD_LANES <= a.len) {
        let va: @Vector(16, u8) = a[i..(i + SIMD_LANES)][0..16].*;
        let vb: @Vector(16, u8) = b[i..(i + SIMD_LANES)][0..16].*;
        let eq = va == vb;
        let mask: u16 = @bitCast(eq);
        if (mask != 0xFFFF) return false;
        i += SIMD_LANES;
    }
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// SIMD-accelerated generic first+last byte prefilter substring search (Mula's algorithm).
/// Scans 16 candidate positions per iteration using `@Vector(16, u8)` for both `pattern[0]`
/// and `pattern[pattern.len - 1]`, verifying only matching bit positions.
pub fn simdFindGeneric(text: []const u8, pattern: []const u8): usize? {
    let pat_len = pattern.len;
    if (pat_len == 0) return 0;
    if (text.len < pat_len) return null;
    if (pat_len == 1) return simdFindByte(text, pattern[0]);

    let first_vec: @Vector(16, u8) = @splat(pattern[0]);
    let last_vec: @Vector(16, u8) = @splat(pattern[pat_len - 1]);
    let last_off = pat_len - 1;
    let limit = text.len - pat_len + 1;

    let i: usize = 0;
    while (i + SIMD_LANES <= limit) {
        let block_first: @Vector(16, u8) = text[i..(i + SIMD_LANES)][0..16].*;
        let block_last: @Vector(16, u8) = text[(i + last_off)..(i + last_off + SIMD_LANES)][0..16].*;
        let eq_first = block_first == first_vec;
        let eq_last = block_last == last_vec;
        let mask: u16 = @as(u16, @bitCast(eq_first)) & @as(u16, @bitCast(eq_last));

        let m = mask;
        while (m != 0) {
            let bit: usize = @intCast(@ctz(m));
            let pos = i + bit;
            if (pat_len <= 2 || simdSliceEql(text[(pos + 1)..(pos + last_off)], pattern[1..last_off])) {
                return pos;
            }
            m &= (m - 1);
        }
        i += SIMD_LANES;
    }

    // Tail scan for remaining `< 16` candidate positions
    let first_b = pattern[0];
    let last_b = pattern[last_off];
    while (i < limit) {
        if (text[i] == first_b && text[i + last_off] == last_b) {
            if (pat_len <= 2 || simdSliceEql(text[(i + 1)..(i + last_off)], pattern[1..last_off])) {
                return i;
            }
        }
        i += 1;
    }
    return null;
}

/// SIMD-accelerated reverse first+last byte prefilter substring search.
pub fn simdRfindGeneric(text: []const u8, pattern: []const u8): usize? {
    let pat_len = pattern.len;
    if (pat_len == 0) return text.len;
    if (text.len < pat_len) return null;
    if (pat_len == 1) return simdRfindByte(text, pattern[0]);

    let first_vec: @Vector(16, u8) = @splat(pattern[0]);
    let last_vec: @Vector(16, u8) = @splat(pattern[pat_len - 1]);
    let last_off = pat_len - 1;
    let end = text.len - pat_len + 1;

    while (end >= SIMD_LANES) {
        let start = end - SIMD_LANES;
        let block_first: @Vector(16, u8) = text[start..(start + SIMD_LANES)][0..16].*;
        let block_last: @Vector(16, u8) = text[(start + last_off)..(start + last_off + SIMD_LANES)][0..16].*;
        let eq_first = block_first == first_vec;
        let eq_last = block_last == last_vec;
        let mask: u16 = @as(u16, @bitCast(eq_first)) & @as(u16, @bitCast(eq_last));

        let m = mask;
        while (m != 0) {
            let bit: usize = 15 - @as(usize, @clz(m));
            let pos = start + bit;
            if (pat_len <= 2 || simdSliceEql(text[(pos + 1)..(pos + last_off)], pattern[1..last_off])) {
                return pos;
            }
            let shift: u4 = @intCast(bit);
            m &= ~(@as(u16, 1) << shift);
        }
        end = start;
    }

    let first_b = pattern[0];
    let last_b = pattern[last_off];
    while (end > 0) {
        end -= 1;
        if (text[end] == first_b && text[end + last_off] == last_b) {
            if (pat_len <= 2 || simdSliceEql(text[(end + 1)..(end + last_off)], pattern[1..last_off])) {
                return end;
            }
        }
    }
    return null;
}

/// Hybrid SIMD + Two-Way forward search (mirrors upstream `pcmp::find_inner`):
/// Uses SIMD first+last prefilter for short/medium needles (`<= 32` bytes) on non-trivial haystacks,
/// and falls back to O(n) worst-case `TwoWaySearcher` for long or highly repetitive patterns.
pub fn findInnerSimd(text: []const u8, pattern: []const u8): usize? {
    if (pattern.len == 0) return 0;
    if (text.len < pattern.len) return null;
    if (pattern.len == 1) return simdFindByte(text, pattern[0]);

    // For short needles with distinct endpoints, SIMD prefilter is blazingly fast
    if (pattern.len <= 32 && text.len >= SIMD_LANES + pattern.len && pattern[0] != pattern[pattern.len - 1]) {
        return simdFindGeneric(text, pattern);
    }

    let searcher = TwoWaySearcher.new(pattern, text.len);
    let is_long = searcher.isLongPeriod();
    if (span := searcher.nextMatch(text, pattern, is_long)) {
        return span.start;
    }
    return null;
}

/// Count how many times `byte` appears in `haystack` using 16-byte SIMD chunks.
pub fn simdCountByte(haystack: []const u8, byte: u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    let splat: @Vector(16, u8) = @splat(byte);
    while (i + SIMD_LANES <= haystack.len) {
        let chunk: @Vector(16, u8) = haystack[i..(i + SIMD_LANES)][0..16].*;
        let eq = chunk == splat;
        let mask: u16 = @bitCast(eq);
        count += @as(usize, @popCount(mask));
        i += SIMD_LANES;
    }
    while (i < haystack.len) {
        if (haystack[i] == byte) count += 1;
        i += 1;
    }
    return count;
}
