// Tests for responselike (npm/responselike@4.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { Response, ResponseOptions, HeaderInput } from "responselike";

test("responselike: init lowercases headers and stores fields", () => {
    const alloc = std.testing.allocator;
    const hdrs: [2]HeaderInput = [
        HeaderInput { name: "Content-Type", value: "application/json" },
        HeaderInput { name: "X-Custom-ID", value: "abc-123" },
    ];
    let res = try Response.init(alloc, ResponseOptions {
        status_code: 200,
        headers: &hdrs,
        body: "{\"ok\":true}",
        url: "https://example.com/api",
    });
    defer res.deinit();

    expect(res.status_code).toBe(200);
    expect(res.complete).toBe(true);
    expect(std.mem.eql(u8, res.url, "https://example.com/api")).toBe(true);
    expect(std.mem.eql(u8, res.headers.items[0].name, "content-type")).toBe(true);
    expect(std.mem.eql(u8, res.headers.items[1].name, "x-custom-id")).toBe(true);
    expect(std.mem.eql(u8, res.getHeader("CONTENT-TYPE").?, "application/json")).toBe(true);
    expect(res.getHeader("Missing") == null).toBe(true);
});

test("responselike: read pushes body once then returns null", () => {
    const alloc = std.testing.allocator;
    let res = try Response.init(alloc, ResponseOptions {
        status_code: 201,
        body: "hello stream",
        url: "https://example.com/",
    });
    defer res.deinit();

    const first = res.read();
    expect(first != null).toBe(true);
    expect(std.mem.eql(u8, first.?, "hello stream")).toBe(true);
    expect(res.read() == null).toBe(true);
});

test("responselike: rejects status_code 0", () => {
    const alloc = std.testing.allocator;
    let failed = false;
    * = Response.init(alloc, ResponseOptions { status_code: 0 }) catch { failed = true; };
    expect(failed).toBe(true);
});
