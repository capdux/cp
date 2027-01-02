// Mnemonist 0.40.8 — SuffixArray & GeneralizedSuffixArray
// Migrated from suffix-array.js.
// O(N log N) prefix-doubling suffix array construction, Kasai O(N) LCP array,
// binary-search substring lookup, longest repeated substring, and multi-document
// GeneralizedSuffixArray longest common substring.

const std = @import("std");
import { ManagedVec } from "cap:col";

// ============================================================================
// 1. SuffixArray (suffix-array.js)
// ============================================================================

/// Internal rank-pair entry used during prefix-doubling suffix sort.
struct SuffixRankPair {
    index: usize,
    rank0: i64,
    rank1: i64,
}

fn lessRankPair(a: SuffixRankPair, b: SuffixRankPair): bool {
    if (a.rank0 != b.rank0) return a.rank0 < b.rank0;
    return a.rank1 < b.rank1;
}

/// In-place shell sort for SuffixRankPair slices (O(N log^2 N) worst, very fast in practice).
fn sortRankPairs(pairs: []SuffixRankPair) {
    const n = pairs.len;
    if (n <= 1) return;
    let gap: usize = n >> 1;
    while (gap > 0) : (gap >>= 1) {
        let i: usize = gap;
        while (i < n) : (i += 1) {
            const tmp = pairs[i];
            let j = i;
            while (j >= gap && lessRankPair(tmp, pairs[j - gap])) : (j -= gap) {
                pairs[j] = pairs[j - gap];
            }
            pairs[j] = tmp;
        }
    }
}

/// Build the suffix array for byte string `text` using prefix-doubling.
pub fn buildSuffixArray(allocator: std.mem.Allocator, text: []const u8): ([]usize)! {
    const n = text.len;
    let sa = try unsafe { allocator.alloc(usize, n) };
    if (n == 0) return sa;
    if (n == 1) {
        sa[0] = 0;
        return sa;
    }

    let rank = try unsafe { allocator.alloc(i64, n) };
    defer { unsafe { allocator.free(rank); } }
    let pairs = try unsafe { allocator.alloc(SuffixRankPair, n) };
    defer { unsafe { allocator.free(pairs); } }

    let i: usize = 0;
    while (i < n) : (i += 1) {
        rank[i] = i64(text[i]);
    }

    let k: usize = 1;
    while (k < n) : (k <<= 1) {
        i = 0;
        while (i < n) : (i += 1) {
            const next_r: i64 = if (i + k < n) rank[i + k] else -1;
            pairs[i] = SuffixRankPair{
                index: i,
                rank0: rank[i],
                rank1: next_r,
            };
        }
        sortRankPairs(pairs);

        let cur_rank: i64 = 0;
        rank[pairs[0].index] = 0;
        i = 1;
        while (i < n) : (i += 1) {
            if (pairs[i].rank0 != pairs[i - 1].rank0 || pairs[i].rank1 != pairs[i - 1].rank1) {
                cur_rank += 1;
            }
            rank[pairs[i].index] = cur_rank;
        }
        if (cur_rank == i64(n - 1)) break;
    }

    i = 0;
    while (i < n) : (i += 1) {
        sa[i] = pairs[i].index;
    }
    return sa;
}

/// Build the Longest Common Prefix (LCP) array in O(N) using Kasai's algorithm.
/// `lcp[i]` is the LCP length between `text[sa[i]..]` and `text[sa[i-1]..]` (`lcp[0] = 0`).
pub fn buildLcpArray(allocator: std.mem.Allocator, text: []const u8, sa: []const usize): ([]usize)! {
    const n = text.len;
    let lcp = try unsafe { allocator.alloc(usize, n) };
    @memset(lcp, 0);
    if (n <= 1) return lcp;

    let inv = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(inv); } }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        inv[sa[i]] = i;
    }

    let h: usize = 0;
    i = 0;
    while (i < n) : (i += 1) {
        const pos = inv[i];
        if (pos > 0) {
            const prev_suffix = sa[pos - 1];
            while (i + h < n && prev_suffix + h < n && text[i + h] == text[prev_suffix + h]) {
                h += 1;
            }
            lcp[pos] = h;
            if (h > 0) h -= 1;
        } else {
            h = 0;
        }
    }
    return lcp;
}

/// SuffixArray indexing a byte string with precomputed suffix order and LCP array.
pub struct SuffixArray {
    source: []const u8,
    array: []usize,
    lcp: []usize,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Build a SuffixArray over `text`. Note: `text` slice must outlive the SuffixArray.
    pub static fn init(allocator: std.mem.Allocator, text: []const u8): SuffixArray! {
        const sa = try buildSuffixArray(allocator, text);
        const lcp = try buildLcpArray(allocator, text, sa);
        return SuffixArray{
            source: text,
            array: sa,
            lcp: lcp,
            allocator: allocator,
        };
    }

    /// Free suffix and LCP arrays.
    pub fn deinit(*_) {
        if (_.array.len > 0) unsafe { _.allocator.free(_.array); }
        if (_.lcp.len > 0) unsafe { _.allocator.free(_.lcp); }
        _.array = [];
        _.lcp = [];
    }

