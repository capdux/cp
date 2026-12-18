// Tests for expect-test (crates.io/expect-test@1.5.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Expect,
    ExpectFile,
    Position,
    ExpectError,
    ByteRange,
    Patchwork,
    trimIndent,
    unindent,
    indentText,
    formatPatch,
    formatDiff,
    litKindForPatch,
    findStrLitLen,
    locateEnd,
    StrLitTag,
} from "expect-test";

test("expect-test: Expect assertEq, assertDebugEq, and trimIndent", () => {
    const alloc = std.testing.allocator;

    const e1 = Expect.new("5");
    try e1.assertEq(alloc, "5");

    const e_multi = Expect.new("\n    line 1\n        line 2\n    line 3\n");
    const trimmed = try e_multi.trimmed(alloc);
    defer alloc.free(trimmed);
    expect(std.mem.eql(u8, trimmed, "line 1\n    line 2\nline 3\n")).toBe(true);
    try e_multi.assertEq(alloc, "line 1\n    line 2\nline 3\n");

    const un = try unindent(alloc, "\n    alpha\n    beta\n");
    defer alloc.free(un);
    expect(std.mem.eql(u8, un, "alpha\nbeta\n")).toBe(true);

    const ind = try indentText(alloc, "alpha\n\nbeta\n", 4);
    defer alloc.free(ind);
    expect(std.mem.eql(u8, ind, "    alpha\n\n    beta\n")).toBe(true);

    const e_dbg = Expect.new("42\n");
    try e_dbg.assertDebugEq(alloc, i32(42));
});

test("expect-test: checkEq mismatch report and dissimilar diff", () => {
    const alloc = std.testing.allocator;

    const e = Expect.at("src/demo.cp", 10, 5, "hello world");
    let res = try e.checkEq(alloc, "hello cp");
    defer res.deinit(alloc);
    expect(res.matched).toBe(false);
    expect(std.mem.indexOf(u8, res.report, "src/demo.cp:10:5") != null).toBe(true);
    expect(std.mem.indexOf(u8, res.report, "hello world") != null).toBe(true);
    expect(std.mem.indexOf(u8, res.report, "hello cp") != null).toBe(true);

    const d = try formatDiff(alloc, "abc", "axc");
    defer alloc.free(d);
    expect(std.mem.indexOf(u8, d, "\x1b[4m\x1b[31mb\x1b[0m") != null).toBe(true);
    expect(std.mem.indexOf(u8, d, "\x1b[4m\x1b[32mx\x1b[0m") != null).toBe(true);
});

test("expect-test: formatPatch, locateEnd, Patchwork, and ExpectFile", () => {
    const alloc = std.testing.allocator;

    const k_norm = litKindForPatch("simple");
    expect(k_norm.tag == StrLitTag.Normal).toBe(true);

    const k_raw = litKindForPatch("has \"quote\" and \"#hash\"");
    expect(k_raw.tag == StrLitTag.Raw).toBe(true);
    expect(k_raw.hashes).toBe(usize(2));

    const p1 = try formatPatch(alloc, 4, "hello");
    defer alloc.free(p1);
    expect(std.mem.eql(u8, p1, "\"hello\"")).toBe(true);

    const p2 = try formatPatch(alloc, 4, "line1\nline2\n");
    defer alloc.free(p2);
    expect(std.mem.eql(u8, p2, "[r#\"\n        line1\n        line2\n    \"#]")).toBe(true);

    expect(findStrLitLen("\"hello\" rest").?).toBe(usize(7));
    expect(findStrLitLen("r#\"a\"b\"# rest").?).toBe(usize(8));
    expect(locateEnd("[r#\"hi\"#]]").?).toBe(usize(9));

    let pw = try Patchwork.new(alloc, "one two three");
    defer pw.deinit(alloc);
    try pw.patch(alloc, ByteRange { start: 8, end: 13 }, "THREE!");
    try pw.patch(alloc, ByteRange { start: 0, end: 3 }, "1");
    expect(std.mem.eql(u8, pw.asStr(), "1 two THREE!")).toBe(true);

    const tmp_path = "/tmp/top2000_b44c_expect_file_test.txt";
    const ef = ExpectFile.new(tmp_path);
    try ef.writeData("snapshot line 1\nsnapshot line 2\n");
    try ef.assertEq(alloc, "snapshot line 1\nsnapshot line 2\n");
    let threaded = std.Io.Threaded.init_single_threaded;
    const io = threaded.io();
    std.Io.Dir.deleteFile(.cwd(), io, tmp_path) catch {};
});
