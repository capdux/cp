// packages/io-extras/src/types.cp — Core I/O types, errors, slices, and portable virtual descriptor table
const std = @import("std");

/// POSIX file descriptor integer type (`c_int` / `i32`).
pub const RawFd = i32;

/// Windows raw handle value (opaque integer representation of `HANDLE`).
pub const RawHandle = usize;

/// Windows raw socket value (opaque integer representation of `SOCKET`).
pub const RawSocket = usize;

/// Invalid POSIX file descriptor sentinel (`-1`).
pub const INVALID_RAW_FD: RawFd = -1;

/// Invalid Windows handle sentinel (`INVALID_HANDLE_VALUE`).
pub const INVALID_RAW_HANDLE: RawHandle = std.math.maxInt(usize);

/// Invalid Windows socket sentinel (`INVALID_SOCKET`).
pub const INVALID_RAW_SOCKET: RawSocket = std.math.maxInt(usize);

/// Standard POSIX file descriptors.
pub const STDIN_FD: RawFd = 0;
pub const STDOUT_FD: RawFd = 1;
pub const STDERR_FD: RawFd = 2;

/// Classification of I/O errors across POSIX and Windows grips.
pub enum IoErrorKind {
    NotFound,
    PermissionDenied,
    ConnectionRefused,
    ConnectionReset,
    ConnectionAborted,
    NotConnected,
    AddrInUse,
    AddrNotAvailable,
    BrokenPipe,
    AlreadyExists,
    WouldBlock,
    InvalidInput,
    InvalidData,
    TimedOut,
    WriteZero,
    Interrupted,
    Unsupported,
    UnexpectedEof,
    OutOfMemory,
    BadDescriptor,
    ClosedDescriptor,
    Other,

    pub fn message(): []const u8 {
        return switch (_) {
            .NotFound => "entity not found",
            .PermissionDenied => "permission denied",
            .ConnectionRefused => "connection refused",
            .ConnectionReset => "connection reset",
            .ConnectionAborted => "connection aborted",
            .NotConnected => "not connected",
            .AddrInUse => "address in use",
            .AddrNotAvailable => "address not available",
            .BrokenPipe => "broken pipe",
            .AlreadyExists => "entity already exists",
            .WouldBlock => "operation would block",
            .InvalidInput => "invalid input parameter",
            .InvalidData => "invalid data",
            .TimedOut => "timed out",
            .WriteZero => "write zero",
            .Interrupted => "operation interrupted",
            .Unsupported => "unsupported operation",
            .UnexpectedEof => "failed to fill whole buffer",
            .OutOfMemory => "out of memory",
            .BadDescriptor => "bad file descriptor",
            .ClosedDescriptor => "descriptor already closed",
            .Other => "other I/O error",
        };
    }

    pub fn isRetryable(): bool {
        return switch (_) {
            .Interrupted, .WouldBlock => true,
            else => false,
        };
    }
}

/// Structured I/O error with kind, optional OS errno, and static message.
pub struct IoError {
    pub kind: IoErrorKind,
    pub osCode: i32,
    pub detail: []const u8,

    pub static fn init(kind: IoErrorKind): IoError {
        return IoError {
            kind: kind,
            osCode: 0,
            detail: kind.message(),
        };
    }

    pub static fn withDetail(kind: IoErrorKind, detail: []const u8): IoError {
        return IoError {
            kind: kind,
            osCode: 0,
            detail: detail,
        };
    }

    pub static fn fromOsError(osCode: i32, kind: IoErrorKind): IoError {
        return IoError {
            kind: kind,
            osCode: osCode,
            detail: kind.message(),
        };
    }

    pub fn isKind(k: IoErrorKind): bool {
        return _.kind == k;
    }

    pub fn rawOsError(): i32? {
        if (_.osCode == 0) return null;
        return _.osCode;
    }
}

/// Result of an I/O operation yielding a byte count (`usize`).
pub struct IoCountResult {
    pub count: usize,
    pub err: IoError?,

    pub static fn ok(n: usize): IoCountResult {
        return IoCountResult { count: n, err: null };
    }

    pub static fn fail(e: IoError): IoCountResult {
        return IoCountResult { count: 0, err: e };
    }

    pub static fn failKind(k: IoErrorKind): IoCountResult {
        return IoCountResult { count: 0, err: IoError.init(k) };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn unwrap(): usize {
        return _.count;
    }
}

/// Result of an I/O operation returning nothing on success (e.g., `flush`, `writeAll`, `close`).
pub struct IoUnitResult {
    pub err: IoError?,

