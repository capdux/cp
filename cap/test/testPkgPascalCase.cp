// Tests for pascal-case (npm pascal-case@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    pascalCase,
    pascalCaseWithOptions,
    pascalCaseTransform,
    pascalCaseTransformMerge,
    split,
    freeWords,
} from "../../packages/pascal-case/src/index.cp";

test("1. pascal-case — standard transformations", () => {
    const alloc = std.testing.allocator;

    const a = try pascalCase(alloc, "test string");
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "TestString")).toBe(true);

    const b = try pascalCase(alloc, "test_string");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "TestString")).toBe(true);

    const c = try pascalCase(alloc, "XMLHttpRequest");
    defer alloc.free(c);
    expect(std.mem.eql(u8, c, "XmlHttpRequest")).toBe(true);

    const d = try pascalCase(alloc, "version 1.2.10");
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "Version_1_2_10")).toBe(true);

    const e = try pascalCase(alloc, "");
    defer alloc.free(e);
    expect(std.mem.eql(u8, e, "")).toBe(true);
});

test("2. pascal-case — mergeAmbiguousCharacters, separateNumbers, prefix/suffix", () => {
    const alloc = std.testing.allocator;

    const merged = try pascalCaseWithOptions(alloc, "version 1.2.10", Options{
        .mergeAmbiguousCharacters = true,
    });
    defer alloc.free(merged);
    expect(std.mem.eql(u8, merged, "Version1210")).toBe(true);

    const sep = try pascalCaseWithOptions(alloc, "foo2bar", Options{
        .separateNumbers = true,
    });
    defer alloc.free(sep);
    expect(std.mem.eql(u8, sep, "Foo_2Bar")).toBe(true);

    const t1 = try pascalCaseTransform(alloc, "123", 1, "");
    defer alloc.free(t1);
    expect(std.mem.eql(u8, t1, "_123")).toBe(true);

    const t2 = try pascalCaseTransformMerge(alloc, "123", "");
    defer alloc.free(t2);
    expect(std.mem.eql(u8, t2, "123")).toBe(true);

    const words = try split(alloc, "foo-bar", Options{});
    defer freeWords(alloc, words);
    expect(words.len).toBe(2);
});
