// cap/test/testPkgStreamBuffers.cp — Tests for stream-buffers package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_INITIAL_SIZE,
    DEFAULT_INCREMENT_AMOUNT,
    DEFAULT_FREQUENCY,
    DEFAULT_CHUNK_SIZE,
    Encoding,
    ReadableStreamBufferOptions,
    ReadableStreamBuffer,
    WritableStreamBufferOptions,
    WritableStreamBuffer,
} from "stream-buffers";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("stream-buffers: constants match upstream defaults", () => {
    expect(DEFAULT_INITIAL_SIZE == 8192).toBe(true);
    expect(DEFAULT_INCREMENT_AMOUNT == 8192).toBe(true);
    expect(DEFAULT_FREQUENCY == 1).toBe(true);
    expect(DEFAULT_CHUNK_SIZE == 1024).toBe(true);
});

test("stream-buffers: ReadableStreamBuffer put, chunked read, growth, and stop", () => {
    const alloc = std.heap.page_allocator;
    let rsb = try ReadableStreamBuffer.init(alloc, ReadableStreamBufferOptions{
        .initialSize = 8,
        .incrementAmount = 8,
        .chunkSize = 5,
    });
    defer rsb.deinit();

    expect(rsb.size() == 0).toBe(true);
    expect(rsb.maxSize() == 8).toBe(true);

    try rsb.put("hello world!");
    expect(rsb.size() == 12).toBe(true);
    expect(rsb.maxSize() == 16).toBe(true);

    const c1 = (try rsb.readChunk()).?;
    defer alloc.free(c1);
    expect(strEq(c1, "hello")).toBe(true);
    expect(rsb.size() == 7).toBe(true);

    const c2 = (try rsb.readChunk()).?;
    defer alloc.free(c2);
    expect(strEq(c2, " worl")).toBe(true);

    try rsb.stop();
    expect(rsb.isStopped()).toBe(true);
    expect(rsb.isEnded()).toBe(false);

    const c3 = (try rsb.readChunk()).?;
    defer alloc.free(c3);
    expect(strEq(c3, "d!")).toBe(true);
    expect(rsb.isEnded()).toBe(true);

    const c4 = try rsb.readChunk();
    expect(c4 == null).toBe(true);
});

test("stream-buffers: WritableStreamBuffer write, getContents, getContentsAsString, growth", () => {
    const alloc = std.heap.page_allocator;
    let wsb = try WritableStreamBuffer.init(alloc, WritableStreamBufferOptions{
        .initialSize = 4,
        .incrementAmount = 4,
    });
    defer wsb.deinit();

    expect((try wsb.getContents(null)) == null).toBe(true);
    expect((try wsb.getContentsAsString(Encoding.Utf8, null)) == null).toBe(true);

    try wsb.write("abcdef");
    expect(wsb.size() == 6).toBe(true);
    expect(wsb.maxSize() == 8).toBe(true);

    const part = (try wsb.getContents(2)).?;
    defer alloc.free(part);
    expect(strEq(part, "ab")).toBe(true);
    expect(wsb.size() == 4).toBe(true);

    const hex_str = (try wsb.getContentsAsString(Encoding.Hex, 2)).?;
    defer alloc.free(hex_str);
    expect(strEq(hex_str, "6364")).toBe(true);
    expect(wsb.size() == 2).toBe(true);

    const rest = (try wsb.getContentsAsString(Encoding.Utf8, null)).?;
    defer alloc.free(rest);
    expect(strEq(rest, "ef")).toBe(true);
    expect(wsb.size() == 0).toBe(true);
});
