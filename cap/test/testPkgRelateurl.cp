// Tests for relateurl (npm/relateurl@0.2.7)
const std = @import("std");
import { test, expect } from "cap:test";
import { RelateUrl, relate, OptionsPatch, Output, RelateError } from "relateurl";

fn expectRelate(
    alloc: std.mem.Allocator,
    from_url: []const u8,
    to_url: []const u8,
    opts: OptionsPatch?,
    expected: []const u8,
): !void {
    const actual = try relate(alloc, from_url, to_url, opts);
    defer alloc.free(actual);
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("relateurl mismatch: expected '{s}', got '{s}'\n", .{ expected, actual });
    }
    expect(std.mem.eql(u8, actual, expected)).toBe(true);
}

test("relateurl: shortest, pathRelative, rootRelative, absolute modes", () => {
    const alloc = std.testing.allocator;
    const base = "http://example.com/dir1/dir2/page.html";

    // Same directory
    try expectRelate(alloc, base, "http://example.com/dir1/dir2/other.html", null, "other.html");

    // Parent directory
    try expectRelate(alloc, base, "http://example.com/dir1/other.html", null, "../other.html");

    // Root-relative vs path-relative vs absolute
    try expectRelate(
        alloc,
        base,
        "http://example.com/dir1/dir2/other.html",
        OptionsPatch { output: .root_relative },
        "/dir1/dir2/other.html",
    );
    try expectRelate(
        alloc,
        base,
        "http://example.com/dir1/dir2/other.html",
        OptionsPatch { output: .path_relative },
        "other.html",
    );
    try expectRelate(
        alloc,
        base,
        "other.html",
        OptionsPatch { output: .absolute },
        "http://example.com/dir1/dir2/other.html",
    );

    // Directory index removal
    try expectRelate(alloc, base, "http://example.com/dir1/dir2/index.html", null, "./");
    try expectRelate(
        alloc,
        base,
        "http://example.com/dir1/dir2/index.html",
        OptionsPatch { remove_directory_indexes: false },
        "index.html",
    );
});

test("relateurl: schemeRelative, ignore_www, queries, rejectedSchemes, reusable instance", () => {
    const alloc = std.testing.allocator;

    // Cross-host scheme-relative & root trailing slash removal
    try expectRelate(alloc, "http://example.com/a/b", "http://other.com/", null, "//other.com");
    try expectRelate(
        alloc,
        "http://example.com/a/b",
        "http://other.com/",
        OptionsPatch { scheme_relative: false, remove_root_trailing_slash: false },
        "http://other.com/",
    );

    // ignore_www
    try expectRelate(
        alloc,
        "http://www.example.com/dir/page.html",
        "http://example.com/dir/other.html",
        OptionsPatch { ignore_www: true },
        "other.html",
    );

    // removeEmptyQueries
    try expectRelate(
        alloc,
        "http://example.com/dir/page.html",
        "http://example.com/dir/other.html?a=&b=1&c=hello%20world",
        OptionsPatch { remove_empty_queries: true },
        "other.html?b=1&c=hello+world",
    );

    // Rejected schemes returned verbatim
    try expectRelate(alloc, "http://example.com/", "mailto:test@example.com", null, "mailto:test@example.com");
    try expectRelate(alloc, "http://example.com/", "javascript:void(0)", null, "javascript:void(0)");

    // Hash-only
    try expectRelate(alloc, "http://example.com/dir/page.html", "http://example.com/dir/page.html#sec", null, "#sec");

    // Reusable instance
    let rel = try RelateUrl.init(alloc, "https://example.com/docs/v1/intro.html", null);
    defer rel.deinit();

    const r1 = try rel.relate(alloc, "https://example.com/docs/v1/guide.html", null);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "guide.html")).toBe(true);

    const r2 = try rel.relate(alloc, "https://example.com/docs/v2/guide.html", null);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "../v2/guide.html")).toBe(true);

    // Errors: empty from & non-absolute from
    const err_empty = relate(alloc, "", "http://example.com/", null);
    expect(err_empty == RelateError.FromNotDefined).toBe(true);
    const err_rel = relate(alloc, "/relative/path", "http://example.com/", null);
    expect(err_rel == RelateError.FromNotAbsolute).toBe(true);
});
