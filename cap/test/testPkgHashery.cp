// Tests for hashery (npm/hashery@3.0.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Cache,
    CacheOptions,
    CRC,
    DJB2,
    FNV1,
    Murmur,
    WebCrypto,
    WebCryptoOptions,
    HashProvider,
    HashProviders,
    HashProvidersOptions,
    GetProviderOptions,
    Hashery,
    HasheryOptions,
    ToHashOptions,
    ToNumberOptions,
} from "hashery";

test("hashery: FIFO Cache eviction and operations", () => {
    const alloc = std.testing.allocator;
    let c = Cache.init(alloc, CacheOptions { enabled: true, max_size: 2 });
    defer c.deinit();

    try c.set("k1", "v1");
    try c.set("k2", "v2");
    expect(c.size()).toBe(2);
    expect(std.mem.eql(u8, c.get("k1").?, "v1")).toBe(true);

    // Adding k3 evicts k1 (FIFO)
    try c.set("k3", "v3");
    expect(c.size()).toBe(2);
    expect(c.has("k1")).toBe(false);
    expect(c.has("k2")).toBe(true);
    expect(c.has("k3")).toBe(true);

    c.clear();
    expect(c.size()).toBe(0);
});

test("hashery: individual providers (CRC, DJB2, FNV1, Murmur, WebCrypto)", () => {
    const alloc = std.testing.allocator;

    const djb2 = DJB2.init();
    const h_djb2 = try djb2.toHashSync(alloc, "hello");
    defer alloc.free(h_djb2);
    expect(std.mem.eql(u8, h_djb2, "0f923099")).toBe(true);

    const murmur = Murmur.init(0);
    const h_murmur = try murmur.toHashSync(alloc, "hello");
    defer alloc.free(h_murmur);
    expect(std.mem.eql(u8, h_murmur, "248bfa47")).toBe(true);

    const crc = CRC.init();
    const h_crc = try crc.toHashSync(alloc, "123456789");
    defer alloc.free(h_crc);
    expect(std.mem.eql(u8, h_crc, "cbf43926")).toBe(true);

    const fnv = FNV1.init();
    const h_fnv = try fnv.toHashSync(alloc, "hello");
    defer alloc.free(h_fnv);
    expect(h_fnv.len).toBe(8);

    const wc = WebCrypto.init(WebCryptoOptions { algorithm: "SHA-256" });
    const h_sha = try wc.toHash(alloc, "hello");
    defer alloc.free(h_sha);
    expect(std.mem.eql(u8, h_sha, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);
});

test("hashery: Hashery toHash, toHashSync, fuzzy lookup, cache, toNumber", () => {
    const alloc = std.testing.allocator;
    let h = try Hashery.init(alloc, HasheryOptions {});
    defer h.deinit();

    // Fuzzy lookup: sha256 matches SHA-256
    const sha = try h.toHash(alloc, "hello", ToHashOptions { algorithm: "sha256" });
    defer alloc.free(sha);
    expect(std.mem.eql(u8, sha, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824")).toBe(true);
    expect(h.cache().size()).toBe(1);

    // Cached + max_length truncation
    const sha_short = try h.toHash(alloc, "hello", ToHashOptions { algorithm: "sha256", max_length: 12 });
    defer alloc.free(sha_short);
    expect(std.mem.eql(u8, sha_short, "2cf24dba5fb0")).toBe(true);

    // Sync hash with murmur
    const m = try h.toHashSync(alloc, "hello", ToHashOptions { algorithm: "MURMUR" });
    defer alloc.free(m);
    expect(std.mem.eql(u8, m, "248bfa47")).toBe(true);

    // Deterministic toNumber & toNumberSync
    const n1 = try h.toNumber("user:john", ToNumberOptions { min: 10, max: 50 });
    const n2 = try h.toNumber("user:john", ToNumberOptions { min: 10, max: 50 });
    expect(n1).toBe(n2);
    expect(n1 >= 10 && n1 <= 50).toBe(true);

    const ns1 = try h.toNumberSync("user:john", ToNumberOptions { min: 0, max: 100 });
    expect(ns1 >= 0 && ns1 <= 100).toBe(true);

    // Fallback warning on unknown algorithm
    const fb = try h.toHash(alloc, "hello", ToHashOptions { algorithm: "unknown-algo" });
    defer alloc.free(fb);
    expect(h.warnCount()).toBe(1);
    expect(fb.len).toBe(64);
});
