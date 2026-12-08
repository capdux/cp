// packages/io-extras/src/adapters.cp — Standard I/O handle adapters (File, TcpStream, UdpSocket, Stdio, Child pipes, LineWriter, Take, Chain)
// Mirrors upstream `io-extras` trait implementations across `read_write.rs`, `grip.rs`, and `os/windows/traits.rs`.
const std = @import("std");
import {
    RawFd,
    RawHandle,
    RawSocket,
    STDIN_FD,
    STDOUT_FD,
    STDERR_FD,
    IoError,
    IoErrorKind,
    IoCountResult,
    IoUnitResult,
    IoSlice,
    IoSliceMut,
    SeekFrom,
    ShutdownHow,
    DescriptorFlags,
    VirtualFdTable,
} from "./types.cp";
import {
    RawGrip,
    BorrowedGrip,
    OwnedGrip,
    RawReadWriteGrip,
    BorrowedReadWriteGrip,
} from "./grip.cp";
import {
    RawHandleOrSocket,
    BorrowedHandleOrSocket,
    OwnedHandleOrSocket,
    StdioKind,
} from "./windows.cp";
import {
    RawReadable,
    RawWriteable,
} from "./raw.cp";
import {
    BorrowedReadable,
    BorrowedWriteable,
} from "./borrowed.cp";
import {
    OwnedReadable,
    OwnedWriteable,
} from "./owned.cp";
import {
    ReadHalf,
    WriteHalf,
    SplitHalves,
} from "./read_write.cp";

/// Portable file handle adapter implementing full Grip + Read/Write/Seek semantics.
pub struct FileGrip {
    owned: OwnedGrip,
    path: []const u8,

    pub static fn openRead(table: *VirtualFdTable, path: []const u8, contents: []const u8): FileGrip? {
        const fd = table.openChannel(DescriptorFlags.readOnly(), contents) orelse return null;
        return FileGrip {
            owned: OwnedGrip.fromRawFd(fd),
            path: path,
        };
    }

    pub static fn openWrite(table: *VirtualFdTable, path: []const u8): FileGrip? {
        const fd = table.openChannel(DescriptorFlags.writeOnly(), "") orelse return null;
        return FileGrip {
            owned: OwnedGrip.fromRawFd(fd),
            path: path,
        };
    }

    pub static fn openReadWrite(table: *VirtualFdTable, path: []const u8, contents: []const u8): FileGrip? {
        const fd = table.openChannel(DescriptorFlags.readWrite(), contents) orelse return null;
        return FileGrip {
            owned: OwnedGrip.fromRawFd(fd),
            path: path,
        };
    }

    pub fn filePath(): []const u8 {
        return _.path;
    }

    pub fn asGrip(): BorrowedGrip {
        return _.owned.asGrip();
    }

    pub fn asRawGrip(): RawGrip {
        return _.owned.asRawGrip();
    }

    pub fn asRawFd(): RawFd {
        return _.owned.asRawFd();
    }

    pub fn asReadWriteGrip(): BorrowedReadWriteGrip {
        return BorrowedReadWriteGrip.symmetric(_.owned.asGrip());
    }

    pub fn asRawReadWriteGrip(): RawReadWriteGrip {
        return RawReadWriteGrip.symmetric(_.owned.asRawGrip());
    }

    pub fn asHandleOrSocket(): BorrowedHandleOrSocket {
        const h: RawHandle = @intCast(_.owned.asRawFd());
        return BorrowedHandleOrSocket.borrowHandle(h);
    }

    pub fn intoGrip(*_): OwnedGrip {
        return OwnedGrip.fromRawGrip(_.owned.intoRawGrip());
    }

    pub fn read(table: *VirtualFdTable, buf: []u8): IoCountResult {
        if (_.owned.isClosed()) return IoCountResult.failKind(.ClosedDescriptor);
        return BorrowedReadable.borrow(_.owned.asGrip()).read(table, buf);
    }

    pub fn readExact(table: *VirtualFdTable, buf: []u8): IoUnitResult {
        if (_.owned.isClosed()) return IoUnitResult.failKind(.ClosedDescriptor);
        return BorrowedReadable.borrow(_.owned.asGrip()).readExact(table, buf);
    }

    pub fn write(table: *VirtualFdTable, data: []const u8): IoCountResult {
        if (_.owned.isClosed()) return IoCountResult.failKind(.ClosedDescriptor);
        return BorrowedWriteable.borrow(_.owned.asGrip()).write(table, data);
    }

