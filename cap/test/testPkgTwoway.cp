// cap/test/testPkgTwoway.cp — Tests for twoway package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    find_bytes,
    rfind_bytes,
    find_str,
    rfind_str,
    containsStr,
    countMatches,
    isPrefixOf,
    isSuffixOf,
    TwoWaySearcher,
    StrSearcher,
    MatchIter,
    bmhFind,
    bmhRfind,
    BmhTable,
    simdFindByte,
    simdRfindByte,
    simdFindGeneric,
    simdRfindGeneric,
    simdCountByte,
    classicFindFirst,
    classicFindAll,
    critPeriod,
} from "twoway";

test("twoway: find_bytes, rfind_bytes, find_str, rfind_str core & edge cases", () => {
    expect(find_str("GCATCGCAGAGAGTATACAGTACG", "GCAGAGAG") == 5).toBe(true);
    expect(rfind_str("GCATCGCAGAGAGTATACAGTACG", "GCAGAGAG") == 5).toBe(true);

    // Empty needle & empty haystack
    expect(find_str("abc", "") == 0).toBe(true);
    expect(rfind_str("abc", "") == 3).toBe(true);
    expect(find_str("", "") == 0).toBe(true);
    expect(rfind_str("", "") == 0).toBe(true);
    expect(find_str("", "a") == null).toBe(true);
    expect(rfind_str("", "a") == null).toBe(true);

    // Single-byte fast path (SIMD memchr / memrchr)
    expect(find_bytes("0123456789abcdef0123456789abcdefZ", "Z") == 32).toBe(true);
    expect(rfind_bytes("a123456789abcdef0123456789abcdefa", "a") == 32).toBe(true);
    expect(find_bytes("0123456789abcdef0123456789abcdef", "Z") == null).toBe(true);

    // Periodic / repetitive patterns (short-period Two-Way memorization stress)
    const rep = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab";
    expect(find_str(rep, "aaaaaab") == 28).toBe(true);
    expect(rfind_str(rep, "aaaaaab") == 28).toBe(true);
    expect(find_str(rep, "aaaaac") == null).toBe(true);
    expect(rfind_str(rep, "aaaaac") == null).toBe(true);

    // Multiple occurrences
    expect(find_str("bananas and bandanas", "ana") == 1).toBe(true);
    expect(rfind_str("bananas and bandanas", "ana") == 16).toBe(true);
    expect(countMatches("ababababab", "abab") == 2).toBe(true);
    expect(containsStr("hello world", "world")).toBe(true);
    expect(isPrefixOf("hello", "hello world")).toBe(true);
    expect(isSuffixOf("world", "hello world")).toBe(true);
});

test("twoway: SIMD, BMH, and classic Crochemore-Perrin cross-verification", () => {
    const alloc = std.testing.allocator;
    const text = "The quick brown fox jumps over the lazy dog. The quick brown fox!";
    const pat = "brown fox";

    const expected: usize = 10;
    const expected_rev: usize = 55;

    expect(find_bytes(text, pat) == expected).toBe(true);
    expect(simdFindGeneric(text, pat) == expected).toBe(true);
    expect(bmhFind(text, pat) == expected).toBe(true);
    expect(classicFindFirst(pat, text) == expected).toBe(true);

    expect(rfind_bytes(text, pat) == expected_rev).toBe(true);
    expect(simdRfindGeneric(text, pat) == expected_rev).toBe(true);
    expect(bmhRfind(text, pat) == expected_rev).toBe(true);

    expect(simdFindByte(text, 'z') == 37).toBe(true);
    expect(simdRfindByte(text, 'T') == 45).toBe(true);
    expect(simdCountByte("abracadabra0123456789a", 'a') == 6).toBe(true);

    // BMH skip table matches upstream bmh_preprocess test
    const tbl = BmhTable.build("gcagagag");
    expect(tbl.skip['g'] == 2).toBe(true);
    expect(tbl.skip['c'] == 6).toBe(true);
    expect(tbl.skip['a'] == 1).toBe(true);
    expect(tbl.skip['t'] == 8).toBe(true);

    // Classic critical factorization & overlapping findAll
    const cp = critPeriod("aab");
    expect(cp.pos == 2 && cp.period == 1).toBe(true);

    const all = classicFindAll(alloc, "aba", "abababa") catch unreachable;
    defer alloc.free(all);
    expect(all.len == 3).toBe(true);
    expect(all[0] == 0 && all[1] == 2 && all[2] == 4).toBe(true);
});

test("twoway: StrSearcher (forward & reverse) and MatchIter", () => {
    let s = StrSearcher.new("foo bar foo baz foo", "foo");
    const m1 = s.nextMatch() orelse unreachable;
    expect(m1.start == 0 && m1.end == 3).toBe(true);
    const m2 = s.nextMatch() orelse unreachable;
    expect(m2.start == 8 && m2.end == 11).toBe(true);
    const m3 = s.nextMatch() orelse unreachable;
    expect(m3.start == 16 && m3.end == 19).toBe(true);
    expect(s.nextMatch() == null).toBe(true);

    // Reverse search on fresh StrSearcher
    let rs = StrSearcher.new("foo bar foo baz foo", "foo");
    const r1 = rs.nextMatchBack() orelse unreachable;
    expect(r1.start == 16 && r1.end == 19).toBe(true);
    const r2 = rs.nextMatchBack() orelse unreachable;
    expect(r2.start == 8 && r2.end == 11).toBe(true);
    const r3 = rs.nextMatchBack() orelse unreachable;
    expect(r3.start == 0 && r3.end == 3).toBe(true);
    expect(rs.nextMatchBack() == null).toBe(true);

    // Empty needle UTF-8 char boundaries
    let es = StrSearcher.new("aé", "");
    let match_count: usize = 0;
    while (true) {
        const step = es.next();
        if (step.isDone()) break;
        if (step.isMatch()) match_count += 1;
    }
    // "a" (1 byte) + "é" (2 bytes) -> 3 boundaries: 0, 1, 3
    expect(match_count == 3).toBe(true);

    // MatchIter
    let it = MatchIter.init("xxabxxabxx", "ab");
    expect(it.next() == 2).toBe(true);
    expect(it.next() == 6).toBe(true);
    expect(it.next() == null).toBe(true);
});
