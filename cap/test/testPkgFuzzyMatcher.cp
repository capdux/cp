// cap/test/testPkgFuzzyMatcher.cp — Comprehensive tests for fuzzy-matcher package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ClangdMatcher,
    clangdFuzzyMatch,
    clangdFuzzyIndices,
    SkimMatcher,
    SkimMatcherV2,
    SkimScoreConfig,
    wrapMatches,
} from "fuzzy-matcher";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

test("fuzzy-matcher: ClangdMatcher basic & Unicode & ranking", () => {
    const alloc = std.heap.page_allocator;

    expect((try clangdFuzzyMatch(alloc, "abcdefaghi", "中")) == null).toBe(true);
    expect((try clangdFuzzyMatch(alloc, "abc", "abx")) == null).toBe(true);
    expect((try clangdFuzzyMatch(alloc, "axbycz", "abc")) != null).toBe(true);
    expect((try clangdFuzzyMatch(alloc, "axbycz", "xyz")) != null).toBe(true);

    let r1 = (try clangdFuzzyIndices(alloc, "axbycz", "abc")).?;
    defer r1.deinit();
    expect(r1.indices.len).toBe(3);
    expect(r1.indices[0]).toBe(0);
    expect(r1.indices[1]).toBe(2);
    expect(r1.indices[2]).toBe(4);
    const w1 = try wrapMatches(alloc, "axbycz", r1.indices);
    defer alloc.free(w1);
    expect(bytesEq(w1, "[a]x[b]y[c]z")).toBe(true);

    let r2 = (try clangdFuzzyIndices(alloc, "Hello, 世界", "H世")).?;
    defer r2.deinit();
    const w2 = try wrapMatches(alloc, "Hello, 世界", r2.indices);
    defer alloc.free(w2);
    expect(bytesEq(w2, "[H]ello, [世]界")).toBe(true);

    // Quality ranking: exact case > capitalized > uppercase
    const matcher = ClangdMatcher.default();
    const s_monad = (try matcher.fuzzyMatch(alloc, "monad", "monad")).?;
    const s_Monad = (try matcher.fuzzyMatch(alloc, "Monad", "monad")).?;
    const s_mONAD = (try matcher.fuzzyMatch(alloc, "mONAD", "monad")).?;
    expect(s_monad > s_Monad).toBe(true);
    expect(s_Monad > s_mONAD).toBe(true);

    // Initials: "ab" > "aoo_boo" > "acb"
    const s_ab = (try matcher.fuzzyMatch(alloc, "ab", "ab")).?;
    const s_aoo = (try matcher.fuzzyMatch(alloc, "aoo_boo", "ab")).?;
    const s_acb = (try matcher.fuzzyMatch(alloc, "acb", "ab")).?;
    expect(s_ab > s_aoo).toBe(true);
    expect(s_aoo > s_acb).toBe(true);
});

test("fuzzy-matcher: SkimMatcherV2 DP, smartCase, elementLimit fallback", () => {
    const alloc = std.heap.page_allocator;
    const matcher = SkimMatcherV2.default();

    expect((try matcher.fuzzyMatch(alloc, "abc", "abx")) == null).toBe(true);
    expect((try matcher.fuzzyMatch(alloc, "axbycz", "abc")) != null).toBe(true);

    let r = (try matcher.fuzzyIndices(alloc, "axbycz", "abc")).?;
    defer r.deinit();
    expect(r.indices.len).toBe(3);
    expect(r.indices[0]).toBe(0);
    expect(r.indices[1]).toBe(2);
    expect(r.indices[2]).toBe(4);

    // Smart case: uppercase in pattern makes matching case-sensitive
    expect((try matcher.fuzzyMatch(alloc, "camelcase", "CC")) == null).toBe(true);
    expect((try matcher.fuzzyMatch(alloc, "CamelCase", "CC")) != null).toBe(true);

    // Ignore case overrides smart case
    const ic = SkimMatcherV2.default().ignoreCase();
    expect((try ic.fuzzyMatch(alloc, "camelcase", "CC")) != null).toBe(true);

    // Ranking: exact match > camelCase > scattered
    const s1 = (try matcher.fuzzyMatch(alloc, "abc", "abc")).?;
    const s2 = (try matcher.fuzzyMatch(alloc, "a_b_c", "abc")).?;
    const s3 = (try matcher.fuzzyMatch(alloc, "axxxbxxxc", "abc")).?;
    expect(s1 > s2).toBe(true);
    expect(s2 > s3).toBe(true);

    // elementLimit fallback triggers simpleMatch
    const limited = SkimMatcherV2.default().elementLimit(10);
    let r_lim = (try limited.fuzzyIndices(alloc, "src/components/Button.tsx", "Btn")).?;
    defer r_lim.deinit();
    expect(r_lim.indices.len).toBe(3);
});

test("fuzzy-matcher: SkimMatcher V1 compatibility", () => {
    const alloc = std.heap.page_allocator;
    const v1 = SkimMatcher.default();

    expect((try v1.fuzzyMatch(alloc, "abc", "abx")) == null).toBe(true);
    let r = (try v1.fuzzyIndices(alloc, "axbycz", "abc")).?;
    defer r.deinit();
    expect(r.indices.len).toBe(3);
    expect(r.indices[0]).toBe(0);
    expect(r.indices[1]).toBe(2);
    expect(r.indices[2]).toBe(4);
    expect(r.score > 0).toBe(true);
});
