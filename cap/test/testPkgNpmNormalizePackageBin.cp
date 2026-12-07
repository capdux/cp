// cap/test/testPkgNpmNormalizePackageBin.cp — Tests for npm-normalize-package-bin package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BinEntry,
    BinFieldKind,
    PackageManifest,
    NormalizedPackage,
    normalize,
    sanitizeBinKey,
    sanitizeBinTarget,
    posixBasename,
} from "npm-normalize-package-bin";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("npm-normalize-package-bin: string bin with scoped and unscoped package name", () => {
    const alloc = std.heap.page_allocator;

    const pkg1 = PackageManifest.withString("my-cli", "./bin/cli.js");
    let res1 = try normalize(alloc, pkg1);
    defer res1.deinit();
    expect(res1.hasBin()).toBe(true);
    expect(res1.count() == 1).toBe(true);
    expect(strEq(res1.get("my-cli").?, "bin/cli.js")).toBe(true);

    const pkg2 = PackageManifest.withString("@scope/tool", "bin\\tool.js");
    let res2 = try normalize(alloc, pkg2);
    defer res2.deinit();
    expect(res2.hasBin()).toBe(true);
    expect(strEq(res2.get("tool").?, "bin/tool.js")).toBe(true);

    const pkg3 = PackageManifest.withString(null, "./bin/cli.js");
    let res3 = try normalize(alloc, pkg3);
    defer res3.deinit();
    expect(res3.hasBin()).toBe(false);
});

test("npm-normalize-package-bin: array bin normalization", () => {
    const alloc = std.heap.page_allocator;
    const paths: [2][]const u8 = .{ "./bin/a.js", "scripts/b.sh" };
    const pkg = PackageManifest.withArray("arr-pkg", &paths);

    let res = try normalize(alloc, pkg);
    defer res.deinit();
    expect(res.hasBin()).toBe(true);
    expect(res.count() == 2).toBe(true);
    expect(strEq(res.get("a.js").?, "bin/a.js")).toBe(true);
    expect(strEq(res.get("b.sh").?, "scripts/b.sh")).toBe(true);
});

test("npm-normalize-package-bin: object bin sanitization and path traversal defense", () => {
    const alloc = std.heap.page_allocator;
    const entries: [4]BinEntry = .{
        BinEntry{ .key = "../../evil:cmd\\name", .target = "../../bin/good.js" },
        BinEntry{ .key = "bad-target", .target = "../.." },
        BinEntry{ .key = "non-string", .target = null },
        BinEntry{ .key = "..", .target = "bin/ok.js" },
    };
    const pkg = PackageManifest.withObject("obj-pkg", &entries);

    let res = try normalize(alloc, pkg);
    defer res.deinit();
    expect(res.hasBin()).toBe(true);
    expect(res.count() == 1).toBe(true);
    expect(strEq(res.get("name").?, "bin/good.js")).toBe(true);
});

test("npm-normalize-package-bin: empty/invalid bin removed", () => {
    const alloc = std.heap.page_allocator;

    let r1 = try normalize(alloc, PackageManifest.empty("x"));
    defer r1.deinit();
    expect(r1.hasBin()).toBe(false);

    let r2 = try normalize(alloc, PackageManifest.withInvalid("x"));
    defer r2.deinit();
    expect(r2.hasBin()).toBe(false);

    expect(strEq(posixBasename("/foo/bar/baz.js"), "baz.js")).toBe(true);
    const k = try sanitizeBinKey(alloc, "a:b\\c");
    defer alloc.free(k);
    expect(strEq(k, "c")).toBe(true);

    const t = try sanitizeBinTarget(alloc, "./dir\\sub/../file.js");
    defer alloc.free(t);
    expect(strEq(t, "dir/file.js")).toBe(true);
});
