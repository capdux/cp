// Tests for js-cookie (npm js-cookie@3.0.8 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    MS_PER_DAY,
    CookieAttributes,
    CookieConverter,
    Cookies,
    encodeURIComponent,
    decodeURIComponent,
    defaultConverterRead,
    defaultConverterWrite,
    encodeCookieName,
    formatUtcDate,
    freeCookieEntries,
} from "../../packages/js-cookie/src/index.cp";

fn customUpperWrite(allocator: std.mem.Allocator, value: []const u8, _name: []const u8) -> ![]u8 {
    let out = try allocator.alloc(u8, value.len);
    let i: usize = 0;
    while (i < value.len) {
        out[i] = std.ascii.toUpper(value[i]);
        i += 1;
    }
    return out;
}

test("1. js-cookie — percent-encoding, cookie name escaping, and defaultConverter", () => {
    const allocator = std.testing.allocator;

    const enc_name = try encodeCookieName(allocator, "a(b) #c=d");
    defer allocator.free(enc_name);
    // '(' -> %28, ')' -> %29, space -> %20, '#' preserved, '=' -> %3D
    expect(std.mem.eql(u8, enc_name, "a%28b%29%20#c%3Dd")).toBe(true);

    const enc_val = try defaultConverterWrite(allocator, "a=1&b=2; c/d:e@f", "");
    defer allocator.free(enc_val);
    // ';', ' ' encoded; '=', '&', '/', ':', '@' preserved
    expect(std.mem.eql(u8, enc_val, "a=1&b=2%3B%20c/d:e@f")).toBe(true);

    // Quoted value + percent-decoding + stray '%' preserved
    const dec_quoted = try defaultConverterRead(allocator, "\"hello%20world%ZZ\"", "k");
    defer allocator.free(dec_quoted);
    expect(std.mem.eql(u8, dec_quoted, "hello world%ZZ")).toBe(true);

    const uri_enc = try encodeURIComponent(allocator, "hi there!");
    defer allocator.free(uri_enc);
    expect(std.mem.eql(u8, uri_enc, "hi%20there!")).toBe(true);

    const uri_dec = try decodeURIComponent(allocator, "hi%20there!");
    defer allocator.free(uri_dec);
    expect(std.mem.eql(u8, uri_dec, "hi there!")).toBe(true);
});

test("2. js-cookie — formatUtcDate, serialize attributes, and RFC 6265 semicolon truncation", () => {
    const allocator = std.testing.allocator;

    const epoch_str = try formatUtcDate(allocator, 0);
    defer allocator.free(epoch_str);
    expect(std.mem.eql(u8, epoch_str, "Thu, 01 Jan 1970 00:00:00 GMT")).toBe(true);

    const plus_one_day = try formatUtcDate(allocator, MS_PER_DAY);
    defer allocator.free(plus_one_day);
    expect(std.mem.eql(u8, plus_one_day, "Fri, 02 Jan 1970 00:00:00 GMT")).toBe(true);

    let cookies = Cookies.init(allocator);
    defer cookies.deinit();

    const serialized = try cookies.serialize(
        "session",
        "abc=123",
        CookieAttributes {
            path: "/app; injected=1",
            domain: "example.com",
            expires_days: 1.0,
            secure: true,
            same_site: "Lax",
        },
        0,
    );
    defer allocator.free(serialized);
    expect(std.mem.eql(
        u8,
        serialized,
        "session=abc=123; path=/app; domain=example.com; expires=Fri, 02 Jan 1970 00:00:00 GMT; secure; samesite=Lax",
    )).toBe(true);
});

test("3. js-cookie — jar set/get/remove, getAll, withAttributes, and withConverter", () => {
    const allocator = std.testing.allocator;

    let jar = Cookies.init(allocator);
    defer jar.deinit();

    const s1 = try jar.set("user", "alice smith", null);
    defer allocator.free(s1);
    expect(std.mem.eql(u8, s1, "user=alice%20smith; path=/")).toBe(true);

    const s2 = try jar.set("theme", "dark", null);
    defer allocator.free(s2);

    const header = try jar.toCookieHeader();
    defer allocator.free(header);
    expect(std.mem.eql(u8, header, "user=alice%20smith; theme=dark")).toBe(true);

    const got_user = try jar.get(header, "user");
    expect(got_user != null).toBe(true);
    defer allocator.free(got_user.?);
    expect(std.mem.eql(u8, got_user.?, "alice smith")).toBe(true);

    // First-wins deduplication and skipping malformed cookie names
    const raw_hdr = "bad%ZZ=1; dup=first; dup=second; eq=a=b=c";
    const all = try jar.getAll(raw_hdr);
    defer freeCookieEntries(allocator, all);
    expect(all.len == 2).toBe(true);
    expect(std.mem.eql(u8, all[0].name, "dup")).toBe(true);
    expect(std.mem.eql(u8, all[0].value, "first")).toBe(true);
    expect(std.mem.eql(u8, all[1].name, "eq")).toBe(true);
    expect(std.mem.eql(u8, all[1].value, "a=b=c")).toBe(true);

    // Remove deletes from jar
    const rm = try jar.remove("user", null);
    defer allocator.free(rm);
    expect(jar.getFromJar("user") == null).toBe(true);
    expect(std.mem.eql(u8, jar.getFromJar("theme") ?? "", "dark")).toBe(true);

    // withAttributes & withConverter
    let api = jar.withAttributes(CookieAttributes { secure: true, path: "/v2" })
        .withConverter(CookieConverter { read: defaultConverterRead, write: customUpperWrite });
    defer api.deinit();
    const s3 = try api.serialize("tok", "hello", null, 0);
    defer allocator.free(s3);
    expect(std.mem.eql(u8, s3, "tok=HELLO; path=/v2; secure")).toBe(true);
});
