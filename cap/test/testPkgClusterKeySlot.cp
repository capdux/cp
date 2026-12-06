// Tests for cluster-key-slot (npm cluster-key-slot@1.1.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    SLOT_COUNT,
    SLOT_MASK,
    LOOKUP,
    crc16,
    toUTF8Array,
    extractHashTag,
    generate,
    calculate,
    generateMulti,
} from "../../packages/cluster-key-slot/src/index.cp";

test("1. cluster-key-slot — CRC-16/XMODEM standard test vector & lookup table", () => {
    expect(SLOT_COUNT).toBe(16384);
    expect(SLOT_MASK).toBe(0x3FFF);
    expect(LOOKUP[0]).toBe(0x0000);
    expect(LOOKUP[1]).toBe(0x1021);
    expect(LOOKUP[255]).toBe(0x1ef0);

    // Standard XMODEM CRC-16 vector: "123456789" -> 0x31C3
    expect(crc16("123456789")).toBe(0x31C3);
    expect(generate("123456789")).toBe(0x31C3 & 0x3FFF);
    expect(calculate("123456789")).toBe(12739);
});

test("2. cluster-key-slot — Redis Cluster {hashtag} extraction & edge cases", () => {
    // Keys sharing the same {tag} MUST map to the exact same slot
    const slot_tag = generate("user1000");
    expect(generate("{user1000}.following")).toBe(slot_tag);
    expect(generate("{user1000}.followers")).toBe(slot_tag);
    expect(generate("prefix:{user1000}:suffix")).toBe(slot_tag);

    // Only the first non-empty {tag} is hashed
    expect(generate("foo{bar}{baz}")).toBe(generate("bar"));
    expect(std.mem.eql(u8, extractHashTag("foo{bar}{baz}"), "bar")).toBe(true);

    // Empty {} does NOT count as a hashtag — whole key is hashed
    expect(std.mem.eql(u8, extractHashTag("foo{}{bar}"), "foo{}{bar}")).toBe(true);
    expect(generate("foo{}bar")).toBe(crc16("foo{}bar") & 0x3FFF);

    // Unclosed { hashes whole key
    expect(std.mem.eql(u8, extractHashTag("foo{bar"), "foo{bar")).toBe(true);
    expect(generate("foo{bar")).toBe(crc16("foo{bar") & 0x3FFF);
});

test("3. cluster-key-slot — generateMulti & UTF-16 to UTF-8 conversion", () => {
    const same_keys: [3][]const u8 = [
        "{user:42}:profile",
        "{user:42}:settings",
        "{user:42}:sessions",
    ];
    const expected_slot: i32 = @intCast(generate("user:42"));
    expect(generateMulti(&same_keys)).toBe(expected_slot);

    const diff_keys: [2][]const u8 = [
        "{user:42}:profile",
        "{user:99}:profile",
    ];
    expect(generateMulti(&diff_keys)).toBe(-1);

    const empty_keys: [0][]const u8 = [];
    expect(generateMulti(&empty_keys)).toBe(-1);

    // UTF-16 with ASCII, 2-byte, 3-byte, and surrogate pair (U+1F600 😀 = 0xD83D 0xDE00)
    const alloc = std.testing.allocator;
    const units: [4]u16 = [0x0041, 0x00E9, 0xD83D, 0xDE00];
    const utf8 = try toUTF8Array(alloc, &units);
    defer alloc.free(utf8);
    expect(std.mem.eql(u8, utf8, "A\xC3\xA9\xF0\x9F\x98\x80")).toBe(true);
});
