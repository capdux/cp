// cap/test/testPkgSentenceCase.cp — Tests for sentence-case package
import { test, expect } from "cap:test";
import { Options, sentenceCase } from "sentence-case";

const std = @import("std");

test("sentence-case: standard transformations", () => {
    const alloc = std.heap.page_allocator;

    const r1 = try sentenceCase(alloc, "test string", Options{});
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "Test string")).toBe(true);

    const r2 = try sentenceCase(alloc, "TestString", Options{});
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "Test string")).toBe(true);

    const r3 = try sentenceCase(alloc, "TEST_STRING", Options{});
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "Test string")).toBe(true);

    const r4 = try sentenceCase(alloc, "HTTPServerURL", Options{});
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "Http server url")).toBe(true);

    const r5 = try sentenceCase(alloc, "foo-bar.baz", Options{});
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "Foo bar baz")).toBe(true);
});

test("sentence-case: options separateNumbers, locale, empty", () => {
    const alloc = std.heap.page_allocator;

    const r1 = try sentenceCase(alloc, "foo2bar", Options{ .separateNumbers = true });
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "Foo 2 bar")).toBe(true);

    const r2 = try sentenceCase(alloc, "istanbul_city", Options{ .locale = "tr" });
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "\u{0130}stanbul city")).toBe(true);

    const r3 = try sentenceCase(alloc, "", Options{});
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "")).toBe(true);
});
