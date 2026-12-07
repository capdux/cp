// cap/test/testPkgUpperCase.cp — Tests for upper-case package
const std = @import("std");
import { test, expect } from "cap:test";
import { upperCase, localeUpperCase } from "upper-case";

test("upper-case: basic ASCII and Latin-1", () => {
    const alloc = std.testing.allocator;

    const r1 = try upperCase(alloc, "test");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "TEST")).toBe(true);

    const r2 = try upperCase(alloc, "Hello, World! 123");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "HELLO, WORLD! 123")).toBe(true);

    const r3 = try upperCase(alloc, "café");
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "CAFÉ")).toBe(true);
});

test("upper-case: Turkish, Azerbaijani, and Lithuanian locales", () => {
    const alloc = std.testing.allocator;

    const tr = try localeUpperCase(alloc, "string", "tr");
    defer alloc.free(tr);
    expect(std.mem.eql(u8, tr, "STR\u{0130}NG")).toBe(true);

    const az = try localeUpperCase(alloc, "i", "AZ");
    defer alloc.free(az);
    expect(std.mem.eql(u8, az, "\u{0130}")).toBe(true);

    const lt1 = try localeUpperCase(alloc, "i\u{0307}", "lt");
    defer alloc.free(lt1);
    expect(std.mem.eql(u8, lt1, "I")).toBe(true);

    const lt2 = try localeUpperCase(alloc, "i\u{0307}\u{0301}", "lt");
    defer alloc.free(lt2);
    expect(std.mem.eql(u8, lt2, "\u{00CD}")).toBe(true);

    const en = try localeUpperCase(alloc, "string", "en");
    defer alloc.free(en);
    expect(std.mem.eql(u8, en, "STRING")).toBe(true);
});
