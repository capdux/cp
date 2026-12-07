// Tests for regex-recursion (npm/regex-recursion@6.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RecursionError,
    RecursionOptions,
    CaptureTransfer,
    recursion,
    expandShorthand,
} from "regex-recursion";

test("regex-recursion: global (?R=N) expansion & no-op passthrough", () => {
    const alloc = std.testing.allocator;

    let passthrough = try recursion(alloc, "a+b+", RecursionOptions {});
    defer passthrough.deinit(alloc);
    expect(std.mem.eql(u8, passthrough.pattern, "a+b+")).toBe(true);

    let res2 = try recursion(alloc, "\\((?R=2)\\)", RecursionOptions {});
    defer res2.deinit(alloc);
    expect(std.mem.eql(u8, res2.pattern, "\\((?:\\((?:)\\))\\)")).toBe(true);

    let res3 = try recursion(alloc, "a(?R=3)b", RecursionOptions {});
    defer res3.deinit(alloc);
    expect(std.mem.eql(u8, res3.pattern, "a(?:a(?:a(?:)b)b)b")).toBe(true);
});

test("regex-recursion: named and numbered subpattern recursion \\g<name&R=N>", () => {
    const alloc = std.testing.allocator;

    let named = try recursion(alloc, "(?<bal>\\((?:[^()]|\\g<bal&R=2>)*\\))", RecursionOptions {});
    defer named.deinit(alloc);
    expect(std.mem.indexOf(u8, named.pattern, "(?:)") != null).toBe(true);
    expect(std.mem.startsWith(u8, named.pattern, "(?<bal>")).toBe(true);

    let numbered = try recursion(alloc, "(\\[(?:[^\\[\\]]|\\g<1&R=2>)*\\])", RecursionOptions {});
    defer numbered.deinit(alloc);
    expect(std.mem.indexOf(u8, numbered.pattern, "(?:)") != null).toBe(true);

    let renamed = try recursion(alloc, "(?<a>x)(?R=2)\\k<a>", RecursionOptions {});
    defer renamed.deinit(alloc);
    expect(std.mem.indexOf(u8, renamed.pattern, "(?<a_$2>") != null).toBe(true);
    expect(std.mem.indexOf(u8, renamed.pattern, "\\k<a_$2>") != null).toBe(true);
    expect(renamed.hidden_captures.len).toBe(1);
});

test("regex-recursion: PCRE shorthand (?R), (?&name), (?1) & error validation", () => {
    const alloc = std.testing.allocator;

    let sh1 = try expandShorthand(alloc, "a(?R)b", 2);
    defer sh1.deinit(alloc);
    expect(std.mem.eql(u8, sh1.pattern, "a(?:a(?:)b)b")).toBe(true);

    let sh2 = try expandShorthand(alloc, "(?<p>\\((?&p)\\))", 2);
    defer sh2.deinit(alloc);
    expect(std.mem.eql(u8, sh2.pattern, "(?<p>\\((?:\\((?:)\\))\\))")).toBe(true);

    let sh3 = try expandShorthand(alloc, "(\\[(?1)\\])", 2);
    defer sh3.deinit(alloc);
    expect(std.mem.eql(u8, sh3.pattern, "(\\[(?:\\[(?:)\\])\\])")).toBe(true);

    const e_depth = recursion(alloc, "a(?R=1)b", RecursionOptions {});
    expect(e_depth == RecursionError.InvalidMaxDepth).toBe(true);

    const e_overlap = recursion(alloc, "(?R=2)(?R=2)", RecursionOptions {});
    expect(e_overlap == RecursionError.OverlappingRecursion).toBe(true);

    const e_outside = recursion(alloc, "(?<a>x)\\g<a&R=2>", RecursionOptions {});
    expect(e_outside == RecursionError.RecursiveOutsideGroup).toBe(true);

    const e_define = recursion(alloc, "(?(DEFINE)(?<a>x))(?R=2)", RecursionOptions {});
    expect(e_define == RecursionError.DefineNotAllowed).toBe(true);
});
