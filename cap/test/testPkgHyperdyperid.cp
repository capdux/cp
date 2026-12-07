// cap/test/testPkgHyperdyperid.cp — Tests for hyperdyperid package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BASE36_CHARS,
    map1,
    map2,
    map3,
    Xorshift32,
    makexorshift32,
    xorshift32,
    randomU32,
    str,
    makestr3_36,
    makestr5_36,
    makestr6_36,
    makestr10_36,
    str3_36,
    str5_36,
    str6_36,
    str10_36,
    hyperid,
} from "hyperdyperid";

fn isBase36(s: []const u8): bool {
    for (i of 0..s.len) {
        if (std.mem.indexOfScalar(u8, BASE36_CHARS, s[i]) == null) return false;
    }
    return true;
}

test("hyperdyperid: base36 maps, xorshift32, randomU32", () => {
    expect(map1(0)).toBe('0');
    expect(map1(35)).toBe('z');
    const m2 = map2(36);
    expect(std.mem.eql(u8, &m2, "10")).toBe(true);
    const m3 = map3(46655);
    expect(std.mem.eql(u8, &m3, "zzz")).toBe(true);

    let rng = Xorshift32.initSeed(42);
    const a = rng.nextSigned();
    const b = rng.nextSigned();
    expect(a != b).toBe(true);

    let rng2 = makexorshift32();
    expect(rng2.state != 0).toBe(true);
    * = xorshift32();

    for (i of 0..200) {
        * = i;
        const r = randomU32(10, 20);
        expect(r >= 10 && r <= 20).toBe(true);
    }
});

test("hyperdyperid: str, str3/5/6/10_36, and hyperid", () => {
    const alloc = std.testing.allocator;

    const s1 = try str(alloc, 16, null);
    defer alloc.free(s1);
    expect(s1.len).toBe(16);
    expect(isBase36(s1)).toBe(true);

    const s2 = try str(alloc, 8, "AB");
    defer alloc.free(s2);
    expect(s2.len).toBe(8);
    for (i of 0..s2.len) {
        expect(s2[i] == 'A' || s2[i] == 'B').toBe(true);
    }

    const r3 = str3_36();
    const r5 = str5_36();
    const r6 = str6_36();
    const r10 = str10_36();
    expect(isBase36(&r3)).toBe(true);
    expect(isBase36(&r5)).toBe(true);
    expect(isBase36(&r6)).toBe(true);
    expect(isBase36(&r10)).toBe(true);

    let g3 = makestr3_36();
    let g5 = makestr5_36();
    let g6 = makestr6_36();
    let g10 = makestr10_36();
    const x3 = g3.next();
    const x5 = g5.next();
    const x6 = g6.next();
    const x10 = g10.next();
    expect(isBase36(&x3)).toBe(true);
    expect(isBase36(&x5)).toBe(true);
    expect(isBase36(&x6)).toBe(true);
    expect(isBase36(&x10)).toBe(true);

    let hid = hyperid();
    const id0 = try hid.next(alloc);
    defer alloc.free(id0);
    const id1 = try hid.next(alloc);
    defer alloc.free(id1);
    expect(id0.len).toBe(24);
    expect(id0[22]).toBe('/');
    expect(id0[23]).toBe('0');
    expect(id1[23]).toBe('1');
    expect(std.mem.eql(u8, id0[0..23], id1[0..23])).toBe(true);
});
