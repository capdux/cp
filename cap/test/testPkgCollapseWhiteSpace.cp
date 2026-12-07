// cap/test/testPkgCollapseWhiteSpace.cp — Tests for collapse-white-space package
const std = @import("std");
import { test, expect } from "cap:test";
import { collapseWhiteSpace, Options, Style } from "collapse-white-space";

test("collapse-white-space: default js style", () => {
    const alloc = std.testing.allocator;

    const r1 = try collapseWhiteSpace(alloc, " \t\n bar \n\t foo \r\n ", Options{});
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, " bar foo ")).toBe(true);

    // Unicode non-breaking space U+00A0 collapsed in js style
    const r2 = try collapseWhiteSpace(alloc, "a\u{00A0}\u{2003}b", Options{});
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "a b")).toBe(true);
});

test("collapse-white-space: html style, trim, and preserveLineEndings", () => {
    const alloc = std.testing.allocator;

    // HTML style does NOT collapse U+00A0
    const r1 = try collapseWhiteSpace(alloc, "a\u{00A0}  b", Options.fromStyle("html"));
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "a\u{00A0} b")).toBe(true);

    // trim drops leading/trailing whitespace
    const r2 = try collapseWhiteSpace(alloc, "  foo   bar  ", Options{ trim: true });
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "foo bar")).toBe(true);

    // preserveLineEndings preserves CRLF / LF / CR
    const r3 = try collapseWhiteSpace(alloc, "foo \r\n  bar \n baz", Options{ preserveLineEndings: true });
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "foo\r\nbar\nbaz")).toBe(true);
});
