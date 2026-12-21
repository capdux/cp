// Mnemonist 0.40.8 — InvertedIndex, PassjoinIndex & SymSpell
// Migrated from inverted-index.js, passjoin-index.js, symspell.js.
// Full-text tokenized inverted index, pigeonhole edit-distance join index,
// and Symmetric Delete spelling correction engine.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";
import { levenshteinDistance, boundedLevenshtein } from "./utils.cp";

// ============================================================================
// 1. InvertedIndex (inverted-index.js) — Tokenized Document Search Index
// ============================================================================

/// Default ASCII alphanumeric lowercase tokenizer splitting on non-alphanumeric bytes.
pub fn defaultTokenize(allocator: std.mem.Allocator, text: []const u8): ([][]u8)! {
    let tokens: std.ArrayListUnmanaged([]u8) = .empty;
    let i: usize = 0;
    while (i < text.len) {
        while (i < text.len && !std.ascii.isAlphanumeric(text[i])) : (i += 1) {}
        const start = i;
        while (i < text.len && std.ascii.isAlphanumeric(text[i])) : (i += 1) {}
        if (i > start) {
            let tok = try unsafe { allocator.alloc(u8, i - start) };
            let k: usize = 0;
            while (k < tok.len) : (k += 1) {
                let c = text[start + k];
                if (c >= 'A' && c <= 'Z') c += 32;
                tok[k] = c;
            }
            try tokens.append(allocator, tok);
        }
    }
    return try tokens.toOwnedSlice(allocator);
}

