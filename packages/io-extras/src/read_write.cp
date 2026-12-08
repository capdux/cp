// packages/io-extras/src/read_write.cp — ReadHalf, WriteHalf, DuplexStream, and high-level grip I/O utilities
const std = @import("std");
import {
    RawFd,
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

/// A wrapper around the read half of an `AsReadWriteGrip` / `AsReadWriteFd` stream.
/// Mirrors `io_extras::read_write::ReadHalf<'a, RW>`.
pub struct ReadHalf {
    grip: BorrowedGrip,

    /// Create a `ReadHalf` borrowing the read grip of a `BorrowedReadWriteGrip`.
    pub static fn init(rw: BorrowedReadWriteGrip): ReadHalf {
        return ReadHalf { grip: rw.asReadGrip() };
    }

    /// Create a `ReadHalf` directly from a `BorrowedGrip`.
    pub static fn fromGrip(grip: BorrowedGrip): ReadHalf {
        return ReadHalf { grip: grip };
    }

    /// Return the borrowed read grip.
    pub fn asGrip(): BorrowedGrip {
        return _.grip;
    }

    /// Return the raw read grip.
    pub fn asRawGrip(): RawGrip {
        return _.grip.asRawGrip();
    }

    /// Return the raw POSIX fd.
    pub fn asRawFd(): RawFd {
        return _.grip.asRawFd();
    }

    /// View as `BorrowedReadable`.
    pub fn asReadable(): BorrowedReadable {
        return BorrowedReadable.borrow(_.grip);
    }

    /// Read bytes into `buf`.
    pub fn read(table: *VirtualFdTable, buf: []u8): IoCountResult {
        return _.asReadable().read(table, buf);
    }

    /// Vectored read into `bufs`.
    pub fn readVectored(table: *VirtualFdTable, bufs: []IoSliceMut): IoCountResult {
        return _.asReadable().readVectored(table, bufs);
    }

    /// Read exact bytes into `buf`.
    pub fn readExact(table: *VirtualFdTable, buf: []u8): IoUnitResult {
        return _.asReadable().readExact(table, buf);
    }

    /// Read all remaining bytes until EOF.
    pub fn readToEnd(
        table: *VirtualFdTable,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): IoCountResult {
        return _.asReadable().readToEnd(table, out, allocator);
    }
}

/// A wrapper around the write half of an `AsReadWriteGrip` / `AsReadWriteFd` stream.
/// Mirrors `io_extras::read_write::WriteHalf<'a, RW>`.
pub struct WriteHalf {
    grip: BorrowedGrip,

    /// Create a `WriteHalf` borrowing the write grip of a `BorrowedReadWriteGrip`.
    pub static fn init(rw: BorrowedReadWriteGrip): WriteHalf {
        return WriteHalf { grip: rw.asWriteGrip() };
    }

    /// Create a `WriteHalf` directly from a `BorrowedGrip`.
    pub static fn fromGrip(grip: BorrowedGrip): WriteHalf {
        return WriteHalf { grip: grip };
    }

    /// Return the borrowed write grip.
    pub fn asGrip(): BorrowedGrip {
        return _.grip;
    }

    /// Return the raw write grip.
    pub fn asRawGrip(): RawGrip {
        return _.grip.asRawGrip();
    }

    /// Return the raw POSIX fd.
    pub fn asRawFd(): RawFd {
        return _.grip.asRawFd();
    }

    /// View as `BorrowedWriteable`.
    pub fn asWriteable(): BorrowedWriteable {
        return BorrowedWriteable.borrow(_.grip);
    }

    /// Write bytes from `buf`.
    pub fn write(table: *VirtualFdTable, buf: []const u8): IoCountResult {
        return _.asWriteable().write(table, buf);
    }

    /// Vectored write from `bufs`.
    pub fn writeVectored(table: *VirtualFdTable, bufs: []const IoSlice): IoCountResult {
        return _.asWriteable().writeVectored(table, bufs);
    }

    /// Write all bytes of `buf`.
    pub fn writeAll(table: *VirtualFdTable, buf: []const u8): IoUnitResult {
        return _.asWriteable().writeAll(table, buf);
    }

    /// Flush the write half.
    pub fn flush(table: *VirtualFdTable): IoUnitResult {
        return _.asWriteable().flush(table);
    }
}

/// Split result holding both `ReadHalf` and `WriteHalf` of a read/write stream.
pub struct SplitHalves {
    pub readHalf: ReadHalf,
    pub writeHalf: WriteHalf,
}

/// Split a `BorrowedReadWriteGrip` into `(ReadHalf, WriteHalf)`.
pub fn splitReadWrite(rw: BorrowedReadWriteGrip): SplitHalves {
    return SplitHalves {
        readHalf: ReadHalf.init(rw),
        writeHalf: WriteHalf.init(rw),
    };
}

/// An owned bidirectional stream holding separate or shared read and write grips.
/// Useful for modeling pipes, sockets, stdio pairs, and child process handles.
pub struct ReadWriteStream {
    readGrip: OwnedGrip,
    writeGrip: OwnedGrip,
    symmetric: bool,

    /// Create a symmetric read/write stream backed by a single virtual channel.
    pub static fn openSymmetric(
        table: *VirtualFdTable,
        flags: DescriptorFlags,
        initialData: []const u8,
    ): ReadWriteStream? {
        const fd = table.openChannel(flags, initialData) orelse return null;
        return ReadWriteStream {
            readGrip: OwnedGrip.fromRawFd(fd),
            writeGrip: OwnedGrip.fromRawFd(fd),
            symmetric: true,
        };
    }

    /// Create an asymmetric read/write stream backed by two independent channels (e.g., stdin/stdout pair).
    pub static fn openAsymmetric(
        table: *VirtualFdTable,
        initialReadData: []const u8,
    ): ReadWriteStream? {
        const rFd = table.openChannel(DescriptorFlags.pipe(true, false), initialReadData) orelse return null;
        const wFd = table.openChannel(DescriptorFlags.pipe(false, true), "") orelse {
            * = table.closeFd(rFd);
            return null;
        };
        return ReadWriteStream {
            readGrip: OwnedGrip.fromRawFd(rFd),
            writeGrip: OwnedGrip.fromRawFd(wFd),
            symmetric: false,
        };
    }

    /// Return the `BorrowedReadWriteGrip` view.
    pub fn asReadWriteGrip(): BorrowedReadWriteGrip {
        return BorrowedReadWriteGrip.init(_.readGrip.asGrip(), _.writeGrip.asGrip());
    }

    /// Return the `RawReadWriteGrip` view.
    pub fn asRawReadWriteGrip(): RawReadWriteGrip {
        return RawReadWriteGrip.init(_.readGrip.asRawGrip(), _.writeGrip.asRawGrip());
    }

    /// Borrow the read half.
    pub fn readHalf(): ReadHalf {
        return ReadHalf.fromGrip(_.readGrip.asGrip());
    }

    /// Borrow the write half.
    pub fn writeHalf(): WriteHalf {
        return WriteHalf.fromGrip(_.writeGrip.asGrip());
    }

    /// Split into `(ReadHalf, WriteHalf)`.
    pub fn split(): SplitHalves {
        return splitReadWrite(_.asReadWriteGrip());
    }

    /// Read from the stream.
    pub fn read(table: *VirtualFdTable, buf: []u8): IoCountResult {
        return _.readHalf().read(table, buf);
    }

    /// Write to the stream.
    pub fn write(table: *VirtualFdTable, buf: []const u8): IoCountResult {
        return _.writeHalf().write(table, buf);
    }

    /// Write all bytes to the stream.
    pub fn writeAll(table: *VirtualFdTable, buf: []const u8): IoUnitResult {
        return _.writeHalf().writeAll(table, buf);
    }

    /// Flush the stream.
    pub fn flush(table: *VirtualFdTable): IoUnitResult {
        return _.writeHalf().flush(table);
    }

    /// Shutdown read, write, or both halves on the underlying channel(s).
    pub fn shutdown(*_, table: *VirtualFdTable, how: ShutdownHow): IoUnitResult {
        if (_.symmetric) {
            const ch = table.findChannelMut(_.readGrip.asRawFd()) orelse return IoUnitResult.failKind(.BadDescriptor);
            return ch.shutdown(how);
        }
        switch (how) {
            .Read => {
                const ch = table.findChannelMut(_.readGrip.asRawFd()) orelse return IoUnitResult.failKind(.BadDescriptor);
                return ch.shutdown(.Read);
            },
            .Write => {
                const ch = table.findChannelMut(_.writeGrip.asRawFd()) orelse return IoUnitResult.failKind(.BadDescriptor);
                return ch.shutdown(.Write);
            },
            .Both => {
                const rCh = table.findChannelMut(_.readGrip.asRawFd()) orelse return IoUnitResult.failKind(.BadDescriptor);
                const wCh = table.findChannelMut(_.writeGrip.asRawFd()) orelse return IoUnitResult.failKind(.BadDescriptor);
                const rRes = rCh.shutdown(.Read);
                if (rRes.isErr()) return rRes;
                return wCh.shutdown(.Write);
            },
        }
    }

    /// Close underlying descriptor(s).
    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        if (_.symmetric) {
            const res = _.readGrip.close(table);
            * = _.writeGrip.intoRawGrip();
            return res;
        }
        const rRes = _.readGrip.close(table);
        const wRes = _.writeGrip.close(table);
        if (rRes.isErr()) return rRes;
        return wRes;
    }

    pub fn isSymmetric(): bool {
        return _.symmetric;
    }
}

