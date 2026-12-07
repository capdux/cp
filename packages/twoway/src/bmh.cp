// packages/twoway/src/bmh.cp — Boyer-Moore-Horspool substring search (mirrors upstream src/bmh.rs)

const std = @import("std");
import { simdFindByte, simdRfindByte, simdSliceEql } from "./simd.cp";

/// Precomputed 256-entry bad-character shift table for Boyer-Moore-Horspool search.
pub struct BmhTable {
    pub skip: [256]u16,
    pub pat_len: usize,

    /// Build a forward Boyer-Moore-Horspool bad-character skip table for `pat`.
    pub static fn build(pat: []const u8): BmhTable {
        let table: [256]u16 = undefined;
        let max_u16: usize = std.math.maxInt(u16);
        let pat_skip: u16 = @intCast(if (pat.len < max_u16) pat.len else max_u16);

        for (i of 0..256) {
            table[i] = pat_skip;
        }
        if (pat.len > 1) {
            for (i of 0..(pat.len - 1)) {
                let dist = pat.len - i - 1;
                table[pat[i]] = @intCast(if (dist < max_u16) dist else max_u16);
            }
        }
        return BmhTable { skip: table, pat_len: pat.len };
    }

    /// Build a reverse Boyer-Moore-Horspool bad-character skip table for `pat`.
    pub static fn buildReverse(pat: []const u8): BmhTable {
        let table: [256]u16 = undefined;
        let max_u16: usize = std.math.maxInt(u16);
        let pat_skip: u16 = @intCast(if (pat.len < max_u16) pat.len else max_u16);

        for (i of 0..256) {
            table[i] = pat_skip;
        }
        if (pat.len > 1) {
            let idx = pat.len - 1;
            while (idx > 0) {
                table[pat[idx]] = @intCast(if (idx < max_u16) idx else max_u16);
                idx -= 1;
            }
        }
        return BmhTable { skip: table, pat_len: pat.len };
    }

    /// Search `text` forward for `pat` using this precomputed skip table.
    pub fn find(text: []const u8, pat: []const u8): usize? {
        if (pat.len == 0) return 0;
        if (text.len < pat.len) return null;
        if (pat.len == 1) return simdFindByte(text, pat[0]);

        let pat_len = pat.len;
        let pat_len_m1 = pat_len - 1;
        let pat_last = pat[pat_len_m1];

        let j = simdFindByte(text, pat[0]) orelse return null;
        while (j + pat_len_m1 < text.len) {
            let c = text[j + pat_len_m1];
            if (c == pat_last && simdSliceEql(text[j..(j + pat_len)], pat)) {
                return j;
            }
            j += @as(usize, _.skip[c]);
        }
        return null;
    }

    /// Search `text` backward for `pat` using this precomputed reverse skip table.
    pub fn rfind(text: []const u8, pat: []const u8): usize? {
        if (pat.len == 0) return text.len;
        if (text.len < pat.len) return null;
        if (pat.len == 1) return simdRfindByte(text, pat[0]);

        let pat_len = pat.len;
        let pat_first = pat[0];

        let last_pos = simdRfindByte(text, pat[pat_len - 1]) orelse return null;
        if (last_pos + 1 < pat_len) return null;
        let j = last_pos + 1 - pat_len;

        while (true) {
            let c = text[j];
            if (c == pat_first && simdSliceEql(text[j..(j + pat_len)], pat)) {
                return j;
            }
            let step: usize = @intCast(_.skip[c]);
            if (j < step) return null;
            j -= step;
        }
    }
}

/// Boyer-Moore-Horspool forward substring search.
pub fn bmhFind(text: []const u8, pat: []const u8): usize? {
    if (pat.len == 0) return 0;
    if (text.len < pat.len) return null;
    let table = BmhTable.build(pat);
    return table.find(text, pat);
}

/// Boyer-Moore-Horspool reverse substring search.
pub fn bmhRfind(text: []const u8, pat: []const u8): usize? {
    if (pat.len == 0) return text.len;
    if (text.len < pat.len) return null;
    let table = BmhTable.buildReverse(pat);
    return table.rfind(text, pat);
}