    /// Length of the indexed string.
    pub fn length(): usize {
        return _.source.len;
    }

    /// Read-only view of the suffix array indices.
    pub fn suffixSlice(): []const usize {
        return _.array;
    }

    /// Read-only view of the LCP array.
    pub fn lcpSlice(): []const usize {
        return _.lcp;
    }

    /// Compare `pattern` against suffix starting at `suffix_start`, up to `pattern.len` bytes.
    fn comparePrefix(suffix_start: usize, pattern: []const u8): i32 {
        const suffix = _.source[suffix_start..];
        const cmp_len = if (suffix.len < pattern.len) suffix.len else pattern.len;
        let i: usize = 0;
        while (i < cmp_len) : (i += 1) {
            if (suffix[i] < pattern[i]) return -1;
            if (suffix[i] > pattern[i]) return 1;
        }
        if (suffix.len < pattern.len) return -1;
        return 0;
    }

    /// Lower bound index in `array` for suffixes `>= pattern`.
    fn lowerBoundPattern(pattern: []const u8): usize {
        let lo: usize = 0;
        let hi: usize = _.array.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            if (_.comparePrefix(_.array[mid], pattern) < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Upper bound index in `array` for suffixes strictly `> pattern` (by prefix).
    fn upperBoundPattern(pattern: []const u8): usize {
        let lo: usize = 0;
        let hi: usize = _.array.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            if (_.comparePrefix(_.array[mid], pattern) <= 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Returns true if `pattern` occurs anywhere in the indexed text in O(|pattern| log N).
    pub fn has(pattern: []const u8): bool {
        if (pattern.len == 0) return true;
        if (_.array.len == 0 || pattern.len > _.source.len) return false;
        const lo = _.lowerBoundPattern(pattern);
        if (lo >= _.array.len) return false;
        return _.comparePrefix(_.array[lo], pattern) == 0;
    }

    /// Count how many times `pattern` occurs in the indexed text in O(|pattern| log N).
    pub fn countOccurrences(pattern: []const u8): usize {
        if (pattern.len == 0) return _.source.len + 1;
        if (_.array.len == 0 || pattern.len > _.source.len) return 0;
        const lo = _.lowerBoundPattern(pattern);
        const hi = _.upperBoundPattern(pattern);
        return hi - lo;
    }

    /// Find all starting byte offsets of `pattern` in the indexed text.
    pub fn findAll(allocator: std.mem.Allocator, pattern: []const u8): ([]usize)! {
        if (pattern.len == 0 || _.array.len == 0 || pattern.len > _.source.len) {
            return try unsafe { allocator.alloc(usize, 0) };
        }
        const lo = _.lowerBoundPattern(pattern);
        const hi = _.upperBoundPattern(pattern);
        const count = hi - lo;
        let out = try unsafe { allocator.alloc(usize, count) };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            out[i] = _.array[lo + i];
        }
        return out;
    }

    /// Return the longest repeated substring within the indexed text (using LCP array).
    pub fn longestRepeatedSubstring(): []const u8 {
        if (_.lcp.len <= 1) return "";
        let best_len: usize = 0;
        let best_pos: usize = 0;
        let i: usize = 1;
        while (i < _.lcp.len) : (i += 1) {
            if (_.lcp[i] > best_len) {
                best_len = _.lcp[i];
                best_pos = _.array[i];
            }
        }
        return _.source[best_pos .. best_pos + best_len];
    }

    /// Return the suffix string at sorted rank `rank_idx`.
    pub fn suffixAt(rank_idx: usize): ([]const u8)? {
        if (rank_idx >= _.array.len) return null;
        return _.source[_.array[rank_idx]..];
    }
}

// ============================================================================
// 2. GeneralizedSuffixArray (suffix-array.js) — Multi-Document Suffix Array
// ============================================================================

/// GeneralizedSuffixArray indexing multiple documents concatenated with unique
/// separator sentinels (`0x00`), enabling O(N) longest common substring across
/// all documents and multi-document substring search.
pub struct GeneralizedSuffixArray {
    combined: []u8,
    doc_ids: []usize, // document id for each position in `combined` (sentinel = doc_count)
    array: []usize,
    lcp: []usize,
    doc_count: usize,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Build a GeneralizedSuffixArray over a slice of document byte slices.
    pub static fn init(allocator: std.mem.Allocator, docs: []const []const u8): GeneralizedSuffixArray! {
        let total_len: usize = 0;
        let d: usize = 0;
        while (d < docs.len) : (d += 1) {
            total_len += docs[d].len + 1; // +1 for sentinel separator
        }

        let combined = try unsafe { allocator.alloc(u8, total_len) };
        let doc_ids = try unsafe { allocator.alloc(usize, total_len) };

        let pos: usize = 0;
        d = 0;
        while (d < docs.len) : (d += 1) {
            const doc = docs[d];
            let j: usize = 0;
            while (j < doc.len) : (j += 1) {
                combined[pos] = doc[j];
                doc_ids[pos] = d;
                pos += 1;
            }
            combined[pos] = 0; // sentinel
            doc_ids[pos] = docs.len;
            pos += 1;
        }

        const sa = try buildSuffixArray(allocator, combined);
        const lcp = try buildLcpArray(allocator, combined, sa);

        return GeneralizedSuffixArray{
            combined: combined,
            doc_ids: doc_ids,
            array: sa,
            lcp: lcp,
            doc_count: docs.len,
            allocator: allocator,
        };
    }

    /// Free all allocated buffers.
    pub fn deinit(*_) {
        if (_.combined.len > 0) unsafe { _.allocator.free(_.combined); }
        if (_.doc_ids.len > 0) unsafe { _.allocator.free(_.doc_ids); }
        if (_.array.len > 0) unsafe { _.allocator.free(_.array); }
        if (_.lcp.len > 0) unsafe { _.allocator.free(_.lcp); }
        _.combined = [];
        _.doc_ids = [];
        _.array = [];
        _.lcp = [];
        _.doc_count = 0;
    }

    /// Number of indexed documents.
    pub fn documentCount(): usize {
        return _.doc_count;
    }

    /// Total combined length including sentinels.
    pub fn length(): usize {
        return _.combined.len;
    }

    /// Compute the longest common substring shared by ALL indexed documents
    /// using a sliding window over the suffix + LCP arrays.
    pub fn longestCommonSubstring(allocator: std.mem.Allocator): ([]const u8)! {
        if (_.doc_count == 0 || _.array.len == 0) return "";
        if (_.doc_count == 1) {
            // Single document: return everything before trailing sentinel
            return if (_.combined.len > 0) _.combined[0 .. _.combined.len - 1] else "";
        }

        let counts = try unsafe { allocator.alloc(usize, _.doc_count) };
        defer { unsafe { allocator.free(counts); } }
        @memset(counts, 0);

        let covered: usize = 0;
        let left: usize = 0;
        let right: usize = 0;
        let best_len: usize = 0;
        let best_pos: usize = 0;

        while (right < _.array.len) : (right += 1) {
            const doc_r = _.doc_ids[_.array[right]];
            if (doc_r < _.doc_count) {
                if (counts[doc_r] == 0) covered += 1;
                counts[doc_r] += 1;
            }

            while (covered == _.doc_count && left <= right) {
                // Compute min LCP across window (left+1..=right) clamped at sentinel
                let min_lcp: usize = std.math.maxInt(usize);
                let k: usize = left + 1;
                while (k <= right) : (k += 1) {
                    if (_.lcp[k] < min_lcp) min_lcp = _.lcp[k];
                }
                if (min_lcp != std.math.maxInt(usize) && min_lcp > best_len) {
                    // Trim at any sentinel byte (0)
                    const start_pos = _.array[left];
                    let valid_len: usize = 0;
                    while (valid_len < min_lcp && start_pos + valid_len < _.combined.len && _.combined[start_pos + valid_len] != 0) {
                        valid_len += 1;
                    }
                    if (valid_len > best_len) {
                        best_len = valid_len;
                        best_pos = start_pos;
                    }
                }

                const doc_l = _.doc_ids[_.array[left]];
                if (doc_l < _.doc_count) {
                    counts[doc_l] -= 1;
                    if (counts[doc_l] == 0) covered -= 1;
                }
                left += 1;
            }
        }

        return _.combined[best_pos .. best_pos + best_len];
    }

    /// Find all unique document IDs that contain `pattern`.
    pub fn findDocumentsContaining(allocator: std.mem.Allocator, pattern: []const u8): ([]usize)! {
        let out = ManagedVec<usize>.init(allocator);
        if (pattern.len == 0 || _.doc_count == 0) return try out.toOwnedSlice();

        let seen = try unsafe { allocator.alloc(bool, _.doc_count) };
        defer { unsafe { allocator.free(seen); } }
        @memset(seen, false);

        // Binary search range matching `pattern`
        let lo: usize = 0;
        let hi: usize = _.array.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const s = _.combined[_.array[mid]..];
            const cl = if (s.len < pattern.len) s.len else pattern.len;
            const ord = std.mem.order(u8, s[0..cl], pattern[0..cl]);
            if (ord == .lt || (ord == .eq && s.len < pattern.len)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }

        let idx = lo;
        while (idx < _.array.len) : (idx += 1) {
            const start = _.array[idx];
            if (start + pattern.len > _.combined.len) break;
            if (!std.mem.eql(u8, _.combined[start .. start + pattern.len], pattern)) break;
            // Ensure match does not cross a sentinel
            let crosses: bool = false;
            let j: usize = 0;
            while (j < pattern.len) : (j += 1) {
                if (_.combined[start + j] == 0) {
                    crosses = true;
                    break;
                }
            }
            if (!crosses) {
                const d = _.doc_ids[start];
                if (d < _.doc_count && !seen[d]) {
                    seen[d] = true;
                    try out.push(d);
                }
            }
        }
        return try out.toOwnedSlice();
    }
}