    pub static fn ok(): IoUnitResult {
        return IoUnitResult { err: null };
    }

    pub static fn fail(e: IoError): IoUnitResult {
        return IoUnitResult { err: e };
    }

    pub static fn failKind(k: IoErrorKind): IoUnitResult {
        return IoUnitResult { err: IoError.init(k) };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }
}

/// Read-only vectored I/O buffer slice (mirrors `std::io::IoSlice`).
pub struct IoSlice {
    pub data: []const u8,

    pub static fn init(buf: []const u8): IoSlice {
        return IoSlice { data: buf };
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.data;
    }

    pub fn advance(*_, n: usize) {
        if (n >= _.data.len) {
            _.data = _.data[_.data.len..];
        } else {
            _.data = _.data[n..];
        }
    }
}

/// Mutable vectored I/O buffer slice (mirrors `std::io::IoSliceMut`).
pub struct IoSliceMut {
    pub data: []u8,

    pub static fn init(buf: []u8): IoSliceMut {
        return IoSliceMut { data: buf };
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.data;
    }

    pub fn asSliceMut(*_): []u8 {
        return _.data;
    }

    pub fn advance(*_, n: usize) {
        if (n >= _.data.len) {
            _.data = _.data[_.data.len..];
        } else {
            _.data = _.data[n..];
        }
    }
}

/// Seek origin for seekable grips (mirrors `std::io::SeekFrom`).
pub enum SeekFromTag {
    Start,
    End,
    Current,
}

pub struct SeekFrom {
    pub tag: SeekFromTag,
    pub offset: i64,

    pub static fn start(pos: u64): SeekFrom {
        return SeekFrom { tag: .Start, offset: @intCast(pos) };
    }

    pub static fn end(delta: i64): SeekFrom {
        return SeekFrom { tag: .End, offset: delta };
    }

    pub static fn current(delta: i64): SeekFrom {
        return SeekFrom { tag: .Current, offset: delta };
    }
}

/// Direction of a shutdown operation on a socket-like grip.
pub enum ShutdownHow {
    Read,
    Write,
    Both,
}

/// Access permissions for a descriptor in the portable virtual descriptor table.
pub struct DescriptorFlags {
    pub readable: bool,
    pub writeable: bool,
    pub seekable: bool,
    pub isSocket: bool,
    pub isConsole: bool,
    pub nonBlocking: bool,

    pub static fn readOnly(): DescriptorFlags {
        return DescriptorFlags {
            readable: true,
            writeable: false,
            seekable: true,
            isSocket: false,
            isConsole: false,
            nonBlocking: false,
        };
    }

    pub static fn writeOnly(): DescriptorFlags {
        return DescriptorFlags {
            readable: false,
            writeable: true,
            seekable: true,
            isSocket: false,
            isConsole: false,
            nonBlocking: false,
        };
    }

    pub static fn readWrite(): DescriptorFlags {
        return DescriptorFlags {
            readable: true,
            writeable: true,
            seekable: true,
            isSocket: false,
            isConsole: false,
            nonBlocking: false,
        };
    }

    pub static fn socket(): DescriptorFlags {
        return DescriptorFlags {
            readable: true,
            writeable: true,
            seekable: false,
            isSocket: true,
            isConsole: false,
            nonBlocking: false,
        };
    }

    pub static fn console(readable: bool, writeable: bool): DescriptorFlags {
        return DescriptorFlags {
            readable: readable,
            writeable: writeable,
            seekable: false,
            isSocket: false,
            isConsole: true,
            nonBlocking: false,
        };
    }

    pub static fn pipe(readable: bool, writeable: bool): DescriptorFlags {
        return DescriptorFlags {
            readable: readable,
            writeable: writeable,
            seekable: false,
            isSocket: false,
            isConsole: false,
            nonBlocking: false,
        };
    }
}

/// In-memory byte buffer backing a portable virtual descriptor.
/// Allows `RawReadable`, `RawWriteable`, `BorrowedReadable`, `BorrowedWriteable`,
/// `OwnedReadable`, `OwnedWriteable`, and `ReadHalf`/`WriteHalf` to execute real
/// I/O operations portably without requiring host OS pipes or temporary files.
pub struct VirtualChannel {
    pub fd: RawFd,
    pub open: bool,
    pub flags: DescriptorFlags,
    pub readClosed: bool,
    pub writeClosed: bool,
    pub refCount: usize,
    pub readPos: usize,
    pub writePos: usize,
    pub flushCount: usize,
    pub data: std.ArrayListUnmanaged(u8),

