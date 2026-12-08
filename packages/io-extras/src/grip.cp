// packages/io-extras/src/grip.cp — Cross-platform RawGrip, BorrowedGrip, OwnedGrip, and ReadWriteGrip abstractions
const std = @import("std");
import {
    RawFd,
    RawHandle,
    RawSocket,
    INVALID_RAW_FD,
    STDIN_FD,
    STDOUT_FD,
    STDERR_FD,
    IoUnitResult,
    VirtualFdTable,
} from "./types.cp";
import {
    RawHandleOrSocket,
    BorrowedHandleOrSocket,
    OwnedHandleOrSocket,
} from "./windows.cp";

/// Platform backend kind for a `RawGrip`.
pub enum GripPlatform {
    PosixFd,
    WindowsHandleOrSocket,
}

/// Cross-platform raw grip (mirrors `io_extras::grip::RawGrip`).
/// Unifies POSIX `RawFd` and Windows `RawHandleOrSocket` under a single value type.
pub struct RawGrip {
    pub platform: GripPlatform,
    pub fd: RawFd,
    pub win: RawHandleOrSocket,

    /// Create a POSIX `RawGrip` from a `RawFd`.
    pub static fn fromRawFd(fd: RawFd): RawGrip {
        return RawGrip {
            platform: .PosixFd,
            fd: fd,
            win: RawHandleOrSocket.unownedFromRawHandle(0),
        };
    }

    /// Create a Windows `RawGrip` from a `RawHandleOrSocket`.
    pub static fn fromRawHandleOrSocket(hos: RawHandleOrSocket): RawGrip {
        return RawGrip {
            platform: .WindowsHandleOrSocket,
            fd: hos.toVirtualFd(),
            win: hos,
        };
    }

    /// Create a Windows `RawGrip` from a `RawHandle`.
    pub static fn fromRawHandle(h: RawHandle): RawGrip {
        return RawGrip.fromRawHandleOrSocket(RawHandleOrSocket.unownedFromRawHandle(h));
    }

    /// Create a Windows `RawGrip` from a `RawSocket`.
    pub static fn fromRawSocket(s: RawSocket): RawGrip {
        return RawGrip.fromRawHandleOrSocket(RawHandleOrSocket.unownedFromRawSocket(s));
    }

    /// Standard input raw grip.
    pub static fn stdin(): RawGrip {
        return RawGrip.fromRawFd(STDIN_FD);
    }

    /// Standard output raw grip.
    pub static fn stdout(): RawGrip {
        return RawGrip.fromRawFd(STDOUT_FD);
    }

    /// Standard error raw grip.
    pub static fn stderr(): RawGrip {
        return RawGrip.fromRawFd(STDERR_FD);
    }

    /// Extract the POSIX `RawFd` (or virtual fd for Windows grips).
    pub fn asRawFd(): RawFd {
        return _.fd;
    }

    /// Extract the Windows `RawHandleOrSocket` if this is a Windows grip.
    pub fn asRawHandleOrSocket(): RawHandleOrSocket? {
        if (_.platform == .WindowsHandleOrSocket) return _.win;
        return null;
    }

    /// Returns true if this grip represents a valid non-sentinel descriptor.
    pub fn isValid(): bool {
        return switch (_.platform) {
            .PosixFd => _.fd >= 0,
            .WindowsHandleOrSocket => !_.win.isNullOrInvalid(),
        };
    }

    /// Value equality comparison.
    pub fn equals(other: RawGrip): bool {
        if (_.platform != other.platform) return false;
        return switch (_.platform) {
            .PosixFd => _.fd == other.fd,
            .WindowsHandleOrSocket => _.win.equals(other.win),
        };
    }
}

/// Cross-platform borrowed grip (mirrors `io_extras::grip::BorrowedGrip`).
pub struct BorrowedGrip {
    raw: RawGrip,

    /// Borrow a `RawGrip`.
    pub static fn borrowRaw(raw: RawGrip): BorrowedGrip {
        return BorrowedGrip { raw: raw };
    }

    /// Borrow a POSIX `RawFd`.
    pub static fn borrowRawFd(fd: RawFd): BorrowedGrip {
        return BorrowedGrip { raw: RawGrip.fromRawFd(fd) };
    }

    /// Borrow a Windows `BorrowedHandleOrSocket`.
    pub static fn borrowHandleOrSocket(b: BorrowedHandleOrSocket): BorrowedGrip {
        return BorrowedGrip {
            raw: RawGrip.fromRawHandleOrSocket(b.asRawHandleOrSocket()),
        };
    }

    /// Standard input borrowed grip.
    pub static fn stdin(): BorrowedGrip {
        return BorrowedGrip { raw: RawGrip.stdin() };
    }

    /// Standard output borrowed grip.
    pub static fn stdout(): BorrowedGrip {
        return BorrowedGrip { raw: RawGrip.stdout() };
    }

    /// Standard error borrowed grip.
    pub static fn stderr(): BorrowedGrip {
        return BorrowedGrip { raw: RawGrip.stderr() };
    }

    /// Access the underlying `RawGrip`.
    pub fn asRawGrip(): RawGrip {
        return _.raw;
    }

    /// Access the underlying POSIX `RawFd`.
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Access the underlying Windows `BorrowedHandleOrSocket` if Windows-backed.
    pub fn asHandleOrSocket(): BorrowedHandleOrSocket? {
        const hos = _.raw.asRawHandleOrSocket() orelse return null;
        return BorrowedHandleOrSocket.borrowRaw(hos);
    }

