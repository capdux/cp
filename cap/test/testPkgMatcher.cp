// Tests for matcher (npm/matcher@7.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { matcher, isMatch, isMatchOne, MatcherOptions } from "matcher";

test("matcher: basic wildcard and negation", () => {
    const alloc = std.testing.allocator;
    const inputs: [4][]const u8 = [ "foo", "bar", "moo", "foobar" ];
    const pats: [2][]const u8 = [ "*oo", "!moo" ];

    const res = try matcher(alloc, &inputs, &pats, MatcherOptions{});
    defer alloc.free(res);
    expect(res.len).toBe(1);
    expect(std.mem.eql(u8, res[0], "foo")).toBe(true);

    const neg_only: [1][]const u8 = [ "!foo*" ];
    const res2 = try matcher(alloc, &inputs, &neg_only, MatcherOptions{});
    defer alloc.free(res2);
    expect(res2.len).toBe(2);
    expect(std.mem.eql(u8, res2[0], "bar")).toBe(true);
    expect(std.mem.eql(u8, res2[1], "moo")).toBe(true);
});

test("matcher: allPatterns, caseSensitive, and escaped wildcards", () => {
    const alloc = std.testing.allocator;

    const inputs: [3][]const u8 = [ "cake", "pie", "cupcake" ];
    const pats: [2][]const u8 = [ "*c*", "*e" ];
    const res = try matcher(alloc, &inputs, &pats, MatcherOptions{ all_patterns: true });
    defer alloc.free(res);
    expect(res.len).toBe(2);
    expect(std.mem.eql(u8, res[0], "cake")).toBe(true);
    expect(std.mem.eql(u8, res[1], "cupcake")).toBe(true);

    expect(try isMatchOne(alloc, "Unicorn", "uni*", MatcherOptions{})).toBe(true);
    expect(try isMatchOne(alloc, "Unicorn", "uni*", MatcherOptions{ case_sensitive: true })).toBe(false);
    expect(try isMatchOne(alloc, "Unicorn", "Uni*", MatcherOptions{ case_sensitive: true })).toBe(true);

    expect(try isMatchOne(alloc, "a*b", "a\\*b", MatcherOptions{})).toBe(true);
    expect(try isMatchOne(alloc, "axb", "a\\*b", MatcherOptions{})).toBe(false);
    expect(try isMatchOne(alloc, "a\\b", "a\\\\b", MatcherOptions{})).toBe(true);

    const empty_pats: [0][]const u8 = [];
    expect(try isMatch(alloc, &inputs, &empty_pats, MatcherOptions{})).toBe(false);
});
