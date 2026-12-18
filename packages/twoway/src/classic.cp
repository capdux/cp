// packages/twoway/src/classic.cp — Textbook Crochemore & Perrin (1991) Two-Way algorithms (mirrors src/tw.rs)

const std = @import("std");
import { MaximalSuffix } from "./two_way.cp";

fn sliceEqlClassic(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

/// Simple Duval-style computation of the zero-based starting position of the maximal suffix of `w`.
pub fn computeMaxSufPos(w: []const u8): usize {
    let n = w.len;
    if (n <= 1) return 0;
    let i: usize = 0;
    let j: usize = 1;
    while (j < n) {
        let k: usize = 0;
        while (j + k < n - 1 && w[i + k] == w[j + k]) {
            k += 1;
        }
        if (w[i + k] < w[j + k]) {
            i += k + 1;
        } else {
            j += k + 1;
        }
        if (i == j) {
            j += 1;
        }
    }
    return i;
}

/// Jewels of Stringology `Maxsuf-and-Period(x)`: returns zero-based maximal suffix start and period.
pub fn maxsufAndPeriod(x: []const u8): MaximalSuffix {
    let n = x.len;
    if (n == 0) return MaximalSuffix { pos: 0, period: 1 };

    let s: usize = 1;
    let i: usize = 2;
    let p: usize = 1;

    while (i <= n) {
        let r = (i - s) % p;
        if (x[i - 1] == x[s + r - 1]) {
            i += 1;
        } else if (x[i - 1] < x[s + r - 1]) {
            i += 1;
            p = i - s;
        } else {
            s = i - r;
            i = s;
            p = 1;
        }
    }
    return MaximalSuffix { pos: s - 1, period: p };
}

/// Crochemore & Perrin (1991) maximal suffix algorithm (returns zero-based `pos` and `period`).
pub fn classicMaximalSuffix(x: []const u8, rev: bool): MaximalSuffix {
    let n = x.len;
    let i: usize = 0;
    let j: usize = 1;
    let k: usize = 1;
    let p: usize = 1;

    while (j + k <= n) {
        let ap = x[i + k - 1];
        let a = x[j + k - 1];
        if ((a < ap && !rev) || (a > ap && rev)) {
            j += k;
            k = 1;
            p = j - i;
        } else if (a == ap) {
            if (k == p) {
                j += p;
                k = 1;
            } else {
                k += 1;
            }
        } else {
            i = j;
            j = i + 1;
            k = 1;
            p = 1;
        }
    }
    return MaximalSuffix { pos: i, period: p };
}

/// Compute zero-based critical position and period of `x` per Crochemore & Perrin (1991).
pub fn critPeriod(x: []const u8): MaximalSuffix {
    let m1 = classicMaximalSuffix(x, false);
    let m2 = classicMaximalSuffix(x, true);
    if (m1.pos >= m2.pos) return m1;
    return m2;
}

/// Classic Crochemore & Perrin Two-Way search returning the zero-based index of the first match.
pub fn classicFindFirst(pattern: []const u8, text: []const u8): usize? {
    let n = pattern.len;
    if (n == 0) return 0;
    if (text.len < n) return null;

    let cp = critPeriod(pattern);
    let l = cp.pos;
    let p = cp.period;

    if (l <= n / 2 && p + l <= n && sliceEqlClassic(pattern[0..l], pattern[p..(p + l)])) {
        // Short period case (Algorithm CP1 with memory `s`)
        let pos: usize = 0;
        let s: usize = 0;
        while (pos + n <= text.len) {
            let i: usize = (if (l > s) l else s) + 1;
            while (i <= n && pattern[i - 1] == text[pos + i - 1]) {
                i += 1;
            }
            if (i <= n) {
                let d1 = i - l;
                let max_sp = if (s > p) s else p;
                let d2 = 1 + max_sp - p;
                pos += if (d1 > d2) d1 else d2;
                s = 0;
            } else {
                let j = l;
                while (j > s && pattern[j - 1] == text[pos + j - 1]) {
                    j -= 1;
                }
                if (j <= s) return pos;
                pos += p;
                s = n - p;
            }
        }
    } else {
        // Long period case (Algorithm CP2 without memory)
        let q = (if (l > n - l) l else n - l) + 1;
        let pos: usize = 0;
        while (pos + n <= text.len) {
            let i: usize = l + 1;
            while (i <= n && pattern[i - 1] == text[pos + i - 1]) {
                i += 1;
            }
            if (i <= n) {
                pos += i - l;
            } else {
                let j = l;
                while (j > 0 && pattern[j - 1] == text[pos + j - 1]) {
                    j -= 1;
                }
                if (j == 0) return pos;
                pos += q;
            }
        }
    }
    return null;
}

/// Classic Two-Way search collecting all (potentially overlapping) match start indices.
pub fn classicFindAll(alloc: std.mem.Allocator, pattern: []const u8, text: []const u8): std.mem.Allocator.Error![]usize {
    let out = std.ArrayList(usize).empty;
    errdefer out.deinit(alloc);

    let n = pattern.len;
    if (n == 0) {
        for (i of 0..(text.len + 1)) {
            try out.append(alloc, i);
        }
        return out.toOwnedSlice(alloc);
    }
    if (text.len < n) return out.toOwnedSlice(alloc);

    let cp = critPeriod(pattern);
    let l = cp.pos;
    let p = cp.period;

    if (l <= n / 2 && p + l <= n && sliceEqlClassic(pattern[0..l], pattern[p..(p + l)])) {
        let pos: usize = 0;
        let s: usize = 0;
        while (pos + n <= text.len) {
            let i: usize = (if (l > s) l else s) + 1;
            while (i <= n && pattern[i - 1] == text[pos + i - 1]) {
                i += 1;
            }
            if (i <= n) {
                let d1 = i - l;
                let max_sp = if (s > p) s else p;
                let d2 = 1 + max_sp - p;
                pos += if (d1 > d2) d1 else d2;
                s = 0;
            } else {
                let j = l;
                while (j > s && pattern[j - 1] == text[pos + j - 1]) {
                    j -= 1;
                }
                if (j <= s) try out.append(alloc, pos);
                pos += p;
                s = n - p;
            }
        }
    } else {
        let q = (if (l > n - l) l else n - l) + 1;
        let pos: usize = 0;
        while (pos + n <= text.len) {
            let i: usize = l + 1;
            while (i <= n && pattern[i - 1] == text[pos + i - 1]) {
                i += 1;
            }
            if (i <= n) {
                pos += i - l;
            } else {
                let j = l;
                while (j > 0 && pattern[j - 1] == text[pos + j - 1]) {
                    j -= 1;
                }
                if (j == 0) try out.append(alloc, pos);
                pos += q;
            }
        }
    }
    return out.toOwnedSlice(alloc);
}
