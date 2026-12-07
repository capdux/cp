// Tests for create-hash (npm/create-hash@1.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { createHash, md5 } from "create-hash";

test("create-hash: md5, sha1, sha224, sha256, sha384, sha512, rmd160", () => {
    const alloc = std.testing.allocator;

    let h_md5 = try createHash("md5");
    * = h_md5.update("hello");
    const d_md5 = try h_md5.digestHex(alloc);
    defer alloc.free(d_md5);
    expect(std.mem.eql(u8, d_md5, "5d41402abc4b2a76b9719d911017c592")).toBe(true);

    let h_sha1 = try createHash("SHA1");
    * = h_sha1.update("hel").update("lo");
    const d_sha1 = try h_sha1.digestHex(alloc);
    defer alloc.free(d_sha1);
    expect(std.mem.eql(u8, d_sha1, "aaf4c61ddcc5e8a2dabede0f3b482cd9aea9434d")).toBe(true);

    let h_sha224 = try createHash("sha224");
    * = h_sha224.update("hello");
    const d_sha224 = try h_sha224.digestHex(alloc);
    defer alloc.free(d_sha224);
    expect(std.mem.eql(u8, d_sha224, "ea09ae9cc6768c50fcee903ed054556e5bfc8347907f12598aa24193")).toBe(true);

    let h_sha256 = try createHash("sha256");
    * = h_sha256.update("hello");
    const d_sha256 = try h_sha256.digestHex(alloc);
    defer alloc.free(d_sha256);
    expect(std.mem.eql(u8, d_sha256, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);

    let h_sha384 = try createHash("sha384");
    * = h_sha384.update("hello");
    const d_sha384 = try h_sha384.digestHex(alloc);
    defer alloc.free(d_sha384);
    expect(std.mem.eql(u8, d_sha384, "59e1748777448c69de6b800d7a33bbfb9ff1b463e44354c3553bcdb9c666fa90125a3c79f90397bdf5f6a13de828684f")).toBe(true);

    let h_sha512 = try createHash("sha512");
    * = h_sha512.update("hello");
    const d_sha512 = try h_sha512.digestHex(alloc);
    defer alloc.free(d_sha512);
    expect(std.mem.eql(u8, d_sha512, "9b71d224bd62f3785d96d46ad3ea3d73319bfbc2890caadae2dff72519673ca72323c3d99ba5c11d7c7acc6e14b8c5da0c4663475c2e5c3adef46f73bcdec043")).toBe(true);

    let h_rmd = try createHash("rmd160");
    * = h_rmd.update("hello");
    const d_rmd = try h_rmd.digestHex(alloc);
    defer alloc.free(d_rmd);
    expect(std.mem.eql(u8, d_rmd, "108f07b8382412612c048d07d13f814118445acd")).toBe(true);

    let h_ripemd = try createHash("ripemd160");
    * = h_ripemd.update("hello");
    const d_ripemd = try h_ripemd.digestHex(alloc);
    defer alloc.free(d_ripemd);
    expect(std.mem.eql(u8, d_ripemd, "108f07b8382412612c048d07d13f814118445acd")).toBe(true);
});

test("create-hash: md5 raw helper and unknown algorithm", () => {
    const raw = md5("hello");
    expect(raw[0]).toBe(0x5d);
    expect(raw[15]).toBe(0x92);

    let failed = false;
    * = createHash("not-a-hash") catch {
        failed = true;
    };
    expect(failed).toBe(true);
});
