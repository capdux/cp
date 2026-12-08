// cap/test/testPkgIoExtras.cp — Comprehensive unit tests for io-extras package
import { test, expect } from "cap:test";
import {
    IoErrorKind,
    IoSlice,
    IoSliceMut,
    SeekFrom,
    ShutdownHow,
    DescriptorFlags,
    VirtualFdTable,
    StdioKind,
    RawHandleOrSocket,
    BorrowedHandleOrSocket,
    OwnedHandleOrSocket,
    encodeUtf8ToUtf16,
    decodeUtf16ToUtf8,
    WinConsoleBuffer,
    RawGrip,
    BorrowedGrip,
    OwnedGrip,
    RawReadable,
    RawWriteable,
    BorrowedReadable,
    BorrowedWriteable,
    OwnedReadable,
    OwnedWriteable,
    ReadWriteStream,
    PipePair,
    copyBetweenGrips,
    copyLimitedBetweenGrips,
    BufferedGripReader,
    BufferedGripWriter,
    FileGrip,
    TcpStreamGrip,
    ChildStdioSet,
    StdioHandle,
    LineWriterGrip,
    TakeGripReader,
    ChainGripReader,
} from "io-extras";

const std = @import("std");

test("io-extras: RawReadable/RawWriteable & BorrowedReadable/BorrowedWriteable & vectored I/O", () => {
    let table = VirtualFdTable.init(std.heap.page_allocator);
    defer table.deinit();

    const fd = table.openChannel(DescriptorFlags.readWrite(), "") orelse unreachable;
    const rawW = RawWriteable.fromRawFd(fd);
    const rawR = RawReadable.fromRawFd(fd);

    const s1 = IoSlice.init("hello ");
    const s2 = IoSlice.init("world!");
    const slices: [2]IoSlice = [s1, s2];
    const wRes = rawW.writeVectored(&table, slices[0..]);
    expect(wRes.isOk() and wRes.count == 12).toBe(true);
    expect(rawW.flush(&table).isOk()).toBe(true);

    let b1: [6]u8 = std.mem.zeroes([6]u8);
    let b2: [6]u8 = std.mem.zeroes([6]u8);
    let mutSlices: [2]IoSliceMut = [IoSliceMut.init(b1[0..]), IoSliceMut.init(b2[0..])];
    const rRes = rawR.readVectored(&table, mutSlices[0..]);
    expect(rRes.isOk() and rRes.count == 12).toBe(true);
    expect(std.mem.eql(u8, b1[0..], "hello ")).toBe(true);
    expect(std.mem.eql(u8, b2[0..], "world!")).toBe(true);

    // Seek back and read via BorrowedReadable
    expect(rawR.seek(&table, SeekFrom.start(6)).isOk()).toBe(true);
    const borrowed = BorrowedReadable.borrow(BorrowedGrip.borrowRawFd(fd));
    let exact: [6]u8 = std.mem.zeroes([6]u8);
    expect(borrowed.readExact(&table, exact[0..]).isOk()).toBe(true);
    expect(std.mem.eql(u8, exact[0..], "world!")).toBe(true);
    // EOF -> UnexpectedEof on readExact
    expect(borrowed.readExact(&table, exact[0..]).err.?.kind == .UnexpectedEof).toBe(true);
});

test("io-extras: OwnedReadable/OwnedWriteable lifecycle, clone, and PipePair", () => {
    let table = VirtualFdTable.init(std.heap.page_allocator);
    defer table.deinit();

    let pipe = PipePair.open(&table) orelse unreachable;
    expect(pipe.writer.writeAll(&table, "stream-payload").isOk()).toBe(true);

    let clonedReader = pipe.reader.tryClone(&table) orelse unreachable;
    let out1: [14]u8 = std.mem.zeroes([14]u8);
    let out2: [14]u8 = std.mem.zeroes([14]u8);
    expect(pipe.reader.readExact(&table, out1[0..]).isOk()).toBe(true);
    expect(clonedReader.readExact(&table, out2[0..]).isOk()).toBe(true);
    expect(std.mem.eql(u8, out1[0..], "stream-payload")).toBe(true);
    expect(std.mem.eql(u8, out2[0..], "stream-payload")).toBe(true);

    expect(pipe.close(&table).isOk()).toBe(true);
    expect(pipe.reader.isClosed()).toBe(true);
    expect(pipe.reader.read(&table, out1[0..]).err.?.kind == .ClosedDescriptor).toBe(true);
    expect(clonedReader.close(&table).isOk()).toBe(true);
    expect(table.openCount() == 0).toBe(true);
});

