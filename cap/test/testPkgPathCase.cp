// Tests for path-case (npm path-case@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    pathCase,
    pathCaseWithOptions,
} from "../../packages/path-case/src/index.cp";

test("1. path-case — standard transformations", () => {
    const alloc = std.testing.allocator;

    const a = try pathCase(alloc, "test string");
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "test/string")).toBe(true);

    const b = try pathCase(alloc, "TestString");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "test/string")).toBe(true);

    const c = try pathCase(alloc, "XMLHttpRequest");
    defer alloc.free(c);
    expect(std.mem.eql(u8, c, "xml/http/request")).toBe(true);

    const d = try pathCase(alloc, "foo_bar.baz");
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "foo/bar/baz")).toBe(true);

    const e = try pathCase(alloc, "");
    defer alloc.free(e);
    expect(std.mem.eql(u8, e, "")).toBe(true);
});

test("2. path-case — separateNumbers option", () => {
    const alloc = std.testing.allocator;

    const a = try pathCaseWithOptions(alloc, "foo2bar", Options{ .separateNumbers = true });
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "foo/2/bar")).toBe(true);

    const b = try pathCaseWithOptions(alloc, "HELLO_WORLD", Options{});
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "hello/world")).toBe(true);
});