/// An in-process unidirectional pipe pair (`reader`, `writer`) sharing a single channel.
pub struct PipePair {
    pub reader: OwnedReadable,
    pub writer: OwnedWriteable,

    /// Open a new pipe pair in `table`.
    pub static fn open(table: *VirtualFdTable): PipePair? {
        const fd = table.openChannel(DescriptorFlags.pipe(true, true), "") orelse return null;
        return PipePair {
            reader: OwnedReadable.fromRawFd(fd),
            writer: OwnedWriteable.fromRawFd(fd),
        };
    }

    /// Close both ends of the pipe.
    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        const res = _.reader.close(table);
        * = _.writer.intoRawGrip();
        return res;
    }
}

/// Copy all available bytes from a `BorrowedReadable` to a `BorrowedWriteable`
/// until EOF, returning the total number of bytes copied.
pub fn copyBetweenGrips(
    table: *VirtualFdTable,
    src: BorrowedReadable,
    dst: BorrowedWriteable,
): IoCountResult {
    let total: usize = 0;
    let buf: [1024]u8 = std.mem.zeroes([1024]u8);
    while (true) {
        const r = src.read(table, buf[0..]);
        if (err := r.err) {
            if (err.kind == .Interrupted) continue;
            return IoCountResult.fail(err);
        }
        if (r.count == 0) break;
        const w = dst.writeAll(table, buf[0..r.count]);
        if (err := w.err) {
            return IoCountResult.fail(err);
        }
        total += r.count;
    }
    return IoCountResult.ok(total);
}