test("io-extras: Windows RawHandleOrSocket, OwnedHandleOrSocket & Console UTF-8<->UTF-16", () => {
    const h = RawHandleOrSocket.unownedFromRawHandle(42);
    expect(h.isHandle() and !h.isSocket() and !h.isNullOrInvalid()).toBe(true);
    expect(h.asRawHandle().? == 42).toBe(true);
    expect(h.asRawSocket() == null).toBe(true);

    const s = RawHandleOrSocket.unownedFromRawSocket(99);
    expect(s.isSocket() and !s.isHandle()).toBe(true);
    expect(s.asRawSocket().? == 99).toBe(true);

    const st = RawHandleOrSocket.stdout();
    expect(st.isStdio() and st.asStdioKind().? == .Stdout).toBe(true);
    expect(StdioKind.Stdin.stdHandleId() == -10).toBe(true);

    let consoleOut = WinConsoleBuffer.init(.Stdout, std.heap.page_allocator);
    defer consoleOut.deinit();
    const text = "Hi \xE4\xB8\xAD\xE6\x96\x87 \xF0\x9F\x9A\x80";
    const wr = consoleOut.writeUtf8(text);
    expect(wr.isOk() and wr.count == text.len).toBe(true);

    let decoded: [64]u8 = std.mem.zeroes([64]u8);
    const decRes = decodeUtf16ToUtf8(consoleOut.utf16Units(), decoded[0..]);
    expect(decRes.valid and decRes.bytesWritten == text.len).toBe(true);
    expect(std.mem.eql(u8, decoded[0..decRes.bytesWritten], text)).toBe(true);

    let consoleIn = WinConsoleBuffer.init(.Stdin, std.heap.page_allocator);
    defer consoleIn.deinit();
    expect(consoleIn.pushInputUtf8("abc").isOk()).toBe(true);
    let inBuf: [8]u8 = std.mem.zeroes([8]u8);
    const rr = consoleIn.readUtf8(inBuf[0..]);
    expect(rr.isOk() and rr.count == 3).toBe(true);
    expect(std.mem.eql(u8, inBuf[0..3], "abc")).toBe(true);
});

test("io-extras: ReadWriteStream, ReadHalf/WriteHalf, FileGrip, TcpStreamGrip & Adapters", () => {
    let table = VirtualFdTable.init(std.heap.page_allocator);
    defer table.deinit();

    let stream = ReadWriteStream.openAsymmetric(&table, "line1\nline2\n") orelse unreachable;
    const halves = stream.split();

    let lineReader = BufferedGripReader.init(halves.readHalf.asReadable());
    let line = std.ArrayListUnmanaged(u8).empty;
    defer line.deinit(std.heap.page_allocator);
    const l1 = lineReader.readLine(&table, &line, std.heap.page_allocator);
    expect(l1.isOk() and std.mem.eql(u8, line.items, "line1\n")).toBe(true);

    let lw = LineWriterGrip.init(halves.writeHalf.asWriteable());
    expect(lw.write(&table, "part1").isOk()).toBe(true);
    expect(lw.bufferedLen() == 5).toBe(true);
    expect(lw.write(&table, "+part2\ntail").isOk()).toBe(true);
    expect(lw.bufferedLen() == 4).toBe(true);
    expect(lw.flush(&table).isOk()).toBe(true);
    const written = table.channelBytes(halves.writeHalf.asRawFd()) orelse unreachable;
    expect(std.mem.eql(u8, written, "part1+part2\ntail")).toBe(true);
    expect(stream.close(&table).isOk()).toBe(true);

    // FileGrip + TcpStreamGrip + Take + Chain + copyBetweenGrips
    let f1 = FileGrip.openRead(&table, "a.txt", "AAA") orelse unreachable;
    let f2 = FileGrip.openRead(&table, "b.txt", "BBBB") orelse unreachable;
    let fOut = FileGrip.openWrite(&table, "out.txt") orelse unreachable;

    let chain = ChainGripReader.init(
        BorrowedReadable.borrow(f1.asGrip()),
        BorrowedReadable.borrow(f2.asGrip()),
    );
    let combined: [7]u8 = std.mem.zeroes([7]u8);
    const c1 = chain.read(&table, combined[0..3]);
    const c2 = chain.read(&table, combined[3..7]);
    expect(c1.count == 3 and c2.count == 4).toBe(true);
    expect(std.mem.eql(u8, combined[0..], "AAABBBB")).toBe(true);

    expect(f2.rewind(&table).isOk()).toBe(true);
    const copied = copyLimitedBetweenGrips(
        &table,
        BorrowedReadable.borrow(f2.asGrip()),
        BorrowedWriteable.borrow(fOut.asGrip()),
        2,
    );
    expect(copied.isOk() and copied.count == 2).toBe(true);

    let tcp = TcpStreamGrip.connect(&table, 8080, 443, "pong") orelse unreachable;
    expect(tcp.setNonBlocking(&table, true).isOk()).toBe(true);
    let pbuf: [4]u8 = std.mem.zeroes([4]u8);
    expect(tcp.read(&table, pbuf[0..]).count == 4).toBe(true);
    expect(tcp.read(&table, pbuf[0..]).err.?.kind == .WouldBlock).toBe(true);
    expect(tcp.shutdown(&table, .Write).isOk()).toBe(true);
    expect(tcp.write(&table, "x").err.?.kind == .BrokenPipe).toBe(true);
    expect(tcp.close(&table).isOk()).toBe(true);

    let stdio = StdioHandle.stdout();
    const lock = stdio.lock();
    expect(lock.asRawFd() == 1).toBe(true);
    stdio.unlock();

    let child = ChildStdioSet.spawnVirtual(&table, "ok", "") orelse unreachable;
    child.closeAll(&table);

    expect(f1.close(&table).isOk()).toBe(true);
    expect(f2.close(&table).isOk()).toBe(true);
    expect(fOut.close(&table).isOk()).toBe(true);
});
