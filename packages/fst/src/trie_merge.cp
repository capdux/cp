// High-level FST FstSet/FstMap merge, materialize, filter, value-transform, and batch-lookup utilities.
const std = @import("std");
import { FstSet, SetBuilder, SetOpBuilder } from "./set.cp";
import { FstMap, MapBuilder, MapOpBuilder, MapEntry } from "./map.cp";
import { Automaton } from "./automaton.cp";
import { IndexedValue } from "./ops.cp";

/// Strategy for combining values when merging multiple `FstMap`s that share a key.
pub enum ValueCombine {
    Sum,
    Max,
    Min,
    First,
    Last,
}

fn combineIndexedValues(vals: []const IndexedValue, mode: ValueCombine): u64 {
    if (vals.len == 0) return 0;
    switch (mode) {
        .First => return vals[0].value,
        .Last => return vals[vals.len - 1].value,
        .Sum => {
            let acc: u64 = 0;
            for (i of 0..vals.len) {
                acc +%= vals[i].value;
            }
            return acc;
        },
        .Max => {
            let best = vals[0].value;
            for (i of 1..vals.len) {
                if (vals[i].value > best) best = vals[i].value;
            }
            return best;
        },
        .Min => {
            let best = vals[0].value;
            for (i of 1..vals.len) {
                if (vals[i].value < best) best = vals[i].value;
            }
            return best;
        },
    }
}

/// Materializes the union of multiple `FstSet`s into a single compact binary FST `FstSet`.
pub fn mergeSetsUnion(alloc: std.mem.Allocator, sets: []const FstSet): !FstSet {
    let op = SetOpBuilder.init(alloc);
    defer op.deinit();
    for (i of 0..sets.len) {
        try op.addSet(sets[i]);
    }
    let u = try op.unionOp();
    defer u.deinit();

    let builder = try SetBuilder.memory(alloc);
    defer builder.deinit();
    while (k := try u.next()) {
        try builder.insert(k);
    }
    return builder.intoSet();
}

/// Materializes the intersection of multiple `FstSet`s into a single compact binary FST `FstSet`.
pub fn mergeSetsIntersection(alloc: std.mem.Allocator, sets: []const FstSet): !FstSet {
    let op = SetOpBuilder.init(alloc);
    defer op.deinit();
    for (i of 0..sets.len) {
        try op.addSet(sets[i]);
    }
    let inter = try op.intersectionOp();
    defer inter.deinit();

    let builder = try SetBuilder.memory(alloc);
    defer builder.deinit();
    while (k := try inter.next()) {
        try builder.insert(k);
    }
    return builder.intoSet();
}

/// Materializes the difference `sets[0] \ (sets[1] U ...)` into a single compact binary FST `FstSet`.
pub fn mergeSetsDifference(alloc: std.mem.Allocator, sets: []const FstSet): !FstSet {
    let op = SetOpBuilder.init(alloc);
    defer op.deinit();
    for (i of 0..sets.len) {
        try op.addSet(sets[i]);
    }
    let diff = try op.differenceOp();
    defer diff.deinit();

    let builder = try SetBuilder.memory(alloc);
    defer builder.deinit();
    while (k := try diff.next()) {
        try builder.insert(k);
    }
    return builder.intoSet();
}

/// Materializes the symmetric difference of `sets` into a single compact binary FST `FstSet`.
pub fn mergeSetsSymmetricDifference(alloc: std.mem.Allocator, sets: []const FstSet): !FstSet {
    let op = SetOpBuilder.init(alloc);
    defer op.deinit();
    for (i of 0..sets.len) {
        try op.addSet(sets[i]);
    }
    let sdiff = try op.symmetricDifferenceOp();
    defer sdiff.deinit();

    let builder = try SetBuilder.memory(alloc);
    defer builder.deinit();
    while (k := try sdiff.next()) {
        try builder.insert(k);
    }
    return builder.intoSet();
}

/// Materializes the union of multiple `FstMap`s, combining duplicate keys according to `mode`.
pub fn mergeMapsUnion(alloc: std.mem.Allocator, maps: []const FstMap, mode: ValueCombine): !FstMap {
    let op = MapOpBuilder.init(alloc);
    defer op.deinit();
    for (i of 0..maps.len) {
        try op.addMap(maps[i]);
    }
    let u = try op.unionOp();
    defer u.deinit();

    let builder = try MapBuilder.memory(alloc);
    defer builder.deinit();
    while (item := try u.next()) {
        const val = combineIndexedValues(item.values, mode);
        try builder.insert(item.key, val);
    }
    return builder.intoMap();
}

/// Materializes the intersection of multiple `FstMap`s, combining values according to `mode`.
pub fn mergeMapsIntersection(alloc: std.mem.Allocator, maps: []const FstMap, mode: ValueCombine): !FstMap {
    let op = MapOpBuilder.init(alloc);
    defer op.deinit();
    for (i of 0..maps.len) {
        try op.addMap(maps[i]);
    }
    let inter = try op.intersectionOp();
    defer inter.deinit();

    let builder = try MapBuilder.memory(alloc);
    defer builder.deinit();
    while (item := try inter.next()) {
        const val = combineIndexedValues(item.values, mode);
        try builder.insert(item.key, val);
    }
    return builder.intoMap();
}

