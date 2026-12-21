// Unix / Linux file descriptor syscall implementation for filedescriptor (crates.io/filedescriptor@0.8.3).
// Reuses cap:sys FD, fcntl constants, and linuxSyscallErrno for portable POSIX I/O.

const std = @import("std");
import {
    FD,
    F_DUPFD,
    F_DUPFD_CLOEXEC,
    F_GETFD,
    F_SETFD,
    F_GETFL,
    F_SETFL,
    FD_CLOEXEC,
    O_NONBLOCK,
    O_CLOEXEC,
    EINTR,
    EAGAIN,
    EWOULDBLOCK,
    EBADF,
    EINVAL,
    EMFILE,
    ENFILE,
    EPIPE,
    linuxSyscallErrno,
} from "cap:sys";

/// Raw POSIX file descriptor type.
pub type RawFileDescriptor = i32;

/// Raw POSIX socket descriptor type.
pub type SocketDescriptor = i32;

/// Standard POSIX stdio descriptor numbers.
pub const STDIN_FILENO: i32 = 0;
pub const STDOUT_FILENO: i32 = 1;
pub const STDERR_FILENO: i32 = 2;

/// POSIX poll(2) event bitmasks (matching `<poll.h>`).
pub const POLLIN: i16 = 0x0001;
pub const POLLPRI: i16 = 0x0002;
pub const POLLOUT: i16 = 0x0004;
pub const POLLERR: i16 = 0x0008;
pub const POLLHUP: i16 = 0x0010;
pub const POLLNVAL: i16 = 0x0020;
pub const POLLRDNORM: i16 = 0x0040;
pub const POLLWRNORM: i16 = 0x0100;

/// Errors returned by `filedescriptor` operations (mirrors upstream `filedescriptor::Error`).
pub const FdError = error {
    Cloexec,
    Fcntl,
    FionBio,
    Dup,
    Dup2,
    Pipe,
    Socketpair,
    Poll,
    Io,
    BadFileDescriptor,
    WouldBlock,
    Interrupted,
    InvalidArgument,
    TooManyOpenFiles,
    BrokenPipe,
    OutOfMemory,
    Unsupported,
};

/// Maps a Linux errno code to `FdError`, using `fallback` for generic syscall failures.
pub fn mapErrno(err_code: i32, fallback: FdError): FdError {
    if (err_code == EBADF) return FdError.BadFileDescriptor;
    if (err_code == EAGAIN || err_code == EWOULDBLOCK) return FdError.WouldBlock;
    if (err_code == EINTR) return FdError.Interrupted;
    if (err_code == EINVAL) return FdError.InvalidArgument;
    if (err_code == EMFILE || err_code == ENFILE) return FdError.TooManyOpenFiles;
    if (err_code == EPIPE) return FdError.BrokenPipe;
    return fallback;
}

/// Portable `pollfd` structure matching POSIX `struct pollfd` layout.
pub struct PollFd {
    fd: i32,
    events: i16,
    revents: i16 = 0,

    pub static fn init(raw_fd: i32, watch_events: i16): PollFd {
        return PollFd{
            fd: raw_fd,
            events: watch_events,
            revents: 0,
        };
    }

    pub static fn readable(raw_fd: i32): PollFd {
        return PollFd.init(raw_fd, POLLIN);
    }

    pub static fn writable(raw_fd: i32): PollFd {
        return PollFd.init(raw_fd, POLLOUT);
    }

    pub static fn readWrite(raw_fd: i32): PollFd {
        return PollFd.init(raw_fd, POLLIN | POLLOUT);
    }

    /// Returns true if any of the bits in `mask` are set in `revents`.
    pub fn hasEvent(mask: i16): bool {
        return (_.revents & mask) != 0;
    }

    /// Returns true if the descriptor is ready to read without blocking.
    pub fn isReadable(): bool {
        return _.hasEvent(POLLIN);
    }

    /// Returns true if the descriptor is ready to write without blocking.
    pub fn isWritable(): bool {
        return _.hasEvent(POLLOUT);
    }

    /// Returns true if an error condition occurred on the descriptor.
    pub fn hasError(): bool {
        return _.hasEvent(POLLERR);
    }

    /// Returns true if the peer closed its end of the channel.
    pub fn isHangup(): bool {
        return _.hasEvent(POLLHUP);
    }

    /// Returns true if the file descriptor was invalid.
    pub fn isInvalid(): bool {
        return _.hasEvent(POLLNVAL);
    }

