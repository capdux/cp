// packages/io-extras/src/owned.cp — OwnedReadable and OwnedWriteable owning I/O handles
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
    OwnedGrip,
} from "./grip.cp";
import {
    RawHandleOrSocket,
    BorrowedHandleOrSocket,
    OwnedHandleOrSocket,
} from "./windows.cp";
import {
    RawReadable,
    RawWriteable,
} from "./raw.cp";
import {
    BorrowedReadable,
    BorrowedWriteable,
} from "./borrowed.cp";

/// An owning I/O handle that provides `Read` operations and owns its descriptor lifecycle.
/// Mirrors `io_extras::owned::OwnedReadable`.
pub struct OwnedReadable {
    raw: RawReadable,
    closed: bool,

    /// Construct from an `OwnedGrip` (takes ownership).
    pub static fn fromGrip(owned: *OwnedGrip): OwnedReadable {
        const rawGrip = owned.intoRawGrip();
        return OwnedReadable {
            raw: RawReadable.fromRawGrip(rawGrip),
            closed: false,
        };
    }

    /// Construct from a raw `RawGrip`.
    pub static fn fromRawGrip(grip: RawGrip): OwnedReadable {
        return OwnedReadable {
            raw: RawReadable.fromRawGrip(grip),
            closed: false,
        };
    }

    /// Construct from a POSIX `RawFd`.
    pub static fn fromRawFd(fd: RawFd): OwnedReadable {
        return OwnedReadable {
            raw: RawReadable.fromRawFd(fd),
            closed: false,
        };
    }

    /// Construct from a Windows `OwnedHandleOrSocket`.
    pub static fn fromOwnedHandleOrSocket(owned: *OwnedHandleOrSocket): OwnedReadable {
        const hos = owned.intoRawHandleOrSocket();
        return OwnedReadable {
            raw: RawReadable.fromRawHandleOrSocket(hos),
            closed: false,
        };
    }

    /// Borrow as `BorrowedReadable`.
    pub fn asReadable(): BorrowedReadable {
        return BorrowedReadable.borrow(_.asGrip());
    }

    /// Borrow as `BorrowedGrip`.
    pub fn asGrip(): BorrowedGrip {
        return BorrowedGrip.borrowRaw(_.raw.asRawGrip());
    }

    /// Inspect raw grip without releasing ownership.
    pub fn asRawGrip(): RawGrip {
        return _.raw.asRawGrip();
    }

    /// Inspect raw fd without releasing ownership.
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Release ownership into an `OwnedGrip`.
    pub fn intoGrip(*_): OwnedGrip {
        _.closed = true;
        return OwnedGrip.fromRawGrip(_.raw.asRawGrip());
    }

    /// Release ownership and return the raw grip.
    pub fn intoRawGrip(*_): RawGrip {
        _.closed = true;
        return _.raw.asRawGrip();
    }

    /// Release ownership and return the raw fd.
    pub fn intoRawFd(*_): RawFd {
        _.closed = true;
        return _.raw.asRawFd();
    }

    /// Close the owned descriptor in `table`.
    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        if (_.closed) return IoUnitResult.failKind(.ClosedDescriptor);
        _.closed = true;
        return table.closeFd(_.raw.asRawFd());
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Read bytes into `buf`.
    pub fn read(table: *VirtualFdTable, buf: []u8): IoCountResult {
        if (_.closed) return IoCountResult.failKind(.ClosedDescriptor);
        return _.raw.read(table, buf);
    }

    /// Vectored read into `bufs`.
    pub fn readVectored(table: *VirtualFdTable, bufs: []IoSliceMut): IoCountResult {
        if (_.closed) return IoCountResult.failKind(.ClosedDescriptor);
        return _.raw.readVectored(table, bufs);
    }

    /// Read exact bytes to fill `buf`.
    pub fn readExact(table: *VirtualFdTable, buf: []u8): IoUnitResult {
        if (_.closed) return IoUnitResult.failKind(.ClosedDescriptor);
        return _.raw.readExact(table, buf);
    }

    /// Read all remaining bytes until EOF into `out`.
    pub fn readToEnd(
        table: *VirtualFdTable,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): IoCountResult {
        if (_.closed) return IoCountResult.failKind(.ClosedDescriptor);
        return _.raw.readToEnd(table, out, allocator);
    }

    /// Seek underlying descriptor.
    pub fn seek(table: *VirtualFdTable, pos: SeekFrom): IoCountResult {
        if (_.closed) return IoCountResult.failKind(.ClosedDescriptor);
        return _.raw.seek(table, pos);
    }