    pub static fn init(fd: RawFd, flags: DescriptorFlags): VirtualChannel {
        return VirtualChannel {
            fd: fd,
            open: true,
            flags: flags,
            readClosed: false,
            writeClosed: false,
            refCount: 1,
            readPos: 0,
            writePos: 0,
            flushCount: 0,
            data: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.data.deinit(allocator);
        _.open = false;
        _.refCount = 0;
    }

    pub fn remainingToRead(): usize {
        if (_.readPos >= _.data.items.len) return 0;
        return _.data.items.len - _.readPos;
    }

    pub fn readBytes(*_, out: []u8): IoCountResult {
        if (!_.open) return IoCountResult.failKind(.ClosedDescriptor);
        if (!_.flags.readable) return IoCountResult.failKind(.PermissionDenied);
        if (_.readClosed) return IoCountResult.ok(0);
        if (out.len == 0) return IoCountResult.ok(0);
        const avail = _.remainingToRead();
        if (avail == 0) {
            if (_.flags.nonBlocking and !_.writeClosed) {
                return IoCountResult.failKind(.WouldBlock);
            }
            return IoCountResult.ok(0);
        }
        const n = if (out.len < avail) out.len else avail;
        @memcpy(out[0..n], _.data.items[_.readPos.._.readPos + n]);
        _.readPos += n;
        return IoCountResult.ok(n);
    }

    pub fn writeBytes(*_, input: []const u8, allocator: std.mem.Allocator): IoCountResult {
        if (!_.open) return IoCountResult.failKind(.ClosedDescriptor);
        if (!_.flags.writeable) return IoCountResult.failKind(.PermissionDenied);
        if (_.writeClosed) return IoCountResult.failKind(.BrokenPipe);
        if (input.len == 0) return IoCountResult.ok(0);

        if (_.flags.seekable and _.writePos < _.data.items.len) {
            const endPos = _.writePos + input.len;
            if (endPos > _.data.items.len) {
                _.data.resize(allocator, endPos) catch {
                    return IoCountResult.failKind(.OutOfMemory);
                };
            }
            @memcpy(_.data.items[_.writePos..endPos], input);
            _.writePos = endPos;
            return IoCountResult.ok(input.len);
        }

        _.data.appendSlice(allocator, input) catch {
            return IoCountResult.failKind(.OutOfMemory);
        };
        _.writePos = _.data.items.len;
        return IoCountResult.ok(input.len);
    }

    pub fn flush(*_): IoUnitResult {
        if (!_.open) return IoUnitResult.failKind(.ClosedDescriptor);
        if (!_.flags.writeable) return IoUnitResult.failKind(.PermissionDenied);
        _.flushCount += 1;
        return IoUnitResult.ok();
    }

    pub fn seek(*_, pos: SeekFrom): IoCountResult {
        if (!_.open) return IoCountResult.failKind(.ClosedDescriptor);
        if (!_.flags.seekable) return IoCountResult.failKind(.Unsupported);
        const curLen: i64 = @intCast(_.data.items.len);
        const curPos: i64 = @intCast(_.readPos);
        const target: i64 = switch (pos.tag) {
            .Start => pos.offset,
            .End => curLen + pos.offset,
            .Current => curPos + pos.offset,
        };
        if (target < 0) return IoCountResult.failKind(.InvalidInput);
        const newPos: usize = @intCast(target);
        _.readPos = newPos;
        _.writePos = newPos;
        return IoCountResult.ok(newPos);
    }

    pub fn shutdown(*_, how: ShutdownHow): IoUnitResult {
        if (!_.open) return IoUnitResult.failKind(.ClosedDescriptor);
        switch (how) {
            .Read => {
                _.readClosed = true;
            },
            .Write => {
                _.writeClosed = true;
            },
            .Both => {
                _.readClosed = true;
                _.writeClosed = true;
            },
        }
        return IoUnitResult.ok();
    }

    pub fn snapshot(): []const u8 {
        return _.data.items;
    }
}

/// Portable in-process descriptor table managing virtual `RawFd` / `RawHandle` / `RawSocket`
/// channels with reference counting (for `dup` / `tryCloneToOwned`) and clean RAII teardown.
pub struct VirtualFdTable {
    allocator: std.mem.Allocator,
    channels: std.ArrayListUnmanaged(VirtualChannel),
    nextFd: RawFd,