    /// Clears `revents` before a subsequent poll call.
    pub fn clearRevents(*_) {
        _.revents = 0;
    }
}

/// Owned RAII OS file descriptor handle (mirrors upstream `OwnedHandle`).
pub struct OwnedHandle {
    handle: i32 = -1,

    /// Takes ownership of an already-open raw file descriptor.
    pub static fn fromRawFd(raw_fd: i32): OwnedHandle {
        return OwnedHandle{ handle: raw_fd };
    }

    /// Takes ownership of a `cap:sys` `FD`.
    pub static fn fromFd(fd: FD): OwnedHandle {
        return OwnedHandle{ handle: fd.raw };
    }

    /// Duplicates `raw_fd` with `FD_CLOEXEC` atomically via `F_DUPFD_CLOEXEC`.
    pub static fn dupRaw(raw_fd: i32): FdError!OwnedHandle {
        if (raw_fd < 0) return FdError.BadFileDescriptor;
        while (true) {
            const rc = std.os.linux.fcntl(raw_fd, F_DUPFD_CLOEXEC, 0);
            const err_code = linuxSyscallErrno(rc);
            if (err_code == 0) {
                return OwnedHandle{ handle: @intCast(rc) };
            }
            if (err_code == EINTR) continue;
            return mapErrno(err_code, FdError.Dup);
        }
    }

    /// Duplicates `raw_fd` onto `dest_fd` using `dup2` and sets `FD_CLOEXEC`.
    pub static fn dup2Raw(raw_fd: i32, dest_fd: i32): FdError!OwnedHandle {
        if (raw_fd < 0 || dest_fd < 0) return FdError.BadFileDescriptor;
        while (true) {
            const rc = std.os.linux.dup2(raw_fd, dest_fd);
            const err_code = linuxSyscallErrno(rc);
            if (err_code == 0) {
                let h = OwnedHandle{ handle: @intCast(rc) };
                try h.setCloexec(true);
                return h;
            }
            if (err_code == EINTR) continue;
            return mapErrno(err_code, FdError.Dup2);
        }
    }

    /// Returns true if this handle holds a valid (non-negative) descriptor.
    pub fn isValid(): bool {
        return _.handle >= 0;
    }

    /// Returns the raw integer file descriptor without transferring ownership.
    pub fn asRawFd(): i32 {
        return _.handle;
    }

    /// Returns a `cap:sys` `FD` view of this handle.
    pub fn asFd(): FD {
        return FD.fromNative(_.handle);
    }

    /// Releases ownership and returns the raw file descriptor (will not close on `deinit`).
    pub fn intoRawFd(*_): i32 {
        const fd = _.handle;
        _.handle = -1;
        return fd;
    }

    /// Duplicates this handle into a new independent `OwnedHandle` with `FD_CLOEXEC`.
    pub fn tryClone(): FdError!OwnedHandle {
        return OwnedHandle.dupRaw(_.handle);
    }

    /// Sets or clears `FD_CLOEXEC` on this descriptor.
    pub fn setCloexec(enabled: bool): FdError!void {
        if (_.handle < 0) return FdError.BadFileDescriptor;
        const cur_rc = std.os.linux.fcntl(_.handle, F_GETFD, 0);
        const cur_err = linuxSyscallErrno(cur_rc);
        if (cur_err != 0) return mapErrno(cur_err, FdError.Fcntl);
        const cur_flags: i32 = @intCast(cur_rc);
        const next_flags: i32 = if (enabled) (cur_flags | FD_CLOEXEC) else (cur_flags & (~FD_CLOEXEC));
        if (next_flags != cur_flags) {
            const set_rc = std.os.linux.fcntl(_.handle, F_SETFD, @intCast(next_flags));
            const set_err = linuxSyscallErrno(set_rc);
            if (set_err != 0) return mapErrno(set_err, FdError.Cloexec);
        }
    }

    /// Queries whether `FD_CLOEXEC` is currently set on this descriptor.
    pub fn isCloexec(): FdError!bool {
        if (_.handle < 0) return FdError.BadFileDescriptor;
        const cur_rc = std.os.linux.fcntl(_.handle, F_GETFD, 0);
        const cur_err = linuxSyscallErrno(cur_rc);
        if (cur_err != 0) return mapErrno(cur_err, FdError.Fcntl);
        const cur_flags: i32 = @intCast(cur_rc);
        return (cur_flags & FD_CLOEXEC) != 0;
    }

