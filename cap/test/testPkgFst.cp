// Tests for fst (crates.io/fst@0.4.7)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    VERSION,
    Set,
    SetBuilder,
    SetOpBuilder,
    Map,
    MapEntry,
    MapBuilder,
    MapOpBuilder,
    Automaton,
    LevenshteinAutomaton,
    FstError,
    RegexAutomaton,
    topKByPrefix,
    freeTopK,
    rankOfKey,
    kthKey,
    validateIntegrity,
    computeStats,
    damerauDistance,
    FstArchiveBuilder,
    FstArchive,
} from "fst";

test("fst: Set build, binary format v3, CRC32C verify, contains, and range stream", () => {
    const alloc = std.testing.allocator;
    const words: [6][]const u8 = [ "bruce", "clarence", "danny", "garry", "max", "roy" ];
    let set = try Set.fromSlice(alloc, &words);
    defer set.deinit();

    expect(set.raw.version() == VERSION).toBe(true);
    expect(set.len() == 6).toBe(true);
    try set.verify();

    expect(set.contains("bruce")).toBe(true);
    expect(set.contains("garry")).toBe(true);
    expect(!set.contains("steve")).toBe(true);

    // Range query: ge("clarence") .. lt("max") -> clarence, danny, garry
    let rs = try set.range().ge("clarence").lt("max").intoStream(alloc);
    defer rs.deinit();
    const k1 = (try rs.next()).?;
    expect(std.mem.eql(u8, k1, "clarence")).toBe(true);
    const k2 = (try rs.next()).?;
    expect(std.mem.eql(u8, k2, "danny")).toBe(true);
    const k3 = (try rs.next()).?;
    expect(std.mem.eql(u8, k3, "garry")).toBe(true);
    expect((try rs.next()) == null).toBe(true);
});

test("fst: Map build, get, getKey inverse lookup, and prefix/subsequence/Levenshtein search", () => {
    const alloc = std.testing.allocator;
    const entries: [6]MapEntry = [
        MapEntry.new("ban", 1),
        MapEntry.new("banana", 2),
        MapEntry.new("band", 3),
        MapEntry.new("bandana", 4),
        MapEntry.new("cat", 5),
        MapEntry.new("cats", 6),
    ];
    let map = try Map.fromEntries(alloc, &entries);
    defer map.deinit();

    try map.verify();
    expect(map.len() == 6).toBe(true);
    expect(map.get("ban").? == 1).toBe(true);
    expect(map.get("banana").? == 2).toBe(true);
    expect(map.get("bandana").? == 4).toBe(true);
    expect(map.get("cats").? == 6).toBe(true);
    expect(map.get("dog") == null).toBe(true);

    // Inverse lookup
    const inv = (try map.getKey(alloc, 4)).?;
    defer alloc.free(inv);
    expect(std.mem.eql(u8, inv, "bandana")).toBe(true);

    // Prefix search ("band") -> band, bandana
    let ps = try map.search(Automaton.startsWith("band")).intoStream(alloc);
    defer ps.deinit();
    const p1 = (try ps.next()).?;
    expect(std.mem.eql(u8, p1.key, "band") && p1.value == 3).toBe(true);
    const p2 = (try ps.next()).?;
    expect(std.mem.eql(u8, p2.key, "bandana") && p2.value == 4).toBe(true);
    expect((try ps.next()) == null).toBe(true);

    // Levenshtein fuzzy search: query="bat", dist=1 -> ban (1), cat (5)
    let lev = try LevenshteinAutomaton.init(alloc, "bat", 1);
    defer lev.deinit();
    let ls = try map.search(Automaton.levenshtein(&lev)).intoStream(alloc);
    defer ls.deinit();
    const l1 = (try ls.next()).?;
    expect(std.mem.eql(u8, l1.key, "ban") && l1.value == 1).toBe(true);
    const l2 = (try ls.next()).?;
    expect(std.mem.eql(u8, l2.key, "cat") && l2.value == 5).toBe(true);
    expect((try ls.next()) == null).toBe(true);
});

