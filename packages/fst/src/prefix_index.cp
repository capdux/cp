// Autocomplete top-K weighted prefix search and order-statistic queries (floor/ceil/kth/rank).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { RawFst } from "./raw_fst.cp";
import { FstMap } from "./map.cp";
import { Automaton, LevenshteinAutomaton } from "./automaton.cp";
import { CompiledAddr, EMPTY_ADDRESS } from "./types.cp";

/// An owned autocomplete result with `(key, score)` returned by top-K queries.
pub struct TopKEntry {
    pub key: []u8,
    pub score: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
    }
}

/// Frees a slice of `TopKEntry` returned by `topKByPrefix` or `topKByLevenshtein`.
pub fn freeTopK(alloc: std.mem.Allocator, entries: []TopKEntry) {
    for (i of 0..entries.len) {
        unsafe { alloc.free(entries[i].key); }
    }
    unsafe { alloc.free(entries); }
}

fn insertTopK(
    alloc: std.mem.Allocator,
    list: *std.ArrayListUnmanaged(TopKEntry),
    k: usize,
    key: []const u8,
    score: u64,
): !void {
    if (k == 0) return;
    if (list.items.len == k && score <= list.items[k - 1].score) {
        return;
    }
    const dup = try unsafe { alloc.dupe(u8, key) };
    errdefer { unsafe { alloc.free(dup); } }

    if (list.items.len == k) {
        unsafe { alloc.free(list.items[k - 1].key); }
        list.items[k - 1] = TopKEntry { key: dup, score: score };
    } else {
        try list.append(alloc, TopKEntry { key: dup, score: score });
    }

    // Keep list sorted descending by score (tie-break ascending by key)
    let pos = list.items.len - 1;
    while (pos > 0) {
        const prev = list.items[pos - 1];
        const cur = list.items[pos];
        const should_swap = cur.score > prev.score ||
            (cur.score == prev.score && std.mem.order(u8, cur.key, prev.key) == .lt);
        if (!should_swap) break;
        list.items[pos - 1] = cur;
        list.items[pos] = prev;
        pos -= 1;
    }
}

/// Returns up to `k` highest-scoring entries in `map` whose keys start with `prefix`,
/// sorted by descending `value` (tie-broken lexicographically).
pub fn topKByPrefix(alloc: std.mem.Allocator, map: FstMap, prefix: []const u8, k: usize): ![]TopKEntry {
    let list: std.ArrayListUnmanaged(TopKEntry) = .empty;
    errdefer {
        for (i of 0..list.items.len) {
            unsafe { alloc.free(list.items[i].key); }
        }
        list.deinit(alloc);
    }
    let st = try map.search(Automaton.withPrefix(prefix)).intoStream(alloc);
    defer st.deinit();
    while (entry := try st.next()) {
        try insertTopK(alloc, &list, k, entry.key, entry.value);
    }
    return try list.toOwnedSlice(alloc);
}

/// Returns up to `k` highest-scoring entries in `map` within Levenshtein edit distance `max_dist` of `query`.
pub fn topKByLevenshtein(
    alloc: std.mem.Allocator,
    map: FstMap,
    query: []const u8,
    max_dist: u32,
    k: usize,
): ![]TopKEntry {
    let lev = try LevenshteinAutomaton.init(alloc, query, max_dist);
    defer lev.deinit();
    let list: std.ArrayListUnmanaged(TopKEntry) = .empty;
    errdefer {
        for (i of 0..list.items.len) {
            unsafe { alloc.free(list.items[i].key); }
        }
        list.deinit(alloc);
    }
    let st = try map.search(Automaton.levenshtein(&lev)).intoStream(alloc);
    defer st.deinit();
    while (entry := try st.next()) {
        try insertTopK(alloc, &list, k, entry.key, entry.value);
    }
    return try list.toOwnedSlice(alloc);
}

/// Returns the smallest key in `fst` that is `>= target` (ceiling query), or `null` if none exists.
pub fn ceilKey(alloc: std.mem.Allocator, fst: RawFst, target: []const u8): !([]u8)? {
    let st = try fst.range().ge(target).intoStream(alloc);
    defer st.deinit();
    const item = (try st.next()) orelse return null;
    return try unsafe { alloc.dupe(u8, item.key) };
}

/// Returns the largest key in `fst` that is `<= target` (floor query), or `null` if none exists.
pub fn floorKey(alloc: std.mem.Allocator, fst: RawFst, target: []const u8): !([]u8)? {
    let st = try fst.range().le(target).intoStream(alloc);
    defer st.deinit();
    let last = OwnedBytes.init(alloc);
    let found = false;
    while (item := try st.next()) {
        last.clearRetainingCapacity();
        try last.appendSlice(item.key);
        found = true;
    }
    if (!found) return null;
    return try last.toOwnedSlice();
}

fn memoCountSubtree(
    fst: RawFst,
    node_addr: CompiledAddr,
    memo: *std.AutoHashMapUnmanaged(CompiledAddr, usize),
    alloc: std.mem.Allocator,
): !usize {
    if (node_addr == EMPTY_ADDRESS) return 1;
    if (c := memo.get(node_addr)) return c;
    const n = fst.node(node_addr);
    let total: usize = if (n.isFinal()) 1 else 0;
    let i: usize = 0;
    while (i < n.len()) : (i += 1) {
        total += try memoCountSubtree(fst, n.transitionAddr(i), memo, alloc);
    }
    try memo.put(alloc, node_addr, total);
    return total;
}

/// Returns the 0-based lexicographical rank of `key` in `fst`, or `null` if `key` is absent.
pub fn rankOfKey(alloc: std.mem.Allocator, fst: RawFst, key: []const u8): !usize? {
    if (fst.isEmpty()) return null;
    let memo: std.AutoHashMapUnmanaged(CompiledAddr, usize) = .empty;
    defer memo.deinit(alloc);

    let cur = fst.root();
    let rank: usize = 0;
    for (i of 0..key.len) {
        if (cur.isFinal()) rank += 1;
        const b = key[i];
        const ti = cur.findInput(b) orelse return null;
        let j: usize = 0;
        while (j < ti) : (j += 1) {
            rank += try memoCountSubtree(fst, cur.transitionAddr(j), &memo, alloc);
        }
        cur = fst.node(cur.transitionAddr(ti));
    }
    if (!cur.isFinal()) return null;
    return rank;
}

/// Returns the `k`-th (0-based) lexicographical key in `fst`, or `null` if `k >= fst.len()`.
pub fn kthKey(alloc: std.mem.Allocator, fst: RawFst, k_in: usize): !([]u8)? {
    if (fst.isEmpty() || k_in >= fst.len()) return null;
    let memo: std.AutoHashMapUnmanaged(CompiledAddr, usize) = .empty;
    defer memo.deinit(alloc);

    let out = OwnedBytes.init(alloc);

    let cur = fst.root();
    let rem = k_in;
    while (true) {
        if (cur.isFinal()) {
            if (rem == 0) return try out.toOwnedSlice();
            rem -= 1;
        }
        let moved = false;
        let i: usize = 0;
        while (i < cur.len()) : (i += 1) {
            const sub = try memoCountSubtree(fst, cur.transitionAddr(i), &memo, alloc);
            if (rem < sub) {
                try out.appendByte(cur.transitionInput(i));
                cur = fst.node(cur.transitionAddr(i));
                moved = true;
                break;
            }
            rem -= sub;
        }
        if (!moved) return null;
    }
}
