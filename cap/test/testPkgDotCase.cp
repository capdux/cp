// Tests for dot-case (npm dot-case@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    dotCase,
    dotCaseWithOptions,
    split,
    freeWords,
    toLower,
} from "../../packages/dot-case/src/index.cp";

test("1. dot-case — basic camelCase, PascalCase, snake_case, kebab-case, spaces", () => {
    const alloc = std.testing.allocator;

    const r1 = try dotCase(alloc, "testString");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "test.string")).toBe(true);

    const r2 = try dotCase(alloc, "TestString");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "test.string")).toBe(true);

    const r3 = try dotCase(alloc, "test_string");
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "test.string")).toBe(true);

    const r4 = try dotCase(alloc, "test-string");
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "test.string")).toBe(true);

    const r5 = try dotCase(alloc, "test string");
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "test.string")).toBe(true);
});

test("2. dot-case — acronyms, punctuation, empty string, single word", () => {
    const alloc = std.testing.allocator;

    const r1 = try dotCase(alloc, "XMLHttpRequest");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "xml.http.request")).toBe(true);

    const r2 = try dotCase(alloc, "dot.case");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "dot.case")).toBe(true);

    const r3 = try dotCase(alloc, "path/case");
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "path.case")).toBe(true);

    const r4 = try dotCase(alloc, "");
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "")).toBe(true);

    const r5 = try dotCase(alloc, "hello");
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "hello")).toBe(true);

    const r6 = try dotCase(alloc, "  ---__hello___world__  ");
    defer alloc.free(r6);
    expect(std.mem.eql(u8, r6, "hello.world")).toBe(true);
});

test("3. dot-case — options: separateNumbers, prefixCharacters, suffixCharacters, locale", () => {
    const alloc = std.testing.allocator;

    const r1 = try dotCase(alloc, "version2Release");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "version2.release")).toBe(true);

    const r2 = try dotCaseWithOptions(alloc, "version2Release", Options{ .separateNumbers = true });
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "version.2.release")).toBe(true);

    const r3 = try dotCaseWithOptions(alloc, "__privateField__", Options{
        .prefixCharacters = "_",
        .suffixCharacters = "_",
    });
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "__private.field__")).toBe(true);

    const r4 = try dotCaseWithOptions(alloc, "ISTANBUL", Options{ .locale = "tr" });
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "ıstanbul")).toBe(true);
});

test("4. dot-case — split and toLower helpers", () => {
    const alloc = std.testing.allocator;

    const words = try split(alloc, "fooBarBaz", Options{});
    defer freeWords(alloc, words);
    expect(words.len).toBe(3);
    expect(std.mem.eql(u8, words[0], "foo")).toBe(true);
    expect(std.mem.eql(u8, words[1], "Bar")).toBe(true);
    expect(std.mem.eql(u8, words[2], "Baz")).toBe(true);

    const low = try toLower(alloc, "ÜBER", "");
    defer alloc.free(low);
    expect(std.mem.eql(u8, low, "über")).toBe(true);
});
