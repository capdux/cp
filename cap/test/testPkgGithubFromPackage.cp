// cap/test/testPkgGithubFromPackage.cp — Tests for github-from-package package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RepositoryField,
    PackageInfo,
    matchGithubUrl,
    githubFromPackage,
    githubFromJson,
} from "github-from-package";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("github-from-package: matches all 5 upstream test fixtures a.json..e.json", () => {
    const alloc = std.heap.page_allocator;
    const expected = "https://github.com/substack/beep-boop";

    const json_a = "{\"name\":\"beep-boop\",\"version\":\"1.2.3\",\"repository\":{\"type\":\"git\",\"url\":\"git@github.com:substack/beep-boop.git\"}}";
    const r_a = (try githubFromJson(alloc, json_a)).?;
    defer alloc.free(r_a);
    expect(strEq(r_a, expected)).toBe(true);

    const json_b = "{\"name\":\"beep-boop\",\"version\":\"1.2.3\",\"repository\":\"git@github.com:substack/beep-boop.git\"}";
    const r_b = (try githubFromJson(alloc, json_b)).?;
    defer alloc.free(r_b);
    expect(strEq(r_b, expected)).toBe(true);

    const json_c = "{\"name\":\"beep-boop\",\"version\":\"1.2.3\",\"repository\":\"https://github.com/substack/beep-boop.git\"}";
    const r_c = (try githubFromJson(alloc, json_c)).?;
    defer alloc.free(r_c);
    expect(strEq(r_c, expected)).toBe(true);

    const json_d = "{\"name\":\"beep-boop\",\"version\":\"1.2.3\",\"repository\":{\"url\":\"https://github.com/substack/beep-boop\"}}";
    const r_d = (try githubFromJson(alloc, json_d)).?;
    defer alloc.free(r_d);
    expect(strEq(r_d, expected)).toBe(true);

    const json_e = "{\"name\":\"beep-boop\",\"version\":\"1.2.3\",\"homepage\":\"https://github.com/substack/beep-boop/issues\"}";
    const r_e = (try githubFromJson(alloc, json_e)).?;
    defer alloc.free(r_e);
    expect(strEq(r_e, expected)).toBe(true);
});

test("github-from-package: structured PackageInfo and non-github fallback", () => {
    const alloc = std.heap.page_allocator;
    const expected = "https://github.com/substack/beep-boop";

    const p1 = PackageInfo{
        .name = "beep-boop",
        .repository = RepositoryField{
            .repo_type = "git",
            .url = "git@github.com:substack/beep-boop.git",
        },
    };
    const r1 = (try githubFromPackage(alloc, p1)).?;
    defer alloc.free(r1);
    expect(strEq(r1, expected)).toBe(true);

    const p2 = PackageInfo{
        .name = "beep-boop",
        .homepage = "https://github.com/substack/beep-boop/issues",
    };
    const r2 = (try githubFromPackage(alloc, p2)).?;
    defer alloc.free(r2);
    expect(strEq(r2, expected)).toBe(true);

    const p_none = PackageInfo{
        .name = "local-pkg",
        .homepage = "https://example.com/no-repo",
    };
    expect((try githubFromPackage(alloc, p_none)) == null).toBe(true);

    const m = (try matchGithubUrl(alloc, "git://github.com/substack/beep-boop.git")).?;
    defer alloc.free(m);
    expect(strEq(m, expected)).toBe(true);
});
