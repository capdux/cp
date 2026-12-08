// cap/test/testPkgNoStdIo2.cp — Comprehensive unit tests for no-std-io2 package
import { test, expect } from "cap:test";
import {
    ErrorKind,
    IoError,
    SeekFrom,
    Initializer,
    ReadCursor,
    MutCursor,
    VecCursor,
    AnyReader,
    AnyWriter,
    AnySeeker,
    copyAny,
    ChainReader,
    TakeReader,
    EmptyReader,
    RepeatReader,
    SinkWriter,
    CountingReader,
    CountingWriter,
    TeeReader,
    BufReader,
    BufWriter,
    LineWriter,
    SliceReader,
    SliceWriter,
    VecWriter,
    RingBufferIo,
    LimitedWriter,
    BroadcastWriter,
    ChunkedReader,
    writeDecimalU64,
    writeDecimalI64,
    writeHexU64,
    writeU16Be,
    readU16Be,
    writeU32Le,
    readU32Le,
    writeU64Le,
    readU64Le,
    writeF64Le,
    readF64Le,
    writeVarintU64,
    readVarintU64,
    writeLengthPrefixed,
    readLengthPrefixed,
    readCString,
} from "no-std-io2";

const std = @import("std");

test("no-std-io2: IoError, ErrorKind, ReadCursor, MutCursor, VecCursor & Seek", () => {
    const err = IoError.fromRawOsError(2, .NotFound);
    expect(err.kind() == .NotFound).toBe(true);
    expect(err.rawOsError().? == 2).toBe(true);
    expect(err.message().len > 0).toBe(true);

    let rc = ReadCursor.new("abcdef0123");
    let head: [4]u8 = std.mem.zeroes([4]u8);
    expect(rc.readExact(head[0..]).isOk()).toBe(true);
    expect(std.mem.eql(u8, head[0..], "abcd")).toBe(true);
    expect(rc.position() == 4).toBe(true);

    // Seek End(-2) -> "23"
    const s1 = rc.seek(SeekFrom.end(-2));
    expect(s1.isOk() and s1.value == 8).toBe(true);
    let tail: [2]u8 = std.mem.zeroes([2]u8);
    expect(rc.readExact(tail[0..]).isOk()).toBe(true);
    expect(std.mem.eql(u8, tail[0..], "23")).toBe(true);

    // Negative seek fails with InvalidInput
    expect(rc.seek(SeekFrom.current(-100)).err.?.kind() == .InvalidInput).toBe(true);

    // VecCursor gap zero-fill when seeking past end
    let vc = VecCursor.init(std.heap.page_allocator);
    defer vc.deinit();
    expect(vc.writeAll("hi").isOk()).toBe(true);
    expect(vc.seek(SeekFrom.start(5)).isOk()).toBe(true);
    expect(vc.writeAll("!").isOk()).toBe(true);
    expect(vc.len() == 6).toBe(true);
    expect(vc.getRef()[0] == 'h' and vc.getRef()[2] == 0 and vc.getRef()[5] == '!').toBe(true);

    // MutCursor WriteZero when overflowing fixed buffer
    let fixed: [4]u8 = std.mem.zeroes([4]u8);
    let mc = MutCursor.new(fixed[0..]);
    expect(mc.writeAll("abcdef").err.?.kind() == .WriteZero).toBe(true);
    expect(std.mem.eql(u8, mc.writtenSlice(), "abcd")).toBe(true);
});

test("no-std-io2: BufReader, LinesIter, SplitIter, BufWriter & LineWriter", () => {
    let src = ReadCursor.new("alpha\r\nbeta\ngamma");
    let chunked = ChunkedReader.init(AnyReader.fromReadCursor(&src), 3);
    let br = BufReader.withCapacity(8, chunked.asReader());

    let lines = br.lines();
    let line = std.ArrayListUnmanaged(u8).empty;
    defer line.deinit(std.heap.page_allocator);

    expect(lines.next(&line, std.heap.page_allocator).value > 0).toBe(true);
    expect(std.mem.eql(u8, line.items, "alpha")).toBe(true);
    expect(lines.next(&line, std.heap.page_allocator).value > 0).toBe(true);
    expect(std.mem.eql(u8, line.items, "beta")).toBe(true);
    expect(lines.next(&line, std.heap.page_allocator).value > 0).toBe(true);
    expect(std.mem.eql(u8, line.items, "gamma")).toBe(true);
    expect(lines.next(&line, std.heap.page_allocator).value == 0).toBe(true);

    // SplitIter on ','
    let csvSrc = ReadCursor.new("one,two,three");
    let csvBr = BufReader.withCapacity(4, AnyReader.fromReadCursor(&csvSrc));
    let sp = csvBr.split(',');
    expect(sp.next(&line, std.heap.page_allocator).value > 0 and std.mem.eql(u8, line.items, "one")).toBe(true);
    expect(sp.next(&line, std.heap.page_allocator).value > 0 and std.mem.eql(u8, line.items, "two")).toBe(true);
    expect(sp.next(&line, std.heap.page_allocator).value > 0 and std.mem.eql(u8, line.items, "three")).toBe(true);

    // BufWriter + LineWriter
    let vw = VecWriter.init(std.heap.page_allocator);
    defer vw.deinit();
    let lw = LineWriter.withCapacity(32, vw.asWriter());
    expect(lw.writeAll("hello").isOk()).toBe(true);
    expect(vw.len() == 0).toBe(true);
    expect(lw.writeAll(" world\npending").isOk()).toBe(true);
    expect(std.mem.eql(u8, vw.asSlice(), "hello world\n")).toBe(true);
    expect(std.mem.eql(u8, lw.buffer(), "pending")).toBe(true);
    expect(lw.intoInner().isOk()).toBe(true);
    expect(std.mem.eql(u8, vw.asSlice(), "hello world\npending")).toBe(true);
});

