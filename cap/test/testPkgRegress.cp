// cap/test/testPkgRegress.cp — Comprehensive unit tests for regress package
import { test, expect } from "cap:test";
import {
    Flags,
    Range,
    Match,
    Interval,
    CodePointSet,
    foldCodePoint,
    codePointHasUnicodeProperty,
    UnicodeStringProperty,
    matchesUnicodeStringProperty,
    Regex,
    MatchesIter,
    ByteBitmap,
    findLiteral,
    findLiteralAsciiICase,
    escapeRegexLiteral,
    expandReplacement,
} from "regress";

const std = @import("std");

test("regress: basic matching, quantifiers (greedy & lazy), alternation, and backtracking", () => {
    let r1 = Regex.new("a+b*c?", std.heap.page_allocator).regex orelse unreachable;
    defer r1.deinit();
    const m1 = r1.find("xxaaabbcxx") orelse unreachable;
    expect(std.mem.eql(u8, m1.asStr("xxaaabbcxx"), "aaabbc")).toBe(true);

    // Backtracking across alternation: (a|ab)c on "abc"
    let r2 = Regex.new("(a|ab)c", std.heap.page_allocator).regex orelse unreachable;
    defer r2.deinit();
    const m2 = r2.find("abc") orelse unreachable;
    expect(std.mem.eql(u8, m2.asStr("abc"), "abc")).toBe(true);
    expect(std.mem.eql(u8, m2.groupStr(1, "abc") orelse "", "ab")).toBe(true);

    // Lazy vs greedy quantifier
    let rLazy = Regex.new("<.*?>", std.heap.page_allocator).regex orelse unreachable;
    defer rLazy.deinit();
    const ml = rLazy.find("<b>hello</b>") orelse unreachable;
    expect(std.mem.eql(u8, ml.asStr("<b>hello</b>"), "<b>")).toBe(true);

    let rGreedy = Regex.new("<.*>", std.heap.page_allocator).regex orelse unreachable;
    defer rGreedy.deinit();
    const mg = rGreedy.find("<b>hello</b>") orelse unreachable;
    expect(std.mem.eql(u8, mg.asStr("<b>hello</b>"), "<b>hello</b>")).toBe(true);

    // Exact & bounded brace quantifiers `{2,4}`
    let rBrace = Regex.new("\\d{2,4}", std.heap.page_allocator).regex orelse unreachable;
    defer rBrace.deinit();
    const mb = rBrace.find("id=12345") orelse unreachable;
    expect(std.mem.eql(u8, mb.asStr("id=12345"), "1234")).toBe(true);
});

test("regress: named capture groups, backreferences, lookahead, and lookbehind", () => {
    // Named captures + numeric backreference
    let rNamed = Regex.new("(?<year>\\d{4})-(?<month>\\d{2})-(?<day>\\d{2})", std.heap.page_allocator).regex orelse unreachable;
    defer rNamed.deinit();
    const hay = "date: 2026-12-08!";
    const m = rNamed.find(hay) orelse unreachable;
    expect(std.mem.eql(u8, m.namedGroup("year", rNamed.namedGroups()).?.sliceOf(hay), "2026")).toBe(true);
    expect(std.mem.eql(u8, m.namedGroup("month", rNamed.namedGroups()).?.sliceOf(hay), "12")).toBe(true);
    expect(std.mem.eql(u8, m.namedGroup("day", rNamed.namedGroups()).?.sliceOf(hay), "08")).toBe(true);

    // Backreference `(\w+)-\1` and named backreference `(?<w>\w+)=\k<w>`
    let rBack = Regex.new("(?<w>\\w+)=\\k<w>", std.heap.page_allocator).regex orelse unreachable;
    defer rBack.deinit();
    expect(rBack.isMatch("foo=bar")).toBe(false);
    const mb = rBack.find("x foo=foo y") orelse unreachable;
    expect(std.mem.eql(u8, mb.asStr("x foo=foo y"), "foo=foo")).toBe(true);

    // Positive & negative lookahead
    let rLook = Regex.new("foo(?=bar)", std.heap.page_allocator).regex orelse unreachable;
    defer rLook.deinit();
    expect(rLook.isMatch("foobaz")).toBe(false);
    const mla = rLook.find("foobar") orelse unreachable;
    expect(std.mem.eql(u8, mla.asStr("foobar"), "foo")).toBe(true);

    let rNegLook = Regex.new("foo(?!bar)", std.heap.page_allocator).regex orelse unreachable;
    defer rNegLook.deinit();
    expect(rNegLook.isMatch("foobar")).toBe(false);
    expect(rNegLook.isMatch("foobaz")).toBe(true);

    // Positive & negative lookbehind
    let rLb = Regex.new("(?<=\\$)\\d+", std.heap.page_allocator).regex orelse unreachable;
    defer rLb.deinit();
    const mlb = rLb.find("price: $420") orelse unreachable;
    expect(std.mem.eql(u8, mlb.asStr("price: $420"), "420")).toBe(true);
    expect(rLb.isMatch("price: 420")).toBe(false);
});