test("fst: SetOpBuilder union, intersection, difference, symmetricDifference, and subset checks", () => {
    const alloc = std.testing.allocator;
    const a_keys: [3][]const u8 = [ "a", "b", "c" ];
    const b_keys: [3][]const u8 = [ "b", "c", "d" ];
    let s1 = try Set.fromSlice(alloc, &a_keys);
    defer s1.deinit();
    let s2 = try Set.fromSlice(alloc, &b_keys);
    defer s2.deinit();

    expect(!(try s1.isDisjoint(alloc, s2))).toBe(true);
    expect(!(try s1.isSubset(alloc, s2))).toBe(true);

    // Intersection -> b, c
    let op_i = SetOpBuilder.init(alloc);
    defer op_i.deinit();
    try op_i.addSet(s1);
    try op_i.addSet(s2);
    let inter = try op_i.intersectionOp();
    defer inter.deinit();
    expect(std.mem.eql(u8, (try inter.next()).?, "b")).toBe(true);
    expect(std.mem.eql(u8, (try inter.next()).?, "c")).toBe(true);
    expect((try inter.next()) == null).toBe(true);

    // Difference s1 - s2 -> a
    let op_d = SetOpBuilder.init(alloc);
    defer op_d.deinit();
    try op_d.addSet(s1);
    try op_d.addSet(s2);
    let diff = try op_d.differenceOp();
    defer diff.deinit();
    expect(std.mem.eql(u8, (try diff.next()).?, "a")).toBe(true);
    expect((try diff.next()) == null).toBe(true);

    // SymmetricDifference -> a, d
    let op_sd = SetOpBuilder.init(alloc);
    defer op_sd.deinit();
    try op_sd.addSet(s1);
    try op_sd.addSet(s2);
    let sdiff = try op_sd.symmetricDifferenceOp();
    defer sdiff.deinit();
    expect(std.mem.eql(u8, (try sdiff.next()).?, "a")).toBe(true);
    expect(std.mem.eql(u8, (try sdiff.next()).?, "d")).toBe(true);
    expect((try sdiff.next()) == null).toBe(true);
});

test("fst: RegexAutomaton, topKByPrefix, rank/kth, integrity, damerau, and FstArchive", () => {
    const alloc = std.testing.allocator;
    const entries: [5]MapEntry = [
        MapEntry.new("app", 10),
        MapEntry.new("apple", 50),
        MapEntry.new("apply", 30),
        MapEntry.new("banana", 20),
        MapEntry.new("band", 40),
    ];
    let map = try Map.fromEntries(alloc, &entries);
    defer map.deinit();

    try validateIntegrity(map.raw, alloc);
    const stats = try computeStats(map.raw, alloc);
    expect(stats.key_count == 5 && stats.unique_nodes > 0).toBe(true);

    // Top-2 by prefix "app" -> apple (50), apply (30)
    const top2 = try topKByPrefix(alloc, map, "app", 2);
    defer freeTopK(alloc, top2);
    expect(top2.len == 2).toBe(true);
    expect(std.mem.eql(u8, top2[0].key, "apple") && top2[0].score == 50).toBe(true);
    expect(std.mem.eql(u8, top2[1].key, "apply") && top2[1].score == 30).toBe(true);

    // Order statistics
    expect((try rankOfKey(alloc, map.raw, "banana")).? == 3).toBe(true);
    const k2 = (try kthKey(alloc, map.raw, 2)).?;
    defer alloc.free(k2);
    expect(std.mem.eql(u8, k2, "apply")).toBe(true);

    // RegexAutomaton
    const re = try RegexAutomaton.compile("app(le|ly)?");
    expect(re.eval("app")).toBe(true);
    expect(re.eval("apple")).toBe(true);
    expect(re.eval("apply")).toBe(true);
    expect(!re.eval("banana")).toBe(true);

    // Damerau-Levenshtein transposition distance
    expect((try damerauDistance(alloc, "ab", "ba")) == 1).toBe(true);

    // FstArchive roundtrip
    let ab = try FstArchiveBuilder.init(alloc);
    defer ab.deinit();
    try ab.addMap("dict", map);
    const blob = try ab.finish();
    defer alloc.free(blob);

    const arch = try FstArchive.open(blob);
    try arch.verify();
    const restored = (try arch.getMap("dict")).?;
    expect(restored.get("apple").? == 50).toBe(true);
});
