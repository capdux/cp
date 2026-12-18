// Longest Common Subsequence (LCS) dynamic programming engine.
// 1:1 port of `difference/src/lcs.rs`.

const std = @import("std");
import { CpVec } from "cap:collections";

/// Result of `lcs(orig, edit, split)`.
pub struct LcsResult {
    pub distance: i32 = 0;
    pub common: CpVec<u8> = CpVec<u8>.new();

    pub fn asSlice(): []const u8 {
        return _.common.asSlice();
    }

    pub fn deinit(*_) {
        _.common.deinit();
    }
}

fn utf8CharLen(first: u8): usize {
    if (first < 0x80) return 1;
    if ((first & 0xE0) == 0xC0) return 2;
    if ((first & 0xF0) == 0xE0) return 3;
    if ((first & 0xF8) == 0xF0) return 4;
    return 1;
}

/// Splits `s` by `split`. When `split` is `""`, returns UTF-8 codepoint slices
/// (matching Rust `strsplit` which trims the leading and trailing empty elements).
pub fn strsplit(s: []const u8, split: []const u8): CpVec<[]const u8> {
    let out: CpVec<[]const u8> = CpVec<[]const u8>.new();
    if (split.len == 0) {
        let i: usize = 0;
        while (i < s.len) {
            let step = utf8CharLen(s[i]);
            if (i + step > s.len) step = s.len - i;
            out.push(s[i..i + step]);
            i += step;
        }
        return out;
    }
    let start: usize = 0;
    let i: usize = 0;
    while (i + split.len <= s.len) {
        if (std.mem.eql(u8, s[i..i + split.len], split)) {
            out.push(s[start..i]);
            i += split.len;
            start = i;
        } else {
            i += 1;
        }
    }
    out.push(s[start..s.len]);
    return out;
}

/// Joins slices with `sep` into a newly allocated `Vec<u8>`.
pub fn joinSlices(parts: []const []const u8, sep: []const u8): CpVec<u8> {
    let out: CpVec<u8> = CpVec<u8>.new();
    for (i of 0..parts.len) {
        if (i > 0) {
            for (k of 0..sep.len) out.push(sep[k]);
        }
        const p = parts[i];
        for (j of 0..p.len) out.push(p[j]);
    }
    return out;
}

/// Computes the edit distance and longest common subsequence between `orig` and `edit`
/// split by `split`. Mirrors `difference::lcs::lcs`.
pub fn lcs(orig: []const u8, edit: []const u8, split: []const u8): LcsResult {
    let a = strsplit(orig, split);
    defer a.deinit();
    let b = strsplit(edit, split);
    defer b.deinit();

    const n = a.len;
    const m = b.len;

    let idx: CpVec<usize> = CpVec<usize>.new();
    defer idx.deinit();
    const total = n * m;
    for (k of 0..total) idx.push(0);

    for (i of 0..n) {
        const ai = a.get(i).?;
        for (j of 0..m) {
            const bj = b.get(j).?;
            if (std.mem.eql(u8, bj, ai)) {
                if (i == 0 || j == 0) {
                    idx.set(i * m + j, 1);
                } else {
                    idx.set(i * m + j, idx.get((i - 1) * m + j - 1).? + 1);
                }
            } else if (i == 0) {
                if (j == 0) {
                    idx.set(i * m + j, 0);
                } else {
                    idx.set(i * m + j, idx.get(i * m + j - 1).?);
                }
            } else if (j == 0) {
                idx.set(i * m + j, idx.get((i - 1) * m + j).?);
            } else {
                const left = idx.get(i * m + j - 1).?;
                const up = idx.get((i - 1) * m + j).?;
                idx.set(i * m + j, if (left > up) left else up);
            }
        }
    }

    let ii: isize = (n as isize) - 1;
    let jj: isize = (m as isize) - 1;
    let common_rev: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer common_rev.deinit();

    while (ii >= 0 && jj >= 0) {
        const ui = ii as usize;
        const uj = jj as usize;
        if (std.mem.eql(u8, a.get(ui).?, b.get(uj).?)) {
            common_rev.push(a.get(ui).?);
            ii -= 1;
            jj -= 1;
        } else if (jj == 0 && ii == 0) {
            break;
        } else if (ii == 0 || (uj > 0 && idx.get(ui * m + uj - 1).? > idx.get((ui - 1) * m + uj).?)) {
            jj -= 1;
        } else {
            ii -= 1;
        }
    }

    // Reverse `common_rev` into forward order
    let common_parts: CpVec<[]const u8> = CpVec<[]const u8>.new();
    defer common_parts.deinit();
    let rev_i = common_rev.len;
    while (rev_i > 0) {
        rev_i -= 1;
        common_parts.push(common_rev.get(rev_i).?);
    }

    const dist = ((n + m) as i32) - (2 * (common_parts.len as i32));
    return LcsResult {
        distance: dist,
        common: joinSlices(common_parts.asSlice(), split),
    };
}
