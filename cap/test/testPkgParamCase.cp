// Tests for param-case (npm param-case@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    paramCase,
    paramCaseWithOptions,
    split,
    freeWords,
    toLower,
} from "../../packages/param-case/src/index.cp";

test("1. param-case — standard transformations", () => {
    const alloc = std.testing.allocator;

    const a = try paramCase(alloc, "test string");
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "test-string")).toBe(true);

    const b = try paramCase(alloc, "TestString");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "test-string")).toBe(true);

    const c = try paramCase(alloc, "XMLHttpRequest");
    defer alloc.free(c);
    expect(std.mem.eql(u8, c, "xml-http-request")).toBe(true);

    const d = try paramCase(alloc, "foo_bar.baz");
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "foo-bar-baz")).toBe(true);

    const e = try paramCase(alloc, "");
    defer alloc.free(e);
    expect(std.mem.eql(u8, e, "")).toBe(true);
});

test("2. param-case — separateNumbers, prefix/suffix, and locale options", () => {
    const alloc = std.testing.allocator;

    const a = try paramCaseWithOptions(alloc, "foo2bar", Options{ .separateNumbers = true });
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "foo-2-bar")).toBe(true);

    const b = try paramCaseWithOptions(alloc, "__helloWorld__", Options{
        .prefixCharacters = "_",
        .suffixCharacters = "_",
    });
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "__hello-world__")).toBe(true);

    const words = try split(alloc, "helloWorld123", Options{ .separateNumbers = true });
    defer freeWords(alloc, words);
    expect(words.len).toBe(3);

    const low = try toLower(alloc, "HELLO", "");
    defer alloc.free(low);
    expect(std.mem.eql(u8, low, "hello")).toBe(true);
});
