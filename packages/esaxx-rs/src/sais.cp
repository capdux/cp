// SA-IS (Suffix Array - Induced Sorting) linear-time suffix array construction.
// Faithfully ported from esaxx-rs/src/sais.rs (based on Yuta Mori's saisxx).

const std = @import("std");
import { SuffixError, validateAlphabet } from "./types.cp";

const USIZE_HIGH_BIT_THRESHOLD: usize = std.math.maxInt(usize) / 2;

pub fn hasHighBit(j: usize): bool {
    return j > USIZE_HIGH_BIT_THRESHOLD;
}

pub fn getCounts(t: []const u32, c: []usize) {
    for (i of 0..c.len) {
        c[i] = 0;
    }
    for (ch of t) {
        c[usize(ch)] += 1;
    }
}

pub fn getBuckets(c: []const usize, b: []usize, _k: usize, end: bool) {
    * = _k;
    let sum: usize = 0;
    if (end) {
        for (i of 0..b.len) {
            sum += c[i];
            b[i] = sum;
        }
    } else {
        for (i of 0..b.len) {
            b[i] = sum;
            sum += c[i];
        }
    }
}

pub fn induceSa(
    seq: []const u32,
    suffix_array: []usize,
    counts: []usize,
    buckets: []usize,
    n: usize,
    k: usize,
) {
    if (n == 0) return;
    getCounts(seq[0..n], counts[0..k]);
    getBuckets(counts[0..k], buckets[0..k], k, false);

    let c0: usize = 0;
    let j: usize = n - 1;
    let c1: usize = usize(seq[j]);
    let index: usize = buckets[c1];
    suffix_array[index] = if (j > 0 && usize(seq[j - 1]) < c1) ~j else j;
    index += 1;

    for (i of 0..n) {
        j = suffix_array[i];
        suffix_array[i] = ~j;
        if (!hasHighBit(j) && j > 0) {
            j -= 1;
            c0 = usize(seq[j]);
            if (c0 != c1) {
                buckets[c1] = index;
                c1 = c0;
                index = buckets[c1];
            }
            suffix_array[index] = if (j > 0 && !hasHighBit(j) && usize(seq[j - 1]) < c1) ~j else j;
            index += 1;
        }
    }

    getCounts(seq[0..n], counts[0..k]);
    getBuckets(counts[0..k], buckets[0..k], k, true);
    c1 = 0;
    index = buckets[c1];

    let rev_i: usize = n;
    while (rev_i > 0) {
        rev_i -= 1;
        j = suffix_array[rev_i];
        if (j > 0 && !hasHighBit(j)) {
            j -= 1;
            c0 = usize(seq[j]);
            if (c0 != c1) {
                buckets[c1] = index;
                c1 = c0;
                index = buckets[c1];
            }
            index -= 1;
            suffix_array[index] = if (j == 0 || usize(seq[j - 1]) > c1) ~j else j;
        } else {
            suffix_array[rev_i] = ~j;
        }
    }
}

pub fn computeBwt(
    seq: []const u32,
    suffix_array: []usize,
    counts: []usize,
    buckets: []usize,
    n: usize,
    k: usize,
): usize {
    if (n == 0) return 0;
    let pidx: usize = 0;
    getCounts(seq[0..n], counts[0..k]);
    getBuckets(counts[0..k], buckets[0..k], k, false);

    let j: usize = n - 1;
    let c1: usize = usize(seq[j]);
    let c0: usize = 0;
    let index: usize = buckets[c1];
    suffix_array[index] = if (j > 0 && usize(seq[j - 1]) < c1) ~j else j;
    index += 1;

    for (i of 0..n) {
        j = suffix_array[i];
        if (j > 0 && !hasHighBit(j)) {
            j -= 1;
            c0 = usize(seq[j]);
            suffix_array[i] = ~c0;
            if (c0 != c1) {
                buckets[c1] = index;
                c1 = c0;
                index = buckets[c1];
            }
            suffix_array[index] = if (j > 0 && usize(seq[j - 1]) < c1) ~j else j;
            index += 1;
        } else if (j != 0) {
            suffix_array[i] = ~j;
        }
    }

    getCounts(seq[0..n], counts[0..k]);
    getBuckets(counts[0..k], buckets[0..k], k, true);
    c1 = 0;
    index = buckets[c1];

    let rev_i: usize = n;
    while (rev_i > 0) {
        rev_i -= 1;
        j = suffix_array[rev_i];
        if (j > 0 && !hasHighBit(j)) {
            j -= 1;
            c0 = usize(seq[j]);
            suffix_array[rev_i] = c0;
            if (c0 != c1) {
                buckets[c1] = index;
                c1 = c0;
                index = buckets[c1];
            }
            index -= 1;
            suffix_array[index] = if (j > 0 && usize(seq[j - 1]) > c1) ~usize(seq[j - 1]) else j;
        } else if (j != 0) {
            suffix_array[rev_i] = ~j;
        } else {
            pidx = rev_i;
        }
    }
    return pidx;
}

