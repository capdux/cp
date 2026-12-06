// cap/test/testPkgGixGlob.cp — Comprehensive tests for gix-glob package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    GLOB_CHARACTERS,
    PatternMode,
    WildmatchMode,
    WildmatchResult,
    Case,
    Pattern,
    parse,
    wildmatch,
    matchRecursive,
    gitIsSpace,
    Mapping,
    SearchList,
    searchListFromBytes,
    stripBaseHandleRecomputeBasenamePos,
} from "gix-glob";

fn sliceEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("gix-glob: wildmatch basics, *, ?, **, escapes, case-folding", () => {
    const empty = WildmatchMode.empty();
    const path = WildmatchMode.noMatchSlashLiteral();
    const icase = WildmatchMode.ignoreCase();
    const path_icase = path.bitOr(icase);

    expect(wildmatch("*.rs", "lib.rs", empty)).toBe(true);
    expect(wildmatch("*.rs", "src/lib.rs", empty)).toBe(true);
    expect(wildmatch("*.rs", "src/lib.rs", path)).toBe(false);
    expect(wildmatch("src/**/*.rs", "src/lib.rs", path)).toBe(true);
    expect(wildmatch("src/**/*.rs", "src/a/b/c.rs", path)).toBe(true);
    expect(wildmatch("src/**/*.rs", "other/lib.rs", path)).toBe(false);
    expect(wildmatch("a?c", "abc", path)).toBe(true);
    expect(wildmatch("a?c", "a/c", path)).toBe(false);
    expect(wildmatch("a\\*b", "a*b", path)).toBe(true);
    expect(wildmatch("a\\*b", "axxb", path)).toBe(false);
    expect(wildmatch("*.RS", "lib.rs", icase)).toBe(true);
    expect(wildmatch("SRC/**/*.RS", "src/foo/bar.rs", path_icase)).toBe(true);
    expect(wildmatch("foo\\", "foo", empty)).toBe(false);
});

test("gix-glob: character classes and POSIX classes", () => {
    const empty = WildmatchMode.empty();
    const icase = WildmatchMode.ignoreCase();

    expect(wildmatch("[a-z]", "m", empty)).toBe(true);
    expect(wildmatch("[a-z]", "M", empty)).toBe(false);
    expect(wildmatch("[a-z]", "M", icase)).toBe(true);
    expect(wildmatch("[!0-9]", "a", empty)).toBe(true);
    expect(wildmatch("[!0-9]", "5", empty)).toBe(false);
    expect(wildmatch("[^0-9]", "a", empty)).toBe(true);
    expect(wildmatch("[[:digit:]]+", "7+", empty)).toBe(true);
    expect(wildmatch("[[:xdigit:]][[:xdigit:]]", "Af", empty)).toBe(true);
    expect(wildmatch("[[:alpha:]]", "Z", empty)).toBe(true);
    expect(wildmatch("[[:space:]]", "\t", empty)).toBe(true);
    expect(wildmatch("[[:upper:]]", "a", icase)).toBe(true);
    expect(gitIsSpace(' ')).toBe(true);
    expect(gitIsSpace('x')).toBe(false);
});

test("gix-glob: Pattern.fromBytes, flags, matchesRepoRelativePath, toDisplayString", () => {
    const p_empty = parse("   ");
    expect(p_empty == null).toBe(true);

    const p1 = parse("src/**/*.rs").?;
    expect(p1.hasWildcard()).toBe(true);
    expect(p1.isNegative()).toBe(false);
    expect(p1.matchesRepoRelativePath(
        "src/lib.rs",
        4,
        false,
        Case.Sensitive,
        WildmatchMode.noMatchSlashLiteral(),
    )).toBe(true);

    const p_neg = parse("!/build/").?;
    expect(p_neg.isNegative()).toBe(true);
    expect(p_neg.mode.contains(PatternMode.ABSOLUTE)).toBe(true);
    expect(p_neg.mode.contains(PatternMode.MUST_BE_DIR)).toBe(true);
    expect(p_neg.matchesRepoRelativePath("build", null, false, Case.Sensitive, WildmatchMode.noMatchSlashLiteral())).toBe(false);
    expect(p_neg.matchesRepoRelativePath("build", null, true, Case.Sensitive, WildmatchMode.noMatchSlashLiteral())).toBe(true);

    const alloc = std.heap.page_allocator;
    const disp = p_neg.toDisplayString(alloc) catch unreachable;
    defer alloc.free(disp);
    expect(sliceEq(disp, "!/build/")).toBe(true);

    const p_no_neg = Pattern.fromBytesWithoutNegation("!literal").?;
    expect(p_no_neg.isNegative()).toBe(false);
    expect(sliceEq(p_no_neg.text, "!literal")).toBe(true);
});

test("gix-glob: SearchList and stripBaseHandleRecomputeBasenamePos", () => {
    const alloc = std.heap.page_allocator;
    let list = searchListFromBytes(alloc, "# comment\n*.o\n!keep.o\n", "/repo/sub/.gitignore", "/repo") catch unreachable;
    defer list.deinit();

    expect(list.patterns.items.len == 2).toBe(true);
    expect(list.base != null).toBe(true);
    if (b := list.base) {
        expect(sliceEq(b, "sub/")).toBe(true);
    }

    const stripped = list.stripBase("sub/dir/file.o", 8, Case.Sensitive);
    expect(stripped != null).toBe(true);
    if (s := stripped) {
        expect(sliceEq(s.path, "dir/file.o")).toBe(true);
        expect(s.basename_pos != null).toBe(true);
        if (bp := s.basename_pos) {
            expect(bp == 4).toBe(true);
        }
    }

    const stripped_fold = stripBaseHandleRecomputeBasenamePos("sub/", "SUB/file.o", 4, Case.Fold);
    expect(stripped_fold != null).toBe(true);
    if (sf := stripped_fold) {
        expect(sliceEq(sf.path, "file.o")).toBe(true);
        expect(sf.basename_pos == null).toBe(true);
    }
});
