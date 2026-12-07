// Tests for glob-to-regex.js (npm/glob-to-regex.js@1.3.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { ToRegexOptions, posixClass, expandBraces, toRegex, parseRegExpLiteral } from "glob-to-regex.js";

test("glob-to-regex.js: basic wildcards, globstar, and escaping", () => {
    const alloc = std.testing.allocator;
    let r1 = try toRegex(alloc, "src/*.ts", ToRegexOptions {});
    defer r1.deinit(alloc);
    expect(std.mem.eql(u8, r1.source, "^src/[^/]*\\.ts$")).toBe(true);
    expect(std.mem.eql(u8, r1.flags, "")).toBe(true);

    let r2 = try toRegex(alloc, "src/**/*.js", ToRegexOptions { nocase: true });
    defer r2.deinit(alloc);
    expect(std.mem.eql(u8, r2.source, "^src/(?:.*/)?[^/]*\\.js$")).toBe(true);
    expect(std.mem.eql(u8, r2.flags, "i")).toBe(true);

    let r3 = try toRegex(alloc, "a?c.txt", ToRegexOptions {});
    defer r3.deinit(alloc);
    expect(std.mem.eql(u8, r3.source, "^a[^/]c\\.txt$")).toBe(true);
});

test("glob-to-regex.js: character classes and POSIX classes", () => {
    const alloc = std.testing.allocator;
    expect(std.mem.eql(u8, posixClass("digit").?, "0-9")).toBe(true);
    expect(posixClass("nope") == null).toBe(true);

    let r1 = try toRegex(alloc, "[!a-z][[:digit:]]", ToRegexOptions {});
    defer r1.deinit(alloc);
    expect(std.mem.eql(u8, r1.source, "^[^a-z][0-9]$")).toBe(true);
});

test("glob-to-regex.js: brace expansion and numeric/alpha ranges", () => {
    const alloc = std.testing.allocator;
    const exp1 = try expandBraces(alloc, "file.{js,ts}", 100);
    defer {
        for (item of exp1) alloc.free(item);
        alloc.free(exp1);
    }
    expect(exp1.len == 2).toBe(true);
    expect(std.mem.eql(u8, exp1[0], "file.js")).toBe(true);
    expect(std.mem.eql(u8, exp1[1], "file.ts")).toBe(true);

    const exp2 = try expandBraces(alloc, "{01..05..2}", 100);
    defer {
        for (item of exp2) alloc.free(item);
        alloc.free(exp2);
    }
    expect(exp2.len == 3).toBe(true);
    expect(std.mem.eql(u8, exp2[0], "01")).toBe(true);
    expect(std.mem.eql(u8, exp2[1], "03")).toBe(true);
    expect(std.mem.eql(u8, exp2[2], "05")).toBe(true);

    let r = try toRegex(alloc, "*.{html,txt}", ToRegexOptions {});
    defer r.deinit(alloc);
    expect(std.mem.eql(u8, r.source, "^(?:[^/]*\\.html|[^/]*\\.txt)$")).toBe(true);
});

test("glob-to-regex.js: extglob, dot=false, and regex literal parsing", () => {
    const alloc = std.testing.allocator;
    let r1 = try toRegex(alloc, "+(foo|bar).js", ToRegexOptions { extglob: true });
    defer r1.deinit(alloc);
    expect(std.mem.eql(u8, r1.source, "^(?:foo|bar)+\\.js$")).toBe(true);

    let r2 = try toRegex(alloc, "*", ToRegexOptions { dot: false });
    defer r2.deinit(alloc);
    expect(std.mem.eql(u8, r2.source, "^(?!\\.)[^/]+$")).toBe(true);

    const lit = parseRegExpLiteral("/^foo$/i").?;
    expect(std.mem.eql(u8, lit.expr, "^foo$")).toBe(true);
    expect(std.mem.eql(u8, lit.flags, "i")).toBe(true);
    expect(parseRegExpLiteral("plain.glob") == null).toBe(true);
});
