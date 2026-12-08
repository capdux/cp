// packages/io-extras/src/raw.cp — RawReadable and RawWriteable non-owning I/O handles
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
    VirtualFdTable,
} from "./types.cp";
import {
    RawGrip,
    BorrowedGrip,
} from "./grip.cp";
import {
    RawHandleOrSocket,
} from "./windows.cp";

/// Non-owning raw I/O handle providing `read`, `readVectored`, `readExact`, and `readToEnd`.
/// Mirrors `io_extras::raw::RawReadable`.
pub struct RawReadable {
    raw: RawGrip,

    /// Construct from a `RawGrip`.
    pub static fn fromRawGrip(grip: RawGrip): RawReadable {
        return RawReadable { raw: grip };
    }

    /// Construct from a POSIX `RawFd`.
    pub static fn fromRawFd(fd: RawFd): RawReadable {
        return RawReadable { raw: RawGrip.fromRawFd(fd) };
    }

    /// Construct from a Windows `RawHandleOrSocket`.
    pub static fn fromRawHandleOrSocket(hos: RawHandleOrSocket): RawReadable {
        return RawReadable { raw: RawGrip.fromRawHandleOrSocket(hos) };
    }

    /// Access the underlying `RawGrip`.
    pub fn asRawGrip(): RawGrip {
        return _.raw;
    }

    /// Access the underlying `RawFd`.
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Consume and return the underlying `RawGrip`.
    pub fn intoRawGrip(): RawGrip {
        return _.raw;
    }

    /// Consume and return the underlying `RawFd`.
    pub fn intoRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Access the underlying Windows `RawHandleOrSocket` if Windows-backed.
    pub fn asRawHandleOrSocket(): RawHandleOrSocket? {
        return _.raw.asRawHandleOrSocket();
    }

    /// Read bytes into `buf` from the descriptor in `table`.
    pub fn read(table: *VirtualFdTable, buf: []u8): IoCountResult {
        return table.readFd(_.raw.asRawFd(), buf);
    }

    /// Vectored read into multiple `IoSliceMut` buffers.
    pub fn readVectored(table: *VirtualFdTable, bufs: []IoSliceMut): IoCountResult {
        let total: usize = 0;
        let i: usize = 0;
        while (i < bufs.len) {
            if (bufs[i].len() > 0) {
                const res = table.readFd(_.raw.asRawFd(), bufs[i].data);
                if (res.isErr()) {
                    if (total > 0) return IoCountResult.ok(total);
                    return res;
                }
                total += res.count;
                if (res.count < bufs[i].len()) break;
            }
            i += 1;
        }
        return IoCountResult.ok(total);
    }

    /// Read the exact number of bytes required to fill `buf`.
    /// Fails with `UnexpectedEof` if EOF is reached before `buf` is filled.
    pub fn readExact(table: *VirtualFdTable, buf: []u8): IoUnitResult {
        let filled: usize = 0;
        while (filled < buf.len) {
            const res = table.readFd(_.raw.asRawFd(), buf[filled..]);
            if (err := res.err) {
                if (err.kind == .Interrupted) continue;
                return IoUnitResult.fail(err);
            }
            if (res.count == 0) {
                return IoUnitResult.failKind(.UnexpectedEof);
            }
            filled += res.count;
        }
        return IoUnitResult.ok();
    }

    /// Read all remaining bytes until EOF, appending into `out`.
    pub fn readToEnd(
        table: *VirtualFdTable,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): IoCountResult {
        let total: usize = 0;
        let chunk: [512]u8 = std.mem.zeroes([512]u8);
        while (true) {
            const res = table.readFd(_.raw.asRawFd(), chunk[0..]);
            if (err := res.err) {
                if (err.kind == .Interrupted) continue;
                return IoCountResult.fail(err);
            }
            if (res.count == 0) break;
            out.appendSlice(allocator, chunk[0..res.count]) catch {
                return IoCountResult.failKind(.OutOfMemory);
            };
            total += res.count;
        }
        return IoCountResult.ok(total);
    }

    /// Seek the underlying descriptor if seekable.
    pub fn seek(table: *VirtualFdTable, pos: SeekFrom): IoCountResult {
        return table.seekFd(_.raw.asRawFd(), pos);
    }