/// Copy at most `limit` bytes from `src` to `dst`.
pub fn copyLimitedBetweenGrips(
    table: *VirtualFdTable,
    src: BorrowedReadable,
    dst: BorrowedWriteable,
    limit: usize,
): IoCountResult {
    let remaining = limit;
    let total: usize = 0;
    let buf: [512]u8 = std.mem.zeroes([512]u8);
    while (remaining > 0) {
        const want = if (remaining < buf.len) remaining else buf.len;
        const r = src.read(table, buf[0..want]);
        if (err := r.err) {
            if (err.kind == .Interrupted) continue;
            return IoCountResult.fail(err);
        }
        if (r.count == 0) break;
        const w = dst.writeAll(table, buf[0..r.count]);
        if (err := w.err) {
            return IoCountResult.fail(err);
        }
        total += r.count;
        remaining -= r.count;
    }
    return IoCountResult.ok(total);
}

/// Buffered reader wrapping a `BorrowedReadable` grip with line-reading support.
pub struct BufferedGripReader {
    inner: BorrowedReadable,
    buf: [512]u8,
    pos: usize,
    filled: usize,

    pub static fn init(inner: BorrowedReadable): BufferedGripReader {
        return BufferedGripReader {
            inner: inner,
            buf: std.mem.zeroes([512]u8),
            pos: 0,
            filled: 0,
        };
    }

