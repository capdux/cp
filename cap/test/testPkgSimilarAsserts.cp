// Tests for similar-asserts (crates.io/similar-asserts@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SimpleDiff,
    DiffConfig,
    PrintMode,
    printObject,
    truncateStr,
    newlinesMatter,
    formatSerdeDebug,
    checkEq,
    checkStrEq,
    checkSerdeEq,
} from "similar-asserts";

struct Point {
    x: i32,
    y: i32,
}

test("similar-asserts: newlinesMatter detection", () => {
    expect(newlinesMatter("\r\n", "\n")).toBe(true);
    expect(newlinesMatter("foo\n", "foo")).toBe(true);
    expect(newlinesMatter("foo\r\nbar", "foo\rbar")).toBe(true);
    expect(newlinesMatter("foo\r\nbar", "foo\nbar")).toBe(true);
    expect(newlinesMatter("foo\nbar\n", "foo\nbaz\n")).toBe(false);
});

test("similar-asserts: truncateStr UTF-8 aware", () => {
    const t1 = truncateStr("hello world", 5);
    expect(t1.truncated).toBe(true);
    expect(std.mem.eql(u8, t1.slice, "hello")).toBe(true);

    const t2 = truncateStr("short", 10);
    expect(t2.truncated).toBe(false);
    expect(std.mem.eql(u8, t2.slice, "short")).toBe(true);

    const t3 = truncateStr("unlimited", 0);
    expect(t3.truncated).toBe(false);
    expect(std.mem.eql(u8, t3.slice, "unlimited")).toBe(true);
});

test("similar-asserts: SimpleDiff colored and uncolored line diff", () => {
    const alloc = std.testing.allocator;
    const diff = SimpleDiff.fromStr("a\nb\nc\n", "a\nx\nc\n", "expected", "actual");

    const plain_cfg = DiffConfig{ colored: false };
    const plain = try diff.formatDiff(alloc, plain_cfg);
    defer alloc.free(plain);
    expect(std.mem.indexOf(u8, plain, "Differences (-expected|+actual):") != null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "-b\n") != null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "+x\n") != null).toBe(true);

    const colored_cfg = DiffConfig{ colored: true };
    const colored = try diff.formatDiff(alloc, colored_cfg);
    defer alloc.free(colored);
    expect(std.mem.indexOf(u8, colored, "\x1b[") != null).toBe(true);
});

test("similar-asserts: invisible differences when strings are identical", () => {
    const alloc = std.testing.allocator;
    const diff = SimpleDiff.fromStr("same", "same", "left", "right");
    const out = try diff.formatDiff(alloc, DiffConfig{ colored: false });
    defer alloc.free(out);
    expect(std.mem.indexOf(u8, out, "Invisible differences") != null).toBe(true);
});

test("similar-asserts: printObject and formatSerdeDebug", () => {
    const alloc = std.testing.allocator;
    const s_def = (try printObject([]const u8, alloc, "Hello", .Default)).?;
    defer alloc.free(s_def);
    expect(std.mem.eql(u8, s_def, "Hello")).toBe(true);

    const s_exp = try printObject([]const u8, alloc, "Hello", .Expanded);
    expect(s_exp == null).toBe(true);

    const p1 = Point{ x: 1, y: 2 };
    const p2 = Point{ x: 1, y: 9 };
    const dbg = try formatSerdeDebug(Point, alloc, p1, false);
    defer alloc.free(dbg);
    expect(std.mem.indexOf(u8, dbg, "x: 1, y: 2") != null).toBe(true);

    const eq_ok = try checkEq(Point, alloc, p1, p1, DiffConfig{ colored: false });
    expect(eq_ok == null).toBe(true);

    const serde_msg = (try checkSerdeEq(Point, alloc, "expected", p1, "actual", p2, "point mismatch", DiffConfig{ colored: false })).?;
    defer alloc.free(serde_msg);
    expect(std.mem.indexOf(u8, serde_msg, "point mismatch") != null).toBe(true);
    expect(std.mem.indexOf(u8, serde_msg, "-    y: 2,") != null).toBe(true);
    expect(std.mem.indexOf(u8, serde_msg, "+    y: 9,") != null).toBe(true);

    const str_msg = (try checkStrEq(alloc, "left", "foo\n", "right", "bar\n", "", DiffConfig{ colored: false })).?;
    defer alloc.free(str_msg);
    expect(std.mem.indexOf(u8, str_msg, "-foo") != null).toBe(true);
    expect(std.mem.indexOf(u8, str_msg, "+bar") != null).toBe(true);
});
