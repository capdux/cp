// Common set-theoretic helpers, parsing, formatting, and combinatorics for `EnumSet<T>`,
// mirroring `enumset/src/impl_set_common.rs` & `macros.rs`.

const std = @import("std");
import { EnumMeta } from "./traits.cp";
import { EnumSet } from "./impl_set.cp";

/// Parses a separator-delimited list of enum variant names (e.g. `"Read | Write"` or `"Read,Write"`)
/// into an `EnumSet<T>`. Ignores surrounding ASCII whitespace around tokens.
/// Returns `null` if any non-empty token does not match a declared variant of `T`.
pub fn parseEnumSet(comptime T: type, text: []const u8, sep: u8): EnumSet<T>? {
    let set = EnumSet(T).empty();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) {
        if (i == text.len or text[i] == sep) {
            const raw = text[start..i];
            const trimmed = std.mem.trim(u8, raw, " \t\r\n");
            if (trimmed.len > 0) {
                if (v := EnumMeta(T).fromName(trimmed)) {
                    * = set.insert(v);
                } else {
                    return null;
                }
            }
            start = i + 1;
        }
        i += 1;
    }
    return set;
}

/// Computes the Hamming distance (number of differing variants) between two `EnumSet<T>` values.
pub fn hammingDistance(comptime T: type, a: EnumSet<T>, b: EnumSet<T>): usize {
    return a.symmetricDifference(b).len();
}

/// Computes the Jaccard similarity coefficient `|A ∩ B| / |A ∪ B|` in `[0.0, 1.0]`.
/// Returns `1.0` when both sets are empty.
pub fn jaccardSimilarity(comptime T: type, a: EnumSet<T>, b: EnumSet<T>): f64 {
    const u_len = a.unionWith(b).len();
    if (u_len == 0) return 1.0;
    const i_len = a.intersection(b).len();
    return @as(f64, @floatFromInt(i_len)) / @as(f64, @floatFromInt(u_len));
}

/// Returns the union of a slice of `EnumSet<T>` values.
pub fn unionAll(comptime T: type, sets: []const EnumSet<T>): EnumSet<T> {
    let acc = EnumSet(T).empty();
    for (s of sets) {
        acc.insertAll(s);
    }
    return acc;
}

/// Returns the intersection of a slice of `EnumSet<T>` values (or `empty()` if `sets` is empty).
pub fn intersectionAll(comptime T: type, sets: []const EnumSet<T>): EnumSet<T> {
    if (sets.len == 0) return EnumSet(T).empty();
    let acc = sets[0];
    for (i of 1..sets.len) {
        acc = acc.intersection(sets[i]);
    }
    return acc;
}

/// Returns true if every pair of sets in `sets` is pairwise disjoint.
pub fn arePairwiseDisjoint(comptime T: type, sets: []const EnumSet<T>): bool {
    let seen = EnumSet(T).empty();
    for (s of sets) {
        if (!seen.isDisjoint(s)) return false;
        seen.insertAll(s);
    }
    return true;
}

/// Builds an `EnumSet<T>` containing 2 variants (macro replacement for `enum_set!(A | B)`).
pub fn enumSet2(comptime T: type, a: T, b: T): EnumSet<T> {
    let s = EnumSet(T).only(a);
    * = s.insert(b);
    return s;
}

/// Builds an `EnumSet<T>` containing 3 variants (macro replacement for `enum_set!(A | B | C)`).
pub fn enumSet3(comptime T: type, a: T, b: T, c: T): EnumSet<T> {
    let s = EnumSet(T).only(a);
    * = s.insert(b);
    * = s.insert(c);
    return s;
}

/// Builds an `EnumSet<T>` containing 4 variants (macro replacement for `enum_set!(A | B | C | D)`).
pub fn enumSet4(comptime T: type, a: T, b: T, c: T, d: T): EnumSet<T> {
    let s = EnumSet(T).only(a);
    * = s.insert(b);
    * = s.insert(c);
    * = s.insert(d);
    return s;
}

/// Builds an `EnumSet<T>` containing all variants in the closed range `[lo, hi]` (by bit index).
pub fn enumSetRange(comptime T: type, lo: T, hi: T): EnumSet<T> {
    const start_idx = EnumMeta(T).toBitIndex(lo);
    const end_idx = EnumMeta(T).toBitIndex(hi);
    let s = EnumSet(T).empty();
    if (start_idx > end_idx) return s;
    let i = start_idx;
    while (i <= end_idx and i < EnumMeta(T).VARIANT_COUNT) {
        * = s.insert(EnumMeta(T).fromBitIndex(i));
        i += 1;
    }
    return s;
}

/// Subsets iterator that enumerates all `2^|S|` subsets of a given `EnumSet<T>` (for `BIT_WIDTH <= 64`).
pub struct SubsetIter64 {
    mask: u64,
    cur: u64,
    done: bool,

    pub static fn init(mask: u64): SubsetIter64 {
        return SubsetIter64 { mask: mask, cur: 0, done: false };
    }

    /// Yields the next subset bitmask (starting with `0` and ending with `mask`), or `null` when finished.
    pub fn next(*_): u64? {
        if (_.done) return null;
        const out = _.cur;
        if (_.cur == _.mask) {
            _.done = true;
        } else {
            // Gosper / submask enumeration trick: next submask in ascending order
            _.cur = (_.cur -% _.mask) & _.mask;
        }
        return out;
    }
}

/// Returns the rank (0-based position) of variant `v` among the elements currently present in `set`,
/// or `null` if `v` is not in `set`.
pub fn variantRank(comptime T: type, set: EnumSet<T>, v: T): usize? {
    if (!set.contains(v)) return null;
    const target = EnumMeta(T).toBitIndex(v);
    let rank: usize = 0;
    let it = set.iter();
    while (cur := it.next()) {
        if (EnumMeta(T).toBitIndex(cur) == target) return rank;
        rank += 1;
    }
    return null;
}

/// Computes the symmetric difference across a slice of `EnumSet<T>` values (XOR-fold).
pub fn xorAll(comptime T: type, sets: []const EnumSet<T>): EnumSet<T> {
    let acc = EnumSet(T).empty();
    for (s of sets) {
        acc = acc.symmetricDifference(s);
    }
    return acc;
}

/// Partition result splitting `set` into `(matching, non_matching)` by predicate.
pub struct PartitionResult<T> {
    pub matched: EnumSet<T>,
    pub unmatched: EnumSet<T>,
}

/// Partitions `set` into two disjoint `EnumSet<T>` values according to `pred`.
pub fn partitionSet(comptime T: type, set: EnumSet<T>, pred: *const fn (T) bool): PartitionResult<T> {
    let m = EnumSet(T).empty();
    let u = EnumSet(T).empty();
    let it = set.iter();
    while (v := it.next()) {
        if (pred(v)) {
            * = m.insert(v);
        } else {
            * = u.insert(v);
        }
    }
    return PartitionResult<T> { matched: m, unmatched: u };
}
