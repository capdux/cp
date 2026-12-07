// Tests for forwarded-parse (npm forwarded-parse@2.2.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    parse,
    parseDetailed,
    ParseErr,
    isDelimiter,
    isTokenChar,
    isPrint,
    isExtended,
    decode,
} from "../../packages/forwarded-parse/src/index.cp";

test("1. forwarded-parse — ASCII character classifiers & decode", () => {
    const allocator = std.heap.page_allocator;
    expect(isDelimiter('"')).toBe(true);
    expect(isDelimiter(';')).toBe(true);
    expect(isDelimiter(',')).toBe(true);
    expect(isDelimiter('a')).toBe(false);

    expect(isTokenChar('a')).toBe(true);
    expect(isTokenChar('0')).toBe(true);
    expect(isTokenChar('-')).toBe(true);
    expect(isTokenChar(' ')).toBe(false);

    expect(isPrint(' ')).toBe(true);
    expect(isPrint('~')).toBe(true);
    expect(isPrint(0x1F)).toBe(false);

    expect(isExtended(0x80)).toBe(true);
    expect(isExtended(0xFF)).toBe(true);
    expect(isExtended(0x7F)).toBe(false);

    const unescaped = try decode(allocator, "foo\\\"bar\\\\baz");
    defer allocator.free(unescaped);
    expect(std.mem.eql(u8, unescaped, "foo\"bar\\baz")).toBe(true);
});

test("2. forwarded-parse — RFC 7239 examples & quoted strings", () => {
    const allocator = std.heap.page_allocator;

    let r1 = try parse(allocator, "for=\"_gazonk\"");
    defer r1.deinit(allocator);
    expect(r1.len()).toBe(1);
    expect(std.mem.eql(u8, r1.items[0].get("for") ?? "", "_gazonk")).toBe(true);

    let r2 = try parse(allocator, "For=\"[2001:db8:cafe::17]:4711\"");
    defer r2.deinit(allocator);
    expect(r2.len()).toBe(1);
    expect(std.mem.eql(u8, r2.items[0].get("for") ?? "", "[2001:db8:cafe::17]:4711")).toBe(true);

    let r3 = try parse(allocator, "for=192.0.2.60;proto=http;by=203.0.113.43");
    defer r3.deinit(allocator);
    expect(r3.len()).toBe(1);
    expect(std.mem.eql(u8, r3.items[0].get("for") ?? "", "192.0.2.60")).toBe(true);
    expect(std.mem.eql(u8, r3.items[0].get("proto") ?? "", "http")).toBe(true);
    expect(std.mem.eql(u8, r3.items[0].get("by") ?? "", "203.0.113.43")).toBe(true);

    let r4 = try parse(allocator, "for=192.0.2.43, for=198.51.100.17");
    defer r4.deinit(allocator);
    expect(r4.len()).toBe(2);
    expect(std.mem.eql(u8, r4.items[0].get("for") ?? "", "192.0.2.43")).toBe(true);
    expect(std.mem.eql(u8, r4.items[1].get("for") ?? "", "198.51.100.17")).toBe(true);

    let r5 = try parse(allocator, "for=\"\";host=\"example.com\"");
    defer r5.deinit(allocator);
    expect(std.mem.eql(u8, r5.items[0].get("for") ?? "x", "")).toBe(true);
    expect(std.mem.eql(u8, r5.items[0].get("host") ?? "", "example.com")).toBe(true);
});

test("3. forwarded-parse — error diagnostics", () => {
    const allocator = std.heap.page_allocator;

    const d1 = try parseDetailed(allocator, "for=192.0.2.60;");
    switch (d1) {
        .ok => |list| {
            let l = list;
            l.deinit(allocator);
            expect(false).toBe(true);
        },
        .fail => |errInfo| {
            defer errInfo.deinit(allocator);
            expect(std.mem.eql(u8, errInfo.name, "ParseError")).toBe(true);
            expect(std.mem.eql(u8, errInfo.message, "Unexpected end of input")).toBe(true);
        },
    }

    const d2 = try parseDetailed(allocator, " for=192.0.2.60");
    switch (d2) {
        .ok => |list| {
            let l = list;
            l.deinit(allocator);
            expect(false).toBe(true);
        },
        .fail => |errInfo| {
            defer errInfo.deinit(allocator);
            expect(std.mem.eql(u8, errInfo.message, "Unexpected character ' ' at index 0")).toBe(true);
        },
    }

    const rErr = parse(allocator, "for=\"unterminated");
    expect(rErr == ParseErr.UnexpectedEndOfInput).toBe(true);
});
