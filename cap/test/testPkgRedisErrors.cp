// Tests for redis-errors (npm redis-errors@1.2.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    RedisError,
    ParserError,
    ReplyError,
    AbortError,
    InterruptError,
    AnyRedisError,
    RedisErrorKind,
    RedisErrorSet,
    PARSER_STACK_TRACE_LIMIT,
} from "../../packages/redis-errors/src/index.cp";

test("1. redis-errors — RedisError base class & formatting", () => {
    let alloc = std.testing.allocator;
    let err = RedisError.init("connection lost");
    expect(std.mem.eql(u8, err.getName(), "RedisError")).toBe(true);
    expect(std.mem.eql(u8, err.message, "connection lost")).toBe(true);
    expect(err.isInstanceOf(.redis_error)).toBe(true);
    expect(err.isInstanceOf(.abort_error)).toBe(false);

    let s = try err.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "RedisError: connection lost")).toBe(true);
});

test("2. redis-errors — ParserError validation, fields & upcast", () => {
    let alloc = std.testing.allocator;
    let perr = try ParserError.init("Protocol error", "+OK\r\n", 3);
    expect(std.mem.eql(u8, perr.getName(), "ParserError")).toBe(true);
    expect(std.mem.eql(u8, perr.buffer, "+OK\r\n")).toBe(true);
    expect(perr.offset).toBe(3);
    expect(perr.stack_trace_limit).toBe(PARSER_STACK_TRACE_LIMIT);

    let base = perr.asRedisError();
    expect(base.isInstanceOf(.redis_error)).toBe(true);
    expect(base.isInstanceOf(.parser_error)).toBe(true);
    expect(std.mem.eql(u8, base.getName(), "ParserError")).toBe(true);

    let s = try perr.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "ParserError: Protocol error")).toBe(true);

    try std.testing.expectError(RedisErrorSet.InvalidBuffer, ParserError.init("bad", "", 0));
    try std.testing.expectError(RedisErrorSet.InvalidOffset, ParserError.init("bad", "+OK", -1));
});

test("3. redis-errors — ReplyError, AbortError & InterruptError hierarchy", () => {
    let alloc = std.testing.allocator;

    let rerr = ReplyError.init("ERR unknown command");
    expect(std.mem.eql(u8, rerr.getName(), "ReplyError")).toBe(true);
    expect(rerr.stack_trace_limit).toBe(2);
    expect(rerr.asRedisError().isInstanceOf(.reply_error)).toBe(true);
    expect(rerr.asRedisError().isInstanceOf(.redis_error)).toBe(true);

    let aerr = AbortError.init("Command aborted");
    expect(std.mem.eql(u8, aerr.getName(), "AbortError")).toBe(true);
    expect(aerr.asRedisError().isInstanceOf(.abort_error)).toBe(true);
    expect(aerr.asRedisError().isInstanceOf(.redis_error)).toBe(true);

    let ierr = InterruptError.init("Command interrupted");
    expect(std.mem.eql(u8, ierr.getName(), "InterruptError")).toBe(true);
    expect(ierr.asRedisError().isInstanceOf(.interrupt_error)).toBe(true);
    expect(ierr.asRedisError().isInstanceOf(.abort_error)).toBe(true);
    expect(ierr.asRedisError().isInstanceOf(.redis_error)).toBe(true);

    let any_i = AnyRedisError{ .interrupt = ierr };
    expect(any_i.isRedisError()).toBe(true);
    expect(any_i.isAbortError()).toBe(true);
    expect(any_i.isInterruptError()).toBe(true);
    expect(any_i.isParserError()).toBe(false);
    expect(std.mem.eql(u8, any_i.getName(), "InterruptError")).toBe(true);
    expect(std.mem.eql(u8, any_i.getMessage(), "Command interrupted")).toBe(true);

    let s = try any_i.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "InterruptError: Command interrupted")).toBe(true);
});
