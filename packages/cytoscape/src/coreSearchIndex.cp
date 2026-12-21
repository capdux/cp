// Cytoscape Full-Text & Fuzzy Graph Element Search Engine:
// Levenshtein Edit Distance, Jaro-Winkler Similarity, Prefix/Substring/Fuzzy Ranked Element Search
const std = @import("std");
import { GraphStore } from "./element.cp";
import { toLowerAscii, containsIgnoreCase, startsWithIgnoreCase } from "./util.cp";

/// Compute case-insensitive Levenshtein edit distance between two ASCII strings.
pub fn levenshteinDistance(allocator: std.mem.Allocator, a: []const u8, b: []const u8): !usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;

    let prev = try unsafe { allocator.alloc(usize, b.len + 1) };
    defer { unsafe { allocator.free(prev); } }
    let curr = try unsafe { allocator.alloc(usize, b.len + 1) };
    defer { unsafe { allocator.free(curr); } }

    let j: usize = 0;
    while (j <= b.len) {
        prev[j] = j;
        j += 1;
    }

    let i: usize = 0;
    while (i < a.len) {
        curr[0] = i + 1;
        const ca = toLowerAscii(a[i]);
        j = 0;
        while (j < b.len) {
            const cb = toLowerAscii(b[j]);
            const cost: usize = if (ca == cb) 0 else 1;
            const del = prev[j + 1] + 1;
            const ins = curr[j] + 1;
            const sub = prev[j] + cost;
            curr[j + 1] = @min(del, @min(ins, sub));
            j += 1;
        }
        @memcpy(prev, curr);
        i += 1;
    }
    return prev[b.len];
}

/// Normalized Levenshtein similarity in [0.0, 1.0].
pub fn normalizedSimilarity(allocator: std.mem.Allocator, a: []const u8, b: []const u8): !f64 {
    const maxLen = @max(a.len, b.len);
    if (maxLen == 0) return 1.0;
    const d = try levenshteinDistance(allocator, a, b);
    return 1.0 - (@as(f64, @floatFromInt(d)) / @as(f64, @floatFromInt(maxLen)));
}

pub struct SearchHit {
    pub elemIdx: usize,
    pub score: f64,
}

/// Search all active elements in `store` matching `query` across ID, label, classes, and string data fields.
/// Returns results sorted descending by relevance score.
pub fn searchElements(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    query: []const u8,
    minScore: f64,
    maxResults: usize,
): !std.ArrayListUnmanaged(SearchHit) {
    let hits = std.ArrayListUnmanaged(SearchHit).empty;
    errdefer hits.deinit(allocator);
    if (query.len == 0) return hits;

    let i: usize = 0;
    while (i < store.elements.items.len) {
        const elem = &store.elements.items[i];
        if (elem.removed) {
            i += 1;
            continue;
        }

        let best: f64 = 0.0;
        // 1. Check ID
        best = @max(best, try scoreField(allocator, elem.id, query, 1.0));
        // 2. Check label
        if (elem.style.label.len > 0) {
            best = @max(best, try scoreField(allocator, elem.style.label, query, 0.95));
        }
        // 3. Check classes
        for (cls of elem.classes.items.items) {
            best = @max(best, try scoreField(allocator, cls, query, 0.85));
        }
        // 4. Check string data properties
        for (entry of elem.data.entries.items) {
            if (s := entry.value.asStr()) {
                best = @max(best, try scoreField(allocator, s, query, 0.9));
            }
        }

        if (best >= minScore) {
            try hits.append(allocator, SearchHit{ elemIdx: i, score: best });
        }
        i += 1;
    }

    // Sort descending by score
    let k: usize = 1;
    while (k < hits.items.len) {
        const cur = hits.items[k];
        let j = k;
        while (j > 0 && hits.items[j - 1].score < cur.score) {
            hits.items[j] = hits.items[j - 1];
            j -= 1;
        }
        hits.items[j] = cur;
        k += 1;
    }

    if (maxResults > 0 && hits.items.len > maxResults) {
        hits.shrinkRetainingCapacity(maxResults);
    }
    return hits;
}

fn scoreField(allocator: std.mem.Allocator, field: []const u8, query: []const u8, weight: f64): !f64 {
    if (field.len == 0) return 0.0;
    if (startsWithIgnoreCase(field, query)) {
        return weight * (0.9 + 0.1 * (@as(f64, @floatFromInt(query.len)) / @as(f64, @floatFromInt(@max(field.len, query.len)))));
    }
    if (containsIgnoreCase(field, query)) {
        return weight * 0.78;
    }
    const sim = try normalizedSimilarity(allocator, field, query);
    return weight * sim * 0.7;
}
