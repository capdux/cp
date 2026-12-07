// cap/test/testPkgSnakeCase.cp — Tests for snake-case package
import { test, expect } from "cap:test";
import { Options, snakeCase, snakeCaseWithOptions } from "snake-case";

const std = @import("std");

test("snake-case: standard camelCase, PascalCase, kebab-case, and acronyms", () => {
    const alloc = std.heap.page_allocator;

    const r1 = try snakeCase(alloc, "camelCaseString");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "camel_case_string")).toBe(true);

    const r2 = try snakeCase(alloc, "PascalCaseWord");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "pascal_case_word")).toBe(true);

    const r3 = try snakeCase(alloc, "HTTPServerURL");
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "http_server_url")).toBe(true);

    const r4 = try snakeCase(alloc, "foo-bar.baz qux");
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "foo_bar_baz_qux")).toBe(true);
});

test("snake-case: options separateNumbers, prefixCharacters, suffixCharacters", () => {
    const alloc = std.heap.page_allocator;

    const rDefault = try snakeCase(alloc, "foo2bar");
    defer alloc.free(rDefault);
    expect(std.mem.eql(u8, rDefault, "foo2bar")).toBe(true);

    const rSep = try snakeCaseWithOptions(alloc, "foo2bar", Options{ .separateNumbers = true });
    defer alloc.free(rSep);
    expect(std.mem.eql(u8, rSep, "foo_2_bar")).toBe(true);

    const rPrefix = try snakeCaseWithOptions(alloc, "__privateField__", Options{
        .prefixCharacters = "_",
        .suffixCharacters = "_",
    });
    defer alloc.free(rPrefix);
    expect(std.mem.eql(u8, rPrefix, "__private_field__")).toBe(true);
});
