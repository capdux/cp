// Test suite for packages/hash.js (SHA-1, SHA-224, SHA-256, SHA-384, SHA-512, RIPEMD-160, HMAC, utils)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Endian,
    toArray,
    toHex,
    htonl,
    zero2,
    zero8,
    join32,
    split32,
    rotr32,
    rotl32,
    sum64_hi,
    sum64_lo,
    BlockHashAccumulator,
    SHA1,
    sha1,
    sha1Hex,
    SHA224,
    sha224,
    sha224Hex,
    SHA256,
    sha256,
    sha256Hex,
    SHA384,
    sha384,
    sha384Hex,
    SHA512,
    sha512,
    sha512Hex,
    RIPEMD160,
    ripemd160,
    ripemd160Hex,
    HmacAlg,
    Hmac,
    hmac,
    hmacHex,
} from "hash.js";

test("hash.js: SHA-1 and SHA-224 known vectors", () => {
    const alloc = std.testing.allocator;
    const s1_empty = try sha1Hex(alloc, "");
    defer alloc.free(s1_empty);
    expect(std.mem.eql(u8, "da39a3ee5e6b4b0d3255bfef95601890afd80709", s1_empty)).toBe(true);

    const s1_abc = try sha1Hex(alloc, "abc");
    defer alloc.free(s1_abc);
    expect(std.mem.eql(u8, "a9993e364706816aba3e25717850c26c9cd0d89d", s1_abc)).toBe(true);

    const s224_abc = try sha224Hex(alloc, "abc");
    defer alloc.free(s224_abc);
    expect(std.mem.eql(u8, "23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7", s224_abc)).toBe(true);
});

test("hash.js: SHA-256, SHA-384, SHA-512 streaming and hex input", () => {
    const alloc = std.testing.allocator;
    let h256 = sha256();
    * = h256.update("a");
    * = h256.update("b");
    * = h256.update("c");
    const d256 = try h256.digest(alloc, "hex");
    defer alloc.free(d256);
    expect(std.mem.eql(u8, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", d256)).toBe(true);

    // Hex-encoded input "616263" == "abc"
    h256.reset();
    * = try h256.updateEncoded(alloc, "616263", "hex");
    const d256_hex = try h256.digestHex(alloc);
    defer alloc.free(d256_hex);
    expect(std.mem.eql(u8, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", d256_hex)).toBe(true);

    const d384 = try sha384Hex(alloc, "abc");
    defer alloc.free(d384);
    expect(std.mem.eql(u8, "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7", d384)).toBe(true);

    const d512 = try sha512Hex(alloc, "abc");
    defer alloc.free(d512);
    expect(std.mem.eql(u8, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f", d512)).toBe(true);
});

test("hash.js: RIPEMD-160 known vectors (reusing packages/ripemd)", () => {
    const alloc = std.testing.allocator;
    const r_empty = try ripemd160Hex(alloc, "");
    defer alloc.free(r_empty);
    expect(std.mem.eql(u8, "9c1185a5c5e9fc54612808977ee8f548b2258d31", r_empty)).toBe(true);

    let r = ripemd160();
    * = r.update("ab");
    * = r.update("c");
    const r_abc = try r.digestHex(alloc);
    defer alloc.free(r_abc);
    expect(std.mem.eql(u8, "8eb208f7e05d987a9b044a8e98c6b087f15a0bfc", r_abc)).toBe(true);
});

test("hash.js: HMAC-SHA256, HMAC-SHA1, HMAC-RIPEMD160 RFC 2104 vectors", () => {
    const alloc = std.testing.allocator;
    // RFC 4231 Test Case 2: key="Jefe", data="what do ya want for nothing?"
    const mac256 = try hmacHex(alloc, HmacAlg.sha256, "Jefe", "what do ya want for nothing?");
    defer alloc.free(mac256);
    expect(std.mem.eql(u8, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", mac256)).toBe(true);

    // RFC 2202 Test Case 2 (HMAC-SHA1)
    let m1 = hmac(HmacAlg.sha1, "Jefe");
    * = m1.update("what do ya want ");
    * = m1.update("for nothing?");
    const mac1 = try m1.digestHex(alloc);
    defer alloc.free(mac1);
    expect(std.mem.eql(u8, "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79", mac1)).toBe(true);

    // HMAC-RIPEMD160 with long key (> 64 bytes)
    const long_key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const mac_rmd = try hmacHex(alloc, HmacAlg.ripemd160, long_key, "hello hmac");
    defer alloc.free(mac_rmd);
    expect(mac_rmd.len).toBe(40);
});

test("hash.js: utils and BlockHashAccumulator helpers", () => {
    const alloc = std.testing.allocator;
    const arr = try toArray(alloc, "0a ff", "hex");
    defer alloc.free(arr);
    expect(arr.len).toBe(2);
    expect(arr[0]).toBe(0x0a);
    expect(arr[1]).toBe(0xff);

    const h = try toHex(alloc, arr);
    defer alloc.free(h);
    expect(std.mem.eql(u8, "0aff", h)).toBe(true);

    expect(htonl(0x12345678)).toBe(0x78563412);
    expect(rotr32(0x00000001, 1)).toBe(0x80000000);
    expect(rotl32(0x80000000, 1)).toBe(0x00000001);
    expect(sum64_hi(0, 0xffffffff, 0, 1)).toBe(1);
    expect(sum64_lo(0, 0xffffffff, 0, 1)).toBe(0);

    const z2 = try zero2(alloc, "a");
    defer alloc.free(z2);
    expect(std.mem.eql(u8, "0a", z2)).toBe(true);

    const z8 = try zero8(alloc, "1a2b");
    defer alloc.free(z8);
    expect(std.mem.eql(u8, "00001a2b", z8)).toBe(true);

    const words = try join32(alloc, "\x01\x02\x03\x04", 0, 4, Endian.big);
    defer alloc.free(words);
    expect(words[0]).toBe(0x01020304);

    const raw = try split32(alloc, words, Endian.little);
    defer alloc.free(raw);
    expect(raw[0]).toBe(0x04);
    expect(raw[3]).toBe(0x01);

    let acc = BlockHashAccumulator.init(SHA256.meta());
    acc.recordBytes("abc");
    const pad = try acc.pad(alloc);
    defer alloc.free(pad);
    expect(pad.len).toBe(61);
    expect(pad[0]).toBe(0x80);
    expect(pad[60]).toBe(24);
});