fn suffixSort(
    allocator: std.mem.Allocator,
    seq: []const u32,
    suffix_array: []usize,
    fs: usize,
    n: usize,
    k: usize,
    is_bwt: bool,
): !usize {
    let pidx: usize = 0;
    let c0: usize = 0;

    let counts = unsafe { allocator.alloc(usize, k) } catch return error.OutOfMemory;
    defer { unsafe { allocator.free(counts); } }
    let buckets = unsafe { allocator.alloc(usize, k) } catch return error.OutOfMemory;
    defer { unsafe { allocator.free(buckets); } }

    getCounts(seq[0..n], counts);
    getBuckets(counts, buckets, k, true);

    // Stage 1: reduce the problem by at least 1/2 by sorting all LMS subseqs.
    for (i of 0..n) {
        suffix_array[i] = 0;
    }

    let c_index: usize = 0;
    let c1: usize = usize(seq[n - 1]);
    if (n > 1) {
        let i: usize = n - 1;
        while (i > 0) {
            i -= 1;
            c0 = usize(seq[i]);
            if (c0 < c1 + c_index) {
                c_index = 1;
            } else if (c_index != 0) {
                buckets[c1] -= 1;
                suffix_array[buckets[c1]] = i + 1;
                c_index = 0;
            }
            c1 = c0;
        }
    }

    induceSa(seq, suffix_array, counts, buckets, n, k);

    let p: usize = 0;
    let j: usize = 0;
    let m: usize = 0;
    for (i of 0..n) {
        p = suffix_array[i];
        c0 = usize(seq[p]);
        if (p > 0 && usize(seq[p - 1]) > c0) {
            j = p + 1;
            if (j < n) {
                c1 = usize(seq[j]);
            }
            while (j < n && c0 == c1) {
                c1 = usize(seq[j]);
                j += 1;
            }
            if (j < n && c0 < c1) {
                suffix_array[m] = p;
                m += 1;
            }
        }
    }

    j = m + (n >> 1);
    const clear_end: usize = if (j < suffix_array.len) j else suffix_array.len;
    let ci: usize = m;
    while (ci < clear_end) {
        suffix_array[ci] = 0;
        ci += 1;
    }

    // Store the length of all LMS subseqs.
    j = n;
    c_index = 0;
    c1 = usize(seq[n - 1]);
    if (n > 1) {
        let i: usize = n - 1;
        while (i > 0) {
            i -= 1;
            c0 = usize(seq[i]);
            if (c0 < c1 + c_index) {
                c_index = 1;
            } else if (c_index != 0) {
                suffix_array[m + ((i + 1) >> 1)] = j - i - 1;
                j = i + 1;
                c_index = 0;
            }
            c1 = c0;
        }
    }

    // Find lexicographic names of all LMS subseqs.
    let name: usize = 0;
    let q: usize = n;
    let qlen: usize = 0;
    let plen: usize = 0;
    let diff: bool = true;
    for (i of 0..m) {
        p = suffix_array[i];
        plen = suffix_array[m + (p >> 1)];
        diff = true;
        if (plen == qlen) {
            j = 0;
            while (j < plen && seq[p + j] == seq[q + j]) {
                j += 1;
            }
            if (j == plen) {
                diff = false;
            }
        }
        if (diff) {
            name += 1;
            q = p;
            qlen = plen;
        }
        suffix_array[m + (p >> 1)] = name;
    }

    // Stage 2: solve the reduced problem recursively if names are not yet unique.
    if (name < m) {
        const ra_index: usize = n + fs - m;
        j = m - 1;
        const a: usize = m + (n >> 1);
        let ri: usize = a;
        while (ri > m) {
            ri -= 1;
            if (suffix_array[ri] != 0) {
                suffix_array[ra_index + j] = suffix_array[ri] - 1;
                if (j > 0) {
                    j -= 1;
                }
            }
        }

        let ra = unsafe { allocator.alloc(u32, m) } catch return error.OutOfMemory;
        defer { unsafe { allocator.free(ra); } }
        let ridx: usize = 0;
        while (ridx < m) {
            ra[ridx] = u32(suffix_array[ra_index + ridx]);
            ridx += 1;
        }

        * = try suffixSort(allocator, ra, suffix_array, fs + n - m * 2, m, name, false);

        j = m - 1;
        c_index = 0;
        c1 = usize(seq[n - 1]);
        if (n > 1) {
            let i: usize = n - 1;
            while (i > 0) {
                i -= 1;
                c0 = usize(seq[i]);
                if (c0 < c1 + c_index) {
                    c_index = 1;
                } else if (c_index != 0) {
                    suffix_array[ra_index + j] = i + 1;
                    c_index = 0;
                    if (j > 0) {
                        j -= 1;
                    }
                }
                c1 = c0;
            }
        }

        for (i of 0..m) {
            suffix_array[i] = suffix_array[ra_index + suffix_array[i]];
        }
    }

    // Stage 3: induce the final suffix array for the original problem.
    getCounts(seq[0..n], counts);
    getBuckets(counts, buckets, k, true);
    let ci2: usize = m;
    while (ci2 < n) {
        suffix_array[ci2] = 0;
        ci2 += 1;
    }

    let mi: usize = m;
    while (mi > 0) {
        mi -= 1;
        j = suffix_array[mi];
        suffix_array[mi] = 0;
        const sym: usize = usize(seq[j]);
        if (buckets[sym] > 0) {
            buckets[sym] -= 1;
            suffix_array[buckets[sym]] = j;
        }
    }

    if (is_bwt) {
        pidx = computeBwt(seq, suffix_array, counts, buckets, n, k);
    } else {
        induceSa(seq, suffix_array, counts, buckets, n, k);
    }
    return pidx;
}

