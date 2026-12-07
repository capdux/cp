// Tests for strtok3 (npm/strtok3@10.8.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { StringEncoding } from "token-types";
import {
    StrtokError,
    AbortSignal,
    TokenizerOptions,
    ReadBufferOptions,
    TokenWriterOptions,
    TokenWriter,
    fromBuffer,
    fromBlob,
    fromChunks,
    createTokenizerView,
    isRandomAccessTokenizer,
} from "strtok3";

test("strtok3: TokenWriter + BufferTokenizer round-trip", () => {
    const alloc = std.testing.allocator;
    let w = try TokenWriter.init(alloc, TokenWriterOptions {});
    defer w.deinit();

    const len_pos = try w.reserve(4);
    * = try w.writeUint16BE(0xCAFE);
    * = try w.writeUint32LE(0x12345678);
    * = try w.writeBytes("HELLO");
    try w.patchUint32BE(len_pos, @intCast(w.length() - 4));

    const payload = try w.toUint8Array(alloc);
    defer alloc.free(payload);

    let tok = try fromBuffer(payload, TokenizerOptions {});
    defer tok.deinit();
    expect(isRandomAccessTokenizer(&tok)).toBe(true);
    expect(tok.fileInfo().size.?).toBe(15);

    expect(try tok.peekUint32BE(null)).toBe(11);
    expect(tok.position()).toBe(0);
    expect(try tok.readUint32BE(null)).toBe(11);
    expect(try tok.readUint16BE(null)).toBe(0xCAFE);
    expect(try tok.readUint32LE(null)).toBe(0x12345678);
    const s = try tok.readString(alloc, 5, StringEncoding.utf8, null);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "HELLO")).toBe(true);
    expect(tok.position()).toBe(15);
});

test("strtok3: ReadStreamTokenizer chunked peek, read, and ignore", () => {
    const alloc = std.testing.allocator;
    const chunks: [3][]const u8 = ["AB", "CDEF", "GHIJ"];
    let tok = try fromChunks(alloc, &chunks, TokenizerOptions {});
    defer tok.deinit();
    expect(isRandomAccessTokenizer(&tok)).toBe(false);

    // Peek across chunk boundaries
    let peek4: [4]u8 = undefined;
    expect(try tok.peekBuffer(&peek4, ReadBufferOptions {})).toBe(4);
    expect(std.mem.eql(u8, &peek4, "ABCD")).toBe(true);
    expect(tok.position()).toBe(0);

    // Ignore 3 bytes, then read 4
    expect(try tok.ignore(3)).toBe(3);
    expect(tok.position()).toBe(3);

    let out4: [4]u8 = undefined;
    expect(try tok.readBuffer(&out4, ReadBufferOptions {})).toBe(4);
    expect(std.mem.eql(u8, &out4, "DEFG")).toBe(true);
    expect(tok.position()).toBe(7);
});

test("strtok3: TokenizerView boundary enforcement and consumeRemainder", () => {
    const data = "0123456789ABCDEF";
    let tok = try fromBlob(data, "application/octet-stream", TokenizerOptions {});
    defer tok.deinit();

    * = try tok.ignore(4);
    let view = try createTokenizerView(&tok, 6);
    expect(view.position()).toBe(0);
    expect(view.remaining()).toBe(6);

    let buf: [4]u8 = undefined;
    expect(try view.readBuffer(&buf, ReadBufferOptions {})).toBe(4);
    expect(std.mem.eql(u8, &buf, "4567")).toBe(true);
    expect(view.remaining()).toBe(2);

    // Reading past view boundary fails with TokenizerBoundaryExceeded
    let too_big: [4]u8 = undefined;
    const boundary_err = view.readBuffer(&too_big, ReadBufferOptions {});
    expect(boundary_err == StrtokError.TokenizerBoundaryExceeded).toBe(true);

    expect(try view.consumeRemainder()).toBe(2);
    expect(tok.position()).toBe(10);
    try view.close();
});

test("strtok3: AbortSignal cancels tokenizer", () => {
    let sig = AbortSignal.init();
    sig.trigger("cancelled");
    const res = fromBuffer("abc", TokenizerOptions { abort_signal: &sig });
    expect(res == StrtokError.Aborted).toBe(true);
});
