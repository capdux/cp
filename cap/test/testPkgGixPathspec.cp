// Tests for gix-pathspec (crates.io/gix-pathspec@0.23.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    parse,
    Pattern,
    Defaults,
    MagicSignature,
    SearchMode,
    Search,
    MatchKind,
    PathspecEnv,
    defaultsFromEnvironment,
    PathspecError,
    AttrState,
    wildmatch,
    Case,
} from "gix-pathspec";

test("gix-pathspec: parse short and long magic signatures", () => {
    const alloc = std.testing.allocator;

    let p1 = try parse(alloc, ":(top,icase,exclude,glob)src/*.rs", Defaults.default());
    defer p1.deinit();
    expect(p1.signature.contains(MagicSignature.TOP)).toBe(true);
    expect(p1.signature.contains(MagicSignature.ICASE)).toBe(true);
    expect(p1.signature.contains(MagicSignature.EXCLUDE)).toBe(true);
    expect(p1.search_mode == SearchMode.PathAwareGlob).toBe(true);
    expect(std.mem.eql(u8, p1.path(), "src/*.rs")).toBe(true);

    const rendered = try p1.toBstring(alloc);
    defer alloc.free(rendered);
    expect(std.mem.eql(u8, rendered, ":(top,exclude,icase,glob)src/*.rs")).toBe(true);

    let p2 = try parse(alloc, ":!/build/", Defaults.default());
    defer p2.deinit();
    expect(p2.isExcluded()).toBe(true);
    expect(p2.signature.contains(MagicSignature.TOP)).toBe(true);
    expect(p2.signature.contains(MagicSignature.MUST_BE_DIR)).toBe(true);
    expect(std.mem.eql(u8, p2.path(), "build")).toBe(true);

    let nil_p = try parse(alloc, ":", Defaults.default());
    defer nil_p.deinit();
    expect(nil_p.isNil()).toBe(true);
    expect(nil_p.alwaysMatches()).toBe(true);
});

test("gix-pathspec: parse attributes and defaults from env", () => {
    const alloc = std.testing.allocator;

    let p = try parse(alloc, ":(attr:text=auto -binary !custom)src/", Defaults.default());
    defer p.deinit();
    expect(p.attributes.items.len == 3).toBe(true);
    expect(std.mem.eql(u8, p.attributes.items[0].name, "text")).toBe(true);
    expect(p.attributes.items[1].state.eql(AttrState { .Unset = {} })).toBe(true);
    expect(p.attributes.items[2].state.eql(AttrState { .Unspecified = {} })).toBe(true);

    const env = PathspecEnv {
        git_glob_pathspecs: "1",
        git_icase_pathspecs: "true",
    };
    const defs = try defaultsFromEnvironment(env);
    expect(defs.search_mode == SearchMode.PathAwareGlob).toBe(true);
    expect(defs.signature.contains(MagicSignature.ICASE)).toBe(true);

    let got_conflict = false;
    * = defaultsFromEnvironment(PathspecEnv {
        git_glob_pathspecs: "1",
        git_noglob_pathspecs: "1",
    }) catch |e| {
        if (e == PathspecError.ConflictingGlobEnv) {
            got_conflict = true;
        }
    };
    expect(got_conflict).toBe(true);
});

test("gix-pathspec: Search matching and exclusion", () => {
    const alloc = std.testing.allocator;

    let s1 = try parse(alloc, "src/**", Defaults.default());
    defer s1.deinit();
    let s2 = try parse(alloc, ":!src/generated/**", Defaults.default());
    defer s2.deinit();

    const specs: [2]Pattern = [s1, s2];
    let search = try Search.fromSpecs(alloc, &specs, null, "");
    defer search.deinit();

    expect(search.canMatchRelativePath("src", true)).toBe(true);
    expect(search.canMatchRelativePath("docs", true)).toBe(false);
    expect(std.mem.eql(u8, search.commonPrefix(), "src/")).toBe(true);

    const matched = search.patternMatchingRelativePath("src/lib.rs", false, null).?;
    expect(std.mem.eql(u8, matched.pattern.path(), "src/**")).toBe(true);
    expect(!matched.isExcluded()).toBe(true);
    expect(matched.kind == MatchKind.WildcardMatch).toBe(true);

    const excluded = search.patternMatchingRelativePath("src/generated/lib.rs", false, null).?;
    expect(excluded.isExcluded()).toBe(true);

    expect(wildmatch("a/*/c", "a/b/c", Case.Sensitive, true)).toBe(true);
    expect(wildmatch("a/*/c", "a/b/d/c", Case.Sensitive, true)).toBe(false);
    expect(wildmatch("a/**/c", "a/b/d/c", Case.Sensitive, true)).toBe(true);
});
