// cap/test/testPkgConstantCase.cp — Tests for constant-case package
import { test, expect } from "cap:test";
import { Options, constantCase } from "constant-case";

const std = @import("std");

test("constant-case: standard camelCase, PascalCase, kebab-case, acronyms", () => {
    const alloc = std.heap.page_allocator;

    const r1 = try constantCase(alloc, "test string", Options{});
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "TEST_STRING")).toBe(true);

    const r2 = try constantCase(alloc, "camelCaseString", Options{});
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "CAMEL_CASE_STRING")).toBe(true);

    const r3 = try constantCase(alloc, "HTTPServerURL", Options{});
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "HTTP_SERVER_URL")).toBe(true);

    const r4 = try constantCase(alloc, "foo-bar.baz qux", Options{});
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "FOO_BAR_BAZ_QUX")).toBe(true);
});

test("constant-case: options separateNumbers and locale", () => {
    const alloc = std.heap.page_allocator;

    const r1 = try constantCase(alloc, "foo2bar", Options{});
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "FOO2BAR")).toBe(true);

    const r2 = try constantCase(alloc, "foo2bar", Options{ .separateNumbers = true });
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "FOO_2_BAR")).toBe(true);

    const r3 = try constantCase(alloc, "istanbul", Options{ .locale = "tr" });
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "\u{0130}STANBUL")).toBe(true);

    const rEmpty = try constantCase(alloc, "", Options{});
    defer alloc.free(rEmpty);
    expect(std.mem.eql(u8, rEmpty, "")).toBe(true);
});
