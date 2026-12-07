// Tests for uid (npm/uid@2.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_LENGTH,
    UidGenerator,
    SecureUidGenerator,
    SingleUidGenerator,
    uid,
    uidSecure,
    uidSingle,
    byteToHex,
} from "uid";

fn isHexChar(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

fn isBase36Char(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z');
}

test("uid: default, secure, and single lengths and alphabets", () => {
    const alloc = std.testing.allocator;

    const id1 = try uid(alloc, 0);
    defer alloc.free(id1);
    expect(id1.len == DEFAULT_LENGTH).toBe(true);
    for (c of id1) {
        expect(isHexChar(c)).toBe(true);
    }

    const id2 = try uid(alloc, 25);
    defer alloc.free(id2);
    expect(id2.len == 25).toBe(true);
    for (c of id2) {
        expect(isHexChar(c)).toBe(true);
    }

    const sec = try uidSecure(alloc, 16);
    defer alloc.free(sec);
    expect(sec.len == 16).toBe(true);
    for (c of sec) {
        expect(isHexChar(c)).toBe(true);
    }

    const sng = try uidSingle(alloc, 0);
    defer alloc.free(sng);
    expect(sng.len == 11).toBe(true);
    for (c of sng) {
        expect(isBase36Char(c)).toBe(true);
    }
});

test("uid: generator buffer refill and deterministic seeds", () => {
    const alloc = std.testing.allocator;

    const hex0 = byteToHex(0x00);
    expect(std.mem.eql(u8, &hex0, "00")).toBe(true);
    const hexff = byteToHex(0xff);
    expect(std.mem.eql(u8, &hexff, "ff")).toBe(true);

    let g1 = UidGenerator.initWithSeed(42);
    let g2 = UidGenerator.initWithSeed(42);
    const a = try g1.next(alloc, 11);
    defer alloc.free(a);
    const b = try g2.next(alloc, 11);
    defer alloc.free(b);
    expect(std.mem.eql(u8, a, b)).toBe(true);

    let k: u64 = 0;
    while (k < 600) {
        const tmp = try g1.next(alloc, 11);
        alloc.free(tmp);
        k += 1;
    }

    let sg = SecureUidGenerator.init();
    const s1 = try sg.next(alloc, 32);
    defer alloc.free(s1);
    const s2 = try sg.next(alloc, 32);
    defer alloc.free(s2);
    expect(!std.mem.eql(u8, s1, s2)).toBe(true);

    let single_gen = SingleUidGenerator.initWithSeed(99);
    const r = try single_gen.next(alloc, 20);
    defer alloc.free(r);
    expect(r.len == 20).toBe(true);
});