    /// Duplicate into an `OwnedGrip` via the virtual descriptor table.
    pub fn tryCloneToOwned(table: *VirtualFdTable): OwnedGrip? {
        const dupFd = table.duplicate(_.raw.asRawFd()) orelse return null;
        if (_.raw.platform == .WindowsHandleOrSocket) {
            const dupVal: usize = @intCast(dupFd);
            if (_.raw.win.isSocket()) {
                return OwnedGrip.fromRawGrip(RawGrip.fromRawSocket(dupVal));
            }
            return OwnedGrip.fromRawGrip(RawGrip.fromRawHandle(dupVal));
        }
        return OwnedGrip.fromRawFd(dupFd);
    }

    pub fn isValid(): bool {
        return _.raw.isValid();
    }

    pub fn equals(other: BorrowedGrip): bool {
        return _.raw.equals(other.raw);
    }
}

/// Cross-platform owned grip (mirrors `io_extras::grip::OwnedGrip`).
pub struct OwnedGrip {
    raw: RawGrip,
    closed: bool,

    /// Take ownership of a `RawGrip`.
    pub static fn fromRawGrip(raw: RawGrip): OwnedGrip {
        return OwnedGrip { raw: raw, closed: false };
    }

    /// Take ownership of a POSIX `RawFd`.
    pub static fn fromRawFd(fd: RawFd): OwnedGrip {
        return OwnedGrip { raw: RawGrip.fromRawFd(fd), closed: false };
    }

    /// Take ownership of a Windows `OwnedHandleOrSocket`.
    pub static fn fromOwnedHandleOrSocket(owned: *OwnedHandleOrSocket): OwnedGrip {
        const raw = owned.intoRawHandleOrSocket();
        return OwnedGrip {
            raw: RawGrip.fromRawHandleOrSocket(raw),
            closed: false,
        };
    }

    /// Borrow as `BorrowedGrip`.
    pub fn asGrip(): BorrowedGrip {
        return BorrowedGrip.borrowRaw(_.raw);
    }

    /// Inspect the raw grip without releasing ownership.
    pub fn asRawGrip(): RawGrip {
        return _.raw;
    }

    /// Inspect the raw fd without releasing ownership.
    pub fn asRawFd(): RawFd {
        return _.raw.asRawFd();
    }

    /// Consume ownership and return the underlying `RawGrip`.
    pub fn intoRawGrip(*_): RawGrip {
        _.closed = true;
        return _.raw;
    }

    /// Consume ownership and return the underlying `RawFd`.
    pub fn intoRawFd(*_): RawFd {
        _.closed = true;
        return _.raw.asRawFd();
    }

    /// Returns true if this grip has already been closed or moved out.
    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Close the descriptor in `table`.
    pub fn close(*_, table: *VirtualFdTable): IoUnitResult {
        if (_.closed) return IoUnitResult.failKind(.ClosedDescriptor);
        _.closed = true;
        return table.closeFd(_.raw.asRawFd());
    }

    /// Clone into a new `OwnedGrip` sharing the underlying channel data.
    pub fn tryClone(table: *VirtualFdTable): OwnedGrip? {
        if (_.closed) return null;
        return _.asGrip().tryCloneToOwned(table);
    }
}

/// Pair of raw grips representing separate read and write descriptors
/// (mirrors `AsRawReadWriteGrip`).
pub struct RawReadWriteGrip {
    pub readGrip: RawGrip,
    pub writeGrip: RawGrip,

    pub static fn init(readGrip: RawGrip, writeGrip: RawGrip): RawReadWriteGrip {
        return RawReadWriteGrip {
            readGrip: readGrip,
            writeGrip: writeGrip,
        };
    }

    /// Create a symmetric pair where read and write share the same grip (e.g., socket/file).
    pub static fn symmetric(grip: RawGrip): RawReadWriteGrip {
        return RawReadWriteGrip {
            readGrip: grip,
            writeGrip: grip,
        };
    }

    pub fn asRawReadGrip(): RawGrip {
        return _.readGrip;
    }

    pub fn asRawWriteGrip(): RawGrip {
        return _.writeGrip;
    }

    pub fn isSymmetric(): bool {
        return _.readGrip.equals(_.writeGrip);
    }

    pub fn borrow(): BorrowedReadWriteGrip {
        return BorrowedReadWriteGrip {
            readGrip: BorrowedGrip.borrowRaw(_.readGrip),
            writeGrip: BorrowedGrip.borrowRaw(_.writeGrip),
        };
    }
}

/// Pair of borrowed grips representing separate read and write descriptors
/// (mirrors `AsReadWriteGrip`).
pub struct BorrowedReadWriteGrip {
    pub readGrip: BorrowedGrip,
    pub writeGrip: BorrowedGrip,

    pub static fn init(readGrip: BorrowedGrip, writeGrip: BorrowedGrip): BorrowedReadWriteGrip {
        return BorrowedReadWriteGrip {
            readGrip: readGrip,
            writeGrip: writeGrip,
        };
    }

    pub static fn symmetric(grip: BorrowedGrip): BorrowedReadWriteGrip {
        return BorrowedReadWriteGrip {
            readGrip: grip,
            writeGrip: grip,
        };
    }

    pub fn asReadGrip(): BorrowedGrip {
        return _.readGrip;
    }

    pub fn asWriteGrip(): BorrowedGrip {
        return _.writeGrip;
    }

    pub fn asRawReadWriteGrip(): RawReadWriteGrip {
        return RawReadWriteGrip.init(_.readGrip.asRawGrip(), _.writeGrip.asRawGrip());
    }
}