    pub fn writeAll(table: *VirtualFdTable, data: []const u8): IoUnitResult {
        if (_.owned.isClosed()) return IoUnitResult.failKind(.ClosedDescriptor);
        return BorrowedWriteable.borrow(_.owned.asGrip()).writeAll(table, data);
    }

    pub fn flush(table: *VirtualFdTable): IoUnitResult {
        if (_.owned.isClosed()) return IoUnitResult.failKind(.ClosedDescriptor);
        return BorrowedWriteable.borrow(_.owned.asGrip()).flush(table);
    }

    pub fn seek(table: *VirtualFdTable, pos: SeekFrom): IoCountResult {
        if (_.owned.isClosed()) return IoCountResult.failKind(.ClosedDescriptor);
        return table.seekFd(_.owned.asRawFd(), pos);
    }

    pub fn rewind(table: *VirtualFdTable): IoCountResult {
        return _.seek(table, SeekFrom.start(0));
    }

    pub fn tryClone(table: *VirtualFdTable): FileGrip? {
        const cloned = _.owned.tryClone(table) orelse return null;
        return FileGrip { owned: cloned, path: _.path };
    }

    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        return _.owned.close(table);
    }
}

/// Portable TCP stream socket adapter implementing Grip + Socket + ReadHalf/WriteHalf semantics.
pub struct TcpStreamGrip {
    owned: OwnedGrip,
    localPort: u16,
    peerPort: u16,
    nonBlocking: bool,

    pub static fn connect(
        table: *VirtualFdTable,
        localPort: u16,
        peerPort: u16,
        initialIncoming: []const u8,
    ): TcpStreamGrip? {
        const fd = table.openChannel(DescriptorFlags.socket(), initialIncoming) orelse return null;
        return TcpStreamGrip {
            owned: OwnedGrip.fromRawGrip(RawGrip.fromRawSocket(@intCast(fd))),
            localPort: localPort,
            peerPort: peerPort,
            nonBlocking: false,
        };
    }

    pub fn asGrip(): BorrowedGrip {
        return _.owned.asGrip();
    }

    pub fn asRawGrip(): RawGrip {
        return _.owned.asRawGrip();
    }

    pub fn asRawSocket(): RawSocket {
        return @intCast(_.owned.asRawFd());
    }

    pub fn asHandleOrSocket(): BorrowedHandleOrSocket {
        return BorrowedHandleOrSocket.borrowSocket(_.asRawSocket());
    }

    pub fn asReadWriteGrip(): BorrowedReadWriteGrip {
        return BorrowedReadWriteGrip.symmetric(_.owned.asGrip());
    }

    pub fn split(): SplitHalves {
        return SplitHalves {
            readHalf: ReadHalf.fromGrip(_.owned.asGrip()),
            writeHalf: WriteHalf.fromGrip(_.owned.asGrip()),
        };
    }

    pub fn setNonBlocking(*_, table: *VirtualFdTable, enabled: bool): IoUnitResult {
        const ch = table.findChannelMut(_.owned.asRawFd()) orelse return IoUnitResult.failKind(.BadDescriptor);
        ch.flags.nonBlocking = enabled;
        _.nonBlocking = enabled;
        return IoUnitResult.ok();
    }

    pub fn isNonBlocking(): bool {
        return _.nonBlocking;
    }

    pub fn read(table: *VirtualFdTable, buf: []u8): IoCountResult {
        if (_.owned.isClosed()) return IoCountResult.failKind(.ClosedDescriptor);
        return BorrowedReadable.borrow(_.owned.asGrip()).read(table, buf);
    }

    pub fn write(table: *VirtualFdTable, data: []const u8): IoCountResult {
        if (_.owned.isClosed()) return IoCountResult.failKind(.ClosedDescriptor);
        return BorrowedWriteable.borrow(_.owned.asGrip()).write(table, data);
    }

    pub fn writeAll(table: *VirtualFdTable, data: []const u8): IoUnitResult {
        if (_.owned.isClosed()) return IoUnitResult.failKind(.ClosedDescriptor);
        return BorrowedWriteable.borrow(_.owned.asGrip()).writeAll(table, data);
    }

    pub fn shutdown(table: *VirtualFdTable, how: ShutdownHow): IoUnitResult {
        const ch = table.findChannelMut(_.owned.asRawFd()) orelse return IoUnitResult.failKind(.BadDescriptor);
        return ch.shutdown(how);
    }