/// InvertedIndex<V>: maps extracted tokens to lists of document IDs/values,
/// supporting `add`, `get`, `andQuery` (conjunctive), and `orQuery` (disjunctive).
pub struct InvertedIndex<V> {
    docs: std.ArrayListUnmanaged(V) = .empty,
    postings: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)) = .empty,
    term_map: std.StringHashMapUnmanaged(usize) = .empty,
    owned_terms: std.ArrayListUnmanaged([]u8) = .empty,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty InvertedIndex.
    pub static fn init(allocator: std.mem.Allocator): InvertedIndex<V> {
        return InvertedIndex<V>{
            docs: .empty,
            postings: .empty,
            term_map: .empty,
            owned_terms: .empty,
            allocator: allocator,
        };
    }

    /// Free all posting lists, owned terms, and document storage.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.postings.items.len) : (i += 1) {
            _.postings.items[i].deinit(_.allocator);
        }
        _.postings.deinit(_.allocator);
        i = 0;
        while (i < _.owned_terms.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_terms.items[i]); }
        }
        _.owned_terms.deinit(_.allocator);
        _.term_map.deinit(_.allocator);
        _.docs.deinit(_.allocator);
    }

    /// Number of indexed documents.
    pub fn size(): usize {
        return _.docs.items.len;
    }

    /// Number of distinct indexed terms (vocabulary size).
    pub fn dimension(): usize {
        return _.term_map.count();
    }

    /// Index a document `doc` using its searchable `text` (tokenized automatically).
    pub fn add(*_, text: []const u8, doc: V)! {
        const doc_id = _.docs.items.len;
        try _.docs.append(_.allocator, doc);

        const toks = try defaultTokenize(_.allocator, text);
        defer {
            let t_i: usize = 0;
            while (t_i < toks.len) : (t_i += 1) {
                unsafe { _.allocator.free(toks[t_i]); }
            }
            unsafe { _.allocator.free(toks); }
        }

        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            const tok = toks[i];
            if (p_idx := _.term_map.get(tok)) {
                let list = &_.postings.items[p_idx];
                // Avoid duplicate doc_id in same posting list (postings stay sorted ascending)
                if (list.items.len == 0 || list.items[list.items.len - 1] != doc_id) {
                    try list.append(_.allocator, doc_id);
                }
            } else {
                const owned = try unsafe { _.allocator.alloc(u8, tok.len) };
                @memcpy(owned, tok);
                const p_idx = _.postings.items.len;
                let list: std.ArrayListUnmanaged(usize) = .empty;
                try list.append(_.allocator, doc_id);
                try _.postings.append(_.allocator, list);
                try _.owned_terms.append(_.allocator, owned);
                try _.term_map.put(_.allocator, owned, p_idx);
            }
        }
    }

    /// Index a document `doc` with pre-split explicit `tokens`.
    pub fn addTokens(*_, tokens: []const []const u8, doc: V)! {
        const doc_id = _.docs.items.len;
        try _.docs.append(_.allocator, doc);

        let i: usize = 0;
        while (i < tokens.len) : (i += 1) {
            const tok = tokens[i];
            if (p_idx := _.term_map.get(tok)) {
                let list = &_.postings.items[p_idx];
                if (list.items.len == 0 || list.items[list.items.len - 1] != doc_id) {
                    try list.append(_.allocator, doc_id);
                }
            } else {
                const owned = try unsafe { _.allocator.alloc(u8, tok.len) };
                @memcpy(owned, tok);
                const p_idx = _.postings.items.len;
                let list: std.ArrayListUnmanaged(usize) = .empty;
                try list.append(_.allocator, doc_id);
                try _.postings.append(_.allocator, list);
                try _.owned_terms.append(_.allocator, owned);
                try _.term_map.put(_.allocator, owned, p_idx);
            }
        }
    }

    /// Retrieve all documents matching a single normalized `term`.
    pub fn get(allocator: std.mem.Allocator, term: []const u8): ([]V)! {
        let out: std.ArrayListUnmanaged(V) = .empty;
        if (p_idx := _.term_map.get(term)) {
            const ids = _.postings.items[p_idx].items;
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                try out.append(allocator, _.docs.items[ids[i]]);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Conjunctive (AND) query: return documents matching EVERY token in `query`.
    pub fn andQuery(allocator: std.mem.Allocator, query: []const u8): ([]V)! {
        let out: std.ArrayListUnmanaged(V) = .empty;
        const toks = try defaultTokenize(allocator, query);
        defer {
            let t_i: usize = 0;
            while (t_i < toks.len) : (t_i += 1) {
                unsafe { allocator.free(toks[t_i]); }
            }
            unsafe { allocator.free(toks); }
        }
        if (toks.len == 0) return try out.toOwnedSlice(allocator);

        // Start with posting list of first token
        const first_p = _.term_map.get(toks[0]) ?? return try out.toOwnedSlice(allocator);
        let current: std.ArrayListUnmanaged(usize) = .empty;
        defer current.deinit(allocator);
        try current.appendSlice(allocator, _.postings.items[first_p].items);

        // Intersect with each subsequent token's sorted posting list
        let t: usize = 1;
        while (t < toks.len && current.items.len > 0) : (t += 1) {
            const p_opt = _.term_map.get(toks[t]);
            if (p_opt == null) {
                current.clearRetainingCapacity();
                break;
            }
            const next_ids = _.postings.items[p_opt.?].items;
            let intersected = ManagedVec<usize>.init(allocator);
            let a: usize = 0;
            let b: usize = 0;
            while (a < current.items.len && b < next_ids.len) {
                if (current.items[a] < next_ids[b]) {
                    a += 1;
                } else if (next_ids[b] < current.items[a]) {
                    b += 1;
                } else {
                    try intersected.push(current.items[a]);
                    a += 1;
                    b += 1;
                }
            }
            current.deinit(allocator);
            current = intersected;
        }

        let i: usize = 0;
        while (i < current.items.len) : (i += 1) {
            try out.append(allocator, _.docs.items[current.items[i]]);
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Disjunctive (OR) query: return all unique documents matching ANY token in `query`.
    pub fn orQuery(allocator: std.mem.Allocator, query: []const u8): ([]V)! {
        let out: std.ArrayListUnmanaged(V) = .empty;
        const toks = try defaultTokenize(allocator, query);
        defer {
            let t_i: usize = 0;
            while (t_i < toks.len) : (t_i += 1) {
                unsafe { allocator.free(toks[t_i]); }
            }
            unsafe { allocator.free(toks); }
        }
        if (toks.len == 0 || _.docs.items.len == 0) return try out.toOwnedSlice(allocator);

        let seen = try unsafe { allocator.alloc(bool, _.docs.items.len) };
        defer { unsafe { allocator.free(seen); } }
        @memset(seen, false);

        let t: usize = 0;
        while (t < toks.len) : (t += 1) {
            if (p_idx := _.term_map.get(toks[t])) {
                const ids = _.postings.items[p_idx].items;
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    const id = ids[i];
                    if (!seen[id]) {
                        seen[id] = true;
                        try out.append(allocator, _.docs.items[id]);
                    }
                }
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Default search alias (delegates to `andQuery`).
    pub fn search(allocator: std.mem.Allocator, query: []const u8): ([]V)! {
        return try _.andQuery(allocator, query);
    }

    /// Clear all indexed documents and terms.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.postings.items.len) : (i += 1) {
            _.postings.items[i].deinit(_.allocator);
        }
        _.postings.clearRetainingCapacity();
        i = 0;
        while (i < _.owned_terms.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_terms.items[i]); }
        }
        _.owned_terms.clearRetainingCapacity();
        _.term_map.clearRetainingCapacity();
        _.docs.clearRetainingCapacity();
    }
}

// ============================================================================
// 2. PassjoinIndex (passjoin-index.js) — Pigeonhole Edit-Distance Join Index
// ============================================================================

/// Match returned by `PassjoinIndex.search`.
pub struct PassjoinMatch {
    item: []const u8,
    distance: usize,
}

/// Segment partition key `(str_len, part_idx, segment_bytes)` stored in Passjoin inverted index.
struct PassjoinBucket {
    doc_ids: std.ArrayListUnmanaged(usize) = .empty,
}

/// PassjoinIndex: exact edit-distance similarity search index based on the
/// Pass-Join algorithm (Li et al., VLDB 2012). Partitions each indexed string
/// of length `L` into `k + 1` disjoint segments so that any string within
/// Levenshtein distance `k` MUST share at least one exact segment!
pub struct PassjoinIndex {
    max_distance: usize,
    items: std.ArrayListUnmanaged([]const u8) = .empty,
    /// Maps formatted segment key "<len>:<part>:<segment>" -> bucket index
    seg_map: std.StringHashMapUnmanaged(usize) = .empty,
    buckets: std.ArrayListUnmanaged(PassjoinBucket) = .empty,
    owned_keys: std.ArrayListUnmanaged([]u8) = .empty,
    min_len: usize = std.math.maxInt(usize),
    max_len: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a PassjoinIndex configured for maximum edit distance `max_distance` (default 1).
    pub static fn init(allocator: std.mem.Allocator, max_distance: usize = 1): PassjoinIndex {
        return PassjoinIndex{
            max_distance: max_distance,
            items: .empty,
            seg_map: .empty,
            buckets: .empty,
            owned_keys: .empty,
            min_len: std.math.maxInt(usize),
            max_len: 0,
            allocator: allocator,
        };
    }

    /// Free all buckets, segment keys, and item references.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].doc_ids.deinit(_.allocator);
        }
        _.buckets.deinit(_.allocator);
        i = 0;
        while (i < _.owned_keys.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_keys.items[i]); }
        }
        _.owned_keys.deinit(_.allocator);
        _.seg_map.deinit(_.allocator);
        _.items.deinit(_.allocator);
    }

    /// Number of indexed strings.
    pub fn size(): usize {
        return _.items.items.len;
    }

    /// Configured maximum edit distance `k`.
    pub fn maxDist(): usize {
        return _.max_distance;
    }

    /// Build composite key `<len>:<part>:<segment>`.
    static fn makeSegmentKey(allocator: std.mem.Allocator, str_len: usize, part: usize, seg: []const u8): ([]u8)! {
        return try std.fmt.allocPrint(allocator, "{d}:{d}:{s}", .{ str_len, part, seg });
    }

    /// Add `item` to the PassjoinIndex, indexing all `k + 1` pigeonhole segments.
    pub fn add(*_, item: []const u8)! {
        const id = _.items.items.len;
        try _.items.append(_.allocator, item);
        if (item.len < _.min_len) _.min_len = item.len;
        if (item.len > _.max_len) _.max_len = item.len;

        const parts = _.max_distance + 1;
        const base_len = item.len / parts;
        const extra = item.len % parts;

        let offset: usize = 0;
        let p: usize = 0;
        while (p < parts) : (p += 1) {
            const add_one: usize = if (p < extra) 1 else 0;
            const seg_len = base_len + add_one;
            const seg = item[offset .. offset + seg_len];
            offset += seg_len;

            const key = try PassjoinIndex.makeSegmentKey(_.allocator, item.len, p, seg);
            if (b_idx := _.seg_map.get(key)) {
                unsafe { _.allocator.free(key); }
                try _.buckets.items[b_idx].doc_ids.append(_.allocator, id);
            } else {
                const b_idx = _.buckets.items.len;
                let bucket = PassjoinBucket{ doc_ids: .empty };
                try bucket.doc_ids.append(_.allocator, id);
                try _.buckets.append(_.allocator, bucket);
                try _.owned_keys.append(_.allocator, key);
                try _.seg_map.put(_.allocator, key, b_idx);
            }
        }
    }

    /// Search for all indexed strings within `_.max_distance` Levenshtein edits of `query`.
    pub fn search(allocator: std.mem.Allocator, query: []const u8): ([]PassjoinMatch)! {
        let out: std.ArrayListUnmanaged(PassjoinMatch) = .empty;
        if (_.items.items.len == 0) return try out.toOwnedSlice(allocator);

        const k = _.max_distance;
        const parts = k + 1;
        const qlen = query.len;
        const min_cand_len = if (qlen > k) qlen - k else 0;
        const max_cand_len = qlen + k;

        let checked = try unsafe { allocator.alloc(bool, _.items.items.len) };
        defer { unsafe { allocator.free(checked); } }
        @memset(checked, false);

        const low_len = if (min_cand_len > _.min_len) min_cand_len else _.min_len;
        const high_len = if (max_cand_len < _.max_len) max_cand_len else _.max_len;
        if (low_len > high_len) return try out.toOwnedSlice(allocator);

        let cand_len = low_len;
        while (cand_len <= high_len) : (cand_len += 1) {
            const base_len = cand_len / parts;
            const extra = cand_len % parts;
            let part_start: usize = 0;
            let p: usize = 0;
            while (p < parts) : (p += 1) {
                const add_one: usize = if (p < extra) 1 else 0;
            const seg_len = base_len + add_one;
                // Multi-match-aware substring window in `query` for part `p`
                const min_pos = if (part_start > p) part_start - p else 0;
                const max_pos_raw = part_start + p;
                const max_pos = if (max_pos_raw + seg_len <= qlen) max_pos_raw else (if (qlen >= seg_len) qlen - seg_len else 0);

                if (seg_len <= qlen && min_pos <= max_pos) {
                    let pos = min_pos;
                    while (pos <= max_pos) : (pos += 1) {
                        const sub = query[pos .. pos + seg_len];
                        const key = try PassjoinIndex.makeSegmentKey(allocator, cand_len, p, sub);
                        defer { unsafe { allocator.free(key); } }

                        if (b_idx := _.seg_map.get(key)) {
                            const ids = _.buckets.items[b_idx].doc_ids.items;
                            let idx_i: usize = 0;
                            while (idx_i < ids.len) : (idx_i += 1) {
                                const doc_id = ids[idx_i];
                                if (!checked[doc_id]) {
                                    checked[doc_id] = true;
                                    const candidate = _.items.items[doc_id];
                                    if (dist := boundedLevenshtein(query, candidate, k)) {
                                        try out.append(allocator, PassjoinMatch{
                                            item: candidate,
                                            distance: dist,
                                        });
                                    }
                                }
                            }
                        }
                    }
                }
                part_start += seg_len;
            }
        }

        let res = try out.toOwnedSlice(allocator);
        // Sort ascending by distance
        let i: usize = 1;
        while (i < res.len) : (i += 1) {
            const cur = res[i];
            let j = i;
            while (j > 0 && res[j - 1].distance > cur.distance) : (j -= 1) {
                res[j] = res[j - 1];
            }
            res[j] = cur;
        }
        return res;
    }

    /// Clear all indexed entries.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].doc_ids.deinit(_.allocator);
        }
        _.buckets.clearRetainingCapacity();
        i = 0;
        while (i < _.owned_keys.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_keys.items[i]); }
        }
        _.owned_keys.clearRetainingCapacity();
        _.seg_map.clearRetainingCapacity();
        _.items.clearRetainingCapacity();
        _.min_len = std.math.maxInt(usize);
        _.max_len = 0;
    }
}

