// Source: cp/cap/test/test_aho_corasick_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { Match, AhoCorasick } from "cap:ds";

test("aho_corasick: classic ushers overlapping multi-pattern match", () => {
    const alloc = std.testing.allocator;
    const pats: [4][]const u8 = [ "he", "she", "his", "hers" ];
    let ac = AhoCorasick.init(alloc, &pats)?;
    defer ac.deinit(alloc);

    const matches = ac.findAllOverlapping(alloc, "ushers")?;
    defer alloc.free(matches);

    // Matches: "she" (1..4), "he" (2..4), "hers" (2..6)
    expect_eq(matches.len, 3 as usize);
    expect_eq(matches[0].pattern_id, 1 as usize);
    expect_eq(matches[0].start, 1 as usize);
    expect_eq(matches[0].end, 4 as usize);
    expect_eq(matches[1].pattern_id, 0 as usize);
    expect_eq(matches[2].pattern_id, 3 as usize);
    expect_eq(matches[2].start, 2 as usize);
    expect_eq(matches[2].end, 6 as usize);
});

test("aho_corasick: nested suffix output links (a, ab, bab, bc, bca, c, caa)", () => {
    const alloc = std.testing.allocator;
    const pats: [7][]const u8 = [ "a", "ab", "bab", "bc", "bca", "c", "caa" ];
    let ac = AhoCorasick.init(alloc, &pats)?;
    defer ac.deinit(alloc);

    const matches = ac.findAllOverlapping(alloc, "abccab")?;
    defer alloc.free(matches);
    // "a"(0..1), "ab"(0..2), "bc"(1..3), "c"(2..3), "c"(3..4), "a"(4..5), "ab"(4..6)
    expect_eq(matches.len, 7 as usize);
});

test("aho_corasick: containsAny fast zero-alloc check", () => {
    const alloc = std.testing.allocator;
    const pats: [2][]const u8 = [ "error", "panic" ];
    let ac = AhoCorasick.init(alloc, &pats)?;
    defer ac.deinit(alloc);

    expect_eq(ac.containsAny("all systems nominal"), false);
    expect_eq(ac.containsAny("kernel panic detected"), true);
    expect_eq(ac.containsAny(""), false);
});

test("aho_corasick: empty pattern list and empty pattern ignored", () => {
    const alloc = std.testing.allocator;
    const pats: [2][]const u8 = [ "", "xyz" ];
    let ac = AhoCorasick.init(alloc, &pats)?;
    defer ac.deinit(alloc);

    const m = ac.findAllOverlapping(alloc, "abcxyz")?;
    defer alloc.free(m);
    expect_eq(m.len, 1 as usize);
    expect_eq(m[0].pattern_id, 1 as usize);
    expect_eq(m[0].start, 3 as usize);
});

test("aho_corasick: cap.aho_corasick dynamic mount & zero leak", () => {
    const alloc = std.testing.allocator;
    const pats: [2][]const u8 = [ "foo", "bar" ];
    let ac = cap.ds.AhoCorasick.init(alloc, &pats)?;
    defer ac.deinit(alloc);
    expect_eq(ac.containsAny("foobar"), true);
});
