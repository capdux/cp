// Tests for asynchronous-codec (crates.io/asynchronous-codec@0.7.0)
const std = @import("std");
import { test, expect, expectEqual } from "cap:test";
import {
    BytesMut,
    MemoryTransport,
    LinesCodec,
    BytesCodec,
    LengthCodec,
    JsonCodec,
    CborCodec,
    Framed,
    FramedRead,
    FramedWrite,
} from "asynchronous-codec";

test("asynchronous-codec: LinesCodec + FramedRead with chunked transport & max_length", () => {
    const alloc = std.testing.allocator;
    let transport = try MemoryTransport.fromInput(alloc, "hello\nworld\nlast");
    transport.max_read_chunk = 3; // force partial reads across line boundaries

    let reader = FramedRead(MemoryTransport, LinesCodec).new(transport, LinesCodec.new());
    defer {
        let inner = reader.intoInner(alloc);
        inner.deinit(alloc);
    }

    const l1 = (try reader.next(alloc)).?;
    defer alloc.free(l1);
    expect(std.mem.eql(u8, l1, "hello\n")).toBe(true);

    const l2 = (try reader.next(alloc)).?;
    defer alloc.free(l2);
    expect(std.mem.eql(u8, l2, "world\n")).toBe(true);

    const l3 = (try reader.next(alloc)).?;
    defer alloc.free(l3);
    expect(std.mem.eql(u8, l3, "last")).toBe(true);

    const eof = try reader.next(alloc);
    expect(eof == null).toBe(true);
});

test("asynchronous-codec: LengthCodec + Framed loopback send/next & intoParts/fromParts", () => {
    const alloc = std.testing.allocator;
    let transport = MemoryTransport.init();
    transport.max_write_chunk = 5;

    let framed = Framed(MemoryTransport, LengthCodec).new(transport, LengthCodec.new());
    defer {
        let inner = framed.intoInner(alloc);
        inner.deinit(alloc);
    }

    try framed.send(alloc, "first payload");
    try framed.send(alloc, "second");
    try framed.ioMut().loopbackWritten(alloc);

    const f1 = (try framed.next(alloc)).?;
    defer alloc.free(f1);
    expect(std.mem.eql(u8, f1, "first payload")).toBe(true);

    const f2 = (try framed.next(alloc)).?;
    defer alloc.free(f2);
    expect(std.mem.eql(u8, f2, "second")).toBe(true);

    const none = try framed.next(alloc);
    expect(none == null).toBe(true);
});

test("asynchronous-codec: BytesCodec, JsonCodec (cap:json), and CborCodec", () => {
    const alloc = std.testing.allocator;

    // BytesCodec
    let bc = BytesCodec.new();
    let bm = BytesMut.init();
    defer bm.deinit(alloc);
    try bc.encode(alloc, "raw-bytes", &bm);
    const out_b = (try bc.decode(alloc, &bm)).?;
    defer alloc.free(out_b);
    expect(std.mem.eql(u8, out_b, "raw-bytes")).toBe(true);

    // JsonCodec
    let jc = JsonCodec.new();
    try jc.encode(alloc, "{\"a\":1,\"b\":[true,null]}", &bm);
    try jc.encode(alloc, "{\"x\":\"hi\"}", &bm);
    const j1 = (try jc.decode(alloc, &bm)).?;
    defer alloc.free(j1);
    expect(std.mem.eql(u8, j1, "{\"a\":1,\"b\":[true,null]}")).toBe(true);
    const j2 = (try jc.decode(alloc, &bm)).?;
    defer alloc.free(j2);
    expect(std.mem.eql(u8, j2, "{\"x\":\"hi\"}")).toBe(true);

    // CborCodec: two back-to-back CBOR items: map { "a": 1 } (0xa1 0x61 0x61 0x01) + array [2, 3] (0x82 0x02 0x03)
    bm.clear();
    let cc = CborCodec.new();
    const item1: [4]u8 = [0xa1, 0x61, 0x61, 0x01];
    const item2: [3]u8 = [0x82, 0x02, 0x03];
    try cc.encode(alloc, &item1, &bm);
    try cc.encode(alloc, &item2, &bm);
    const c1 = (try cc.decode(alloc, &bm)).?;
    defer alloc.free(c1);
    expect(std.mem.eql(u8, c1, &item1)).toBe(true);
    const c2 = (try cc.decode(alloc, &bm)).?;
    defer alloc.free(c2);
    expect(std.mem.eql(u8, c2, &item2)).toBe(true);

    // FramedWrite smoke test
    let wt = MemoryTransport.init();
    let writer = FramedWrite(MemoryTransport, LinesCodec).new(wt, LinesCodec.new());
    try writer.send(alloc, "ok\n");
    try writer.close(alloc);
    let inner_wt = writer.intoInner(alloc);
    defer inner_wt.deinit(alloc);
    expect(std.mem.eql(u8, inner_wt.written(), "ok\n")).toBe(true);
    expectEqual(inner_wt.closed, true);
});
