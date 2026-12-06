// Unit tests for packages/string-argv (1:1 port of npm string-argv@0.4.0)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    parseArgsStringToArgv,
    stringArgv,
    parseArgsStringToArgvWithEscapes,
} from "../../packages/string-argv/src/index.cp";

test("1. string-argv — basic flags, quotes, nested quotes, env & file", () => {
    const alloc = std.heap.page_allocator;
    let res = parseArgsStringToArgv(
        alloc,
        "-testing test -valid=true --quotes \"test quotes\" \"nested 'quotes'\" --key=\"some value\" --title=\"Peter's Friends\"",
        "node",
        "testing.js",
    )?;
    defer res.deinit();

    expect(res.len()).toEqual(10);
    expect(std.mem.eql(u8, res.get(0) ?? "", "node")).toBe(true);
    expect(std.mem.eql(u8, res.get(1) ?? "", "testing.js")).toBe(true);
    expect(std.mem.eql(u8, res.get(2) ?? "", "-testing")).toBe(true);
    expect(std.mem.eql(u8, res.get(3) ?? "", "test")).toBe(true);
    expect(std.mem.eql(u8, res.get(4) ?? "", "-valid=true")).toBe(true);
    expect(std.mem.eql(u8, res.get(5) ?? "", "--quotes")).toBe(true);
    expect(std.mem.eql(u8, res.get(6) ?? "", "test quotes")).toBe(true);
    expect(std.mem.eql(u8, res.get(7) ?? "", "nested 'quotes'")).toBe(true);
    expect(std.mem.eql(u8, res.get(8) ?? "", "--key=some value")).toBe(true);
    expect(std.mem.eql(u8, res.get(9) ?? "", "--title=Peter's Friends")).toBe(true);
});

test("2. string-argv — bash-compatible adjacent quote concatenation & empty quotes", () => {
    const alloc = std.heap.page_allocator;

    let r1 = stringArgv(alloc, "--foo=\"bar\"'baz' a\" b\" \"a\"b")?;
    defer r1.deinit();
    expect(r1.len()).toEqual(3);
    expect(std.mem.eql(u8, r1.get(0) ?? "", "--foo=barbaz")).toBe(true);
    expect(std.mem.eql(u8, r1.get(1) ?? "", "a b")).toBe(true);
    expect(std.mem.eql(u8, r1.get(2) ?? "", "ab")).toBe(true);

    let r2 = stringArgv(alloc, "jake run:silent[\"echo 1\"][\"echo 2\"] --trace")?;
    defer r2.deinit();
    expect(r2.len()).toEqual(3);
    expect(std.mem.eql(u8, r2.get(0) ?? "", "jake")).toBe(true);
    expect(std.mem.eql(u8, r2.get(1) ?? "", "run:silent[echo 1][echo 2]")).toBe(true);
    expect(std.mem.eql(u8, r2.get(2) ?? "", "--trace")).toBe(true);

    // Empty quotes produce empty string tokens
    let r3 = stringArgv(alloc, "\"\" '' --end")?;
    defer r3.deinit();
    expect(r3.len()).toEqual(3);
    expect(std.mem.eql(u8, r3.get(0) ?? "", "")).toBe(true);
    expect(std.mem.eql(u8, r3.get(1) ?? "", "")).toBe(true);
    expect(std.mem.eql(u8, r3.get(2) ?? "", "--end")).toBe(true);
});

test("3. string-argv — opposite quotes, whitespace variants, empty input & unclosed quotes", () => {
    const alloc = std.heap.page_allocator;

    let r_empty = stringArgv(alloc, "   \t\r\n  ")?;
    defer r_empty.deinit();
    expect(r_empty.len()).toEqual(0);

    let r_opp = stringArgv(alloc, "--name='Phil \"The Power\" Taylor'")?;
    defer r_opp.deinit();
    expect(r_opp.len()).toEqual(1);
    expect(std.mem.eql(u8, r_opp.get(0) ?? "", "--name=Phil \"The Power\" Taylor")).toBe(true);

    // Unclosed quote consumes the rest of the input
    let r_unclosed = stringArgv(alloc, "cmd \"hello world")?;
    defer r_unclosed.deinit();
    expect(r_unclosed.len()).toEqual(2);
    expect(std.mem.eql(u8, r_unclosed.get(1) ?? "", "hello world")).toBe(true);
});

test("4. string-argv — backslash escapes in parseArgsStringToArgvWithEscapes", () => {
    const alloc = std.heap.page_allocator;

    let r = parseArgsStringToArgvWithEscapes(alloc, "foo\\ bar \"a\\\"b\" 'c\\d'", null, null)?;
    defer r.deinit();
    expect(r.len()).toEqual(3);
    expect(std.mem.eql(u8, r.get(0) ?? "", "foo bar")).toBe(true);
    expect(std.mem.eql(u8, r.get(1) ?? "", "a\"b")).toBe(true);
    expect(std.mem.eql(u8, r.get(2) ?? "", "c\\d")).toBe(true);
});
