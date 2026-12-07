// Tests for crypto-random-string (npm/crypto-random-string@6.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RandomStringError,
    RandomStringType,
    Options,
    CHARSET_URL_SAFE,
    CHARSET_NUMERIC,
    CHARSET_DISTINGUISHABLE,
    CHARSET_ASCII_PRINTABLE,
    CHARSET_ALPHANUMERIC,
    parseTypeName,
    cryptoRandomString,
} from "crypto-random-string";

fn allInCharset(s: []const u8, charset: []const u8): bool {
    for (i of 0..s.len) {
        if (std.mem.indexOfScalar(u8, charset, s[i]) == null) return false;
    }
    return true;
}

test("crypto-random-string: hex & base64 lengths and charsets", () => {
    const alloc = std.testing.allocator;

    const hex_str = try cryptoRandomString(alloc, Options { length: 17 });
    defer alloc.free(hex_str);
    expect(hex_str.len).toBe(17);
    expect(allInCharset(hex_str, "0123456789abcdef")).toBe(true);

    const b64_str = try cryptoRandomString(alloc, Options { length: 23, type_kind: .base64 });
    defer alloc.free(b64_str);
    expect(b64_str.len).toBe(23);
    expect(allInCharset(b64_str, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=")).toBe(true);

    const empty = try cryptoRandomString(alloc, Options { length: 0 });
    defer alloc.free(empty);
    expect(empty.len).toBe(0);
});

test("crypto-random-string: built-in character sets & type names", () => {
    const alloc = std.testing.allocator;

    const url_s = try cryptoRandomString(alloc, Options { length: 32, type_name: "url-safe" });
    defer alloc.free(url_s);
    expect(url_s.len).toBe(32);
    expect(allInCharset(url_s, CHARSET_URL_SAFE)).toBe(true);

    const num_s = try cryptoRandomString(alloc, Options { length: 20, type_name: "numeric" });
    defer alloc.free(num_s);
    expect(num_s.len).toBe(20);
    expect(allInCharset(num_s, CHARSET_NUMERIC)).toBe(true);

    const dist_s = try cryptoRandomString(alloc, Options { length: 25, type_kind: .distinguishable });
    defer alloc.free(dist_s);
    expect(dist_s.len).toBe(25);
    expect(allInCharset(dist_s, CHARSET_DISTINGUISHABLE)).toBe(true);

    const ascii_s = try cryptoRandomString(alloc, Options { length: 40, type_name: "ascii-printable" });
    defer alloc.free(ascii_s);
    expect(ascii_s.len).toBe(40);
    expect(allInCharset(ascii_s, CHARSET_ASCII_PRINTABLE)).toBe(true);

    const alnum_s = try cryptoRandomString(alloc, Options { length: 30, type_name: "alphanumeric" });
    defer alloc.free(alnum_s);
    expect(alnum_s.len).toBe(30);
    expect(allInCharset(alnum_s, CHARSET_ALPHANUMERIC)).toBe(true);
});

test("crypto-random-string: custom characters, UTF-8, and error handling", () => {
    const alloc = std.testing.allocator;

    const custom = try cryptoRandomString(alloc, Options { length: 16, characters: "abc" });
    defer alloc.free(custom);
    expect(custom.len).toBe(16);
    expect(allInCharset(custom, "abc")).toBe(true);

    const single = try cryptoRandomString(alloc, Options { length: 5, characters: "Z" });
    defer alloc.free(single);
    expect(std.mem.eql(u8, single, "ZZZZZ")).toBe(true);

    const err1 = cryptoRandomString(alloc, Options { length: 5, type_kind: .hex, characters: "abc" });
    expect(err1 == RandomStringError.BothTypeAndCharacters).toBe(true);

    const err2 = cryptoRandomString(alloc, Options { length: 5, characters: "" });
    expect(err2 == RandomStringError.EmptyCharacters).toBe(true);

    const err3 = cryptoRandomString(alloc, Options { length: 5, type_name: "unknown-kind" });
    expect(err3 == RandomStringError.UnknownType).toBe(true);

    expect(parseTypeName("url-safe") == .url_safe).toBe(true);
    expect(parseTypeName("nope") == null).toBe(true);
});