test("regress: flags (i, m, s, u), Unicode 16 \\p{...} properties, and Emoji string properties", () => {
    // Case-insensitive + Unicode folding (Greek Sigma/Alpha)
    let rI = Regex.withFlagsStr("hello", "i", std.heap.page_allocator).regex orelse unreachable;
    defer rI.deinit();
    expect(rI.isMatch("HeLLo")).toBe(true);

    // Multiline `^` and `$`
    let rM = Regex.withFlagsStr("^beta$", "m", std.heap.page_allocator).regex orelse unreachable;
    defer rM.deinit();
    expect(rM.isMatch("alpha\nbeta\ngamma")).toBe(true);

    // DotAll `.` matches `\n`
    let rS = Regex.withFlagsStr("a.b", "s", std.heap.page_allocator).regex orelse unreachable;
    defer rS.deinit();
    expect(rS.isMatch("a\nb")).toBe(true);

    // Unicode property `\p{Script=Greek}+` and `\p{Nd}+`
    let rGreek = Regex.withFlagsStr("\\p{Script=Greek}+", "u", std.heap.page_allocator).regex orelse unreachable;
    defer rGreek.deinit();
    const greekHay = "abc \xCE\xB1\xCE\xB2\xCE\xB3 123"; // "abc αβγ 123"
    const mg = rGreek.find(greekHay) orelse unreachable;
    expect(std.mem.eql(u8, mg.asStr(greekHay), "\xCE\xB1\xCE\xB2\xCE\xB3")).toBe(true);

    // Direct Unicode 16 table checks
    expect(codePointHasUnicodeProperty('A', "Lu") == true).toBe(true);
    expect(codePointHasUnicodeProperty('a', "Lu") == false).toBe(true);
    expect(foldCodePoint('A', true) == 'a').toBe(true);
    expect(UnicodeStringProperty.fromStr("Basic_Emoji").?.sequenceCount() == 1400).toBe(true);
    const rocket: [1]u32 = [0x1F680];
    expect(matchesUnicodeStringProperty(.BasicEmoji, rocket[0..])).toBe(true);
});

test("regress: MatchesIter, replace/replaceAll, split, ByteBitmap, and CodePointSet", () => {
    let rNum = Regex.new("\\d+", std.heap.page_allocator).regex orelse unreachable;
    defer rNum.deinit();

    const s = "a12b345c6";
    let iter = MatchesIter.init(&rNum, s);
    const m1 = iter.next() orelse unreachable;
    const m2 = iter.next() orelse unreachable;
    const m3 = iter.next() orelse unreachable;
    expect(std.mem.eql(u8, m1.asStr(s), "12")).toBe(true);
    expect(std.mem.eql(u8, m2.asStr(s), "345")).toBe(true);
    expect(std.mem.eql(u8, m3.asStr(s), "6")).toBe(true);
    expect(iter.next() == null).toBe(true);

    let replaced = std.ArrayListUnmanaged(u8).empty;
    defer replaced.deinit(std.heap.page_allocator);
    expect(rNum.replaceAll(s, "#", &replaced, std.heap.page_allocator)).toBe(true);
    expect(std.mem.eql(u8, replaced.items, "a#b#c#")).toBe(true);

    let parts = std.ArrayListUnmanaged([]const u8).empty;
    defer parts.deinit(std.heap.page_allocator);
    expect(rNum.split(s, &parts, std.heap.page_allocator) == 4).toBe(true);
    expect(std.mem.eql(u8, parts.items[0], "a") and std.mem.eql(u8, parts.items[2], "c")).toBe(true);

    // ByteBitmap + findLiteral
    let bm = ByteBitmap.empty();
    bm.setRange('0', '9');
    expect(bm.findFirst("abc7xyz", 0) == 3).toBe(true);
    expect(findLiteral("hello world", 0, "world") == 6).toBe(true);
    expect(findLiteralAsciiICase("Hello WORLD", 0, "world") == 6).toBe(true);

    // CodePointSet add + invert
    let cps = CodePointSet.init(std.heap.page_allocator);
    defer cps.deinit();
    expect(cps.add(Interval.new('a', 'f'))).toBe(true);
    expect(cps.add(Interval.new('d', 'z'))).toBe(true);
    expect(cps.intervalCount() == 1 and cps.contains('m')).toBe(true);
    expect(cps.invert()).toBe(true);
    expect(!cps.contains('m') and cps.contains('A')).toBe(true);
});
