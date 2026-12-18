// cap/test/testPkgConstStr.cp — Comprehensive tests for const-str package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Ordering,
    equal,
    compare,
    eqIgnoreAsciiCase,
    stripPrefix,
    stripSuffix,
    trimAscii,
    find,
    rfind,
    isAscii,
    countChars,
    toCharArray,
    encodeUtf16,
    decodeUtf16,
    CaseStyle,
    convertCase,
    split,
    splitOnce,
    join as joinStr,
    squish,
    replace,
    repeat,
    concat,
    hexEncodeLower,
    hexDecode,
    hexDecodeIgnoreWhitespace,
    toCStr,
    base64Encode,
    base64Decode,
    parseBool,
    parseI32,
    parseU64,
    parseHexU32,
    intToStr,
    parseIpv4Addr,
    parseIpv6Addr,
    parseSocketAddr,
    FormatArg,
    formatArgs,
    quoteStr,
    isPrintable,
    sortedStrings,
    binarySearchStrings,
    isValidHeaderName,
    verifiedRegex,
    FixedStr,
    fixedConcat,
    fixedReplace,
    fixedSquish,
} from "const-str";

test("const-str: bytes, compare, strip, trim, split, replace, squish, and case conversion", () => {
    const alloc = std.heap.page_allocator;

    expect(equal("hello", "hello")).toBe(true);
    expect(compare("abc", "abd") == Ordering.Less).toBe(true);
    expect(eqIgnoreAsciiCase("Hello", "hELLo")).toBe(true);
    expect(equal(stripPrefix("prefix_val", "prefix_").?, "val")).toBe(true);
    expect(equal(stripSuffix("file.cp", ".cp").?, "file")).toBe(true);
    expect(equal(trimAscii("  \t hello \r\n"), "hello")).toBe(true);
    expect(find("banana", "na").? == 2).toBe(true);
    expect(rfind("banana", "na").? == 4).toBe(true);
    expect(isAscii("ASCII 123")).toBe(true);

    const snake = try convertCase(alloc, "HTTPServerConfig", CaseStyle.Snake);
    defer alloc.free(snake);
    expect(equal(snake, "http_server_config")).toBe(true);

    const kebab = try convertCase(alloc, "my_variable_name", CaseStyle.Kebab);
    defer alloc.free(kebab);
    expect(equal(kebab, "my-variable-name")).toBe(true);

    const pascal = try convertCase(alloc, "hello_world", CaseStyle.Pascal);
    defer alloc.free(pascal);
    expect(equal(pascal, "HelloWorld")).toBe(true);

    const parts = try split(alloc, "a,b,c", ",");
    defer alloc.free(parts);
    expect(parts.len == 3).toBe(true);
    const joined = try joinStr(alloc, parts, "-");
    defer alloc.free(joined);
    expect(equal(joined, "a-b-c")).toBe(true);

    const pair = splitOnce("key=value=extra", "=").?;
    expect(equal(pair.left, "key")).toBe(true);
    expect(equal(pair.right, "value=extra")).toBe(true);

    const sq = try squish(alloc, "  hello   \t\n  world  ");
    defer alloc.free(sq);
    expect(equal(sq, "hello world")).toBe(true);

    const rep = try replace(alloc, "foo bar foo", "foo", "baz");
    defer alloc.free(rep);
    expect(equal(rep, "baz bar baz")).toBe(true);

    const rpt = try repeat(alloc, "ab", 3);
    defer alloc.free(rpt);
    expect(equal(rpt, "ababab")).toBe(true);

    const cparts: [3][]const u8 = ["const", "-", "str"];
    const cat = try concat(alloc, &cparts);
    defer alloc.free(cat);
    expect(equal(cat, "const-str")).toBe(true);
});

