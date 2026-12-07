// Tests for concat-stream (npm/concat-stream@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Encoding,
    Chunk,
    ConcatOptions,
    ConcatStream,
    parseEncoding,
} from "concat-stream";

test("concat-stream: parseEncoding aliases", () => {
    expect(parseEncoding(null) == Encoding.auto).toBe(true);
    expect(parseEncoding("u8") == Encoding.uint8array).toBe(true);
    expect(parseEncoding("Uint8") == Encoding.uint8array).toBe(true);
    expect(parseEncoding("uint8array") == Encoding.uint8array).toBe(true);
    expect(parseEncoding("STRING") == Encoding.string_enc).toBe(true);
    expect(parseEncoding("buffer") == Encoding.buffer).toBe(true);
    expect(parseEncoding("array") == Encoding.array).toBe(true);
    expect(parseEncoding("object") == Encoding.object).toBe(true);
});

test("concat-stream: string and buffer concatenation with inference", () => {
    const alloc = std.testing.allocator;
    let cs = ConcatStream.init(alloc, ConcatOptions {});
    defer cs.deinit();

    try cs.writeString("hello ");
    try cs.writeString("world");
    try cs.writeString("!");

    const out = try cs.getBodyBytes(alloc);
    defer alloc.free(out);
    expect(cs.encoding == Encoding.string_enc).toBe(true);
    expect(cs.finished).toBe(true);
    expect(std.mem.eql(u8, out, "hello world!")).toBe(true);
});

test("concat-stream: uint8array and empty stream", () => {
    const alloc = std.testing.allocator;
    let cs = ConcatStream.init(alloc, ConcatOptions { encoding: "u8" });
    defer cs.deinit();

    const b1: [2]u8 = [1, 2];
    const b2: [3]u8 = [3, 4, 5];
    try cs.writeUint8(&b1);
    try cs.writeUint8(&b2);
    const out = try cs.getBodyBytes(alloc);
    defer alloc.free(out);
    expect(out.len == 5).toBe(true);
    expect(out[0] == 1 && out[4] == 5).toBe(true);

    let empty = ConcatStream.init(alloc, ConcatOptions {});
    defer empty.deinit();
    const empty_out = try empty.getBodyBytes(alloc);
    defer alloc.free(empty_out);
    expect(empty_out.len == 0).toBe(true);
});

test("concat-stream: array concatenation", () => {
    const alloc = std.testing.allocator;
    let cs = ConcatStream.init(alloc, ConcatOptions {});
    defer cs.deinit();

    const a1: [2][]const u8 = ["a", "b"];
    const a2: [1][]const u8 = ["c"];
    try cs.writeArray(&a1);
    try cs.writeArray(&a2);
    const out = try cs.getBodyArray(alloc);
    defer alloc.free(out);
    expect(cs.encoding == Encoding.array).toBe(true);
    expect(out.len == 3).toBe(true);
    expect(std.mem.eql(u8, out[0], "a")).toBe(true);
    expect(std.mem.eql(u8, out[2], "c")).toBe(true);
});