pub fn saisxx(
    allocator: std.mem.Allocator,
    seq: []const u32,
    suffix_array: []usize,
    n: usize,
    k: usize,
): !void {
    if (n > seq.len || n > suffix_array.len) {
        return error.InvalidLength;
    }
    if (n == 0) return;
    if (n == 1) {
        suffix_array[0] = 0;
        return;
    }
    try validateAlphabet(seq[0..n], k);
    * = try suffixSort(allocator, seq, suffix_array, 0, n, k, false);
}

pub fn saisxxBwt(
    allocator: std.mem.Allocator,
    t: []const u32,
    u: []u32,
    sa: []usize,
    n: usize,
    k: usize,
): !usize {
    if (n > t.len || n > u.len || n > sa.len) {
        return error.InvalidLength;
    }
    if (n <= 1) {
        if (n == 1) u[0] = t[0];
        return n;
    }
    try validateAlphabet(t[0..n], k);
    let pidx: usize = try suffixSort(allocator, t, sa, 0, n, k, true);
    u[0] = t[n - 1];
    for (i of 0..pidx) {
        u[i + 1] = u32(sa[i]);
    }
    let bi: usize = pidx + 1;
    while (bi < n) {
        u[bi] = u32(sa[bi]);
        bi += 1;
    }
    pidx += 1;
    return pidx;
}