test("const-str: UTF-8/UTF-16, hex, base64, parse, net IP/SocketAddr, fmt, printable, sorted, and FixedStr", () => {
    const alloc = std.heap.page_allocator;

    // UTF-8 & UTF-16 roundtrip with emoji (surrogate pair)
    const utf8_s = "Hi 🚀!";
    expect(countChars(utf8_s) == 5).toBe(true);
    const u16s = try encodeUtf16(alloc, utf8_s);
    defer alloc.free(u16s);
    const back = try decodeUtf16(alloc, u16s);
    defer alloc.free(back);
    expect(equal(back, utf8_s)).toBe(true);

    // Hex, CStr, Base64
    const hex_bytes = try hexDecodeIgnoreWhitespace(alloc, "de ad be ef");
    defer alloc.free(hex_bytes);
    const hex_str = try hexEncodeLower(alloc, hex_bytes);
    defer alloc.free(hex_str);
    expect(equal(hex_str, "deadbeef")).toBe(true);

    const cstr = try toCStr(alloc, "hello");
    defer alloc.free(cstr);
    expect(cstr.len == 5 and cstr[5] == 0).toBe(true);

    const b64 = try base64Encode(alloc, "hello world");
    defer alloc.free(b64);
    const b64_dec = try base64Decode(alloc, b64);
    defer alloc.free(b64_dec);
    expect(equal(b64_dec, "hello world")).toBe(true);

    // Parse & to_str
    expect((try parseBool("true")) == true).toBe(true);
    expect((try parseI32("-12345")) == -12345).toBe(true);
    expect((try parseU64("9876543210")) == 9876543210).toBe(true);
    expect((try parseHexU32("0xDEAD")) == 0xDEAD).toBe(true);
    const s_int = try intToStr(alloc, -42);
    defer alloc.free(s_int);
    expect(equal(s_int, "-42")).toBe(true);

    // Net IPv4/IPv6/SocketAddr
    const ip4 = try parseIpv4Addr("127.0.0.1");
    expect(ip4.isLoopback()).toBe(true);
    const ip6 = try parseIpv6Addr("2001:db8::1");
    const ip6_s = try ip6.format(alloc);
    defer alloc.free(ip6_s);
    expect(equal(ip6_s, "2001:db8::1")).toBe(true);
    const sa = try parseSocketAddr("[::1]:8080");
    expect(sa.port() == 8080).toBe(true);

    // Format engine & printable
    const args: [2]FormatArg = [
        FormatArg{ .Str = "cp" },
        FormatArg{ .Unsigned = 255 },
    ];
    const fmted = try formatArgs(alloc, "lang={}, hex={:#x}", &args);
    defer alloc.free(fmted);
    expect(equal(fmted, "lang=cp, hex=0xff")).toBe(true);

    const q = try quoteStr(alloc, "a\nb");
    defer alloc.free(q);
    expect(equal(q, "\"a\\nb\"")).toBe(true);
    expect(isPrintable('A')).toBe(true);
    expect(isPrintable(0x07)).toBe(false);

    // Sorted & HTTP/Regex validation
    const unsorted: [3][]const u8 = ["cherry", "apple", "banana"];
    const sorted = try sortedStrings(alloc, &unsorted);
    defer alloc.free(sorted);
    expect(equal(sorted[0], "apple")).toBe(true);
    expect(binarySearchStrings(sorted, "banana").? == 1).toBe(true);
    expect(isValidHeaderName("content-type")).toBe(true);
    * = try verifiedRegex("^[a-z0-9_]+$");

    // Zero-allocation FixedStr CTFE helpers
    const fc_parts: [2][]const u8 = ["hello ", "world"];
    const fc = try fixedConcat(32, &fc_parts);
    expect(fc.eqlSlice("hello world")).toBe(true);
    const fr = try fixedReplace(32, "a-b-c", "-", "_");
    expect(fr.eqlSlice("a_b_c")).toBe(true);
    const fs = try fixedSquish(32, "  x   y  ");
    expect(fs.eqlSlice("x y")).toBe(true);
});
