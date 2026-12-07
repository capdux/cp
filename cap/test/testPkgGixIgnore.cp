// cap/test/testPkgGixIgnore.cp — Tests for gix-ignore package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Search,
    Ignore,
    Kind,
    Case,
    parse,
    truncateNonEscapedTrailingSpaces,
    patternIdxMatchingRelativePath,
} from "gix-ignore";

test("gix-ignore: fromOverrides matching target and negation", () => {
    const alloc = std.testing.allocator;
    const overrides: [2][]const u8 = ["target/", "!target/keep.me"];
    let search = try Search.fromOverrides(alloc, &overrides, Ignore.default());
    defer search.deinit();

    const ignored = search.patternMatchingRelativePath("target", true, Case.Sensitive) ?? return error.TestFailed;
    expect(ignored.sequence_number).toBe(1);
    expect(ignored.kind == Kind.Expendable).toBe(true);
    expect(ignored.pattern.isNegative()).toBe(false);

    const kept = search.patternMatchingRelativePath("target/keep.me", false, Case.Sensitive) ?? return error.TestFailed;
    expect(kept.sequence_number).toBe(2);
    expect(kept.pattern.isNegative()).toBe(true);

    const unmatched = search.patternMatchingRelativePath("src/main.cp", false, Case.Sensitive);
    expect(unmatched == null).toBe(true);
});

test("gix-ignore: precious entries, BOM, comments, and trailing spaces", () => {
    const content = "\xEF\xBB\xBF# comment\n$precious.dat   \n!$ignored_invalid\n\\$literal.txt\nbuild/\n";
    let it = parse(content, true);

    const p1 = it.next() ?? return error.TestFailed;
    expect(p1.kind == Kind.Precious).toBe(true);
    expect(p1.line_no).toBe(2);
    expect(std.mem.eql(u8, p1.pattern.text, "precious.dat")).toBe(true);

    const p2 = it.next() ?? return error.TestFailed;
    expect(p2.kind == Kind.Expendable).toBe(true);
    expect(p2.line_no).toBe(4);
    expect(std.mem.eql(u8, p2.pattern.text, "$literal.txt")).toBe(true);

    const p3 = it.next() ?? return error.TestFailed;
    expect(p3.line_no).toBe(5);

    expect(it.next() == null).toBe(true);
    expect(std.mem.eql(u8, truncateNonEscapedTrailingSpaces("foo   "), "foo")).toBe(true);
    expect(std.mem.eql(u8, truncateNonEscapedTrailingSpaces("foo\\ "), "foo\\ ")).toBe(true);
});

test("gix-ignore: addPatternsBuffer with base root and patternIdxMatchingRelativePath", () => {
    const alloc = std.testing.allocator;
    let search = Search.default(alloc);
    defer search.deinit();

    try search.addPatternsBuffer("*.log\n!keep.log\n", "/repo/sub/.gitignore", "/repo", Ignore.default());
    const m = search.patternMatchingRelativePath("sub/app.log", false, Case.Sensitive) ?? return error.TestFailed;
    expect(m.sequence_number).toBe(1);
    expect(m.pattern.isNegative()).toBe(false);

    const idx = patternIdxMatchingRelativePath(&search.patterns.items[0], "sub/keep.log", 4, false, Case.Sensitive) ?? return error.TestFailed;
    expect(idx).toBe(1);
});