    /// Fill internal buffer if empty, returning buffered slice.
    pub fn fillBuf(*_, table: *VirtualFdTable): ([]const u8)? {
        if (_.pos >= _.filled) {
            const r = _.inner.read(table, _.buf[0..]);
            if (r.isErr()) return null;
            _.pos = 0;
            _.filled = r.count;
        }
        return _.buf[_.pos.._.filled];
    }

    /// Consume `amt` bytes from the internal buffer.
    pub fn consume(*_, amt: usize) {
        const avail = _.filled - _.pos;
        const step = if (amt < avail) amt else avail;
        _.pos += step;
    }

    /// Read bytes into `out`.
    pub fn read(*_, table: *VirtualFdTable, out: []u8): IoCountResult {
        if (out.len == 0) return IoCountResult.ok(0);
        if (_.pos < _.filled) {
            const avail = _.filled - _.pos;
            const n = if (out.len < avail) out.len else avail;
            @memcpy(out[0..n], _.buf[_.pos.._.pos + n]);
            _.pos += n;
            return IoCountResult.ok(n);
        }
        return _.inner.read(table, out);
    }

    /// Read until delimiter byte `delim` (inclusive) or EOF, appending into `out`.
    pub fn readUntil(
        *_,
        table: *VirtualFdTable,
        delim: u8,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): IoCountResult {
        let total: usize = 0;
        while (true) {
            const avail = _.fillBuf(table) orelse return IoCountResult.failKind(.Other);
            if (avail.len == 0) break;

            let foundIdx: usize? = null;
            let i: usize = 0;
            while (i < avail.len) {
                if (avail[i] == delim) {
                    foundIdx = i;
                    break;
                }
                i += 1;
            }

            if (idx := foundIdx) {
                const take = idx + 1;
                out.appendSlice(allocator, avail[0..take]) catch {
                    return IoCountResult.failKind(.OutOfMemory);
                };
                _.consume(take);
                total += take;
                break;
            } else {
                out.appendSlice(allocator, avail) catch {
                    return IoCountResult.failKind(.OutOfMemory);
                };
                const len = avail.len;
                _.consume(len);
                total += len;
            }
        }
        return IoCountResult.ok(total);
    }

    /// Read a line ending with `\n` (inclusive) or EOF.
    pub fn readLine(
        *_,
        table: *VirtualFdTable,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): IoCountResult {
        return _.readUntil(table, '\n', out, allocator);
    }
}

/// Buffered writer wrapping a `BorrowedWriteable` grip.
pub struct BufferedGripWriter {
    inner: BorrowedWriteable,
    buf: [512]u8,
    len: usize,

    pub static fn init(inner: BorrowedWriteable): BufferedGripWriter {
        return BufferedGripWriter {
            inner: inner,
            buf: std.mem.zeroes([512]u8),
            len: 0,
        };
    }

    pub fn bufferedLen(): usize {
        return _.len;
    }

    pub fn write(*_, table: *VirtualFdTable, data: []const u8): IoCountResult {
        if (data.len == 0) return IoCountResult.ok(0);
        if (_.len + data.len <= _.buf.len) {
            @memcpy(_.buf[_.len.._.len + data.len], data);
            _.len += data.len;
            return IoCountResult.ok(data.len);
        }
        const f = _.flush(table);
        if (err := f.err) return IoCountResult.fail(err);
        if (data.len >= _.buf.len) {
            return _.inner.write(table, data);
        }
        @memcpy(_.buf[0..data.len], data);
        _.len = data.len;
        return IoCountResult.ok(data.len);
    }

    pub fn flush(*_, table: *VirtualFdTable): IoUnitResult {
        if (_.len > 0) {
            const w = _.inner.writeAll(table, _.buf[0.._.len]);
            if (w.isErr()) return w;
            _.len = 0;
        }
        return _.inner.flush(table);
    }
}