    pub fn tryClone(table: *VirtualFdTable): TcpStreamGrip? {
        const cloned = _.owned.tryClone(table) orelse return null;
        return TcpStreamGrip {
            owned: cloned,
            localPort: _.localPort,
            peerPort: _.peerPort,
            nonBlocking: _.nonBlocking,
        };
    }

    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        return _.owned.close(table);
    }
}

/// Child process standard I/O pipe handles (mirrors `ChildStdin`, `ChildStdout`, `ChildStderr`).
pub struct ChildStdioSet {
    pub stdin: OwnedWriteable,
    pub stdout: OwnedReadable,
    pub stderr: OwnedReadable,

    pub static fn spawnVirtual(
        table: *VirtualFdTable,
        stdoutSeed: []const u8,
        stderrSeed: []const u8,
    ): ChildStdioSet? {
        const inFd = table.openChannel(DescriptorFlags.pipe(false, true), "") orelse return null;
        const outFd = table.openChannel(DescriptorFlags.pipe(true, false), stdoutSeed) orelse {
            * = table.closeFd(inFd);
            return null;
        };
        const errFd = table.openChannel(DescriptorFlags.pipe(true, false), stderrSeed) orelse {
            * = table.closeFd(inFd);
            * = table.closeFd(outFd);
            return null;
        };
        return ChildStdioSet {
            stdin: OwnedWriteable.fromRawFd(inFd),
            stdout: OwnedReadable.fromRawFd(outFd),
            stderr: OwnedReadable.fromRawFd(errFd),
        };
    }

    /// Expose `(stdout, stdin)` as a `BorrowedReadWriteGrip` pair.
    pub fn asReadWriteGrip(): BorrowedReadWriteGrip {
        return BorrowedReadWriteGrip.init(_.stdout.asGrip(), _.stdin.asGrip());
    }

    /// Close all three child stdio pipes.
    pub fn closeAll(*_, table: *VirtualFdTable) {
        * = _.stdin.close(table);
        * = _.stdout.close(table);
        * = _.stderr.close(table);
    }
}

/// Standard stream handle (`Stdin`, `Stdout`, `Stderr`) with lock/unlock tracking.
pub struct StdioHandle {
    pub kind: StdioKind,
    pub grip: BorrowedGrip,
    pub locked: bool,

    pub static fn stdin(): StdioHandle {
        return StdioHandle {
            kind: .Stdin,
            grip: BorrowedGrip.stdin(),
            locked: false,
        };
    }

    pub static fn stdout(): StdioHandle {
        return StdioHandle {
            kind: .Stdout,
            grip: BorrowedGrip.stdout(),
            locked: false,
        };
    }

    pub static fn stderr(): StdioHandle {
        return StdioHandle {
            kind: .Stderr,
            grip: BorrowedGrip.stderr(),
            locked: false,
        };
    }

    pub fn lock(*_): StdioLock {
        _.locked = true;
        return StdioLock {
            kind: _.kind,
            grip: _.grip,
        };
    }

    pub fn unlock(*_) {
        _.locked = false;
    }

    pub fn asGrip(): BorrowedGrip {
        return _.grip;
    }

    pub fn asRawFd(): RawFd {
        return _.grip.asRawFd();
    }

    pub fn asHandleOrSocket(): BorrowedHandleOrSocket {
        return switch (_.kind) {
            .Stdin => BorrowedHandleOrSocket.stdin(),
            .Stdout => BorrowedHandleOrSocket.stdout(),
            .Stderr => BorrowedHandleOrSocket.stderr(),
        };
    }
}

/// Locked guard for `StdioHandle` (mirrors `StdinLock`, `StdoutLock`, `StderrLock`).
pub struct StdioLock {
    pub kind: StdioKind,
    pub grip: BorrowedGrip,

    pub fn asGrip(): BorrowedGrip {
        return _.grip;
    }

    pub fn asRawGrip(): RawGrip {
        return _.grip.asRawGrip();
    }

    pub fn asRawFd(): RawFd {
        return _.grip.asRawFd();
    }
}

/// Line-buffered writer wrapping a `BorrowedWriteable` (mirrors `std::io::LineWriter`).
/// Automatically flushes whenever a `\n` byte is written.
pub struct LineWriterGrip {
    inner: BorrowedWriteable,
    buf: [512]u8,
    len: usize,

    pub static fn init(inner: BorrowedWriteable): LineWriterGrip {
        return LineWriterGrip {
            inner: inner,
            buf: std.mem.zeroes([512]u8),
            len: 0,
        };
    }