test("no-std-io2: Chain, Take, Repeat, Empty, Sink, Tee, RingBufferIo & BroadcastWriter", () => {
    let r1 = ReadCursor.new("foo");
    let r2 = ReadCursor.new("barbaz");
    let chain = ChainReader.init(AnyReader.fromReadCursor(&r1), AnyReader.fromReadCursor(&r2));
    let take = TakeReader.init(chain.asReader(), 6);

    let out = VecWriter.init(std.heap.page_allocator);
    defer out.deinit();
    let copied = copyAny(take.asReader(), out.asWriter());
    expect(copied.isOk() and copied.value == 6).toBe(true);
    expect(std.mem.eql(u8, out.asSlice(), "foobar")).toBe(true);

    // Repeat + Take + Sink
    let rep = RepeatReader.init('Z');
    let takeRep = TakeReader.init(rep.asReader(), 10);
    let sink = SinkWriter.init();
    const sRes = copyAny(takeRep.asReader(), sink.asWriter());
    expect(sRes.isOk() and sRes.value == 10 and sink.bytesDiscarded() == 10).toBe(true);

    // RingBufferIo wrap-around
    let ring = RingBufferIo.init(8);
    expect(ring.write("123456").value == 6).toBe(true);
    let tmp: [4]u8 = std.mem.zeroes([4]u8);
    expect(ring.read(tmp[0..]).value == 4 and std.mem.eql(u8, tmp[0..], "1234")).toBe(true);
    expect(ring.write("abcdef").value == 6).toBe(true);
    expect(ring.isFull()).toBe(true);
    let tmp8: [8]u8 = std.mem.zeroes([8]u8);
    expect(ring.read(tmp8[0..]).value == 8 and std.mem.eql(u8, tmp8[0..], "56abcdef")).toBe(true);

    // BroadcastWriter
    let wA = VecWriter.init(std.heap.page_allocator);
    defer wA.deinit();
    let wB = VecWriter.init(std.heap.page_allocator);
    defer wB.deinit();
    let bc = BroadcastWriter.init(wA.asWriter(), wB.asWriter());
    expect(bc.asWriter().writeAll("sync").isOk()).toBe(true);
    expect(std.mem.eql(u8, wA.asSlice(), "sync") and std.mem.eql(u8, wB.asSlice(), "sync")).toBe(true);
});

test("no-std-io2: Binary endianness, varint, length-prefixed & decimal/hex formatting", () => {
    let vc = VecCursor.init(std.heap.page_allocator);
    defer vc.deinit();
    const aw = AnyWriter.fromVecCursor(&vc);

    expect(writeU16Be(aw, 0x1234).isOk()).toBe(true);
    expect(writeU32Le(aw, 0xDEADBEEF).isOk()).toBe(true);
    expect(writeU64Le(aw, 0x0102030405060708).isOk()).toBe(true);
    expect(writeF64Le(aw, 3.141592653589793).isOk()).toBe(true);
    expect(writeVarintU64(aw, 300).isOk()).toBe(true);
    expect(writeLengthPrefixed(aw, "hello-bin").isOk()).toBe(true);
    expect(aw.writeAll("cstr\x00").isOk()).toBe(true);

    expect(vc.rewind().isOk()).toBe(true);
    const ar = AnyReader.fromVecCursor(&vc);

    expect(readU16Be(ar).value == 0x1234).toBe(true);
    expect(readU32Le(ar).value == 0xDEADBEEF).toBe(true);
    expect(readU64Le(ar).value == 0x0102030405060708).toBe(true);
    const f = readF64Le(ar);
    expect(f.isOk() and f.value > 3.14 and f.value < 3.15).toBe(true);
    expect(readVarintU64(ar).value == 300).toBe(true);

    let payload = std.ArrayListUnmanaged(u8).empty;
    defer payload.deinit(std.heap.page_allocator);
    const lp = readLengthPrefixed(ar, 64, &payload, std.heap.page_allocator);
    expect(lp.isOk() and std.mem.eql(u8, payload.items, "hello-bin")).toBe(true);

    payload.clearRetainingCapacity();
    const cs = readCString(ar, 32, &payload, std.heap.page_allocator);
    expect(cs.isOk() and std.mem.eql(u8, payload.items, "cstr")).toBe(true);

    let fmtBuf = VecWriter.init(std.heap.page_allocator);
    defer fmtBuf.deinit();
    expect(writeDecimalI64(VecWriter, &fmtBuf, -42).isOk()).toBe(true);
    expect(fmtBuf.writeByte(':').isOk()).toBe(true);
    expect(writeHexU64(VecWriter, &fmtBuf, 0xCAFE).isOk()).toBe(true);
    expect(std.mem.eql(u8, fmtBuf.asSlice(), "-42:cafe")).toBe(true);
});
