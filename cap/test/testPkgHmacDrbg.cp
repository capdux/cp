// cap/test/testPkgHmacDrbg.cp — Tests for hmac-drbg package
import { test, expect } from "cap:test";
import { HmacDRBG, Options, Encoding, DrbgError } from "hmac-drbg";

const std = @import("std");

test("hmac-drbg: sha256 upstream vectors", () => {
    const alloc = std.heap.page_allocator;

    let d1 = try HmacDRBG.init(alloc, Options{
        .entropy = "totally random0123456789",
        .entropyEnc = .utf8,
        .nonce = "secret nonce",
        .nonceEnc = .utf8,
        .pers = "my drbg",
        .persEnc = .utf8,
    });
    const r1 = try d1.generateHex(alloc, 32, null, .hex);
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "018ec5f8e08c41e5ac974eb129ac297c5388ee1864324fa13d9b15cf98d9a157")).toBe(true);

    let d2 = try HmacDRBG.init(alloc, Options{
        .entropy = "totally random0123456789",
        .entropyEnc = .utf8,
        .nonce = "secret nonce",
        .nonceEnc = .utf8,
        .pers = null,
    });
    const r2 = try d2.generateHex(alloc, 32, null, .hex);
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "ed5d61ecf0ef38258e62f03bbb49f19f2cd07ba5145a840d83b134d5963b3633")).toBe(true);
});

test("hmac-drbg: NIST SP 800-90A vectors (without and with additional data)", () => {
    const alloc = std.heap.page_allocator;

    let nist0 = try HmacDRBG.init(alloc, Options{
        .entropy = "ca851911349384bffe89de1cbdc46e6831e44d34a4fb935ee285dd14b71a7488",
        .nonce = "659ba96c601dc69fc902940805ec0ca8",
    });
    const first0 = try nist0.generateHex(alloc, 128, null, .hex);
    defer alloc.free(first0);
    const second0 = try nist0.generateHex(alloc, 128, null, .hex);
    defer alloc.free(second0);
    expect(std.mem.eql(u8, second0, "e528e9abf2dece54d47c7e75e5fe302149f817ea9fb4bee6f4199697d04d5b89d54fbb978a15b5c443c9ec21036d2460b6f73ebad0dc2aba6e624abf07745bc107694bb7547bb0995f70de25d6b29e2d3011bb19d27676c07162c8b5ccde0668961df86803482cb37ed6d5c0bb8d50cf1f50d476aa0458bdaba806f48be9dcb8")).toBe(true);

    let nistAdd = try HmacDRBG.init(alloc, Options{
        .entropy = "d3cc4d1acf3dde0c4bd2290d262337042dc632948223d3a2eaab87da44295fbd",
        .nonce = "0109b0e729f457328aa18569a9224921",
    });
    const add1 = try nistAdd.generateHex(alloc, 128, "3c311848183c9a212a26f27f8c6647e40375e466a0857cc39c4e47575d53f1f6", .hex);
    defer alloc.free(add1);
    const add2 = try nistAdd.generateHex(alloc, 128, "fcb9abd19ccfbccef88c9c39bfb3dd7b1c12266c9808992e305bc3cff566e4e4", .hex);
    defer alloc.free(add2);
    expect(std.mem.eql(u8, add2, "9c7b758b212cd0fcecd5daa489821712e3cdea4467b560ef5ddc24ab47749a1f1ffdbbb118f4e62fcfca3371b8fbfc5b0646b83e06bfbbab5fac30ea09ea2bc76f1ea568c9be0444b2cc90517b20ca825f2d0eccd88e7175538b85d90ab390183ca6395535d34473af6b5a5b88f5a59ee7561573337ea819da0dcc3573a22974")).toBe(true);
});

test("hmac-drbg: reseeding and minEntropy enforcement", () => {
    const alloc = std.heap.page_allocator;
    const entropy = "totally random string with many chars that I typed in agony";

    let orig = try HmacDRBG.init(alloc, Options{ .entropy = entropy, .entropyEnc = .utf8, .nonce = "nonce", .nonceEnc = .utf8, .pers = "pers", .persEnc = .utf8 });
    let reseeded = try HmacDRBG.init(alloc, Options{ .entropy = entropy, .entropyEnc = .utf8, .nonce = "nonce", .nonceEnc = .utf8, .pers = "pers", .persEnc = .utf8 });

    const a1 = try orig.generateHex(alloc, 32, null, .hex);
    defer alloc.free(a1);
    const b1 = try reseeded.generateHex(alloc, 32, null, .hex);
    defer alloc.free(b1);
    expect(std.mem.eql(u8, a1, b1)).toBe(true);

    try reseeded.reseed(alloc, "another absolutely random string", .utf8, null, .hex);

    const a2 = try orig.generateHex(alloc, 32, null, .hex);
    defer alloc.free(a2);
    const b2 = try reseeded.generateHex(alloc, 32, null, .hex);
    defer alloc.free(b2);
    expect(std.mem.eql(u8, a2, b2)).toBe(false);

    let failed = false;
    * = HmacDRBG.init(alloc, Options{ .entropy = "short", .entropyEnc = .utf8 }) catch { failed = true; };
    expect(failed).toBe(true);
});
