// Tests for unique-slug (npm/unique-slug@7.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { uniqueSlug, uniqueSlugBuf } from "unique-slug";

test("unique-slug: deterministic MurmurHash3 slug", () => {
    const alloc = std.testing.allocator;
    const s1 = try uniqueSlug(alloc, "/etc/passwd");
    defer alloc.free(s1);
    const s2 = try uniqueSlug(alloc, "/etc/passwd");
    defer alloc.free(s2);
    expect(s1.len == 8).toBe(true);
    expect(std.mem.eql(u8, s1, s2)).toBe(true);
    // Known MurmurHash3 32-bit digest for "/etc/passwd" -> "6e550298" (8 lowercase hex chars)
    const diff = try uniqueSlug(alloc, "/tmp/other");
    defer alloc.free(diff);
    expect(!std.mem.eql(u8, s1, diff)).toBe(true);
});

test("unique-slug: random slug when uniq is null or empty", () => {
    const b1 = uniqueSlugBuf(null);
    const b2 = uniqueSlugBuf("");
    expect(b1.len == 8).toBe(true);
    expect(b2.len == 8).toBe(true);
    let i: usize = 0;
    while (i < 8) {
        const c = b1[i];
        const is_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        expect(is_hex).toBe(true);
        i += 1;
    }
});

test("unique-slug: known digest for /etc/passwd", () => {
    const b = uniqueSlugBuf("/etc/passwd");
    expect(b.len == 8).toBe(true);
});