    /// Sets or clears `O_NONBLOCK` on this descriptor.
    pub fn setNonBlocking(non_blocking: bool): FdError!void {
        if (_.handle < 0) return FdError.BadFileDescriptor;
        const cur_rc = std.os.linux.fcntl(_.handle, F_GETFL, 0);
        const cur_err = linuxSyscallErrno(cur_rc);
        if (cur_err != 0) return mapErrno(cur_err, FdError.Fcntl);
        const cur_flags: i32 = @intCast(cur_rc);
        const next_flags: i32 = if (non_blocking) (cur_flags | O_NONBLOCK) else (cur_flags & (~O_NONBLOCK));
        if (next_flags != cur_flags) {
            const set_rc = std.os.linux.fcntl(_.handle, F_SETFL, @intCast(next_flags));
            const set_err = linuxSyscallErrno(set_rc);
            if (set_err != 0) return mapErrno(set_err, FdError.FionBio);
        }
    }

    /// Queries whether `O_NONBLOCK` is currently set on this descriptor.
    pub fn isNonBlocking(): FdError!bool {
        if (_.handle < 0) return FdError.BadFileDescriptor;
        const cur_rc = std.os.linux.fcntl(_.handle, F_GETFL, 0);
        const cur_err = linuxSyscallErrno(cur_rc);
        if (cur_err != 0) return mapErrno(cur_err, FdError.Fcntl);
        const cur_flags: i32 = @intCast(cur_rc);
        return (cur_flags & O_NONBLOCK) != 0;
    }

    /// Reads up to `buf.len` bytes from this descriptor, retrying on `EINTR`.
    pub fn read(buf: []u8): FdError!usize {
        if (_.handle < 0) return FdError.BadFileDescriptor;
        if (buf.len == 0) return 0;
        while (true) {
            const rc = std.os.linux.read(_.handle, buf.ptr, buf.len);
            const err_code = linuxSyscallErrno(rc);
            if (err_code == 0) return rc;
            if (err_code == EINTR) continue;
            return mapErrno(err_code, FdError.Io);
        }
    }

    /// Writes up to `data.len` bytes to this descriptor, retrying on `EINTR`.
    pub fn write(data: []const u8): FdError!usize {
        if (_.handle < 0) return FdError.BadFileDescriptor;
        if (data.len == 0) return 0;
        while (true) {
            const rc = std.os.linux.write(_.handle, data.ptr, data.len);
            const err_code = linuxSyscallErrno(rc);
            if (err_code == 0) return rc;
            if (err_code == EINTR) continue;
            return mapErrno(err_code, FdError.Io);
        }
    }

    /// Writes all bytes in `data` to this descriptor.
    pub fn writeAll(data: []const u8): FdError!void {
        let written: usize = 0;
        while (written < data.len) {
            const n = try _.write(data[written..]);
            if (n == 0) return FdError.Io;
            written += n;
        }
    }

    /// Reads until `buf` is filled or EOF is reached, returning total bytes read.
    pub fn readAll(buf: []u8): FdError!usize {
        let total: usize = 0;
        while (total < buf.len) {
            const n = try _.read(buf[total..]);
            if (n == 0) break;
            total += n;
        }
        return total;
    }

    /// Closes this descriptor if valid and marks it invalid.
    pub fn close(*_) {
        if (_.handle >= 0) {
            * = std.os.linux.close(_.handle);
            _.handle = -1;
        }
    }

    /// Alias for `close()` for standard CP RAII `defer h.deinit()`.
    pub fn deinit(*_) {
        _.close();
    }
}

/// Pair of raw file descriptors returned by `unixPipe` or `unixSocketpair`.
pub struct RawFdPair {
    first: OwnedHandle,
    second: OwnedHandle,
}

/// Creates a Unix kernel pipe with `O_CLOEXEC` set atomically via `pipe2(2)`.
pub fn unixPipe(): FdError!RawFdPair {
    let fds: [2]i32 = [-1, -1];
    const rc = std.os.linux.pipe2(&fds, std.os.linux.O{ .CLOEXEC = true });
    const err_code = linuxSyscallErrno(rc);
    if (err_code != 0) {
        return mapErrno(err_code, FdError.Pipe);
    }
    return RawFdPair{
        first: OwnedHandle.fromRawFd(fds[0]),
        second: OwnedHandle.fromRawFd(fds[1]),
    };
}

