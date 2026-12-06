// Tests for text-table (npm text-table@0.2.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    dotindex,
    table,
} from "../../packages/text-table/src/index.cp";

test("1. text-table — default left-aligned table (upstream test/table.js)", () => {
    const alloc = std.testing.allocator;
    const r0: [2]string = ["master", "0123456789abcdef"];
    const r1: [2]string = ["staging", "fedcba9876543210"];
    const rows: [2][]const string = [&r0, &r1];

    const out = try table(alloc, &rows, Options {});
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "master   0123456789abcdef\nstaging  fedcba9876543210")).toBe(true);
});

test("2. text-table — left and right alignment (upstream test/align.js)", () => {
    const alloc = std.testing.allocator;
    const r0: [2]string = ["beep", "1024"];
    const r1: [2]string = ["boop", "33450"];
    const r2: [2]string = ["foo", "1006"];
    const r3: [2]string = ["bar", "45"];
    const rows: [4][]const string = [&r0, &r1, &r2, &r3];

    const out = try table(alloc, &rows, Options { align: "lr" });
    defer alloc.free(out);
    const expected =
        "beep   1024\n" ++
        "boop  33450\n" ++
        "foo    1006\n" ++
        "bar      45";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("3. text-table — center alignment (upstream test/center.js)", () => {
    const alloc = std.testing.allocator;
    const r0: [3]string = ["beep", "1024", "xyz"];
    const r1: [3]string = ["boop", "3388450", "tuv"];
    const r2: [3]string = ["foo", "10106", "qrstuv"];
    const r3: [3]string = ["bar", "45", "lmno"];
    const rows: [4][]const string = [&r0, &r1, &r2, &r3];

    const out = try table(alloc, &rows, Options { align: "lcl" });
    defer alloc.free(out);
    const expected =
        "beep    1024   xyz\n" ++
        "boop  3388450  tuv\n" ++
        "foo    10106   qrstuv\n" ++
        "bar      45    lmno";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("4. text-table — decimal dot alignment & double-dot alignment (upstream test/dotalign.js & test/doubledot.js)", () => {
    const alloc = std.testing.allocator;
    expect(dotindex("1024")).toBe(@as(usize, 4));
    expect(dotindex("334.212")).toBe(@as(usize, 4));
    expect(dotindex("11.22.33")).toBe(@as(usize, 6));

    const r0: [2]string = ["beep", "1024"];
    const r1: [2]string = ["boop", "334.212"];
    const r2: [2]string = ["foo", "1006"];
    const r3: [2]string = ["bar", "45.6"];
    const r4: [2]string = ["baz", "123."];
    const rows: [5][]const string = [&r0, &r1, &r2, &r3, &r4];

    const out = try table(alloc, &rows, Options { align: "l." });
    defer alloc.free(out);
    const expected =
        "beep  1024\n" ++
        "boop   334.212\n" ++
        "foo   1006\n" ++
        "bar     45.6\n" ++
        "baz    123.";
    expect(std.mem.eql(u8, out, expected)).toBe(true);

    // Double-dot alignment (aligns on last dot)
    const d0: [1]string = ["0.1.2"];
    const d1: [1]string = ["11.22.33"];
    const d2: [1]string = ["5.6.7"];
    const d3: [1]string = ["1.22222"];
    const d4: [1]string = ["12345."];
    const d5: [1]string = ["5555."];
    const d6: [1]string = ["123"];
    const drows: [7][]const string = [&d0, &d1, &d2, &d3, &d4, &d5, &d6];

    const dout = try table(alloc, &drows, Options { align: "." });
    defer alloc.free(dout);
    const dexpected =
        "  0.1.2\n" ++
        "11.22.33\n" ++
        "  5.6.7\n" ++
        "    1.22222\n" ++
        "12345.\n" ++
        " 5555.\n" ++
        "  123";
    expect(std.mem.eql(u8, dout, dexpected)).toBe(true);
});

fn customHalfLen(s: string): usize {
    return s.len;
}

test("5. text-table — custom hsep and custom stringLength callback", () => {
    const alloc = std.testing.allocator;
    const r0: [2]string = ["a", "1"];
    const r1: [2]string = ["bb", "22"];
    const rows: [2][]const string = [&r0, &r1];

    const out = try table(alloc, &rows, Options {
        hsep: " | ",
        align: "lr",
        stringLength: customHalfLen,
    });
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "a  |  1\nbb | 22")).toBe(true);
});
