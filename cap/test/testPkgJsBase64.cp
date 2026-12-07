// Tests for js-base64 (npm js-base64@3.9.8 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Base64,
    version,
    VERSION,
    encode,
    encodeURI,
    encodeURL,
    decode,
    toBase64,
    fromBase64,
    btoa,
    btoaPolyfill,
    atob,
    atobPolyfill,
    fromUint8Array,
    toUint8Array,
    isValid,
    Base64Error,
} from "../../packages/js-base64/src/index.cp";

test("1. js-base64 — version, standard encode/decode & UTF-8", () => {
    const allocator = std.heap.page_allocator;
    expect(std.mem.eql(u8, version, "3.9.8")).toBe(true);
    expect(std.mem.eql(u8, VERSION, "3.9.8")).toBe(true);

    const enc1 = try encode(allocator, "dankogai", false);
    defer allocator.free(enc1);
    expect(std.mem.eql(u8, enc1, "ZGFua29nYWk=")).toBe(true);

    const dec1 = try decode(allocator, enc1);
    defer allocator.free(dec1);
    expect(std.mem.eql(u8, dec1, "dankogai")).toBe(true);

    const encUtf8 = try toBase64(allocator, "小飼弾", false);
    defer allocator.free(encUtf8);
    expect(std.mem.eql(u8, encUtf8, "5bCP6aO85by+")).toBe(true);

    const decUtf8 = try fromBase64(allocator, encUtf8);
    defer allocator.free(decUtf8);
    expect(std.mem.eql(u8, decUtf8, "小飼弾")).toBe(true);
});

test("2. js-base64 — URL-safe encoding, Uint8Array & btoa/atob", () => {
    const allocator = std.heap.page_allocator;

    const uri = try encodeURI(allocator, "小飼弾");
    defer allocator.free(uri);
    expect(std.mem.eql(u8, uri, "5bCP6aO85by-")).toBe(true);

    const url = try encodeURL(allocator, "小飼弾");
    defer allocator.free(url);
    expect(std.mem.eql(u8, url, "5bCP6aO85by-")).toBe(true);

    const decUri = try decode(allocator, uri);
    defer allocator.free(decUri);
    expect(std.mem.eql(u8, decUri, "小飼弾")).toBe(true);

    const rawBytes: [4]u8 = [0x00, 0xFF, 0xFB, 0x3F];
    const b64 = try fromUint8Array(allocator, rawBytes[0..4], false);
    defer allocator.free(b64);
    const back = try toUint8Array(allocator, b64);
    defer allocator.free(back);
    expect(back.len).toBe(4);
    expect(back[0]).toBe(0x00);
    expect(back[1]).toBe(0xFF);
    expect(back[2]).toBe(0xFB);
    expect(back[3]).toBe(0x3F);

    const b = try btoa(allocator, "hello");
    defer allocator.free(b);
    expect(std.mem.eql(u8, b, "aGVsbG8=")).toBe(true);

    const a = try atob(allocator, "aGVsbG8=");
    defer allocator.free(a);
    expect(std.mem.eql(u8, a, "hello")).toBe(true);

    const bp = try btoaPolyfill(allocator, "hi");
    defer allocator.free(bp);
    const ap = try atobPolyfill(allocator, bp);
    defer allocator.free(ap);
    expect(std.mem.eql(u8, ap, "hi")).toBe(true);
});

test("3. js-base64 — isValid, Base64 namespace & malformed input", () => {
    const allocator = std.heap.page_allocator;

    expect(isValid("")).toBe(true);
    expect(isValid("ZGFua29nYWk=")).toBe(true);
    expect(isValid("5bCP6aO85by-")).toBe(true);
    expect(isValid("abcde")).toBe(false); // 4n+1
    expect(isValid("invalid!@#")).toBe(false);
    expect(Base64.isValid("aGVsbG8=")).toBe(true);

    const bad = atobPolyfill(allocator, "a");
    expect(bad == Base64Error.MalformedBase64).toBe(true);

    const nsEnc = try Base64.encode(allocator, "cp", false);
    defer allocator.free(nsEnc);
    const nsDec = try Base64.decode(allocator, nsEnc);
    defer allocator.free(nsDec);
    expect(std.mem.eql(u8, nsDec, "cp")).toBe(true);
});