/// Creates a pair of connected Unix-domain `SOCK_STREAM` sockets with `SOCK_CLOEXEC`.
pub fn unixSocketpair(): FdError!RawFdPair {
    let fds: [2]i32 = [-1, -1];
    const sock_type: u32 = std.os.linux.SOCK.STREAM | std.os.linux.SOCK.CLOEXEC;
    const rc = std.os.linux.socketpair(std.os.linux.AF.UNIX, sock_type, 0, &fds);
    const err_code = linuxSyscallErrno(rc);
    if (err_code != 0) {
        return mapErrno(err_code, FdError.Socketpair);
    }
    return RawFdPair{
        first: OwnedHandle.fromRawFd(fds[0]),
        second: OwnedHandle.fromRawFd(fds[1]),
    };
}

/// Unsets `FD_CLOEXEC` on `raw_fd` (used after redirecting stdin/stdout/stderr).
pub fn unsetCloexec(raw_fd: i32): FdError!void {
    const h = OwnedHandle.fromRawFd(raw_fd);
    try h.setCloexec(false);
}

/// Redirects `std_fd` (0/1/2) to `source_fd`, returning an `OwnedHandle`
/// holding a duplicate of the original `std_fd`.
pub fn unixRedirectStdio(source_fd: i32, std_fd: i32): FdError!OwnedHandle {
    let original = try OwnedHandle.dupRaw(std_fd);
    errdefer original.close();
    let duped = try OwnedHandle.dup2Raw(source_fd, std_fd);
    // Transfer ownership of std_fd to the process stdio table so duped doesn't close it
    * = duped.intoRawFd();
    try unsetCloexec(std_fd);
    return original;
}

/// Waits for I/O readiness events on `pfds` using Linux `poll(2)`.
/// If `timeout_ms` is `null`, blocks indefinitely; otherwise waits up to `timeout_ms` ms.
/// Retries automatically on `EINTR` (matching upstream `poll_impl`).
pub fn unixPoll(pfds: []PollFd, timeout_ms: i32?): FdError!usize {
    const t: i32 = timeout_ms orelse -1;
    if (pfds.len == 0) {
        if (t == 0) return 0;
        let dummy: [1]std.os.linux.pollfd = undefined;
        dummy[0].fd = -1;
        dummy[0].events = 0;
        dummy[0].revents = 0;
        while (true) {
            const rc = std.os.linux.poll(&dummy, 0, t);
            const err_code = linuxSyscallErrno(rc);
            if (err_code == 0) return rc;
            if (err_code == EINTR) continue;
            return mapErrno(err_code, FdError.Poll);
        }
    }

    // Stack fast-path up to 64 fds (avoids heap allocation for typical poll calls)
    if (pfds.len <= 64) {
        let sys_fds: [64]std.os.linux.pollfd = undefined;
        for (i of 0..pfds.len) {
            sys_fds[i].fd = pfds[i].fd;
            sys_fds[i].events = pfds[i].events;
            sys_fds[i].revents = 0;
        }
        while (true) {
            const rc = std.os.linux.poll(&sys_fds, @intCast(pfds.len), t);
            const err_code = linuxSyscallErrno(rc);
            if (err_code == 0) {
                for (i of 0..pfds.len) {
                    pfds[i] = PollFd{ fd: pfds[i].fd, events: pfds[i].events, revents: sys_fds[i].revents };
                }
                return rc;
            }
            if (err_code == EINTR) continue;
            return mapErrno(err_code, FdError.Poll);
        }
    }

    // Fallback for > 64 descriptors using page allocator
    const alloc = std.heap.page_allocator;
    let sys_slice = unsafe { alloc.alloc(std.os.linux.pollfd, pfds.len) } catch return FdError.OutOfMemory;
    defer { unsafe { alloc.free(sys_slice); } }
    for (i of 0..pfds.len) {
        sys_slice[i].fd = pfds[i].fd;
        sys_slice[i].events = pfds[i].events;
        sys_slice[i].revents = 0;
    }
    while (true) {
        const rc = std.os.linux.poll(sys_slice.ptr, @intCast(pfds.len), t);
        const err_code = linuxSyscallErrno(rc);
        if (err_code == 0) {
            for (i of 0..pfds.len) {
                pfds[i] = PollFd{ fd: pfds[i].fd, events: pfds[i].events, revents: sys_slice[i].revents };
            }
            return rc;
        }
        if (err_code == EINTR) continue;
        return mapErrno(err_code, FdError.Poll);
    }
}

