// Tests for sanitize-filename (npm/sanitize-filename@1.6.5)
const std = @import("std");
import { test, expect } from "cap:test";
import { sanitize, Options } from "sanitize-filename";

test("sanitize-filename: valid names and illegal characters", () => {
    const alloc = std.testing.allocator;

    const r1 = try sanitize(alloc, "the quick brown fox jumped over the lazy dog", Options {});
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "the quick brown fox jumped over the lazy dog")).toBe(true);

    const r2 = try sanitize(alloc, "a/b?c<d>e\\f:g*h|i\"j", Options {});
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "abcdefghij")).toBe(true);

    const r3 = try sanitize(alloc, "foo/bar:baz", Options { replacement: "_" });
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "foo_bar_baz")).toBe(true);
});

test("sanitize-filename: control chars, dots, trailing dots/spaces, Windows reserved", () => {
    const alloc = std.testing.allocator;

    const ctrl = try sanitize(alloc, "a\x00b\x1fc\xc2\x80d\xc2\x9fe", Options {});
    defer alloc.free(ctrl);
    expect(std.mem.eql(u8, ctrl, "abcde")).toBe(true);

    const dots = try sanitize(alloc, "..", Options {});
    defer alloc.free(dots);
    expect(std.mem.eql(u8, dots, "")).toBe(true);

    const trailing = try sanitize(alloc, "hello. . ", Options { replacement: "_" });
    defer alloc.free(trailing);
    expect(std.mem.eql(u8, trailing, "hello_")).toBe(true);

    const win1 = try sanitize(alloc, "CON", Options {});
    defer alloc.free(win1);
    expect(std.mem.eql(u8, win1, "")).toBe(true);

    const win2 = try sanitize(alloc, "lpt9.txt", Options {});
    defer alloc.free(win2);
    expect(std.mem.eql(u8, win2, "")).toBe(true);

    const win3 = try sanitize(alloc, "COM\xc2\xb2.log", Options {});
    defer alloc.free(win3);
    expect(std.mem.eql(u8, win3, "")).toBe(true);

    const bad_repl = try sanitize(alloc, "a/b", Options { replacement: ":" });
    defer alloc.free(bad_repl);
    expect(std.mem.eql(u8, bad_repl, "ab")).toBe(true);
});

test("sanitize-filename: UTF-8 255-byte truncation on valid boundary", () => {
    const alloc = std.testing.allocator;
    // 90 x 3-byte UTF-8 char '中' = 270 bytes -> truncated to 85 * 3 = 255 bytes
    let long_buf: [270]u8 = undefined;
    for (i of 0..90) {
        long_buf[i * 3] = 0xe4;
        long_buf[i * 3 + 1] = 0xb8;
        long_buf[i * 3 + 2] = 0xad;
    }
    const res = try sanitize(alloc, &long_buf, Options {});
    defer alloc.free(res);
    expect(res.len == 255).toBe(true);
});
