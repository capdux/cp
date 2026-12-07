// Tests for utf8-ranges (crates.io/utf8-ranges@1.0.5)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Utf8Range,
    Utf8Sequence,
    Utf8Sequences,
    matchesAny,
    matchesAnyExact,
    encodeUtf8,
} from "utf8-ranges";

test("utf8-ranges: BMP [0000-FFFF] compiles to exact 6 sequences and excludes surrogates", () => {
    const alloc = std.testing.allocator;
    let it = Utf8Sequences.new(0x0000, 0xFFFF);
    const seqs = try it.collect(alloc);
    defer alloc.free(seqs);

    expect(seqs.len).toBe(6);

    let buf: [64]u8 = undefined;
    expect(std.mem.eql(u8, try seqs[0].format(&buf), "[0-7F]")).toBe(true);
    expect(std.mem.eql(u8, try seqs[1].format(&buf), "[C2-DF][80-BF]")).toBe(true);
    expect(std.mem.eql(u8, try seqs[2].format(&buf), "[E0][A0-BF][80-BF]")).toBe(true);
    expect(std.mem.eql(u8, try seqs[3].format(&buf), "[E1-EC][80-BF][80-BF]")).toBe(true);
    expect(std.mem.eql(u8, try seqs[4].format(&buf), "[ED][80-9F][80-BF]")).toBe(true);
    expect(std.mem.eql(u8, try seqs[5].format(&buf), "[EE-EF][80-BF][80-BF]")).toBe(true);

    // 'a' (U+0061)
    const a_bytes: [1]u8 = [0x61];
    expect(matchesAny(seqs, &a_bytes)).toBe(true);
    // snowman (U+2603)
    const snow_bytes: [3]u8 = [0xE2, 0x98, 0x83];
    expect(matchesAny(seqs, &snow_bytes)).toBe(true);
    // U+10348 (outside BMP)
    const astral_bytes: [4]u8 = [0xF0, 0x90, 0x8D, 0x88];
    expect(matchesAny(seqs, &astral_bytes)).toBe(false);
    // Surrogate U+D800 (invalid UTF-8)
    const surr_bytes: [3]u8 = [0xED, 0xA0, 0x80];
    expect(matchesAny(seqs, &surr_bytes)).toBe(false);
    // Invalid UTF-8
    const bad_bytes: [2]u8 = [0xFF, 0xFF];
    expect(matchesAny(seqs, &bad_bytes)).toBe(false);
});

test("utf8-ranges: full Unicode [000000-10FFFF] compiles to 9 disjoint sequences", () => {
    const alloc = std.testing.allocator;
    let it = Utf8Sequences.new(0x0000, 0x10FFFF);
    const seqs = try it.collect(alloc);
    defer alloc.free(seqs);

    expect(seqs.len).toBe(9);
    let buf: [64]u8 = undefined;
    expect(std.mem.eql(u8, try seqs[6].format(&buf), "[F0][90-BF][80-BF][80-BF]")).toBe(true);
    expect(std.mem.eql(u8, try seqs[7].format(&buf), "[F1-F3][80-BF][80-BF][80-BF]")).toBe(true);
    expect(std.mem.eql(u8, try seqs[8].format(&buf), "[F4][80-8F][80-BF][80-BF]")).toBe(true);

    const emoji: [4]u8 = [0xF0, 0x9F, 0x98, 0x80]; // U+1F600
    expect(matchesAnyExact(seqs, &emoji)).toBe(true);
});

test("utf8-ranges: Cyrillic [0400-052F], reset(), and encodeUtf8", () => {
    const alloc = std.testing.allocator;
    let it = Utf8Sequences.new(0x0400, 0x04FF);
    const s1 = try it.collect(alloc);
    defer alloc.free(s1);
    expect(s1.len).toBe(1);
    let buf: [64]u8 = undefined;
    expect(std.mem.eql(u8, try s1[0].format(&buf), "[D0-D3][80-BF]")).toBe(true);

    it.reset(0x0400, 0x052F);
    const s2 = try it.collect(alloc);
    defer alloc.free(s2);
    expect(s2.len).toBe(2);
    expect(std.mem.eql(u8, try s2[0].format(&buf), "[D0-D3][80-BF]")).toBe(true);
    expect(std.mem.eql(u8, try s2[1].format(&buf), "[D4][80-AF]")).toBe(true);

    // Exhaustively check every codepoint in [0400..052F] matches exactly 1 sequence
    let enc: [4]u8 = undefined;
    let cp: u32 = 0x0400;
    while (cp <= 0x052F) {
        const n = encodeUtf8(cp, &enc).?;
        expect(matchesAnyExact(s2, enc[0..n])).toBe(true);
        cp += 1;
    }
    // 0x0530 must NOT match
    const n_out = encodeUtf8(0x0530, &enc).?;
    expect(matchesAnyExact(s2, enc[0..n_out])).toBe(false);
});
