// Tests for header-case (npm header-case@3.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    headerCase,
    headerCaseWithOptions,
} from "../../packages/header-case/src/index.cp";

test("1. header-case — standard HTTP header transformations", () => {
    const alloc = std.testing.allocator;

    const a = try headerCase(alloc, "test string");
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "Test-String")).toBe(true);

    const b = try headerCase(alloc, "contentType");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "Content-Type")).toBe(true);

    const c = try headerCase(alloc, "XMLHttpRequest");
    defer alloc.free(c);
    expect(std.mem.eql(u8, c, "Xml-Http-Request")).toBe(true);

    const d = try headerCase(alloc, "x_forwarded_for");
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "X-Forwarded-For")).toBe(true);

    const e = try headerCase(alloc, "");
    defer alloc.free(e);
    expect(std.mem.eql(u8, e, "")).toBe(true);
});

test("2. header-case — separateNumbers option", () => {
    const alloc = std.testing.allocator;

    const a = try headerCaseWithOptions(alloc, "http2Header", Options{ .separateNumbers = true });
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "Http-2-Header")).toBe(true);

    const b = try headerCaseWithOptions(alloc, "ACCEPT_ENCODING", Options{});
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "Accept-Encoding")).toBe(true);
});
