// Tests for js-levenshtein (npm/js-levenshtein@1.1.6)
const std = @import("std");
import { test, expect } from "cap:test";
import { levenshtein } from "js-levenshtein";

test("js-levenshtein: basic & edge cases", () => {
    const alloc = std.testing.allocator;
    expect(try levenshtein(alloc, "", "")).toBe(0);
    expect(try levenshtein(alloc, "a", "")).toBe(1);
    expect(try levenshtein(alloc, "", "abc")).toBe(3);
    expect(try levenshtein(alloc, "abc", "abc")).toBe(0);
    expect(try levenshtein(alloc, "a", "b")).toBe(1);
    expect(try levenshtein(alloc, "ab", "ac")).toBe(1);
    expect(try levenshtein(alloc, "ac", "bc")).toBe(1);
    expect(try levenshtein(alloc, "abc", "axc")).toBe(1);
});

test("js-levenshtein: classic & long strings (4-col unroll)", () => {
    const alloc = std.testing.allocator;
    expect(try levenshtein(alloc, "kitten", "sitting")).toBe(3);
    expect(try levenshtein(alloc, "sitting", "kitten")).toBe(3);
    expect(try levenshtein(alloc, "saturday", "sunday")).toBe(3);
    expect(try levenshtein(alloc, "gumbo", "gambol")).toBe(2);
    expect(try levenshtein(alloc, "intention", "execution")).toBe(5);
    expect(try levenshtein(alloc, "xabxcdxxefxgx", "1ab2cd34ef5g6")).toBe(6);
    expect(try levenshtein(alloc, "cat", "cow")).toBe(2);
    expect(try levenshtein(alloc, "abcdefg", "xabxcdxxefxgx")).toBe(6);
    expect(try levenshtein(alloc, "javawasneat", "scalaisgreat")).toBe(7);
    expect(try levenshtein(alloc, "example", "samples")).toBe(3);
    expect(try levenshtein(alloc, "sturgeon", "urgently")).toBe(6);
    expect(try levenshtein(alloc, "levenshtein", "frankenstein")).toBe(6);
    expect(try levenshtein(alloc, "distance", "difference")).toBe(5);
});
