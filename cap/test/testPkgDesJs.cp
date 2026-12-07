// Test suite for packages/des.js (DES, 3DES-EDE, CBC, streaming, padding, utils)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    CipherType,
    CipherOptions,
    DES,
    EDE,
    DesCbc,
    EdeCbc,
    readUInt32BE,
    writeUInt32BE,
    r28shl,
    permute,
    padSplit,
} from "des.js";
import { Hex } from "cap:encoding";

test("des.js: DES ECB single-block known vector (no padding)", () => {
    const alloc = std.testing.allocator;
    // NIST DES test vector: key=0123456789abcdef, pt=0123456789abcdef -> ct=56cc09e7cfdc4cef
    const key: [8]u8 = [0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef];
    const pt: [8]u8 = [0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef];
    const expected: [8]u8 = [0x56, 0xcc, 0x09, 0xe7, 0xcf, 0xdc, 0x4c, 0xef];

    let enc = try DES.create(CipherOptions {
        cipher_type: CipherType.encrypt,
        key: key[0..8],
        padding: false,
    });
    const ct = try enc.final(alloc, pt[0..8]);
    defer alloc.free(ct);
    expect(std.mem.eql(u8, expected[0..8], ct)).toBe(true);

    let decipher = try DES.create(CipherOptions {
        cipher_type: CipherType.decrypt,
        key: key[0..8],
        padding: false,
    });
    const out = try decipher.final(alloc, ct);
    defer alloc.free(out);
    expect(std.mem.eql(u8, pt[0..8], out)).toBe(true);
    enc.zeroize();
    decipher.zeroize();
});

test("des.js: DES ECB PKCS7 padding and streaming chunks", () => {
    const alloc = std.testing.allocator;
    const key: [8]u8 = [0x13, 0x34, 0x57, 0x79, 0x9b, 0xbc, 0xdf, 0xf1];
    const msg = "Hello DES.js streaming world!";

    let enc = try DES.create(CipherOptions {
        cipher_type: CipherType.encrypt,
        key: key[0..8],
        padding: true,
    });
    const c1 = try enc.update(alloc, msg[0..5]);
    defer alloc.free(c1);
    const c2 = try enc.update(alloc, msg[5..17]);
    defer alloc.free(c2);
    const c3 = try enc.final(alloc, msg[17..]);
    defer alloc.free(c3);

    let ct = try alloc.alloc(u8, c1.len + c2.len + c3.len);
    defer alloc.free(ct);
    @memcpy(ct[0..c1.len], c1);
    @memcpy(ct[c1.len .. c1.len + c2.len], c2);
    @memcpy(ct[c1.len + c2.len ..], c3);
    expect(ct.len).toBe(32);

    let decipher = try DES.create(CipherOptions {
        cipher_type: CipherType.decrypt,
        key: key[0..8],
        padding: true,
    });
    const p1 = try decipher.update(alloc, ct[0..10]);
    defer alloc.free(p1);
    const p2 = try decipher.final(alloc, ct[10..]);
    defer alloc.free(p2);

    let pt = try alloc.alloc(u8, p1.len + p2.len);
    defer alloc.free(pt);
    @memcpy(pt[0..p1.len], p1);
    @memcpy(pt[p1.len..], p2);
    expect(std.mem.eql(u8, msg, pt)).toBe(true);
});

test("des.js: 3DES-EDE and CBC mode round-trip", () => {
    const alloc = std.testing.allocator;
    const key = "0123456789abcdef01234567";
    const iv: [8]u8 = [0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10];
    const msg = "Triple-DES CBC mode test payload 1234567890!";

    let enc = try EdeCbc.create(CipherOptions {
        cipher_type: CipherType.encrypt,
        key: key,
        iv: iv[0..8],
        padding: true,
    });
    const ct = try enc.final(alloc, msg);
    defer alloc.free(ct);
    expect(ct.len).toBe(48);

    let decipher = try EdeCbc.create(CipherOptions {
        cipher_type: CipherType.decrypt,
        key: key,
        iv: iv[0..8],
        padding: true,
    });
    const pt = try decipher.final(alloc, ct);
    defer alloc.free(pt);
    expect(std.mem.eql(u8, msg, pt)).toBe(true);

    // Single-DES CBC round-trip
    let d_enc = try DesCbc.create(CipherOptions {
        cipher_type: CipherType.encrypt,
        key: key[0..8],
        iv: iv[0..8],
        padding: true,
    });
    const dct = try d_enc.final(alloc, "des-cbc-test");
    defer alloc.free(dct);
    let d_dec = try DesCbc.create(CipherOptions {
        cipher_type: CipherType.decrypt,
        key: key[0..8],
        iv: iv[0..8],
        padding: true,
    });
    const dpt = try d_dec.final(alloc, dct);
    defer alloc.free(dpt);
    expect(std.mem.eql(u8, "des-cbc-test", dpt)).toBe(true);

    // EDE ECB round-trip
    let e_enc = try EDE.create(CipherOptions {
        cipher_type: CipherType.encrypt,
        key: key,
        padding: true,
    });
    const ect = try e_enc.final(alloc, "ede-ecb");
    defer alloc.free(ect);
    let e_dec = try EDE.create(CipherOptions {
        cipher_type: CipherType.decrypt,
        key: key,
        padding: true,
    });
    const ept = try e_dec.final(alloc, ect);
    defer alloc.free(ept);
    expect(std.mem.eql(u8, "ede-ecb", ept)).toBe(true);
});

test("des.js: utils helpers and error handling", () => {
    const alloc = std.testing.allocator;
    let buf: [4]u8 = [0; 4];
    writeUInt32BE(buf[0..4], 0xdeadbeef, 0);
    expect(readUInt32BE(buf[0..4], 0)).toBe(0xdeadbeef);
    expect(r28shl(0x08000000, 1)).toBe(0x00000001);
    expect(permute(0)).toBe(0);

    const bits = try padSplit(alloc, 0b1010, 8, 4);
    defer alloc.free(bits);
    expect(std.mem.eql(u8, "0000 1010", bits)).toBe(true);

    let key_failed = false;
    * = DES.create(CipherOptions { cipher_type: CipherType.encrypt, key: "short" }) catch {
        key_failed = true;
    };
    expect(key_failed).toBe(true);

    let iv_failed = false;
    * = DesCbc.create(CipherOptions { cipher_type: CipherType.encrypt, key: "12345678", iv: "123" }) catch {
        iv_failed = true;
    };
    expect(iv_failed).toBe(true);

    const hex_str = try Hex.encodeAlloc(alloc, buf[0..4]);
    defer alloc.free(hex_str);
    expect(std.mem.eql(u8, "deadbeef", hex_str)).toBe(true);
});
