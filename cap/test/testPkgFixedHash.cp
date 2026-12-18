// cap/test/testPkgFixedHash.cp — Tests for fixed-hash package
import { test, expect } from "cap:test";
import {
    FixedHash,
    FixedHashError,
    Ordering,
    ByteOrder,
    HashRng,
    Unstructured,
    H32,
    H64,
    H128,
    H160,
    H256,
    H512,
    fixedHashSize,
} from "fixed-hash";

const std = @import("std");

fn isHashErr(res: auto, expected: FixedHashError): bool {
    * = res catch (e) {
        return e == expected;
    };
    return false;
}

test("fixed-hash sizes, zero, repeatByte, slice", () => {
    expect(H32.lenBytes()).toBe(4);
    expect(H64.lenBytes()).toBe(8);
    expect(H128.lenBytes()).toBe(16);
    expect(H160.lenBytes()).toBe(20);
    expect(H256.lenBytes()).toBe(32);
    expect(H512.lenBytes()).toBe(64);

    expect(FixedHash<12>.lenBytes()).toBe(12);
    expect(fixedHashSize(12)).toBe(12);

    const z = H256.zero();
    expect(z.isZero()).toBe(true);
    expect(z.isAllOnes()).toBe(false);
    expect(z.countOnes()).toBe(0);
    expect(z.leadingZeros()).toBe(256);

    const ff = H160.repeatByte(0xFF);
    expect(ff.isZero()).toBe(false);
    expect(ff.isAllOnes()).toBe(true);
    expect(ff.countOnes()).toBe(160);
    expect(ff.leadingZeros()).toBe(0);

    const raw: [4]u8 = [0xde, 0xad, 0xbe, 0xef];
    const h = H32.fromSlice(&raw);
    expect(h.get(0)).toBe(0xde);
    expect(h.get(3)).toBe(0xef);
    expect(isHashErr(H32.tryFromSlice("short"), FixedHashError.InvalidSliceLength)).toBe(true);
});

test("fixed-hash hex parsing and formatting", () => {
    const alloc = std.heap.page_allocator;
    const h = H32.fromStr("0xdeadbeef")?;
    const h2 = H32.fromStr("DEADBEEF")?;
    expect(h.eql(h2)).toBe(true);
    expect(h.constantTimeEql(h2)).toBe(true);

    let buf: [16]u8 = undefined;
    const lo = h.toLowerHex(&buf)?;
    expect(std.mem.eql(u8, lo, "deadbeef")).toBe(true);
    const up = h.toUpperHexPrefixed(&buf)?;
    expect(std.mem.eql(u8, up, "0XDEADBEEF")).toBe(true);

    const h256 = H256.fromStr("0x0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20")?;
    const short_s = h256.formatShortAlloc(alloc)?;
    defer alloc.free(short_s);
    expect(std.mem.eql(u8, short_s, "0x0102…1f20")).toBe(true);

    // Invalid hex length / char
    expect(isHashErr(H32.fromStr("0xdead"), FixedHashError.InvalidHexLength)).toBe(true);
    expect(isHashErr(H32.fromStr("0xdeadbeez"), FixedHashError.InvalidHexCharacter)).toBe(true);
});

test("fixed-hash bitwise, covers, cmp, byteorder", () => {
    const a = H32.fromStr("0xf0f000ff")?;
    const b = H32.fromStr("0x0ff0ff00")?;
    expect(a.bitOr(b).eql(H32.fromStr("0xfff0ffff")?)).toBe(true);
    expect(a.bitAnd(b).eql(H32.fromStr("0x00f00000")?)).toBe(true);
    expect(a.bitXor(b).eql(H32.fromStr("0xff00ffff")?)).toBe(true);

    const mask = H32.fromStr("0xf000000f")?;
    expect(a.covers(mask)).toBe(true);
    expect(mask.covers(a)).toBe(false);

    let mut_h = a.clone();
    mut_h.bitXorAssign(a);
    expect(mut_h.isZero()).toBe(true);

    expect(a.cmp(b) == Ordering.Greater).toBe(true);
    expect(b.lt(a)).toBe(true);
    expect(a.gt(b)).toBe(true);

    // ByteOrder round-trips
    const be = H256.fromLowU64Be(0x0102030405060708);
    expect(be.toLowU64Be()).toBe(0x0102030405060708);
    expect(be.get(31)).toBe(0x08);
    expect(be.get(24)).toBe(0x01);

    const le = H256.fromLowU64Le(0x0102030405060708);
    expect(le.toLowU64Le()).toBe(0x0102030405060708);
    expect(le.get(24)).toBe(0x08);
    expect(le.get(31)).toBe(0x01);

    // Sub-64-bit hash (H32)
    const h32_be = H32.fromLowU64Be(0xAABBCCDD);
    expect(h32_be.toLowU64Be()).toBe(0xAABBCCDD);
    expect(h32_be.toLowU32Be()).toBe(0xAABBCCDD);
});

test("fixed-hash random, deterministic rng, and unstructured", () => {
    const r1 = H256.random();
    const r2 = H256.random();
    expect(r1.eql(r2)).toBe(false);

    let rng1 = HashRng.seed(42);
    let rng2 = HashRng.seed(42);
    const d1 = H128.randomUsing(&rng1);
    const d2 = H128.randomUsing(&rng2);
    expect(d1.eql(d2)).toBe(true);
    expect(d1.hashCode()).toBe(d2.hashCode());

    const seed_bytes: [8]u8 = [1, 2, 3, 4, 5, 6, 7, 8];
    let u = Unstructured.init(&seed_bytes);
    const h64 = H64.fromUnstructured(&u)?;
    expect(h64.get(0)).toBe(1);
    expect(h64.get(7)).toBe(8);
    expect(isHashErr(H32.fromUnstructured(&u), FixedHashError.NotEnoughData)).toBe(true);
});