    pub static fn init(allocator: std.mem.Allocator): VirtualFdTable {
        return VirtualFdTable {
            allocator: allocator,
            channels: std.ArrayListUnmanaged(VirtualChannel).empty,
            nextFd: 3,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.channels.items.len) {
            _.channels.items[i].deinit(_.allocator);
            i += 1;
        }
        _.channels.deinit(_.allocator);
    }

    /// Allocate a new virtual descriptor with the given flags and optional initial content.
    pub fn openChannel(*_, flags: DescriptorFlags, initialData: []const u8): RawFd? {
        const fd = _.nextFd;
        _.nextFd += 1;
        let ch = VirtualChannel.init(fd, flags);
        if (initialData.len > 0) {
            ch.data.appendSlice(_.allocator, initialData) catch return null;
            ch.writePos = ch.data.items.len;
        }
        _.channels.append(_.allocator, ch) catch {
            ch.deinit(_.allocator);
            return null;
        };
        return fd;
    }

    /// Duplicate an existing open descriptor (allocates a new fd sharing the current snapshot).
    pub fn duplicate(*_, srcFd: RawFd): RawFd? {
        const src = _.findChannel(srcFd) orelse return null;
        if (!src.open) return null;
        const newFd = _.openChannel(src.flags, src.data.items) orelse return null;
        if (dst := _.findChannelMut(newFd)) {
            dst.readPos = src.readPos;
            dst.writePos = src.writePos;
            dst.readClosed = src.readClosed;
            dst.writeClosed = src.writeClosed;
        }
        return newFd;
    }

    /// Look up a channel by `fd` (read-only).
    pub fn findChannel(*_, fd: RawFd): (*const VirtualChannel)? {
        let i: usize = 0;
        while (i < _.channels.items.len) {
            if (_.channels.items[i].fd == fd) {
                return &_.channels.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Look up a channel by `fd` (mutable).
    pub fn findChannelMut(*_, fd: RawFd): (*VirtualChannel)? {
        let i: usize = 0;
        while (i < _.channels.items.len) {
            if (_.channels.items[i].fd == fd) {
                return &_.channels.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Read from descriptor `fd` into `buf`.
    pub fn readFd(*_, fd: RawFd, buf: []u8): IoCountResult {
        const ch = _.findChannelMut(fd) orelse return IoCountResult.failKind(.BadDescriptor);
        return ch.readBytes(buf);
    }

    /// Write `data` into descriptor `fd`.
    pub fn writeFd(*_, fd: RawFd, data: []const u8): IoCountResult {
        const ch = _.findChannelMut(fd) orelse return IoCountResult.failKind(.BadDescriptor);
        return ch.writeBytes(data, _.allocator);
    }

    /// Flush descriptor `fd`.
    pub fn flushFd(*_, fd: RawFd): IoUnitResult {
        const ch = _.findChannelMut(fd) orelse return IoUnitResult.failKind(.BadDescriptor);
        return ch.flush();
    }

    /// Seek descriptor `fd`.
    pub fn seekFd(*_, fd: RawFd, pos: SeekFrom): IoCountResult {
        const ch = _.findChannelMut(fd) orelse return IoCountResult.failKind(.BadDescriptor);
        return ch.seek(pos);
    }

    /// Close descriptor `fd`.
    pub fn closeFd(*_, fd: RawFd): IoUnitResult {
        const ch = _.findChannelMut(fd) orelse return IoUnitResult.failKind(.BadDescriptor);
        if (!ch.open) return IoUnitResult.failKind(.ClosedDescriptor);
        ch.open = false;
        return IoUnitResult.ok();
    }

    /// Check whether descriptor `fd` is currently open.
    pub fn isOpen(fd: RawFd): bool {
        let i: usize = 0;
        while (i < _.channels.items.len) {
            if (_.channels.items[i].fd == fd) {
                return _.channels.items[i].open;
            }
            i += 1;
        }
        return false;
    }

    /// Count how many descriptors are currently open.
    pub fn openCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.channels.items.len) {
            if (_.channels.items[i].open) count += 1;
            i += 1;
        }
        return count;
    }

    /// Return the full written bytes of a channel for inspection.
    pub fn channelBytes(fd: RawFd): ([]const u8)? {
        let i: usize = 0;
        while (i < _.channels.items.len) {
            if (_.channels.items[i].fd == fd) {
                return _.channels.items[i].snapshot();
            }
            i += 1;
        }
        return null;
    }
}
