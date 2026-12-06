// Tests for fast-decode-uri-component (npm fast-decode-uri-component@1.0.1 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    UTF8_ACCEPT,
    UTF8_REJECT,
    UTF8_DATA,
    hexCodeToInt,
    decodeURIComponent,
    fastDecodeURIComponent,
} from "../../packages/fast-decode-uri-component/src/index.cp";

test("1. fast-decode-uri-component — basic ASCII and percent sequences", () => {
    const alloc = std.testing.allocator;

    expect(UTF8_ACCEPT).toBe(12);
    expect(UTF8_REJECT).toBe(0);
    expect(UTF8_DATA.len).toBe(376);
    expect(hexCodeToInt('a', 4)).toBe(160);
    expect(hexCodeToInt('F', 0)).toBe(15);
    expect(hexCodeToInt('z', 0)).toBe(255);

    const plain = (try decodeURIComponent(alloc, "test")).?;
    defer alloc.free(plain);
    expect(std.mem.eql(u8, plain, "test")).toBe(true);

    const plus = (try decodeURIComponent(alloc, "a+b+c+d")).?;
    defer alloc.free(plus);
    expect(std.mem.eql(u8, plus, "a+b+c+d")).toBe(true);

    const pct = (try decodeURIComponent(alloc, "%25")).?;
    defer alloc.free(pct);
    expect(std.mem.eql(u8, pct, "%")).toBe(true);

    const mixed = (try decodeURIComponent(alloc, "%61+%4d%4D")).?;
    defer alloc.free(mixed);
    expect(std.mem.eql(u8, mixed, "a+MM")).toBe(true);

    const slash = (try fastDecodeURIComponent(alloc, "/test/hel%2Flo")).?;
    defer alloc.free(slash);
    expect(std.mem.eql(u8, slash, "/test/hel/lo")).toBe(true);
});

test("2. fast-decode-uri-component — multi-byte UTF-8 decoding", () => {
    const alloc = std.testing.allocator;

    const nordic = (try decodeURIComponent(alloc, "st%C3%A5le")).?;
    defer alloc.free(nordic);
    expect(std.mem.eql(u8, nordic, "ståle")).toBe(true);

    const micro = (try decodeURIComponent(alloc, "%C2%B5")).?;
    defer alloc.free(micro);
    expect(std.mem.eql(u8, micro, "µ")).toBe(true);

    const bom = (try decodeURIComponent(alloc, "%EF%BB%BFtest")).?;
    defer alloc.free(bom);
    expect(std.mem.eql(u8, bom, "\u{FEFF}test")).toBe(true);

    const emoji = (try decodeURIComponent(alloc, "%F0%9F%98%80")).?;
    defer alloc.free(emoji);
    expect(std.mem.eql(u8, emoji, "😀")).toBe(true);
});

test("3. fast-decode-uri-component — malformed inputs return null safely", () => {
    const alloc = std.testing.allocator;

    expect((try decodeURIComponent(alloc, "%")) == null).toBe(true);
    expect((try decodeURIComponent(alloc, "%2")) == null).toBe(true);
    expect((try decodeURIComponent(alloc, "%%25%%")) == null).toBe(true);
    expect((try decodeURIComponent(alloc, "st%C3%A5le%")) == null).toBe(true);
    expect((try decodeURIComponent(alloc, "%E0%A4%A")) == null).toBe(true);
    expect((try decodeURIComponent(alloc, "%ab")) == null).toBe(true);
    expect((try decodeURIComponent(alloc, "/test/hel%\"Flo")) == null).toBe(true);
});
