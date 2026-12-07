// Tests for spm-precompiled (crates.io/spm_precompiled@0.1.4)
const std = @import("std");
import { test, expect } from "cap:test";
import { writeU32LE } from "cap:bin";
import {
    DoubleArray,
    Precompiled,
    unitHasLeaf,
    unitValue,
    unitLabel,
    unitOffset,
} from "spm-precompiled";

fn makeUnit(label_byte: u8, offset_val: usize, has_leaf: bool): u32 {
    let u: u32 = u32(label_byte);
    u |= u32(offset_val << 10);
    if (has_leaf) {
        u |= (u32(1) << 8);
    }
    return u;
}

fn makeLeafUnit(val: u32): u32 {
    return (u32(1) << 31) | val;
}

fn buildSampleCharsmap(alloc: std.mem.Allocator): ![]u8 {
    // Build a small valid Darts DoubleArray trie mapping:
    //   "a" -> offset 0 ("X")
    //   "ab" -> offset 2 ("YZ")
    // Root at index 0 with offset = 0:
    //   'a' (97): index 0 ^ 97 = 97 -> label='a', has_leaf=true, offset=1
    //   leaf at 97 ^ 1 = 96 -> value = 0 ("X\0")
    //   'b' (98) from 96: index 96 ^ 98 = 2 -> label='b', has_leaf=true, offset=1
    //   leaf at 2 ^ 1 = 3 -> value = 2 ("YZ\0")
    const trie_len: usize = 128;
    let units: [128]u32 = @splat(0);
    units[0] = makeUnit(0, 0, false);
    units[97] = makeUnit('a', 1, true);
    units[96] = makeLeafUnit(0);
    units[2] = makeUnit('b', 1, true);
    units[3] = makeLeafUnit(2);

    const norm_str = "X\x00YZ\x00";
    const total_len: usize = 4 + trie_len * 4 + norm_str.len;
    let buf = try alloc.alloc(u8, total_len);
    * = writeU32LE(buf, 0, u32(trie_len * 4));
    for (i of 0..trie_len) {
        * = writeU32LE(buf, 4 + i * 4, units[i]);
    }
    @memcpy(buf[4 + trie_len * 4..], norm_str);
    return buf;
}

test("spm-precompiled: unit bitfield helpers", () => {
    const u = usize(makeUnit('a', 5, true));
    expect(unitHasLeaf(u)).toBe(true);
    expect(unitLabel(u)).toBe(usize('a'));
    expect(unitOffset(u)).toBe(usize(5));

    const leaf = usize(makeLeafUnit(42));
    expect(unitValue(leaf)).toBe(isize(42));
});

test("spm-precompiled: DoubleArray commonPrefixSearch and Precompiled transform", () => {
    const alloc = std.testing.allocator;
    const raw = try buildSampleCharsmap(alloc);
    defer alloc.free(raw);

    let spm = try Precompiled.fromBytes(alloc, raw);
    defer spm.deinit(alloc);

    const matches = try spm.trie.commonPrefixSearch(alloc, "ab");
    defer alloc.free(matches);
    expect(matches.len).toBe(usize(2));
    expect(matches[0]).toBe(isize(0));
    expect(matches[1]).toBe(isize(2));

    const t_a = spm.transform("a");
    expect(t_a != null).toBe(true);
    expect(std.mem.eql(u8, t_a.?, "X")).toBe(true);

    const t_z = spm.transform("z");
    expect(t_z == null).toBe(true);
});

test("spm-precompiled: normalizeString and Base64 roundtrip", () => {
    const alloc = std.testing.allocator;
    const raw = try buildSampleCharsmap(alloc);
    defer alloc.free(raw);

    let spm = try Precompiled.fromBytes(alloc, raw);
    defer spm.deinit(alloc);

    const normalized = try spm.normalizeString(alloc, "cat");
    defer alloc.free(normalized);
    expect(std.mem.eql(u8, normalized, "cXt")).toBe(true);

    const b64 = try spm.toBase64(alloc);
    defer alloc.free(b64);

    let spm2 = try Precompiled.fromBase64(alloc, b64);
    defer spm2.deinit(alloc);

    const normalized2 = try spm2.normalizeString(alloc, "ba");
    defer alloc.free(normalized2);
    expect(std.mem.eql(u8, normalized2, "bX")).toBe(true);
});
