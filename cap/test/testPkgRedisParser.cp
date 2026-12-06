// Tests for redis-parser (npm redis-parser@3.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    JavascriptRedisParser,
    ParserOptions,
    RedisValue,
    ReplyError,
    ParserError,
    BufferPoolState,
} from "../../packages/redis-parser/src/index.cp";

test("1. redis-parser — simple strings, integers, and bulk strings", () => {
    const allocator = std.testing.allocator;
    let parser = JavascriptRedisParser.init(allocator, ParserOptions{});
    defer parser.deinit();

    try parser.execute("+OK\r\n:42\r\n:-123\r\n$5\r\nhello\r\n$-1\r\n");

    expect(parser.replies.items.len).toBe(5);
    expect(std.mem.eql(u8, parser.replies.items[0].asString() ?? "", "OK")).toBe(true);
    expect(parser.replies.items[1].asInt() ?? 0).toBe(42);
    expect(parser.replies.items[2].asInt() ?? 0).toBe(-123);
    expect(std.mem.eql(u8, parser.replies.items[3].asString() ?? "", "hello")).toBe(true);
    expect(parser.replies.items[4].isNull()).toBe(true);
});

test("2. redis-parser — stringNumbers and returnBuffers options", () => {
    const allocator = std.testing.allocator;
    let parser = JavascriptRedisParser.init(allocator, ParserOptions{
        stringNumbers: true,
        returnBuffers: true,
    });
    defer parser.deinit();

    try parser.execute(":9007199254740993\r\n:-999999999999999999\r\n+PONG\r\n$3\r\nabc\r\n");

    expect(parser.replies.items.len).toBe(4);
    expect(std.mem.eql(u8, parser.replies.items[0].asString() ?? "", "9007199254740993")).toBe(true);
    expect(std.mem.eql(u8, parser.replies.items[1].asString() ?? "", "-999999999999999999")).toBe(true);
    expect(std.mem.eql(u8, parser.replies.items[2].asBytes() ?? "", "PONG")).toBe(true);
    expect(std.mem.eql(u8, parser.replies.items[3].asBytes() ?? "", "abc")).toBe(true);
});

test("3. redis-parser — arrays, null arrays, and nested arrays", () => {
    const allocator = std.testing.allocator;
    let parser = JavascriptRedisParser.init(allocator, ParserOptions{});
    defer parser.deinit();

    try parser.execute("*3\r\n$3\r\nfoo\r\n:7\r\n*2\r\n+bar\r\n$-1\r\n*-1\r\n");

    expect(parser.replies.items.len).toBe(2);
    const outer = parser.replies.items[0].asArray() ?? return;
    expect(outer.len).toBe(3);
    expect(std.mem.eql(u8, outer[0].asString() ?? "", "foo")).toBe(true);
    expect(outer[1].asInt() ?? 0).toBe(7);

    const inner = outer[2].asArray() ?? return;
    expect(inner.len).toBe(2);
    expect(std.mem.eql(u8, inner[0].asString() ?? "", "bar")).toBe(true);
    expect(inner[1].isNull()).toBe(true);

    expect(parser.replies.items[1].isNull()).toBe(true);
});

test("4. redis-parser — incremental chunked bulk strings and chunked arrays", () => {
    const allocator = std.testing.allocator;
    let parser = JavascriptRedisParser.init(allocator, ParserOptions{});
    defer parser.deinit();

    // Multi-chunk bulk string spanning 4 chunks
    try parser.execute("$12\r\nhel");
    expect(parser.replies.items.len).toBe(0);
    try parser.execute("lo ");
    expect(parser.replies.items.len).toBe(0);
    try parser.execute("wor");
    expect(parser.replies.items.len).toBe(0);
    try parser.execute("ld!\r\n");
    expect(parser.replies.items.len).toBe(1);
    expect(std.mem.eql(u8, parser.replies.items[0].asString() ?? "", "hello world!")).toBe(true);

    // Chunked array across multiple execute calls
    try parser.execute("*2\r\n$4\r\npa");
    try parser.execute("rt1\r\n$5\r\npart");
    try parser.execute("2\r\n");
    expect(parser.replies.items.len).toBe(2);
    const arr = parser.replies.items[1].asArray() ?? return;
    expect(arr.len).toBe(2);
    expect(std.mem.eql(u8, arr[0].asString() ?? "", "part1")).toBe(true);
    expect(std.mem.eql(u8, arr[1].asString() ?? "", "part2")).toBe(true);
});

test("5. redis-parser — ReplyError and fatal ParserError handling", () => {
    const allocator = std.testing.allocator;
    let parser = JavascriptRedisParser.init(allocator, ParserOptions{});
    defer parser.deinit();

    try parser.execute("-ERR unknown command 'FOO'\r\n");
    expect(parser.replyErrors.items.len).toBe(1);
    expect(std.mem.eql(u8, parser.replyErrors.items[0].message, "ERR unknown command 'FOO'")).toBe(true);

    // Invalid RESP type byte triggers fatal ParserError
    try parser.execute("?invalid\r\n");
    expect(parser.fatalErrors.items.len).toBe(1);
    expect(std.mem.indexOf(u8, parser.fatalErrors.items[0].message, "Protocol error") != null).toBe(true);
});

test("6. redis-parser — reset, setters, and BufferPoolState heuristics", () => {
    const allocator = std.testing.allocator;
    let parser = JavascriptRedisParser.init(allocator, ParserOptions{});
    defer parser.deinit();

    try parser.execute("$10\r\npartial");
    parser.reset();
    parser.setStringNumbers(true);
    parser.setReturnBuffers(false);

    try parser.execute(":12345\r\n");
    expect(parser.replies.items.len).toBe(1);
    expect(std.mem.eql(u8, parser.replies.items[0].asString() ?? "", "12345")).toBe(true);

    let pool = BufferPoolState{};
    pool.resize(64 * 1024);
    expect(pool.capacity >= 64 * 1024).toBe(true);
    pool.decrease();
    expect(pool.capacity > 0).toBe(true);
});