    /// Duplicate into a new `OwnedReadable`.
    pub fn tryClone(table: *VirtualFdTable): OwnedReadable? {
        if (_.closed) return null;
        let cloned = _.asGrip().tryCloneToOwned(table) orelse return null;
        return OwnedReadable.fromGrip(&cloned);
    }
}

/// An owning I/O handle that provides `Write` operations and owns its descriptor lifecycle.
/// Mirrors `io_extras::owned::OwnedWriteable`.
pub struct OwnedWriteable {
    raw: RawWriteable,
    closed: bool,

    /// Construct from an `OwnedGrip` (takes ownership).
    pub static fn fromGrip(owned: *OwnedGrip): OwnedWriteable {
        const rawGrip = owned.intoRawGrip();
        return OwnedWriteable {
            raw: RawWriteable.fromRawGrip(rawGrip),
            closed: false,
        };
    }

    /// Construct from a raw `RawGrip`.
    pub static fn fromRawGrip(grip: RawGrip): OwnedWriteable {
        return OwnedWriteable {
            raw: RawWriteable.fromRawGrip(grip),
            closed: false,
        };
    }

    /// Construct from a POSIX `RawFd`.
    pub static fn fromRawFd(fd: RawFd): OwnedWriteable {
        return OwnedWriteable {
            raw: RawWriteable.fromRawFd(fd),
            closed: false,
        };
    }

    /// Construct from a Windows `OwnedHandleOrSocket`.
    pub static fn fromOwnedHandleOrSocket(owned: *OwnedHandleOrSocket): OwnedWriteable {
        const hos = owned.intoRawHandleOrSocket();
        return OwnedWriteable {
            raw: RawWriteable.fromRawHandleOrSocket(hos),
            closed: false,
        };
    }

    /// Borrow as `BorrowedWriteable`.
    pub fn asWriteable(): BorrowedWriteable {
        return BorrowedWriteable.borrow(_.asGrip());
    }

    /// Borrow as `BorrowedGrip`.
    pub fn asGrip(): BorrowedGrip {
        return BorrowedGrip.borrowRaw(_.raw.asRawGrip());
    }

    /// Inspect raw grip without releasing ownership.
    pub fn asRawGrip(): RawGrip {
        return _.raw.asRawGrip();
    }

    /// Inspect raw fd without releasing ownership.
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Release ownership into an `OwnedGrip`.
    pub fn intoGrip(*_): OwnedGrip {
        _.closed = true;
        return OwnedGrip.fromRawGrip(_.raw.asRawGrip());
    }

    /// Release ownership and return the raw grip.
    pub fn intoRawGrip(*_): RawGrip {
        _.closed = true;
        return _.raw.asRawGrip();
    }

    /// Release ownership and return the raw fd.
    pub fn intoRawFd(*_): RawFd {
        _.closed = true;
        return _.raw.asRawFd();
    }

    /// Close the owned descriptor in `table`.
    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        if (_.closed) return IoUnitResult.failKind(.ClosedDescriptor);
        _.closed = true;
        return table.closeFd(_.raw.asRawFd());
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Write bytes from `buf`.
    pub fn write(table: *VirtualFdTable, buf: []const u8): IoCountResult {
        if (_.closed) return IoCountResult.failKind(.ClosedDescriptor);
        return _.raw.write(table, buf);
    }

    /// Vectored write from `bufs`.
    pub fn writeVectored(table: *VirtualFdTable, bufs: []const IoSlice): IoCountResult {
        if (_.closed) return IoCountResult.failKind(.ClosedDescriptor);
        return _.raw.writeVectored(table, bufs);
    }

    /// Write all bytes of `buf`.
    pub fn writeAll(table: *VirtualFdTable, buf: []const u8): IoUnitResult {
        if (_.closed) return IoUnitResult.failKind(.ClosedDescriptor);
        return _.raw.writeAll(table, buf);
    }

    /// Flush underlying descriptor.
    pub fn flush(table: *VirtualFdTable): IoUnitResult {
        if (_.closed) return IoUnitResult.failKind(.ClosedDescriptor);
        return _.raw.flush(table);
    }

    /// Seek underlying descriptor.
    pub fn seek(table: *VirtualFdTable, pos: SeekFrom): IoCountResult {
        if (_.closed) return IoCountResult.failKind(.ClosedDescriptor);
        return _.raw.seek(table, pos);
    }

    /// Duplicate into a new `OwnedWriteable`.
    pub fn tryClone(table: *VirtualFdTable): OwnedWriteable? {
        if (_.closed) return null;
        let cloned = _.asGrip().tryCloneToOwned(table) orelse return null;
        return OwnedWriteable.fromGrip(&cloned);
    }
}
