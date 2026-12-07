// cap/test/testPkgDecodeUriComponent.cp — Tests for decode-uri-component package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    REPLACEMENT_CHAR,
    DOUBLE_REPLACEMENT_CHAR,
    parsePercentByte,
    utf8SequenceLength,
    isContinuationByte,
    tryDecodeURIComponent,
    decode,
    customDecodeURIComponent,
    decodeUriComponent,
} from "decode-uri-component";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("decode-uri-component: helper functions parsePercentByte, utf8SequenceLength, isContinuationByte", () => {
    const pb = parsePercentByte("%C3%A5", 0).?;
    expect(pb.byte == 0xC3).toBe(true);
    expect(pb.next == 3).toBe(true);
    expect(parsePercentByte("%GG", 0) == null).toBe(true);
    expect(parsePercentByte("%2", 0) == null).toBe(true);

    expect(utf8SequenceLength(0x41) == 1).toBe(true);
    expect(utf8SequenceLength(0xC0) == 0).toBe(true);
    expect(utf8SequenceLength(0xC2) == 2).toBe(true);
    expect(utf8SequenceLength(0xE2) == 3).toBe(true);
    expect(utf8SequenceLength(0xF0) == 4).toBe(true);
    expect(utf8SequenceLength(0xFE) == 0).toBe(true);

    expect(isContinuationByte(0x80)).toBe(true);
    expect(isContinuationByte(0xBF)).toBe(true);
    expect(isContinuationByte(0x7F)).toBe(false);
    expect(isContinuationByte(0xC0)).toBe(false);
});

test("decode-uri-component: valid and partial/malformed URI components", () => {
    const alloc = std.heap.page_allocator;

    const r1 = try decodeUriComponent(alloc, "%25");
    defer alloc.free(r1);
    expect(strEq(r1, "%")).toBe(true);

    const r2 = try decodeUriComponent(alloc, "%");
    defer alloc.free(r2);
    expect(strEq(r2, "%")).toBe(true);

    const r3 = try decodeUriComponent(alloc, "st%C3%A5le");
    defer alloc.free(r3);
    expect(strEq(r3, "ståle")).toBe(true);

    const r4 = try decodeUriComponent(alloc, "%st%C3%A5le%");
    defer alloc.free(r4);
    expect(strEq(r4, "%ståle%")).toBe(true);

    const r5 = try decodeUriComponent(alloc, "%%7Bst%C3%A5le%7D%");
    defer alloc.free(r5);
    expect(strEq(r5, "%{ståle}%")).toBe(true);

    const r6 = try decodeUriComponent(alloc, "%7B%ab%%7C%de%%7D");
    defer alloc.free(r6);
    expect(strEq(r6, "{%ab%|%de%}")).toBe(true);

    const r7 = try decodeUriComponent(alloc, "%C2%B5");
    defer alloc.free(r7);
    expect(strEq(r7, "µ")).toBe(true);
});

test("decode-uri-component: BOM replacement, truncated %C2, and no double-decode", () => {
    const alloc = std.heap.page_allocator;

    const bom1 = try decodeUriComponent(alloc, "%FE%FF");
    defer alloc.free(bom1);
    expect(strEq(bom1, DOUBLE_REPLACEMENT_CHAR)).toBe(true);

    const bom2 = try decodeUriComponent(alloc, "%FF%FE");
    defer alloc.free(bom2);
    expect(strEq(bom2, DOUBLE_REPLACEMENT_CHAR)).toBe(true);

    const trunc = try decodeUriComponent(alloc, "%C2");
    defer alloc.free(trunc);
    expect(strEq(trunc, REPLACEMENT_CHAR)).toBe(true);

    // Ensure strict decoder returns null on invalid input
    expect((try tryDecodeURIComponent(alloc, "%FE%FF")) == null).toBe(true);
    expect((try tryDecodeURIComponent(alloc, "%ED%A0%80")) == null).toBe(true);

    // Ensure decoded output is never rescanned (%2525 -> %25, not %)
    const dbl = try customDecodeURIComponent(alloc, "%2525");
    defer alloc.free(dbl);
    expect(strEq(dbl, "%25")).toBe(true);

    const dec_direct = try decode(alloc, "%7B%C3%A5%7D");
    defer alloc.free(dec_direct);
    expect(strEq(dec_direct, "{å}")).toBe(true);
});
