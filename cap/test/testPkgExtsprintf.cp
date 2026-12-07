// Tests for extsprintf (npm/extsprintf@1.4.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    FormatArg,
    ExceptionInfo,
    sprintf,
    sprintfWithError,
    fprintf,
    doPad,
    dumpException,
} from "extsprintf";

test("extsprintf: basic %s, %d, %f, %x, %% formatting", () => {
    const alloc = std.testing.allocator;

    const a1: [1]FormatArg = [FormatArg { .str = "world" }];
    const s1 = try sprintf(alloc, "hello %s\n", &a1);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "hello world\n")).toBe(true);

    const s2 = try sprintf(alloc, "hello %10s\n", &a1);
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "hello      world\n")).toBe(true);

    const s3 = try sprintf(alloc, "hello %-10sagain\n", &a1);
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "hello world     again\n")).toBe(true);

    const a4: [3]FormatArg = [
        FormatArg { .int = 17 },
        FormatArg { .int = 17 },
        FormatArg { .float = 17.3 },
    ];
    const s4 = try sprintf(alloc, "%04d %+d %d", &a4);
    defer alloc.free(s4);
    expect(std.mem.eql(u8, s4, "0017 +17 17")).toBe(true);

    const a5: [2]FormatArg = [
        FormatArg { .uint = 0xfeedface },
        FormatArg { .float = 3.2 },
    ];
    const s5 = try sprintf(alloc, "0x%08x %% %5f", &a5);
    defer alloc.free(s5);
    expect(std.mem.eql(u8, s5, "0xfeedface %   3.2")).toBe(true);
});

test("extsprintf: %j, %r exception chain, and fprintf", () => {
    const alloc = std.testing.allocator;

    const root_ex = ExceptionInfo { name: "Error", stack: "Error: disk full" };
    const top_ex = ExceptionInfo {
        name: "VError",
        stack: "VError: write failed",
        cause: &root_ex,
    };

    const a_ex: [1]FormatArg = [FormatArg { .exception = &top_ex }];
    const dumped = try sprintf(alloc, "%r", &a_ex);
    defer alloc.free(dumped);
    expect(std.mem.indexOf(u8, dumped, "EXCEPTION: VError: VError: write failed") != null).toBe(true);
    expect(std.mem.indexOf(u8, dumped, "Caused by: EXCEPTION: Error: Error: disk full") != null).toBe(true);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    defer out.deinit(alloc);
    const a_j: [1]FormatArg = [FormatArg { .str = "abc" }];
    try fprintf(alloc, &out, "val=%j", &a_j);
    expect(std.mem.eql(u8, out.items, "val='abc'")).toBe(true);

    const padded = try doPad(alloc, '0', 5, false, "42");
    defer alloc.free(padded);
    expect(std.mem.eql(u8, padded, "00042")).toBe(true);
});

test("extsprintf: error cases", () => {
    const alloc = std.testing.allocator;
    let err_msg: ([]u8)? = null;

    const empty_args: [0]FormatArg = [];
    const res1 = sprintfWithError(alloc, "%s", &empty_args, &err_msg);
    expect(res1 == error.TooFewArguments).toBe(true);
    if (m := err_msg) {
        expect(std.mem.indexOf(u8, m, "too few arguments") != null).toBe(true);
        alloc.free(m);
        err_msg = null;
    }

    const a_null: [1]FormatArg = [FormatArg { .null_val = {} }];
    const res2 = sprintf(alloc, "%s", &a_null);
    expect(res2 == error.NullOrUndefinedString).toBe(true);

    const a_flt: [1]FormatArg = [FormatArg { .float = 1.5 }];
    const res3 = sprintf(alloc, "%.2f", &a_flt);
    expect(res3 == error.UnsupportedPrecision).toBe(true);
});