    /// Returns true if `isReadVectored` is supported.
    pub fn isReadVectored(): bool {
        return true;
    }

    pub fn equals(other: RawReadable): bool {
        return _.raw.equals(other.raw);
    }
}

/// Non-owning raw I/O handle providing `write`, `writeVectored`, `writeAll`, and `flush`.
/// Mirrors `io_extras::raw::RawWriteable`.
pub struct RawWriteable {
    raw: RawGrip,

    /// Construct from a `RawGrip`.
    pub static fn fromRawGrip(grip: RawGrip): RawWriteable {
        return RawWriteable { raw: grip };
    }

    /// Construct from a POSIX `RawFd`.
    pub static fn fromRawFd(fd: RawFd): RawWriteable {
        return RawWriteable { raw: RawGrip.fromRawFd(fd) };
    }

    /// Construct from a Windows `RawHandleOrSocket`.
    pub static fn fromRawHandleOrSocket(hos: RawHandleOrSocket): RawWriteable {
        return RawWriteable { raw: RawGrip.fromRawHandleOrSocket(hos) };
    }

    /// Access the underlying `RawGrip`.
    pub fn asRawGrip(): RawGrip {
        return _.raw;
    }

    /// Access the underlying `RawFd`.
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Consume and return the underlying `RawGrip`.
    pub fn intoRawGrip(): RawGrip {
        return _.raw;
    }

    /// Consume and return the underlying `RawFd`.
    pub fn intoRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Access the underlying Windows `RawHandleOrSocket` if Windows-backed.
    pub fn asRawHandleOrSocket(): RawHandleOrSocket? {
        return _.raw.asRawHandleOrSocket();
    }

    /// Write bytes from `buf` to the descriptor in `table`.
    pub fn write(table: *VirtualFdTable, buf: []const u8): IoCountResult {
        return table.writeFd(_.raw.asRawFd(), buf);
    }

    /// Vectored write from multiple `IoSlice` buffers.
    pub fn writeVectored(table: *VirtualFdTable, bufs: []const IoSlice): IoCountResult {
        let total: usize = 0;
        let i: usize = 0;
        while (i < bufs.len) {
            if (bufs[i].len() > 0) {
                const res = table.writeFd(_.raw.asRawFd(), bufs[i].data);
                if (res.isErr()) {
                    if (total > 0) return IoCountResult.ok(total);
                    return res;
                }
                total += res.count;
                if (res.count < bufs[i].len()) break;
            }
            i += 1;
        }
        return IoCountResult.ok(total);
    }

    /// Write every byte of `buf` to the descriptor.
    pub fn writeAll(table: *VirtualFdTable, buf: []const u8): IoUnitResult {
        let written: usize = 0;
        while (written < buf.len) {
            const res = table.writeFd(_.raw.asRawFd(), buf[written..]);
            if (err := res.err) {
                if (err.kind == .Interrupted) continue;
                return IoUnitResult.fail(err);
            }
            if (res.count == 0) {
                return IoUnitResult.failKind(.WriteZero);
            }
            written += res.count;
        }
        return IoUnitResult.ok();
    }

    /// Write all slices in `bufs` sequentially.
    pub fn writeAllVectored(table: *VirtualFdTable, bufs: []const IoSlice): IoUnitResult {
        let i: usize = 0;
        while (i < bufs.len) {
            const res = _.writeAll(table, bufs[i].data);
            if (res.isErr()) return res;
            i += 1;
        }
        return IoUnitResult.ok();
    }

    /// Flush the descriptor.
    pub fn flush(table: *VirtualFdTable): IoUnitResult {
        return table.flushFd(_.raw.asRawFd());
    }

    /// Seek the underlying descriptor if seekable.
    pub fn seek(table: *VirtualFdTable, pos: SeekFrom): IoCountResult {
        return table.seekFd(_.raw.asRawFd(), pos);
    }

    /// Returns true if `isWriteVectored` is supported.
    pub fn isWriteVectored(): bool {
        return true;
    }

    pub fn equals(other: RawWriteable): bool {
        return _.raw.equals(other.raw);
    }
}
