// Tests for camel-case (npm camel-case@5.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    camelCase,
    camelCaseTransform,
    camelCaseTransformMerge,
    split,
    freeWords,
} from "../../packages/camel-case/src/index.cp";

test("1. camel-case — standard cases from upstream test suite", () => {
    let alloc = std.testing.allocator;
    const opts = Options{};

    const r1 = try camelCase(alloc, "", opts);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "")).toBe(true);

    const r2 = try camelCase(alloc, "test", opts);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "test")).toBe(true);

    const r3 = try camelCase(alloc, "test string", opts);
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "testString")).toBe(true);

    const r4 = try camelCase(alloc, "Test String", opts);
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "testString")).toBe(true);

    const r5 = try camelCase(alloc, "TestV2", opts);
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "testV2")).toBe(true);

    const r6 = try camelCase(alloc, "_foo_bar_", opts);
    defer alloc.free(r6);
    expect(std.mem.eql(u8, r6, "fooBar")).toBe(true);

    const r7 = try camelCase(alloc, "version 1.2.10", opts);
    defer alloc.free(r7);
    expect(std.mem.eql(u8, r7, "version_1_2_10")).toBe(true);

    const r8 = try camelCase(alloc, "version 1.21.0", opts);
    defer alloc.free(r8);
    expect(std.mem.eql(u8, r8, "version_1_21_0")).toBe(true);
});

test("2. camel-case — separateNumbers, mergeAmbiguousCharacters, prefix/suffix", () => {
    let alloc = std.testing.allocator;

    const r1 = try camelCase(alloc, "foo2bar", Options{ .separateNumbers = true });
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "foo_2Bar")).toBe(true);

    const r2 = try camelCase(alloc, "version 1.2.10", Options{ .mergeAmbiguousCharacters = true });
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "version1210")).toBe(true);

    const r3 = try camelCase(alloc, "__foo_bar__", Options{ .prefixCharacters = "_", .suffixCharacters = "_" });
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "__fooBar__")).toBe(true);
});

test("3. camel-case — acronyms, split, and direct transforms", () => {
    let alloc = std.testing.allocator;

    const r1 = try camelCase(alloc, "XMLHttpRequest", Options{});
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "xmlHttpRequest")).toBe(true);

    const words = try split(alloc, "hello_world-fooBar", Options{});
    defer freeWords(alloc, words);
    expect(words.len).toBe(4);
    expect(std.mem.eql(u8, words[0], "hello")).toBe(true);
    expect(std.mem.eql(u8, words[3], "Bar")).toBe(true);

    const t1 = try camelCaseTransform(alloc, "2nd", 1, "");
    defer alloc.free(t1);
    expect(std.mem.eql(u8, t1, "_2nd")).toBe(true);

    const t2 = try camelCaseTransformMerge(alloc, "2nd", 1, "");
    defer alloc.free(t2);
    expect(std.mem.eql(u8, t2, "2nd")).toBe(true);
});