/// Builds a new `FstSet` containing only the keys from `src` that match `aut`.
pub fn filterSetByAutomaton(alloc: std.mem.Allocator, src: FstSet, aut: Automaton): !FstSet {
    let st = try src.search(aut).intoStream(alloc);
    defer st.deinit();
    let builder = try SetBuilder.memory(alloc);
    defer builder.deinit();
    while (k := try st.next()) {
        try builder.insert(k);
    }
    return builder.intoSet();
}

/// Builds a new `FstMap` containing only the entries from `src` whose keys match `aut`.
pub fn filterMapByAutomaton(alloc: std.mem.Allocator, src: FstMap, aut: Automaton): !FstMap {
    let st = try src.search(aut).intoStream(alloc);
    defer st.deinit();
    let builder = try MapBuilder.memory(alloc);
    defer builder.deinit();
    while (entry := try st.next()) {
        try builder.insert(entry.key, entry.value);
    }
    return builder.intoMap();
}

/// Builds a new `FstMap` by extracting all entries with `prefix` and stripping `prefix` from each key.
pub fn stripPrefixMap(alloc: std.mem.Allocator, src: FstMap, prefix: []const u8): !FstMap {
    let st = try src.search(Automaton.withPrefix(prefix)).intoStream(alloc);
    defer st.deinit();
    let builder = try MapBuilder.memory(alloc);
    defer builder.deinit();
    while (entry := try st.next()) {
        try builder.insert(entry.key[prefix.len..], entry.value);
    }
    return builder.intoMap();
}

/// Builds a `FstSet` from an unsorted slice of byte strings (sorts and deduplicates automatically).
pub fn setFromUnsorted(alloc: std.mem.Allocator, keys: []const []const u8): !FstSet {
    let sorted = try unsafe { alloc.dupe([]const u8, keys) };
    defer { unsafe { alloc.free(sorted); } }
    sortByteSlices(sorted);
    return FstSet.fromSlice(alloc, sorted);
}

/// Builds a `FstMap` from an unsorted slice of `MapEntry` pairs (sorts by key; keeps last on duplicate).
pub fn mapFromUnsorted(alloc: std.mem.Allocator, entries: []const MapEntry): !FstMap {
    let sorted = try unsafe { alloc.dupe(MapEntry, entries) };
    defer { unsafe { alloc.free(sorted); } }
    sortMapEntries(sorted);

    let builder = try MapBuilder.memory(alloc);
    defer builder.deinit();
    let i: usize = 0;
    while (i < sorted.len) {
        let last_same = i;
        while (last_same + 1 < sorted.len && std.mem.eql(u8, sorted[last_same + 1].key, sorted[i].key)) {
            last_same += 1;
        }
        try builder.insert(sorted[last_same].key, sorted[last_same].value);
        i = last_same + 1;
    }
    return builder.intoMap();
}

fn sortByteSlices(items: [][]const u8) {
    if (items.len < 2) return;
    // Insertion/shell sort (simple, deterministic, zero-alloc)
    let gap = items.len / 2;
    while (gap > 0) {
        let i = gap;
        while (i < items.len) {
            const tmp = items[i];
            let j = i;
            while (j >= gap && std.mem.order(u8, items[j - gap], tmp) == .gt) {
                items[j] = items[j - gap];
                j -= gap;
            }
            items[j] = tmp;
            i += 1;
        }
        gap /= 2;
    }
}

fn sortMapEntries(items: []MapEntry) {
    if (items.len < 2) return;
    let gap = items.len / 2;
    while (gap > 0) {
        let i = gap;
        while (i < items.len) {
            const tmp = items[i];
            let j = i;
            while (j >= gap && std.mem.order(u8, items[j - gap].key, tmp.key) == .gt) {
                items[j] = items[j - gap];
                j -= gap;
            }
            items[j] = tmp;
            i += 1;
        }
        gap /= 2;
    }
}

/// Performs batch membership queries against `set`, writing results into `out_hits`.
pub fn batchContains(set: FstSet, queries: []const []const u8, out_hits: []bool): usize {
    const n = @min(queries.len, out_hits.len);
    let found: usize = 0;
    for (i of 0..n) {
        const hit = set.contains(queries[i]);
        out_hits[i] = hit;
        if (hit) found += 1;
    }
    return found;
}

/// Performs batch lookups against `map`, writing optional `u64` values into `out_vals`.
pub fn batchLookup(map: FstMap, queries: []const []const u8, out_vals: []u64?): usize {
    const n = @min(queries.len, out_vals.len);
    let found: usize = 0;
    for (i of 0..n) {
        const v = map.get(queries[i]);
        out_vals[i] = v;
        if (v != null) found += 1;
    }
    return found;
}
