// Levenshtein & Damerau-Levenshtein (optimal string alignment) edit-distance scoring and fuzzy FST search.
const std = @import("std");
import { RawFst } from "./raw_fst.cp";
import { FstMap } from "./map.cp";

/// Computes exact Levenshtein edit distance (insert, delete, substitute) between `a` and `b`.
pub fn levenshteinDistance(alloc: std.mem.Allocator, a: []const u8, b: []const u8): !usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;

    let prev = try unsafe { alloc.alloc(usize, b.len + 1) };
    defer { unsafe { alloc.free(prev); } }
    let curr = try unsafe { alloc.alloc(usize, b.len + 1) };
    defer { unsafe { alloc.free(curr); } }

    for (j of 0..b.len + 1) {
        prev[j] = j;
    }
    for (i of 0..a.len) {
        curr[0] = i + 1;
        for (j of 0..b.len) {
            const cost: usize = if (a[i] == b[j]) 0 else 1;
            const del = prev[j + 1] + 1;
            const ins = curr[j] + 1;
            const sub = prev[j] + cost;
            curr[j + 1] = @min(del, @min(ins, sub));
        }
        @memcpy(prev, curr);
    }
    return prev[b.len];
}

/// Computes Optimal String Alignment (restricted Damerau-Levenshtein) distance allowing
/// adjacent character transpositions (e.g. "ab" <-> "ba" has distance 1).
pub fn damerauDistance(alloc: std.mem.Allocator, a: []const u8, b: []const u8): !usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;

    const cols = b.len + 1;
    let prev2 = try unsafe { alloc.alloc(usize, cols) };
    defer { unsafe { alloc.free(prev2); } }
    let prev1 = try unsafe { alloc.alloc(usize, cols) };
    defer { unsafe { alloc.free(prev1); } }
    let curr = try unsafe { alloc.alloc(usize, cols) };
    defer { unsafe { alloc.free(curr); } }

    for (j of 0..cols) {
        prev1[j] = j;
        prev2[j] = 0;
    }
    for (i of 0..a.len) {
        curr[0] = i + 1;
        for (j of 0..b.len) {
            const cost: usize = if (a[i] == b[j]) 0 else 1;
            let best = @min(prev1[j + 1] + 1, @min(curr[j] + 1, prev1[j] + cost));
            if (i > 0 && j > 0 && a[i] == b[j - 1] && a[i - 1] == b[j]) {
                const trans = prev2[j - 1] + 1;
                if (trans < best) best = trans;
            }
            curr[j + 1] = best;
        }
        @memcpy(prev2, prev1);
        @memcpy(prev1, curr);
    }
    return prev1[b.len];
}

/// A fuzzy match result returned by `searchFstDamerau`.
pub struct FuzzyMatch {
    pub key: []u8,
    pub value: u64,
    pub distance: usize,
}

/// Frees a slice of `FuzzyMatch` entries.
pub fn freeFuzzyMatches(alloc: std.mem.Allocator, matches: []FuzzyMatch) {
    for (i of 0..matches.len) {
        unsafe { alloc.free(matches[i].key); }
    }
    unsafe { alloc.free(matches); }
}

/// Searches `fst` for all keys within Damerau-Levenshtein edit distance `<= max_dist` of `query`,
/// returning matches sorted by ascending distance (tie-broken lexicographically).
pub fn searchFstDamerau(
    alloc: std.mem.Allocator,
    fst: RawFst,
    query: []const u8,
    max_dist: usize,
): ![]FuzzyMatch {
    let out: std.ArrayListUnmanaged(FuzzyMatch) = .empty;
    errdefer {
        for (i of 0..out.items.len) {
            unsafe { alloc.free(out.items[i].key); }
        }
        out.deinit(alloc);
    }

    let st = try fst.stream(alloc);
    defer st.deinit();
    while (item := try st.next()) {
        // Length-difference lower bound pruning before running DP
        const len_diff = if (item.key.len >= query.len) item.key.len - query.len else query.len - item.key.len;
        if (len_diff > max_dist) continue;

        const d = try damerauDistance(alloc, query, item.key);
        if (d <= max_dist) {
            const dup = try unsafe { alloc.dupe(u8, item.key) };
            try out.append(alloc, FuzzyMatch {
                key: dup,
                value: item.output.val,
                distance: d,
            });
        }
    }

    // Sort by (distance asc, key asc)
    let items = out.items;
    if (items.len >= 2) {
        let i: usize = 1;
        while (i < items.len) {
            const cur = items[i];
            let j = i;
            while (j > 0 && (items[j - 1].distance > cur.distance ||
                (items[j - 1].distance == cur.distance && std.mem.order(u8, items[j - 1].key, cur.key) == .gt)))
            {
                items[j] = items[j - 1];
                j -= 1;
            }
            items[j] = cur;
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Returns the single closest key in `map` to `query` under Damerau-Levenshtein distance
/// (within `max_dist`), or `null` if no key is close enough.
pub fn closestFuzzyKey(
    alloc: std.mem.Allocator,
    map: FstMap,
    query: []const u8,
    max_dist: usize,
): !FuzzyMatch? {
    const all = try searchFstDamerau(alloc, map.raw, query, max_dist);
    if (all.len == 0) {
        unsafe { alloc.free(all); }
        return null;
    }
    const best = all[0];
    for (i of 1..all.len) {
        unsafe { alloc.free(all[i].key); }
    }
    unsafe { alloc.free(all); }
    return best;
}