    pub fn asGrip(): BorrowedGrip {
        return _.inner.asGrip();
    }

    pub fn bufferedLen(): usize {
        return _.len;
    }

    pub fn write(*_, table: *VirtualFdTable, data: []const u8): IoCountResult {
        if (data.len == 0) return IoCountResult.ok(0);

        // Find last newline in data
        let lastNewline: usize? = null;
        let i: usize = 0;
        while (i < data.len) {
            if (data[i] == '\n') {
                lastNewline = i;
            }
            i += 1;
        }

        if (nl := lastNewline) {
            // Flush existing buffer + everything up through last newline
            const flushExisting = _.flushBuffer(table);
            if (err := flushExisting.err) return IoCountResult.fail(err);

            const throughNl = data[0..nl + 1];
            const w = _.inner.writeAll(table, throughNl);
            if (err := w.err) return IoCountResult.fail(err);

            const tail = data[nl + 1..];
            if (tail.len > 0) {
                if (tail.len <= _.buf.len) {
                    @memcpy(_.buf[0..tail.len], tail);
                    _.len = tail.len;
                } else {
                    const w2 = _.inner.writeAll(table, tail);
                    if (err := w2.err) return IoCountResult.fail(err);
                }
            }
            return IoCountResult.ok(data.len);
        }

        // No newline: buffer if it fits, otherwise flush and write directly
        if (_.len + data.len <= _.buf.len) {
            @memcpy(_.buf[_.len.._.len + data.len], data);
            _.len += data.len;
            return IoCountResult.ok(data.len);
        }

        const flushRes = _.flushBuffer(table);
        if (err := flushRes.err) return IoCountResult.fail(err);

        if (data.len < _.buf.len) {
            @memcpy(_.buf[0..data.len], data);
            _.len = data.len;
            return IoCountResult.ok(data.len);
        }

        return _.inner.write(table, data);
    }

    pub fn flushBuffer(*_, table: *VirtualFdTable): IoUnitResult {
        if (_.len == 0) return IoUnitResult.ok();
        const w = _.inner.writeAll(table, _.buf[0.._.len]);
        if (w.isErr()) return w;
        _.len = 0;
        return IoUnitResult.ok();
    }

    pub fn flush(*_, table: *VirtualFdTable): IoUnitResult {
        const fb = _.flushBuffer(table);
        if (fb.isErr()) return fb;
        return _.inner.flush(table);
    }
}

/// Reader adapter that limits reading from a `BorrowedReadable` to at most `limit` bytes.
/// Mirrors `std::io::Take<BorrowedReadable>`.
pub struct TakeGripReader {
    inner: BorrowedReadable,
    remaining: usize,

    pub static fn init(inner: BorrowedReadable, maxBytes: usize): TakeGripReader {
        return TakeGripReader { inner: inner, remaining: maxBytes };
    }

    pub fn limit(): usize {
        return _.remaining;
    }

    pub fn setLimit(*_, newLimit: usize) {
        _.remaining = newLimit;
    }

    pub fn asGrip(): BorrowedGrip {
        return _.inner.asGrip();
    }

    pub fn read(*_, table: *VirtualFdTable, buf: []u8): IoCountResult {
        if (_.remaining == 0 or buf.len == 0) return IoCountResult.ok(0);
        const maxLen = if (buf.len < _.remaining) buf.len else _.remaining;
        const r = _.inner.read(table, buf[0..maxLen]);
        if (r.isOk()) {
            _.remaining -= r.count;
        }
        return r;
    }
}

/// Reader adapter that chains two `BorrowedReadable` grips sequentially.
/// Mirrors `std::io::Chain<BorrowedReadable, BorrowedReadable>`.
pub struct ChainGripReader {
    first: BorrowedReadable,
    second: BorrowedReadable,
    doneFirst: bool,

    pub static fn init(first: BorrowedReadable, second: BorrowedReadable): ChainGripReader {
        return ChainGripReader {
            first: first,
            second: second,
            doneFirst: false,
        };
    }

    pub fn read(*_, table: *VirtualFdTable, buf: []u8): IoCountResult {
        if (!_.doneFirst) {
            const r1 = _.first.read(table, buf);
            if (r1.isErr() or r1.count > 0) return r1;
            _.doneFirst = true;
        }
        return _.second.read(table, buf);
    }

    pub fn isOnSecond(): bool {
        return _.doneFirst;
    }
}
