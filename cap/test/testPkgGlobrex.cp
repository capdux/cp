// Tests for globrex (npm globrex@0.1.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    globrex,
    GlobrexOptions,
    defaultOptions,
    hasFlag,
    GLOBSTAR,
    WILDCARD,
} from "../../packages/globrex/src/index.cp";

test("1. globrex — basic wildcards and escaping", () => {
    const allocator = std.heap.page_allocator;

    let r1 = try globrex(allocator, "*.js", defaultOptions());
    defer r1.deinit(allocator);
    expect(std.mem.eql(u8, r1.regex, "^.*\\.js$")).toBe(true);
    expect(r1.path == null).toBe(true);

    let r2 = try globrex(allocator, "a/b//c.txt", defaultOptions());
    defer r2.deinit(allocator);
    expect(std.mem.eql(u8, r2.regex, "^a\\/b\\/?\\/c\\.txt$")).toBe(true);

    let r3 = try globrex(allocator, "a//b", GlobrexOptions{ .strict = true });
    defer r3.deinit(allocator);
    expect(std.mem.eql(u8, r3.regex, "^a\\/\\/b$")).toBe(true);
});

test("2. globrex — extended globs, ranges, POSIX classes, groups", () => {
    const allocator = std.heap.page_allocator;

    let r1 = try globrex(allocator, "*.{html,js}", GlobrexOptions{ .extended = true });
    defer r1.deinit(allocator);
    expect(std.mem.eql(u8, r1.regex, "^.*\\.(html|js)$")).toBe(true);

    let r2 = try globrex(allocator, "+([[:digit:]]).js", GlobrexOptions{ .extended = true });
    defer r2.deinit(allocator);
    expect(std.mem.eql(u8, r2.regex, "^([\\d])+\\.js$")).toBe(true);

    let r3 = try globrex(allocator, "!(foo|bar)", GlobrexOptions{ .extended = true });
    defer r3.deinit(allocator);
    expect(std.mem.eql(u8, r3.regex, "^(?!foo|bar)([^\\/]*)$")).toBe(true);

    let r4 = try globrex(allocator, "@(a|b)?(c)", GlobrexOptions{ .extended = true });
    defer r4.deinit(allocator);
    expect(std.mem.eql(u8, r4.regex, "^(a|b){1}(c)?$")).toBe(true);

    let r5 = try globrex(allocator, "[!a-z]?", GlobrexOptions{ .extended = true });
    defer r5.deinit(allocator);
    expect(std.mem.eql(u8, r5.regex, "^[^a-z].$")).toBe(true);
});

test("3. globrex — globstar, filepath segments & flags", () => {
    const allocator = std.heap.page_allocator;

    let r1 = try globrex(allocator, "a/**/*.js", GlobrexOptions{
        .globstar = true,
        .filepath = true,
    });
    defer r1.deinit(allocator);
    expect(std.mem.eql(u8, r1.regex, "^a\\/((?:[^/]*(?:/|$))*)([^/]*)\\.js$")).toBe(true);
    expect(r1.path != null).toBe(true);
    if (p := r1.path) {
        expect(p.segments.len).toBe(3);
        expect(std.mem.eql(u8, p.segments[0], "^a$")).toBe(true);
        expect(std.mem.eql(u8, p.segments[1], "^((?:[^/]*(?:/|$))*)$")).toBe(true);
        expect(std.mem.eql(u8, p.segments[2], "^([^/]*)\\.js$")).toBe(true);
    }

    let r2 = try globrex(allocator, "*.js", GlobrexOptions{ .flags = "gi" });
    defer r2.deinit(allocator);
    expect(std.mem.eql(u8, r2.regex, ".*\\.js")).toBe(true);
    expect(hasFlag(r2.flags, 'g')).toBe(true);
    expect(hasFlag(r2.flags, 'i')).toBe(true);
    expect(GLOBSTAR.len > 0 && WILDCARD.len > 0).toBe(true);
});