// ============================================================================
// 3. SymSpell (symspell.js) — Symmetric Delete Spelling Correction
// ============================================================================

/// Configuration options for SymSpell.
pub struct SymSpellOptions {
    max_distance: usize = 2,
    prefix_length: usize = 7,
}

/// Spelling suggestion match returned by `SymSpell.search`.
pub struct SymSpellMatch {
    term: []const u8,
    distance: usize,
    frequency: usize,
}

/// Internal bucket of dictionary term IDs sharing a deleted-character key.
struct SymDeleteBucket {
    term_ids: std.ArrayListUnmanaged(usize) = .empty,
}

/// SymSpell: Symmetric Delete spelling correction algorithm achieving 1000x+
/// speedup over brute-force edit distance by pre-generating delete-only
/// variants of dictionary terms up to `max_distance`.
pub struct SymSpell {
    max_distance: usize = 2,
    prefix_length: usize = 7,
    terms: std.ArrayListUnmanaged([]const u8) = .empty,
    freqs: std.ArrayListUnmanaged(usize) = .empty,
    exact_map: std.StringHashMapUnmanaged(usize) = .empty,
    deletes_map: std.StringHashMapUnmanaged(usize) = .empty,
    delete_buckets: std.ArrayListUnmanaged(SymDeleteBucket) = .empty,
    owned_deletes: std.ArrayListUnmanaged([]u8) = .empty,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a SymSpell index with `SymSpellOptions` (default max_distance=2, prefix_length=7).
    pub static fn init(allocator: std.mem.Allocator, opts: SymSpellOptions = SymSpellOptions{}): SymSpell {
        return SymSpell{
            max_distance: opts.max_distance,
            prefix_length: if (opts.prefix_length == 0) 7 else opts.prefix_length,
            terms: .empty,
            freqs: .empty,
            exact_map: .empty,
            deletes_map: .empty,
            delete_buckets: .empty,
            owned_deletes: .empty,
            allocator: allocator,
        };
    }

