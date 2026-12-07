// cap/test/testPkgTouch.cp — Tests for touch package
const std = @import("std");
import { test, expect } from "cap:test";
import { stat, open, close, O_RDWR } from "cap:sys";
import { exists, remove } from "cap:fs";
import {
    TouchOptions,
    touch,
    touchSync,
    ftouchSync,
    parseTimeSpec,
    parseCliArgs,
} from "touch";

test("touch: create file, nocreate, explicit time, and ref", () => {
    const p1 = "/tmp/cp_test_touch_1.tmp";
    const p2 = "/tmp/cp_test_touch_2.tmp";
    const p_missing = "/tmp/cp_test_touch_missing.tmp";
    if (exists(p1)) remove(p1);
    if (exists(p2)) remove(p2);
    if (exists(p_missing)) remove(p_missing);
    defer {
        if (exists(p1)) remove(p1);
        if (exists(p2)) remove(p2);
        if (exists(p_missing)) remove(p_missing);
    }

    // nocreate on missing file succeeds without creating
    touch(p_missing, TouchOptions{ nocreate: true }) catch unreachable;
    expect(exists(p_missing)).toBe(false);

    // Create p1 with specific timestamp (2020-01-02T03:04:05Z = 1577934245000 ms)
    const ts1: i64 = 1577934245000;
    touchSync(p1, TouchOptions{ time: ts1 }) catch unreachable;
    expect(exists(p1)).toBe(true);
    const st1 = stat(p1) catch unreachable;
    expect(st1.atime == 1577934245).toBe(true);
    expect(st1.mtime == 1577934245).toBe(true);

    // Update only mtime on p1; atime should be preserved
    const ts2: i64 = 1600000000000;
    touch(p1, TouchOptions{ mtime: true, time: ts2 }) catch unreachable;
    const st1b = stat(p1) catch unreachable;
    expect(st1b.atime == 1577934245).toBe(true);
    expect(st1b.mtime == 1600000000).toBe(true);

    // Create p2 using ref = p1
    touch(p2, TouchOptions{ ref: p1 }) catch unreachable;
    const st2 = stat(p2) catch unreachable;
    expect(st2.atime == 1577934245).toBe(true);
    expect(st2.mtime == 1600000000).toBe(true);

    // ftouchSync on open FD
    const fd = open(p2, O_RDWR, 0o666) catch unreachable;
    defer close(fd);
    ftouchSync(fd, TouchOptions{ atime: true, time: 1700000000000 }) catch unreachable;
    const st2b = stat(p2) catch unreachable;
    expect(st2b.atime == 1700000000).toBe(true);
    expect(st2b.mtime == 1600000000).toBe(true);
});

test("touch: parseTimeSpec and parseCliArgs", () => {
    const alloc = std.testing.allocator;
    // 2020-01-02 03:04:05 UTC == 1577934245000
    const parsed = parseTimeSpec("202001020304.05") catch unreachable;
    expect(parsed == 1577934245000).toBe(true);

    const parsed2 = parseTimeSpec("2001020304") catch unreachable;
    expect(parsed2 == 1577934240000).toBe(true);

    const argv: [4][]const u8 = ["-ac", "-t202001020304.05", "--ref=foo.txt", "target.txt"];
    let res = parseCliArgs(alloc, argv[0..4]) catch unreachable;
    defer res.deinit(alloc);
    expect(res.options.atime).toBe(true);
    expect(res.options.nocreate).toBe(true);
    expect(res.options.time.? == 1577934245000).toBe(true);
    expect(std.mem.eql(u8, res.options.ref.?, "foo.txt")).toBe(true);
    expect(res.files.items.len == 1).toBe(true);
    expect(std.mem.eql(u8, res.files.items[0], "target.txt")).toBe(true);
});
