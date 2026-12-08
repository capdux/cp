// cap/test/testPkgPear.cp — Comprehensive unit tests for pear parser combinator package
import { test, expect } from "cap:test";
import {
    ParserInfo,
    Expected,
    ParseError,
    Extent,
    LineCol,
    StrCursor,
    ByteCursor,
    Span,
    Text,
    TextFile,
    TreeDebugger,
    PearOptions,
    PearStr,
    PearBytes,
    eat,
    eatIf,
    eatAny,
    eatSlice,
    peek,
    peekSlice,
    skipWhile,
    takeWhile,
    takeSomeWhile,
    takeUntilSlice,
    takeN,
    delimited,
    delimitedSome,
    enclosed,
    eof,
    eatByte,
    eatBytes,
    eofBytes,
    readU16Be,
    readU32Le,
    readLenPrefixedBytes16,
    parseEscapedString,
    parseLine,
    isAsciiAlpha,
    isAsciiDigit,
    isAsciiAlnum,
    isAsciiWhitespace,
    isAnyChar,
    ok,
    succeeds,
    optional,
    surrounded,
    series,
    trailingSeries,
    delimitedCollect,
    alt2,
    parseInt,
    parseIdent,
    parseU64,
    parseHexU64,
    parseBool,
    parseFloat,
    skipWhitespace,
    wsSurrounded,
} from "pear";

const std = @import("std");

test("pear: StrCursor, eat, eatSlice, peek, takeWhile, and backtracking", () => {
    let input = PearStr.from("hello, world! 123");
    expect(std.mem.eql(u8, try eatSlice(&input, "hello"), "hello")).toBe(true);
    expect(try eat(&input, ',')).toBe(@as(u21, ','));
    expect(skipWhitespace(&input)).toBe(@as(usize, 1));
    try peekSlice(&input, "world");
    const word = try takeSomeWhile(&input, isAsciiAlpha);
    expect(std.mem.eql(u8, word, "world")).toBe(true);
    expect(try eat(&input, '!')).toBe(@as(u21, '!'));
    * = skipWhitespace(&input);
    const num = try parseInt(&input);
    expect(num).toBe(@as(i64, 123));
    try eof(&input);

    // Test mark & rewind
    let inp2 = PearStr.from("abcdef");
    const m = inp2.mark(ParserInfo.init("test", false));
    expect(std.mem.eql(u8, try takeN(&inp2, 3), "abc")).toBe(true);
    inp2.rewindTo(m);
    expect(std.mem.eql(u8, inp2.remaining(), "abcdef")).toBe(true);
});

test("pear: delimited, enclosed (nested), takeUntilSlice, and escaped strings", () => {
    const alloc = std.testing.allocator;
    let inp1 = PearStr.from("[abc123]rest");
    const inner = try delimitedSome(&inp1, '[', isAsciiAlnum, ']');
    expect(std.mem.eql(u8, inner, "abc123")).toBe(true);
    expect(std.mem.eql(u8, inp1.remaining(), "rest")).toBe(true);

    let inp2 = PearStr.from("(a(b(c)d)e)tail");
    const nested = try enclosed(&inp2, '(', isAnyChar, ')');
    expect(std.mem.eql(u8, nested, "a(b(c)d)e")).toBe(true);
    expect(std.mem.eql(u8, inp2.remaining(), "tail")).toBe(true);

    let inp3 = PearStr.from("foo<!--comment-->bar");
    const before = takeUntilSlice(&inp3, "<!--");
    expect(std.mem.eql(u8, before, "foo")).toBe(true);

    let inp4 = PearStr.from("\"hi\\nthere\\t\\\"ok\\\"\"");
    const decoded = try parseEscapedString(alloc, &inp4);
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, "hi\nthere\t\"ok\"")).toBe(true);
});

test("pear: combinators (series, trailingSeries, delimitedCollect, optional, alt2, primitives)", () => {
    const alloc = std.testing.allocator;

    let inp = PearStr.from("[10, 20, -30,]");
    const nums = try delimitedCollect(i64, alloc, &inp, '[', parseWsInt, ',', ']');
    defer alloc.free(nums);
    expect(nums.len).toBe(@as(usize, 3));
    expect(nums[0]).toBe(@as(i64, 10));
    expect(nums[1]).toBe(@as(i64, 20));
    expect(nums[2]).toBe(@as(i64, -30));

    let inp2 = PearStr.from("0xFF true 3.25 foo_bar");
    expect(try parseHexU64(&inp2)).toBe(@as(u64, 255));
    * = skipWhitespace(&inp2);
    expect(try parseBool(&inp2)).toBe(true);
    * = skipWhitespace(&inp2);
    const f = try parseFloat(&inp2);
    expect(f > 3.24 and f < 3.26).toBe(true);
    * = skipWhitespace(&inp2);
    expect(std.mem.eql(u8, try parseIdent(&inp2), "foo_bar")).toBe(true);

    let inp3 = PearStr.from("42");
    expect(optional(string, &inp3, parseIdent) == null).toBe(true);
    expect(try parseU64(&inp3)).toBe(@as(u64, 42));
});

fn parseWsInt(input: *PearStr): !i64 {
    return wsSurrounded(i64, input, parseInt);
}

test("pear: TextFile spans, TreeDebugger trace, and PearBytes binary parsing", () => {
    const alloc = std.testing.allocator;
    let dbg = TreeDebugger.init(alloc);
    defer dbg.deinit();

    let inp = PearStr.fromWithOptions("alpha 99", PearOptions.withDebugger(&dbg));
    expect(std.mem.eql(u8, try parseIdent(&inp), "alpha")).toBe(true);
    * = skipWhitespace(&inp);
    expect(try parseInt(&inp)).toBe(@as(i64, 99));
    expect(dbg.nodeCount() >= 2).toBe(true);
    const tree = try dbg.formatTreeAlloc(alloc);
    defer alloc.free(tree);
    expect(tree.len > 0).toBe(true);

    // TextFile error formatting
    const tf = TextFile.init("demo.txt", "line1\nline2\n");
    let tfInp = PearStr.fromTextFile(tf);
    expect(std.mem.eql(u8, try parseLine(&tfInp), "line1")).toBe(true);
    const failed = eat(&tfInp, 'Z');
    expect(failed == error.UnexpectedToken).toBe(true);
    expect(tfInp.lastError.hasError).toBe(true);
    let ebuf: [256]u8 = undefined;
    const errText = tfInp.lastError.format(&ebuf);
    expect(std.mem.indexOf(u8, errText, "demo.txt:2:1") != null).toBe(true);

    // PearBytes binary parsing
    const bin: [11]u8 = [0xCA, 0xFE, 0x00, 0x03, 'a', 'b', 'c', 0x04, 0x03, 0x02, 0x01];
    let bInp = PearBytes.from(&bin);
    expect(try readU16Be(&bInp)).toBe(@as(u16, 0xCAFE));
    const payload = try readLenPrefixedBytes16(&bInp);
    expect(std.mem.eql(u8, payload, "abc")).toBe(true);
    expect(try readU32Le(&bInp)).toBe(@as(u32, 0x01020304));
    try eofBytes(&bInp);
});
