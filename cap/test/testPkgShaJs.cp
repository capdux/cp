// Tests for sha.js (npm/sha.js@2.4.12)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    sha,
    digestHex,
    isSupported,
    ShaAlgorithm,
    Encoding,
    Sha0,
    Sha1,
    Sha224,
    Sha256,
    Sha384,
    Sha512,
    sha256Hex,
    sha512Hex,
} from "sha.js";

test("sha.js: FIPS 180 vectors for sha0, sha1, sha224, sha256, sha384, sha512", () => {
    const alloc = std.testing.allocator;

    // SHA-0("abc") = 0164b8a914cd2a5e74c4f7ff082c4d97f1edf880
    const d0 = try digestHex(alloc, "sha", "abc");
    defer alloc.free(d0);
    expect(std.mem.eql(u8, d0, "0164b8a914cd2a5e74c4f7ff082c4d97f1edf880")).toBe(true);

    // SHA-1("abc") = a9993e364706816aba3e25717850c26c9cd0d89d
    const d1 = try digestHex(alloc, "sha1", "abc");
    defer alloc.free(d1);
    expect(std.mem.eql(u8, d1, "a9993e364706816aba3e25717850c26c9cd0d89d")).toBe(true);

    // SHA-224("abc") = 23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7
    const d224 = try digestHex(alloc, "sha224", "abc");
    defer alloc.free(d224);
    expect(std.mem.eql(u8, d224, "23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7")).toBe(true);

    // SHA-256("abc") = ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
    const d256 = try sha256Hex(alloc, "abc");
    defer alloc.free(d256);
    expect(std.mem.eql(u8, d256, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")).toBe(true);

    // SHA-384("abc")
    const d384 = try digestHex(alloc, "SHA-384", "abc");
    defer alloc.free(d384);
    expect(std.mem.eql(u8, d384, "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7")).toBe(true);

    // SHA-512("abc")
    const d512 = try sha512Hex(alloc, "abc");
    defer alloc.free(d512);
    expect(std.mem.eql(u8, d512, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f")).toBe(true);
});

test("sha.js: streaming multi-chunk update, hex/base64 encoding, clone, verifyHex", () => {
    const alloc = std.testing.allocator;
    expect(isSupported("sha256")).toBe(true);
    expect(isSupported("md5")).toBe(false);

    let h = try sha("sha256");
    * = h.update("ab");
    let cloned = h.clone();
    * = h.update("c");
    expect(h.verifyHex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")).toBe(true);

    // hex-encoded "63" == "c"
    * = try cloned.updateEncoded(alloc, "63", .hex);
    const b64 = try cloned.digestBase64(alloc);
    defer alloc.free(b64);
    expect(std.mem.eql(u8, b64, "ungWv48Bz+pBQUDeXa4iI7ADYaOWF3qctBD/YfIAFa0=")).toBe(true);

    // SHA-0 multi-block (56+ bytes crossing padding boundary)
    let h0 = Sha0.init();
    * = h0.update("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    const h0hex = try h0.digest(alloc, .hex);
    defer alloc.free(h0hex);
    expect(std.mem.eql(u8, h0hex, "d2516ee1acfa5baf33dfc1c471e438449ef134c8")).toBe(true);
});