    /// Free all dictionary terms, delete buckets, and hash maps.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.delete_buckets.items.len) : (i += 1) {
            _.delete_buckets.items[i].term_ids.deinit(_.allocator);
        }
        _.delete_buckets.deinit(_.allocator);
        i = 0;
        while (i < _.owned_deletes.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_deletes.items[i]); }
        }
        _.owned_deletes.deinit(_.allocator);
        _.deletes_map.deinit(_.allocator);
        _.exact_map.deinit(_.allocator);
        _.terms.deinit(_.allocator);
        _.freqs.deinit(_.allocator);
    }

    /// Number of unique dictionary words indexed.
    pub fn size(): usize {
        return _.terms.items.len;
    }

    /// Configured maximum edit distance.
    pub fn maxDist(): usize {
        return _.max_distance;
    }

    /// Generate all unique single-to-`max_d` deletion variants of `word` into `out`.
    static fn generateDeletes(
        allocator: std.mem.Allocator,
        word: []const u8,
        max_d: usize,
        out: *std.ArrayListUnmanaged([]u8),
    )! {
        let seen: std.StringHashMapUnmanaged(u8) = .empty;
        defer seen.deinit(allocator);

        let queue: std.ArrayListUnmanaged([]u8) = .empty;
        defer {
            let qi: usize = 0;
            while (qi < queue.items.len) : (qi += 1) {
                unsafe { allocator.free(queue.items[qi]); }
            }
            queue.deinit(allocator);
        }
        let depths: std.ArrayListUnmanaged(usize) = .empty;
        defer depths.deinit(allocator);

        const initial = try unsafe { allocator.alloc(u8, word.len) };
        @memcpy(initial, word);
        try queue.append(allocator, initial);
        try depths.append(allocator, 0);

        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const cur = queue.items[head];
            const d = depths.items[head];
            if (d >= max_d || cur.len == 0) continue;

            let i: usize = 0;
            while (i < cur.len) : (i += 1) {
                let del_buf = try unsafe { allocator.alloc(u8, cur.len - 1) };
                if (i > 0) @memcpy(del_buf[0..i], cur[0..i]);
                if (i + 1 < cur.len) @memcpy(del_buf[i..], cur[i + 1 ..]);

                if (seen.contains(del_buf)) {
                    unsafe { allocator.free(del_buf); }
                    continue;
                }
                try out.append(allocator, del_buf);
                try seen.put(allocator, del_buf, 1);

                if (d + 1 < max_d) {
                    let q_copy = try unsafe { allocator.alloc(u8, del_buf.len) };
                    @memcpy(q_copy, del_buf);
                    try queue.append(allocator, q_copy);
                    try depths.append(allocator, d + 1);
                }
            }
        }
    }

    /// Add `term` to the dictionary (or increment its frequency if already present).
    pub fn add(*_, term: []const u8, frequency: usize = 1)! {
        if (existing_id := _.exact_map.get(term)) {
            _.freqs.items[existing_id] += frequency;
            return;
        }
        const term_id = _.terms.items.len;
        try _.terms.append(_.allocator, term);
        try _.freqs.append(_.allocator, frequency);
        try _.exact_map.put(_.allocator, term, term_id);

        // Index deletes of the prefix up to `prefix_length`
        const pref = if (term.len > _.prefix_length) term[0.._.prefix_length] else term;
        let deletes = ManagedVec<[]u8>.init(_.allocator);
        try SymSpell.generateDeletes(_.allocator, pref, _.max_distance, *deletes);

        // Also index `pref` itself if shorter than `term`
        if (pref.len < term.len) {
            let p_copy = try unsafe { _.allocator.alloc(u8, pref.len) };
            @memcpy(p_copy, pref);
            try deletes.push(p_copy);
        }

        let i: usize = 0;
        while (i < deletes.items.len) : (i += 1) {
            const del_key = deletes.items[i];
            if (b_idx := _.deletes_map.get(del_key)) {
                unsafe { _.allocator.free(del_key); }
                let list = &_.delete_buckets.items[b_idx].term_ids;
                if (list.items.len == 0 || list.items[list.items.len - 1] != term_id) {
                    try list.append(_.allocator, term_id);
                }
            } else {
                const b_idx = _.delete_buckets.items.len;
                let bucket = SymDeleteBucket{ term_ids: .empty };
                try bucket.term_ids.append(_.allocator, term_id);
                try _.delete_buckets.append(_.allocator, bucket);
                try _.owned_deletes.append(_.allocator, del_key);
                try _.deletes_map.put(_.allocator, del_key, b_idx);
            }
        }
    }

    /// Check if `term` exists verbatim in the dictionary.
    pub fn hasExact(term: []const u8): bool {
        return _.exact_map.contains(term);
    }

    /// Search for all dictionary terms within `edit_dist` (clamped to `_.max_distance`)
    /// of `query`, sorted by `(distance ASC, frequency DESC)`.
    pub fn search(allocator: std.mem.Allocator, query: []const u8, edit_dist_in: usize = 2): ([]SymSpellMatch)! {
        let out: std.ArrayListUnmanaged(SymSpellMatch) = .empty;
        if (_.terms.items.len == 0) return try out.toOwnedSlice(allocator);

        const max_d = if (edit_dist_in <= _.max_distance) edit_dist_in else _.max_distance;
        let visited = try unsafe { allocator.alloc(bool, _.terms.items.len) };
        defer { unsafe { allocator.free(visited); } }
        @memset(visited, false);

        // 1. Exact match check
        if (exact_id := _.exact_map.get(query)) {
            visited[exact_id] = true;
            try out.append(allocator, SymSpellMatch{
                term: _.terms.items[exact_id],
                distance: 0,
                frequency: _.freqs.items[exact_id],
            });
            if (max_d == 0) return try out.toOwnedSlice(allocator);
        }

        // 2. Check delete buckets for `query_prefix` and all its delete variants
        const q_pref = if (query.len > _.prefix_length) query[0.._.prefix_length] else query;
        let probes = ManagedVec<[]u8>.init(allocator);
        defer {
            let pi: usize = 0;
            while (pi < probes.items.len) : (pi += 1) {
                unsafe { allocator.free(probes.items[pi]); }
            }
            probes.deinit();
        }

        let qp_copy = try unsafe { allocator.alloc(u8, q_pref.len) };
        @memcpy(qp_copy, q_pref);
        try probes.push(qp_copy);
        try SymSpell.generateDeletes(allocator, q_pref, max_d, *probes);

        let p_i: usize = 0;
        while (p_i < probes.items.len) : (p_i += 1) {
            const probe = probes.items[p_i];

            // Probe against exact dictionary terms (covers deletions from query)
            if (exact_id := _.exact_map.get(probe)) {
                if (!visited[exact_id]) {
                    visited[exact_id] = true;
                    const cand = _.terms.items[exact_id];
                    if (d := boundedLevenshtein(query, cand, max_d)) {
                        try out.append(allocator, SymSpellMatch{
                            term: cand,
                            distance: d,
                            frequency: _.freqs.items[exact_id],
                        });
                    }
                }
            }

            // Probe against precomputed delete buckets
            if (b_idx := _.deletes_map.get(probe)) {
                const ids = _.delete_buckets.items[b_idx].term_ids.items;
                let k: usize = 0;
                while (k < ids.len) : (k += 1) {
                    const tid = ids[k];
                    if (!visited[tid]) {
                        visited[tid] = true;
                        const cand = _.terms.items[tid];
                        if (d := boundedLevenshtein(query, cand, max_d)) {
                            try out.append(allocator, SymSpellMatch{
                                term: cand,
                                distance: d,
                                frequency: _.freqs.items[tid],
                            });
                        }
                    }
                }
            }
        }

        // Sort by distance ascending, then frequency descending
        let res = try out.toOwnedSlice(allocator);
        let i: usize = 1;
        while (i < res.len) : (i += 1) {
            const cur = res[i];
            let j = i;
            while (j > 0 && (res[j - 1].distance > cur.distance || (res[j - 1].distance == cur.distance && res[j - 1].frequency < cur.frequency))) : (j -= 1) {
                res[j] = res[j - 1];
            }
            res[j] = cur;
        }
        return res;
    }

    /// Return the single best spelling suggestion for `query`, or null if none within `max_d`.
    pub fn bestSuggestion(allocator: std.mem.Allocator, query: []const u8, edit_dist: usize = 2): SymSpellMatch?! {
        const matches = try _.search(allocator, query, edit_dist);
        defer { unsafe { allocator.free(matches); } }
        if (matches.len == 0) return null;
        return matches[0];
    }

    /// Clear all dictionary words and delete indices.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.delete_buckets.items.len) : (i += 1) {
            _.delete_buckets.items[i].term_ids.deinit(_.allocator);
        }
        _.delete_buckets.clearRetainingCapacity();
        i = 0;
        while (i < _.owned_deletes.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_deletes.items[i]); }
        }
        _.owned_deletes.clearRetainingCapacity();
        _.deletes_map.clearRetainingCapacity();
        _.exact_map.clearRetainingCapacity();
        _.terms.clearRetainingCapacity();
        _.freqs.clearRetainingCapacity();
    }
}
