// Tests for encoding (npm/encoding@0.1.14)
const std = @import("std");
import { test, expect } from "cap:test";
import { checkEncoding, convert } from "../../packages/encoding/src/index.cp";

test("encoding: checkEncoding normalizes charset aliases", () => {
    const alloc = std.testing.allocator;
    const a = try checkEncoding(alloc, "  latin1 ");
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "ISO-8859-1")).toBe(true);

    const b = try checkEncoding(alloc, "win_1252");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "WINDOWS-1252")).toBe(true);

    const c = try checkEncoding(alloc, "utf8");
    defer alloc.free(c);
    expect(std.mem.eql(u8, c, "UTF-8")).toBe(true);

    const d = try checkEncoding(alloc, "ks_c_5601-1987");
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "CP949")).toBe(true);

    const e = try checkEncoding(alloc, "us-ascii");
    defer alloc.free(e);
    expect(std.mem.eql(u8, e, "ASCII")).toBe(true);
});

test("encoding: convert UTF-8 <-> Latin1 and Windows-1252", () => {
    const alloc = std.testing.allocator;
    // "café" in UTF-8 -> Latin1
    const latin = try convert(alloc, "caf\xC3\xA9", "latin1", "utf8");
    defer alloc.free(latin);
    expect(latin.len).toBe(4);
    expect(latin[3]).toBe(0xE9);

    // Latin1 -> UTF-8
    const back = try convert(alloc, latin, "UTF-8", "ISO-8859-1");
    defer alloc.free(back);
    expect(std.mem.eql(u8, back, "caf\xC3\xA9")).toBe(true);

    // Same encoding passthrough
    const same = try convert(alloc, "hello", "utf8", "");
    defer alloc.free(same);
    expect(std.mem.eql(u8, same, "hello")).toBe(true);

    // Windows-1252 Euro sign (0x80) -> UTF-8 (E2 82 AC)
    const euro_w1252: [1]u8 = [0x80];
    const euro_utf8 = try convert(alloc, &euro_w1252, "utf-8", "win1252");
    defer alloc.free(euro_utf8);
    expect(std.mem.eql(u8, euro_utf8, "\xE2\x82\xAC")).toBe(true);
});
