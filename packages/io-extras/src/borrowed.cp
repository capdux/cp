// packages/io-extras/src/borrowed.cp — BorrowedReadable and BorrowedWriteable safe borrowed I/O handles
const std = @import("std");
import {
    RawFd,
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
    BorrowedHandleOrSocket,
} from "./windows.cp";
import {
    RawReadable,
    RawWriteable,
} from "./raw.cp";

/// A borrowed I/O handle that provides safe `read`, `readVectored`, `readExact`, and `readToEnd`.
/// Mirrors `io_extras::borrowed::BorrowedReadable<'a>`.
pub struct BorrowedReadable {
    raw: RawReadable,

    /// Create a `BorrowedReadable` from a `BorrowedGrip`.
    pub static fn borrow(grip: BorrowedGrip): BorrowedReadable {
        return BorrowedReadable {
            raw: RawReadable.fromRawGrip(grip.asRawGrip()),
        };
    }

    /// Create a `BorrowedReadable` directly from a POSIX `RawFd`.
    pub static fn borrowRawFd(fd: RawFd): BorrowedReadable {
        return BorrowedReadable {
            raw: RawReadable.fromRawFd(fd),
        };
    }

    /// Create a `BorrowedReadable` from a Windows `BorrowedHandleOrSocket`.
    pub static fn borrowHandleOrSocket(b: BorrowedHandleOrSocket): BorrowedReadable {
        return BorrowedReadable {
            raw: RawReadable.fromRawHandleOrSocket(b.asRawHandleOrSocket()),
        };
    }

    /// Return the borrowed grip (`AsGrip`).
    pub fn asGrip(): BorrowedGrip {
        return BorrowedGrip.borrowRaw(_.raw.asRawGrip());
    }

    /// Return the underlying `RawGrip` (`AsRawGrip`).
    pub fn asRawGrip(): RawGrip {
        return _.raw.asRawGrip();
    }

    /// Return the underlying POSIX `RawFd` (`AsRawFd`).
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Return the underlying Windows `BorrowedHandleOrSocket` if Windows-backed.
    pub fn asHandleOrSocket(): BorrowedHandleOrSocket? {
        const hos = _.raw.asRawHandleOrSocket() orelse return null;
        return BorrowedHandleOrSocket.borrowRaw(hos);
    }

    /// Read bytes into `buf`.
    pub fn read(table: *VirtualFdTable, buf: []u8): IoCountResult {
        return _.raw.read(table, buf);
    }

    /// Vectored read into multiple `IoSliceMut` buffers.
    pub fn readVectored(table: *VirtualFdTable, bufs: []IoSliceMut): IoCountResult {
        return _.raw.readVectored(table, bufs);
    }

    /// Read exact bytes to fill `buf`.
    pub fn readExact(table: *VirtualFdTable, buf: []u8): IoUnitResult {
        return _.raw.readExact(table, buf);
    }

    /// Read all remaining bytes until EOF into `out`.
    pub fn readToEnd(
        table: *VirtualFdTable,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): IoCountResult {
        return _.raw.readToEnd(table, out, allocator);
    }

    /// Seek underlying descriptor.
    pub fn seek(table: *VirtualFdTable, pos: SeekFrom): IoCountResult {
        return _.raw.seek(table, pos);
    }

    pub fn isReadVectored(): bool {
        return _.raw.isReadVectored();
    }

    pub fn equals(other: BorrowedReadable): bool {
        return _.raw.equals(other.raw);
    }
}

/// A borrowed I/O handle that provides safe `write`, `writeVectored`, `writeAll`, and `flush`.
/// Mirrors `io_extras::borrowed::BorrowedWriteable<'a>`.
pub struct BorrowedWriteable {
    raw: RawWriteable,

    /// Create a `BorrowedWriteable` from a `BorrowedGrip`.
    pub static fn borrow(grip: BorrowedGrip): BorrowedWriteable {
        return BorrowedWriteable {
            raw: RawWriteable.fromRawGrip(grip.asRawGrip()),
        };
    }

    /// Create a `BorrowedWriteable` directly from a POSIX `RawFd`.
    pub static fn borrowRawFd(fd: RawFd): BorrowedWriteable {
        return BorrowedWriteable {
            raw: RawWriteable.fromRawFd(fd),
        };
    }

    /// Create a `BorrowedWriteable` from a Windows `BorrowedHandleOrSocket`.
    pub static fn borrowHandleOrSocket(b: BorrowedHandleOrSocket): BorrowedWriteable {
        return BorrowedWriteable {
            raw: RawWriteable.fromRawHandleOrSocket(b.asRawHandleOrSocket()),
        };
    }

    /// Return the borrowed grip (`AsGrip`).
    pub fn asGrip(): BorrowedGrip {
        return BorrowedGrip.borrowRaw(_.raw.asRawGrip());
    }

    /// Return the underlying `RawGrip` (`AsRawGrip`).
    pub fn asRawGrip(): RawGrip {
        return _.raw.asRawGrip();
    }

    /// Return the underlying POSIX `RawFd` (`AsRawFd`).
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Return the underlying Windows `BorrowedHandleOrSocket` if Windows-backed.
    pub fn asHandleOrSocket(): BorrowedHandleOrSocket? {
        const hos = _.raw.asRawHandleOrSocket() orelse return null;
        return BorrowedHandleOrSocket.borrowRaw(hos);
    }

    /// Write bytes from `buf`.
    pub fn write(table: *VirtualFdTable, buf: []const u8): IoCountResult {
        return _.raw.write(table, buf);
    }

    /// Vectored write from multiple `IoSlice` buffers.
    pub fn writeVectored(table: *VirtualFdTable, bufs: []const IoSlice): IoCountResult {
        return _.raw.writeVectored(table, bufs);
    }

    /// Write all bytes of `buf`.
    pub fn writeAll(table: *VirtualFdTable, buf: []const u8): IoUnitResult {
        return _.raw.writeAll(table, buf);
    }

    /// Write all slices in `bufs`.
    pub fn writeAllVectored(table: *VirtualFdTable, bufs: []const IoSlice): IoUnitResult {
        return _.raw.writeAllVectored(table, bufs);
    }

    /// Flush underlying descriptor.
    pub fn flush(table: *VirtualFdTable): IoUnitResult {
        return _.raw.flush(table);
    }

    /// Seek underlying descriptor.
    pub fn seek(table: *VirtualFdTable, pos: SeekFrom): IoCountResult {
        return _.raw.seek(table, pos);
    }

    pub fn isWriteVectored(): bool {
        return _.raw.isWriteVectored();
    }

    pub fn equals(other: BorrowedWriteable): bool {
        return _.raw.equals(other.raw);
    }
}
