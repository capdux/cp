// Tests for sha1-checked (crates.io/sha1-checked@0.10.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { Sha1, Builder, CollisionResult } from "sha1-checked";

const REDUCED_SHA_COLL: [128]u8 = [
    0xbc, 0x7e, 0x39, 0x3a, 0x04, 0x70, 0xf6, 0x84, 0xe0, 0xa4, 0x84, 0xde, 0xa5, 0x56, 0x87, 0x5a,
    0xcd, 0xdf, 0xf9, 0xc8, 0x2d, 0x02, 0x01, 0x6b, 0x86, 0x0e, 0xe7, 0xf9, 0x11, 0xe1, 0x84, 0x18,
    0x71, 0xbf, 0xbf, 0xf1, 0x06, 0x70, 0x95, 0xc9, 0xed, 0x44, 0xaf, 0xee, 0x78, 0x12, 0x24, 0x09,
    0xa3, 0xb2, 0xeb, 0x2e, 0x16, 0xc0, 0xcf, 0xc2, 0x06, 0xc5, 0x20, 0x28, 0x10, 0x38, 0x3c, 0x2b,
    0x73, 0xe6, 0xe2, 0xc8, 0x43, 0x7f, 0xb1, 0x3e, 0x4e, 0x4d, 0x5d, 0xb6, 0xe3, 0x83, 0xe0, 0x1d,
    0x7b, 0xea, 0x24, 0x2c, 0x2b, 0xb6, 0x30, 0x54, 0x68, 0x45, 0xb1, 0x43, 0x0c, 0x21, 0x94, 0xab,
    0xfb, 0x52, 0x36, 0xbe, 0x2b, 0xc9, 0x1e, 0x19, 0x1d, 0x11, 0xbf, 0x8f, 0x66, 0x5e, 0xf9, 0xab,
    0x9f, 0x8f, 0xe3, 0x6a, 0x40, 0x2c, 0xbf, 0x39, 0xd7, 0x7c, 0x1f, 0xb4, 0x3c, 0xb0, 0x08, 0x72,
];

test("sha1-checked: standard SHA-1 vectors with no collision", () => {
    const r0 = Sha1.tryDigest("");
    expect(!r0.hasCollision()).toBe(true);
    const h0 = Sha1.toHex(r0.hash());
    expect(std.mem.eql(u8, &h0, "da39a3ee5e6b4b0d3255bfef95601890afd80709")).toBe(true);

    const r1 = Sha1.tryDigest("hello world");
    expect(!r1.hasCollision()).toBe(true);
    const h1 = Sha1.toHex(r1.hash());
    expect(std.mem.eql(u8, &h1, "2aae6c35c94fcfb415dbe95f408b9ce91ee846ed")).toBe(true);

    const r2 = Sha1.tryDigest("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    expect(!r2.hasCollision()).toBe(true);
    const h2 = Sha1.toHex(r2.hash());
    expect(std.mem.eql(u8, &h2, "84983e441c3bd26ebaae4aa1f95129e5e54670f1")).toBe(true);
});

test("sha1-checked: incremental update and reset", () => {
    let h = Sha1.new();
    h.update("hello");
    h.update(" ");
    h.update("world");
    const d1 = h.finalizeReset();
    const hex1 = Sha1.toHex(d1);
    expect(std.mem.eql(u8, &hex1, "2aae6c35c94fcfb415dbe95f408b9ce91ee846ed")).toBe(true);

    // After reset, hashing empty string produces empty SHA-1
    const d2 = h.finalizeReset();
    const hex2 = Sha1.toHex(d2);
    expect(std.mem.eql(u8, &hex2, "da39a3ee5e6b4b0d3255bfef95601890afd80709")).toBe(true);
});

test("sha1-checked: detects and mitigates real collision vector (sha1_reducedsha_coll)", () => {
    // 1. No detection
    let c0 = Sha1.builder().detectCollision(false).build();
    c0.update(&REDUCED_SHA_COLL);
    const d0 = c0.tryFinalize();
    expect(!d0.hasCollision()).toBe(true);
    const hex0 = Sha1.toHex(d0.hash());
    expect(std.mem.eql(u8, &hex0, "a56374e1cf4c3746499bc7c0acb39498ad2ee185")).toBe(true);

    // 2. Detection without mitigation (UBC enabled)
    let c1 = Sha1.builder().safeHash(false).reducedRoundCollision(true).build();
    c1.update(&REDUCED_SHA_COLL);
    const d1 = c1.tryFinalize();
    expect(d1.hasCollision()).toBe(true);
    expect(!d1.isMitigated()).toBe(true);
    const hex1 = Sha1.toHex(d1.hash());
    expect(std.mem.eql(u8, &hex1, "a56374e1cf4c3746499bc7c0acb39498ad2ee185")).toBe(true);

    // 3. Detection without mitigation (UBC disabled)
    let c2 = Sha1.builder().safeHash(false).useUbc(false).reducedRoundCollision(true).build();
    c2.update(&REDUCED_SHA_COLL);
    const d2 = c2.tryFinalize();
    expect(d2.hasCollision()).toBe(true);
    const hex2 = Sha1.toHex(d2.hash());
    expect(std.mem.eql(u8, &hex2, "a56374e1cf4c3746499bc7c0acb39498ad2ee185")).toBe(true);

    // 4. Detection WITH safe-hash mitigation
    let c3 = Sha1.builder().reducedRoundCollision(true).build();
    c3.update(&REDUCED_SHA_COLL);
    const d3 = c3.tryFinalize();
    expect(d3.hasCollision()).toBe(true);
    expect(d3.isMitigated()).toBe(true);
    const hex3 = Sha1.toHex(d3.hash());
    expect(std.mem.eql(u8, &hex3, "dd39885a2a5d8f59030b451e00cb45da9f9d3828")).toBe(true);
});