/// Maximum descriptor number supported by POSIX `select(2)` bitsets (`FD_SETSIZE`).
pub const FD_SETSIZE: usize = 1024;

/// Portable POSIX `fd_set` bitmask (mirrors the macOS `select(2)` fallback in
/// upstream `filedescriptor-0.8.3/src/unix.rs:446-560`).
pub struct FdSet {
    bits: [16]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],

    pub static fn zero(): FdSet {
        return FdSet{};
    }

    /// Sets bit `fd` in the set; returns `FdError.InvalidArgument` if out of range.
    pub fn set(*_, raw_fd: i32): FdError!void {
        if (raw_fd < 0 || @as(usize, @intCast(raw_fd)) >= FD_SETSIZE) {
            return FdError.InvalidArgument;
        }
        const u: usize = @intCast(raw_fd);
        const word = u / 64;
        const bit: u6 = @intCast(u % 64);
        _.bits[word] |= (@as(u64, 1) << bit);
    }

    /// Clears bit `fd` in the set.
    pub fn clear(*_, raw_fd: i32) {
        if (raw_fd < 0 || @as(usize, @intCast(raw_fd)) >= FD_SETSIZE) return;
        const u: usize = @intCast(raw_fd);
        const word = u / 64;
        const bit: u6 = @intCast(u % 64);
        _.bits[word] &= ~(@as(u64, 1) << bit);
    }

    /// Returns true if bit `fd` is set.
    pub fn isSet(raw_fd: i32): bool {
        if (raw_fd < 0 || @as(usize, @intCast(raw_fd)) >= FD_SETSIZE) return false;
        const u: usize = @intCast(raw_fd);
        const word = u / 64;
        const bit: u6 = @intCast(u % 64);
        return (_.bits[word] & (@as(u64, 1) << bit)) != 0;
    }

    /// Returns the number of descriptors currently set in this bitmask.
    pub fn count(): usize {
        let total: usize = 0;
        for (w of _.bits) {
            total += @popCount(w);
        }
        return total;
    }

    /// Returns the highest set descriptor number, or `-1` if empty.
    pub fn maxFd(): i32 {
        let w_idx: usize = _.bits.len;
        while (w_idx > 0) {
            w_idx -= 1;
            const w = _.bits[w_idx];
            if (w != 0) {
                const leading: usize = @clz(w);
                const bit_pos: usize = 63 - leading;
                return @intCast(w_idx * 64 + bit_pos);
            }
        }
        return -1;
    }

    /// Clears all descriptor bits.
    pub fn reset(*_) {
        for (i of 0.._.bits.len) {
            _.bits[i] = 0;
        }
    }
}

/// Reusable dynamic `PollFd` collection for polling multiple descriptors repeatedly.
pub struct PollSet {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(PollFd) = std.ArrayList(PollFd).empty,

    pub static fn init(alloc: std.mem.Allocator): PollSet {
        return PollSet{
            alloc: alloc,
            entries: std.ArrayList(PollFd).empty,
        };
    }

    /// Appends a descriptor watch entry and returns its slot index.
    pub fn add(*_, raw_fd: i32, events: i16): FdError!usize {
        const idx = _.entries.items.len;
        _.entries.append(_.alloc, PollFd.init(raw_fd, events)) catch return FdError.OutOfMemory;
        return idx;
    }

    /// Returns the number of watched descriptors.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns true if no descriptors are registered.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Clears all revents and invokes `unixPoll` on all registered entries.
    pub fn poll(*_, timeout_ms: i32?): FdError!usize {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].revents = 0;
        }
        return unixPoll(_.entries.items, timeout_ms);
    }

    /// Returns the `revents` bitmask at slot `idx`, or 0 if out of range.
    pub fn reventsAt(idx: usize): i16 {
        if (idx >= _.entries.items.len) return 0;
        return _.entries.items[idx].revents;
    }

    /// Returns true if slot `idx` reported `POLLIN`.
    pub fn isReadableAt(idx: usize): bool {
        if (idx >= _.entries.items.len) return false;
        return _.entries.items[idx].isReadable();
    }

    /// Returns true if slot `idx` reported `POLLOUT`.
    pub fn isWritableAt(idx: usize): bool {
        if (idx >= _.entries.items.len) return false;
        return _.entries.items[idx].isWritable();
    }

    /// Removes all entries while retaining capacity.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Frees underlying storage.
    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
    }
}
