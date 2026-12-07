// cap/test/testPkgAbab.cp — Tests for abab package
const std = @import("std");
import { test, expect } from "cap:test";
import { atob, btoa, btoaBytes, btoaCodePoints, atobLookup, btoaLookup, KEYSTR } from "abab";

test("abab: btoa and atob ASCII roundtrip", () => {
    const alloc = std.testing.allocator;

    const encoded = (try btoa(alloc, "Hello, World!")).?;
    defer alloc.free(encoded);
    expect(std.mem.eql(u8, encoded, "SGVsbG8sIFdvcmxkIQ==")).toBe(true);

    const decoded = (try atob(alloc, encoded)).?;
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, "Hello, World!")).toBe(true);

    const empty_enc = (try btoa(alloc, "")).?;
    defer alloc.free(empty_enc);
    expect(std.mem.eql(u8, empty_enc, "")).toBe(true);

    const empty_dec = (try atob(alloc, "")).?;
    defer alloc.free(empty_dec);
    expect(std.mem.eql(u8, empty_dec, "")).toBe(true);
});

test("abab: atob strips ASCII whitespace and handles optional padding", () => {
    const alloc = std.testing.allocator;

    const dec1 = (try atob(alloc, "  SGVs\tbG8=\n\r ")).?;
    defer alloc.free(dec1);
    expect(std.mem.eql(u8, dec1, "Hello")).toBe(true);

    // Unpadded valid base64 (len % 4 == 2 or 3)
    const dec2 = (try atob(alloc, "YWI")).?;
    defer alloc.free(dec2);
    expect(std.mem.eql(u8, dec2, "ab")).toBe(true);

    const dec3 = (try atob(alloc, "YQ")).?;
    defer alloc.free(dec3);
    expect(std.mem.eql(u8, dec3, "a")).toBe(true);

    // Invalid length % 4 == 1 or illegal char returns null
    const bad1 = try atob(alloc, "a");
    expect(bad1 == null).toBe(true);

    const bad2 = try atob(alloc, "SGVs$G8=");
    expect(bad2 == null).toBe(true);
});

test("abab: btoa rejects codepoints > U+00FF and supports Latin-1 / lookups", () => {
    const alloc = std.testing.allocator;

    // U+20AC Euro sign > 255 -> returns null
    const bad = try btoa(alloc, "€");
    expect(bad == null).toBe(true);

    // Latin-1 code points via btoaCodePoints
    const cps: [3]u21 = [0x41, 0xE9, 0xFF];
    const enc_cp = (try btoaCodePoints(alloc, &cps)).?;
    defer alloc.free(enc_cp);
    expect(std.mem.eql(u8, enc_cp, "Qen/")).toBe(true);

    const raw: [3]u8 = [0x41, 0xE9, 0xFF];
    const enc_raw = try btoaBytes(alloc, &raw);
    defer alloc.free(enc_raw);
    expect(std.mem.eql(u8, enc_raw, "Qen/")).toBe(true);

    expect(KEYSTR.len).toBe(64);
    expect(atobLookup('A').?).toBe(0);
    expect(atobLookup('/').?).toBe(63);
    expect(atobLookup('!') == null).toBe(true);
    expect(btoaLookup(0).?).toBe('A');
    expect(btoaLookup(63).?).toBe('/');
    expect(btoaLookup(64) == null).toBe(true);
});
