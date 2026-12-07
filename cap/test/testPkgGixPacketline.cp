// Tests for gix-packetline (crates.io/gix-packetline@0.24.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    PacketLineRef,
    PacketLineError,
    Channel,
    BandRef,
    TextRef,
    decode,
    streaming,
    hexPrefix,
    u16ToHex,
    ByteWriter,
    SliceReader,
    SliceDecoder,
    StreamingPeekableIter,
    WithSidebands,
    SidebandCollector,
    flushToBuf,
    delimToBuf,
    responseEndToBuf,
    dataToBuf,
    textToBuf,
    bandToBuf,
    errorToBuf,
} from "gix-packetline";

test("gix-packetline: special packets, hex prefix, and streaming decode", () => {
    let buf: [64]u8 = undefined;
    expect(std.mem.eql(u8, try flushToBuf(&buf), "0000")).toBe(true);
    expect(std.mem.eql(u8, try delimToBuf(&buf), "0001")).toBe(true);
    expect(std.mem.eql(u8, try responseEndToBuf(&buf), "0002")).toBe(true);

    expect((try decode("0000")).isFlush()).toBe(true);
    expect((try decode("0001")).isDelimiter()).toBe(true);
    expect((try decode("0002")).isResponseEnd()).toBe(true);

    // Invalid lengths 0003 and 0004
    expect(hexPrefix("0003") == PacketLineError.InvalidLengthThree).toBe(true);
    expect(hexPrefix("0004") == PacketLineError.InvalidEmptyLine).toBe(true);
    expect(hexPrefix("zzzz") == PacketLineError.InvalidHexPrefix).toBe(true);

    // Streaming incomplete vs complete
    const wire = try textToBuf("hello", &buf);
    expect(std.mem.eql(u8, wire, "000ahello\n")).toBe(true);

    const inc1 = try streaming(wire[0..2]);
    expect(inc1.isIncomplete()).toBe(true);
    const inc2 = try streaming(wire[0..6]);
    expect(inc2.isIncomplete()).toBe(true);
    const done = try streaming(wire);
    expect(done.isComplete()).toBe(true);
    const line = try decode(wire);
    expect(std.mem.eql(u8, line.asText().?.asSlice(), "hello")).toBe(true);
});

test("gix-packetline: ByteWriter text mode + StreamingPeekableIter + peek", () => {
    const alloc = std.testing.allocator;
    let writer = ByteWriter.init(alloc);
    defer writer.deinit();

    writer.enableTextMode();
    try writer.writeAll("command=ls-refs");
    try writer.writeAll("agent=gitoxide");
    * = try writer.writeFlush();
    try writer.writeAll("after-flush");
    * = try writer.writeResponseEnd();

    const raw = writer.bytes();
    const stops: [1]PacketLineRef = [PacketLineRef { Flush: {} }];
    let iter = try StreamingPeekableIter(SliceReader).init(alloc, SliceReader.init(raw), stops[0..], false);
    defer iter.deinit();

    // Peek twice yields same line without consuming
    const p1 = (try iter.peekLine()).?;
    const p2 = (try iter.peekLine()).?;
    expect(std.mem.eql(u8, p1.asText().?.asSlice(), "command=ls-refs")).toBe(true);
    expect(p1.eql(p2)).toBe(true);

    // Read consumes peeked line, then next line, then stops at Flush
    const l1 = (try iter.readLine()).?;
    expect(std.mem.eql(u8, l1.asText().?.asSlice(), "command=ls-refs")).toBe(true);
    const l2 = (try iter.readLine()).?;
    expect(std.mem.eql(u8, l2.asText().?.asSlice(), "agent=gitoxide")).toBe(true);
    expect((try iter.readLine()) == null).toBe(true);
    expect(iter.stoppedAt().?.isFlush()).toBe(true);

    // Reset with ResponseEnd delimiter and continue reading
    const stops2: [1]PacketLineRef = [PacketLineRef { ResponseEnd: {} }];
    iter.resetWith(stops2[0..]);
    const l3 = (try iter.readLine()).?;
    expect(std.mem.eql(u8, l3.asText().?.asSlice(), "after-flush")).toBe(true);
    expect((try iter.readLine()) == null).toBe(true);
    expect(iter.stoppedAt().?.isResponseEnd()).toBe(true);
});

test("gix-packetline: Sideband demultiplexing with WithSidebands and SidebandCollector", () => {
    const alloc = std.testing.allocator;
    let writer = ByteWriter.init(alloc);
    defer writer.deinit();

    * = try writer.writeBandData(.Progress, "Enumerating objects: 10\n");
    * = try writer.writeBandData(.Data, "PACK");
    * = try writer.writeBandData(.Progress, "Counting objects: 100%\n");
    * = try writer.writeBandData(.Data, "123456");
    * = try writer.writeBandData(.Error, "minor warning\n");
    * = try writer.writeFlush();

    const stops: [1]PacketLineRef = [PacketLineRef { Flush: {} }];
    let iter = try StreamingPeekableIter(SliceReader).init(alloc, SliceReader.init(writer.bytes()), stops[0..], false);
    defer iter.deinit();

    let collector = SidebandCollector.init(alloc, false);
    defer collector.deinit();

    let sb = WithSidebands(SliceReader).withProgressHandler(&iter, &collector, SidebandCollector.onProgress);
    const payload = try sb.readAll(alloc);
    defer alloc.free(payload);

    expect(std.mem.eql(u8, payload, "PACK123456")).toBe(true);
    expect(collector.progressMessages().len == 2).toBe(true);
    expect(std.mem.eql(u8, collector.progressMessages()[0], "Enumerating objects: 10")).toBe(true);
    expect(std.mem.eql(u8, collector.progressMessages()[1], "Counting objects: 100%")).toBe(true);
    expect(collector.errorMessages().len == 1).toBe(true);
    expect(std.mem.eql(u8, collector.errorMessages()[0], "minor warning")).toBe(true);
});

test("gix-packetline: ERR line handling and SliceDecoder", () => {
    const alloc = std.testing.allocator;
    let writer = ByteWriter.init(alloc);
    defer writer.deinit();

    * = try writer.writeErrorLine("repository not found");
    * = try writer.writeFlush();

    // Check SliceDecoder
    let dec_cur = SliceDecoder.init(writer.bytes());
    const first = (try dec_cur.next()).?;
    expect(std.mem.eql(u8, first.checkError().?.asSlice(), "repository not found")).toBe(true);
    expect((try dec_cur.next()).?.isFlush()).toBe(true);
    expect(dec_cur.isEmpty()).toBe(true);

    // Check failOnErrLines
    const stops: [1]PacketLineRef = [PacketLineRef { Flush: {} }];
    let iter = try StreamingPeekableIter(SliceReader).init(alloc, SliceReader.init(writer.bytes()), stops[0..], false);
    defer iter.deinit();
    iter.failOnErrLines(true);

    const res = iter.readLine();
    expect(res == PacketLineError.ErrLineEncountered).toBe(true);
    expect(std.mem.eql(u8, iter.lastErrMessage().?, "repository not found")).toBe(true);
});
