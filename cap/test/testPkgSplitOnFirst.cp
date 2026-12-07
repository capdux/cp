// Tests for split-on-first (npm/split-on-first@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { splitOnFirst, splitOnFirstRegex } from "split-on-first";

test("split-on-first: string separator", () => {
    const r1 = splitOnFirst("a-b-c", "-").?;
    expect(std.mem.eql(u8, r1.first, "a")).toBe(true);
    expect(std.mem.eql(u8, r1.rest, "b-c")).toBe(true);

    const r2 = splitOnFirst("key:value:value2", ":").?;
    expect(std.mem.eql(u8, r2.first, "key")).toBe(true);
    expect(std.mem.eql(u8, r2.rest, "value:value2")).toBe(true);

    const r3 = splitOnFirst("a---b---c", "---").?;
    expect(std.mem.eql(u8, r3.first, "a")).toBe(true);
    expect(std.mem.eql(u8, r3.rest, "b---c")).toBe(true);

    expect(splitOnFirst("a-b-c", "+") == null).toBe(true);
    expect(splitOnFirst("abc", "") == null).toBe(true);
    expect(splitOnFirst("", "-") == null).toBe(true);
});

test("split-on-first: regex separator", () => {
    const r1 = splitOnFirstRegex("foo123bar456baz", "[0-9]+").?;
    expect(std.mem.eql(u8, r1.first, "foo")).toBe(true);
    expect(std.mem.eql(u8, r1.rest, "bar456baz")).toBe(true);

    const r2 = splitOnFirstRegex("hello   world  again", " +").?;
    expect(std.mem.eql(u8, r2.first, "hello")).toBe(true);
    expect(std.mem.eql(u8, r2.rest, "world  again")).toBe(true);

    expect(splitOnFirstRegex("abcdef", "[0-9]+") == null).toBe(true);
    expect(splitOnFirstRegex("", "[0-9]+") == null).toBe(true);
});
