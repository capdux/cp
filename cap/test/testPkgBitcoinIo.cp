// cap/test/testPkgBitcoinIo.cp — Tests for bitcoin-io package
import {
    IoError,
    ErrorKind,
    BitcoinIoError,
    ReadError,
    SliceReader,
    SliceWriter,
    VecWriter,
    Cursor,
    Take,
    Chain,
    sink,
    copy,
    BufferedReader,
    BufferedWriter,
    fromStd,
    toStd,
    Sha256Writer,
    Sha256dWriter,
    hashReaderSha256,
    hashReaderSha256d,
    readLeU32,
    writeLeU32,
    readCompactSize,
    writeCompactSize,
} from "bitcoin-io";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Error & ErrorKind & ReadError
    {
        const e = BitcoinIoError.init(ErrorKind.UnexpectedEof, "short read");
        assertTrue(e.kind().eql(ErrorKind.UnexpectedEof));
        let buf: [128]u8 = undefined;
        const s = e.format(&buf);
        assertTrue(std.mem.indexOf(u8, s, "unexpected end of file") != null);

        const re = ReadError { Io: e };
        assertTrue(re.isIo());
        assertTrue(!re.isDecode());
    }

    // 2. SliceReader, Cursor, Take, Chain, Copy, VecWriter, SliceWriter, Sink
    {
        let sr = SliceReader.init("hello bitcoin-io");
        let r = sr.reader();
        let head: [5]u8 = undefined;
        try r.readExact(&head);
        assertTrue(std.mem.eql(u8, &head, "hello"));

        let taken = r.take(8);
        let tr = taken.reader();
        let vw = VecWriter.init(alloc);
        defer vw.deinit();
        let w = vw.writer();
        const copied = try copy(&tr, &w);
        assertTrue(copied == 8);
        assertTrue(std.mem.eql(u8, vw.items(), " bitcoin"));

        // Cursor seek / position / remainingSlice
        let cur = Cursor.init("abcdef");
        cur.setPosition(2);
        assertTrue(std.mem.eql(u8, cur.remainingSlice(), "cdef"));
        let cbuf: [2]u8 = undefined;
        try cur.readExact(&cbuf);
        assertTrue(std.mem.eql(u8, &cbuf, "cd"));
        assertTrue(cur.position() == 4);

        // Chain
        let sr1 = SliceReader.init("foo");
        let sr2 = SliceReader.init("bar");
        let ch = Chain.init(sr1.reader(), sr2.reader());
        let chr = ch.reader();
        let out6: [6]u8 = undefined;
        try chr.readExact(&out6);
        assertTrue(std.mem.eql(u8, &out6, "foobar"));

        // Sink & SliceWriter
        let sk = sink();
        let sw_sink = sk.writer();
        try sw_sink.writeAll("discarded");
        assertTrue(sk.bytes_discarded == 9);

        let fixed: [4]u8 = undefined;
        let slw = SliceWriter.init(&fixed);
        let slw_w = slw.writer();
        const nw = try slw_w.write("abcdef");
        assertTrue(nw == 4);
        assertTrue(std.mem.eql(u8, slw.bytesWritten(), "abcd"));
    }

    // 3. BufferedReader / BufferedWriter / fromStd / toStd
    {
        let vw = VecWriter.init(alloc);
        defer vw.deinit();
        let bw = BufferedWriter.init(vw.writer());
        let wrapped_w = toStd(bw.writer());
        try wrapped_w.writeAll("buffered ");
        try wrapped_w.writeAll("stream");
        try wrapped_w.flush();
        assertTrue(std.mem.eql(u8, vw.items(), "buffered stream"));

        let sr = SliceReader.init(vw.items());
        let br = BufferedReader.init(sr.reader());
        let wrapped_r = fromStd(br.reader());
        let out: [15]u8 = undefined;
        try wrapped_r.readExact(&out);
        assertTrue(std.mem.eql(u8, &out, "buffered stream"));
    }

    // 4. Hashing writers & hashReader (SHA-256 and Bitcoin SHA-256d)
    {
        let sr1 = SliceReader.init("abc");
        let br1 = sr1.bufReader();
        const h1 = try hashReaderSha256(alloc, &br1);
        // SHA256("abc") starts with 0xba, 0x78, 0x16, 0xbf
        assertTrue(h1[0] == 0xba && h1[1] == 0x78 && h1[2] == 0x16 && h1[3] == 0xbf);

        let hw = Sha256Writer.init(alloc);
        defer hw.deinit();
        let w = hw.writer();
        try w.writeAll("abc");
        const h2 = hw.finalize();
        assertTrue(std.mem.eql(u8, &h1, &h2));

        let sr2 = SliceReader.init("abc");
        let br2 = sr2.bufReader();
        const hd1 = try hashReaderSha256d(alloc, &br2);
        let hwd = Sha256dWriter.init(alloc);
        defer hwd.deinit();
        let wd = hwd.writer();
        try wd.writeAll("abc");
        const hd2 = hwd.finalize();
        assertTrue(std.mem.eql(u8, &hd1, &hd2));
        assertTrue(!std.mem.eql(u8, &h1, &hd1));
    }

    // 5. Bitcoin CompactSize & LE binary codec
    {
        let vw = VecWriter.init(alloc);
        defer vw.deinit();
        let w = vw.writer();
        try writeCompactSize(&w, 42);
        try writeCompactSize(&w, 0x1234);
        try writeCompactSize(&w, 0x0001_0000);
        try writeLeU32(&w, 0xDEADBEEF);

        let sr = SliceReader.init(vw.items());
        let r = sr.reader();
        assertTrue(try readCompactSize(&r) == 42);
        assertTrue(try readCompactSize(&r) == 0x1234);
        assertTrue(try readCompactSize(&r) == 0x0001_0000);
        assertTrue(try readLeU32(&r) == 0xDEADBEEF);
    }

    std.debug.print("PASS testPkgBitcoinIo\n", .{});
}
