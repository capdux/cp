// Tests for thousands (crates.io/thousands@0.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ASCII_DECIMAL,
    SeparatorPolicy,
    COMMA_SEPARATOR,
    SPACE_SEPARATOR,
    DOT_SEPARATOR,
    UNDERSCORE_SEPARATOR,
    HEX_FOUR,
    INDIAN_SEPARATOR,
    Policies,
    Separable,
    separateByPolicy,
    separateWithCommas,
    separateWithSpaces,
    separateWithDots,
    separateWithUnderscores,
    separateI64,
    separateU64,
    separateF64,
} from "thousands";

test("thousands: standard comma, space, dot, underscore policies", () => {
    const alloc = std.testing.allocator;

    const c1 = try separateWithCommas(alloc, "12345");
    defer alloc.free(c1);
    expect(std.mem.eql(u8, c1, "12,345")).toBe(true);

    const c2 = try separateWithCommas(alloc, "-1234567.89");
    defer alloc.free(c2);
    expect(std.mem.eql(u8, c2, "-1,234,567.89")).toBe(true);

    const sp = try separateWithSpaces(alloc, "1234567");
    defer alloc.free(sp);
    expect(std.mem.eql(u8, sp, "1 234 567")).toBe(true);

    const dt = try separateWithDots(alloc, "1234567");
    defer alloc.free(dt);
    expect(std.mem.eql(u8, dt, "1.234.567")).toBe(true);

    const us = try separateWithUnderscores(alloc, "1234567");
    defer alloc.free(us);
    expect(std.mem.eql(u8, us, "1_234_567")).toBe(true);
});

test("thousands: hex, Indian, and custom group policies", () => {
    const alloc = std.testing.allocator;

    const hx = try separateByPolicy(alloc, "deadbeef01", HEX_FOUR);
    defer alloc.free(hx);
    expect(std.mem.eql(u8, hx, "de adbe ef01")).toBe(true);

    const ind = try separateByPolicy(alloc, "1234567890", INDIAN_SEPARATOR);
    defer alloc.free(ind);
    expect(std.mem.eql(u8, ind, "1,23,45,67,890")).toBe(true);

    const custom_groups: [4]u8 = [1, 2, 3, 4];
    const custom_policy = SeparatorPolicy {
        separator: ":",
        groups: &custom_groups,
        digits: &ASCII_DECIMAL,
    };
    const cu = try separateByPolicy(alloc, "1234567654321", custom_policy);
    defer alloc.free(cu);
    expect(std.mem.eql(u8, cu, "123:4567:654:32:1")).toBe(true);
});

test("thousands: typed numeric formatters and Separable wrapper", () => {
    const alloc = std.testing.allocator;

    const i1 = try separateI64(alloc, -9876543, COMMA_SEPARATOR);
    defer alloc.free(i1);
    expect(std.mem.eql(u8, i1, "-9,876,543")).toBe(true);

    const u1 = try separateU64(alloc, 1000000, Policies.underscore());
    defer alloc.free(u1);
    expect(std.mem.eql(u8, u1, "1_000_000")).toBe(true);

    const f1 = try separateF64(alloc, 9876.5, COMMA_SEPARATOR);
    defer alloc.free(f1);
    expect(std.mem.eql(u8, f1, "9,876.5")).toBe(true);

    const w1 = try Separable.of("€1234567.89").separateWithCommas(alloc);
    defer alloc.free(w1);
    expect(std.mem.eql(u8, w1, "€1,234,567.89")).toBe(true);

    // No digits or short numbers remain unchanged
    const nd = try Separable.of("hello").separateWithCommas(alloc);
    defer alloc.free(nd);
    expect(std.mem.eql(u8, nd, "hello")).toBe(true);

    const sh = try Separable.of("123").separateWithCommas(alloc);
    defer alloc.free(sh);
    expect(std.mem.eql(u8, sh, "123")).toBe(true);

    const s_sp = try Separable.of("12345").separateWithSpaces(alloc);
    defer alloc.free(s_sp);
    expect(std.mem.eql(u8, s_sp, "12 345")).toBe(true);

    const s_dt = try Separable.of("12345").separateWithDots(alloc);
    defer alloc.free(s_dt);
    expect(std.mem.eql(u8, s_dt, "12.345")).toBe(true);

    const s_us = try Separable.of("12345").separateWithUnderscores(alloc);
    defer alloc.free(s_us);
    expect(std.mem.eql(u8, s_us, "12_345")).toBe(true);
});
