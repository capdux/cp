// Tests for base64id (npm/base64id@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Base64Id,
    BUFFER_SIZE,
    DEFAULT_RANDOM_BYTES,
    ID_LEN,
} from "base64id";

fn isUrlSafeBase64Char(c: u8): bool {
    return (c >= 'A' && c <= 'Z') ||
        (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') ||
        c == '-' ||
        c == '_';
}

test("base64id: generateId produces 20-char URL-safe base64 IDs", () => {
    const alloc = std.testing.allocator;
    let gen = Base64Id.init();

    const id1 = try gen.generateId(alloc);
    defer alloc.free(id1);
    const id2 = try gen.generateId(alloc);
    defer alloc.free(id2);

    expect(id1.len).toBe(ID_LEN);
    expect(id2.len).toBe(ID_LEN);
    expect(std.mem.eql(u8, id1, id2)).toBe(false);
    expect(gen.sequence_number).toBe(2);

    for (c of id1) {
        expect(isUrlSafeBase64Char(c)).toBe(true);
    }
});

test("base64id: getRandomBytes default, pooled refill, and large fallback", () => {
    const alloc = std.testing.allocator;
    let gen = Base64Id.init();

    const def_bytes = try gen.getRandomBytes(alloc, 0);
    defer alloc.free(def_bytes);
    expect(def_bytes.len).toBe(DEFAULT_RANDOM_BYTES);
    expect(gen.has_buffer).toBe(true);

    // Exhaust past 85% threshold to trigger refill
    let buf: [12]u8 = undefined;
    for (_i of 0..320) {
        gen.getRandomBytesInto(&buf);
    }
    expect(gen.has_buffer).toBe(true);

    // Large request > BUFFER_SIZE falls back directly
    const big = try gen.getRandomBytes(alloc, BUFFER_SIZE + 16);
    defer alloc.free(big);
    expect(big.len).toBe(BUFFER_SIZE + 16);
});

test("base64id: generateIdInto zero-allocation path", () => {
    let gen = Base64Id.init();
    let out1: [ID_LEN]u8 = undefined;
    let out2: [ID_LEN]u8 = undefined;
    const s1 = gen.generateIdInto(&out1);
    const s2 = gen.generateIdInto(&out2);
    expect(s1.len).toBe(ID_LEN);
    expect(s2.len).toBe(ID_LEN);
    expect(std.mem.eql(u8, s1, s2)).toBe(false);
});
